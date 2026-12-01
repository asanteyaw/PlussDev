#pragma once

// Running your own work in parallel: a parallel loop (parfor), a parallel map (parmap), and tasks that run in the
// background (spawn, with wait and next to collect them). Every Series operation already spreads its own work over the
// cores; these are for running many independent pieces of work at once, such as the paths of a simulation or the
// models of a parameter sweep.
//
// The work runs on one pool of threads (threads() of them, all cores by default). Inside it, Series operations run on
// the thread they are called from, so the pieces do not compete for the cores. Each iteration of parfor and parmap can
// take its own random seed, derived from one base seed and its index, so a parallel simulation gives the same answer
// on every run and with any number of threads.

#include <pluss/core.h>
#include <pluss/exception.h>

#include "MSharp/Parallel.h"
#include "pluss/tils/kit/rng_seed.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace pluss::tils {

// How a parallel loop is run.
struct ParforOptions {
  std::int64_t workers = 0;           // at most this many threads at once; 0: all of threads()
  std::int64_t chunk = 0;             // iterations taken at a time by a thread; 0: chosen from n and the threads
  std::optional<std::uint64_t> seed;  // base of the iterations' seeds; unset: rng_seed()
};

namespace detail {

// What one error says, whatever was thrown.
inline std::string thrown_text(const std::exception_ptr& error) {
  try {
    std::rethrow_exception(error);
  } catch (const pluss::Error& e) {
    return e.message();
  } catch (const std::exception& e) {
    return e.what();
  } catch (...) {
    return "an exception that is not a std::exception";
  }
}

// The threads that run parfor iterations and spawned tasks. Its threads are marked as workers, so a Series operation
// inside them runs on that thread instead of handing its work to the cores again.
class TaskPool {
 public:
  static TaskPool& instance() {
    static TaskPool pool;
    return pool;
  }

  std::int64_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return static_cast<std::int64_t>(threads_.size());
  }

  // Changes the number of threads: the work queued so far is kept, and finishes on the new threads.
  void resize(std::int64_t count) {
    count = std::max<std::int64_t>(1, count);
    stop_threads_();
    start_threads_(count);
  }

  void submit(std::function<void()> job) {
    {
      std::lock_guard<std::mutex> lock(mutex_);
      queue_.push_back(std::move(job));
    }
    ready_.notify_one();
  }

  // Whether the calling thread is one of the pool's: work started from inside the pool runs where it is.
  static bool inside() noexcept { return in_pool_(); }

  ~TaskPool() { stop_threads_(); }

 private:
  TaskPool() {
    const auto cores = static_cast<std::int64_t>(std::max(1u, std::thread::hardware_concurrency()));
    start_threads_(cores);
  }

  static bool& in_pool_() noexcept {
    static thread_local bool flag = false;
    return flag;
  }

  void start_threads_(std::int64_t count) {
    std::lock_guard<std::mutex> lock(mutex_);
    stopping_ = false;
    for (std::int64_t i = 0; i < count; ++i) {
      threads_.emplace_back([this] {
        in_pool_() = true;
        pluss::msharp::g_in_parallel_worker = true;  // Series operations here run on this thread
        while (true) {
          std::function<void()> job;
          {
            std::unique_lock<std::mutex> wait_lock(mutex_);
            ready_.wait(wait_lock, [this] { return stopping_ || !queue_.empty(); });
            if (stopping_) return;
            job = std::move(queue_.front());
            queue_.pop_front();
          }
          job();
        }
      });
    }
  }

  void stop_threads_() {
    std::vector<std::thread> old;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      stopping_ = true;
      old.swap(threads_);
    }
    ready_.notify_all();
    for (auto& thread : old) {
      if (thread.joinable()) thread.join();
    }
  }

  mutable std::mutex mutex_;
  std::condition_variable ready_;
  std::deque<std::function<void()>> queue_;
  std::vector<std::thread> threads_;
  bool stopping_ = false;
};

// Marks the calling thread as a worker while a loop runs on it too, and restores it afterwards.
class WorkerMark {
 public:
  WorkerMark() : saved_(pluss::msharp::g_in_parallel_worker) { pluss::msharp::g_in_parallel_worker = true; }
  ~WorkerMark() { pluss::msharp::g_in_parallel_worker = saved_; }
  WorkerMark(const WorkerMark&) = delete;
  WorkerMark& operator=(const WorkerMark&) = delete;

 private:
  bool saved_;
};

// Calls body(i) or body(i, seed), whichever the body takes.
template <class Body>
void call_iteration(Body& body, std::int64_t i, std::uint64_t base) {
  if constexpr (std::is_invocable_v<Body&, std::int64_t, std::uint64_t>) {
    body(i, derive_seed(base, static_cast<std::uint64_t>(i)));
  } else {
    static_assert(std::is_invocable_v<Body&, std::int64_t>,
                  "parfor: the body must take the iteration index (std::int64_t), or the index and its seed");
    body(i);
  }
}

}  // namespace detail

// How many threads run parallel work (parfor, parmap, spawn). All cores by default.
inline std::int64_t threads() { return detail::TaskPool::instance().size(); }

// Sets how many threads run parallel work. Work already submitted finishes on the new threads.
inline void threads(std::int64_t count) {
  PLUSS_CHECK(count >= 1, "threads: the number of threads must be at least 1, got " + std::to_string(count));
  detail::TaskPool::instance().resize(count);
}

// Runs body for every i in [begin, end), many at a time: the iterations must not depend on one another. body takes the
// index, or the index and that iteration's seed (the same for that index on every run, whatever the thread). The loop
// returns when every iteration has run. An error in one stops the iterations not yet started and is raised here,
// naming the iteration. A parfor started inside parallel work runs its iterations one after another, where it is.
template <class Body>
void parfor(std::int64_t begin, std::int64_t end, Body body, const ParforOptions& options = {}) {
  PLUSS_CHECK(options.workers >= 0, "parfor: workers must be 0 (all threads) or more, got " + std::to_string(options.workers));
  PLUSS_CHECK(options.chunk >= 0, "parfor: chunk must be 0 (chosen for you) or more, got " + std::to_string(options.chunk));
  if (end <= begin) return;
  const std::uint64_t base = options.seed.value_or(rng_seed());
  const std::int64_t n = end - begin;
  auto& pool = detail::TaskPool::instance();
  const std::int64_t available = options.workers > 0 ? std::min(options.workers, pool.size()) : pool.size();
  if (detail::TaskPool::inside() || available <= 1 || n == 1) {
    detail::WorkerMark mark;
    for (std::int64_t i = begin; i < end; ++i) {
      try {
        detail::call_iteration(body, i, base);
      } catch (...) {
        PLUSS_FAIL("parfor: iteration " + std::to_string(i) + " failed: " + detail::thrown_text(std::current_exception()));
      }
    }
    return;
  }
  // Iterations are taken a chunk at a time, so a slow iteration does not hold up the others; by default each thread
  // takes about eight chunks over the loop.
  const std::int64_t chunk = options.chunk > 0 ? options.chunk : std::max<std::int64_t>(1, n / (available * 8));
  struct Shared {
    std::atomic<std::int64_t> next{0};
    std::atomic<bool> failed{false};
    std::mutex mutex;
    std::condition_variable done;
    std::int64_t active = 0;
    std::int64_t failed_at = -1;
    std::exception_ptr error;
  };
  auto shared = std::make_shared<Shared>();
  auto run = [shared, &body, begin, end, chunk, base] {
    while (!shared->failed.load(std::memory_order_relaxed)) {
      const std::int64_t first = begin + shared->next.fetch_add(chunk, std::memory_order_relaxed);
      if (first >= end) break;
      const std::int64_t last = std::min(end, first + chunk);
      for (std::int64_t i = first; i < last; ++i) {
        try {
          detail::call_iteration(body, i, base);
        } catch (...) {
          std::lock_guard<std::mutex> lock(shared->mutex);
          if (!shared->error || i < shared->failed_at) {
            shared->error = std::current_exception();
            shared->failed_at = i;
          }
          shared->failed.store(true, std::memory_order_relaxed);
          return;
        }
      }
    }
  };
  // A helper counts itself in before it looks for work, so the loop waits for every helper that took iterations; one
  // that starts after all were taken finds none and leaves without touching the body.
  auto helper = [shared, run] {
    {
      std::lock_guard<std::mutex> lock(shared->mutex);
      ++shared->active;
    }
    run();
    {
      std::lock_guard<std::mutex> lock(shared->mutex);
      --shared->active;
    }
    shared->done.notify_all();
  };
  for (std::int64_t t = 1; t < available; ++t) pool.submit(helper);
  {
    detail::WorkerMark mark;  // the calling thread takes iterations too
    run();
  }
  {
    std::unique_lock<std::mutex> lock(shared->mutex);
    shared->done.wait(lock, [&] {
      return shared->active == 0 && (shared->failed.load() || shared->next.load() >= end - begin);
    });
  }
  if (shared->error) {
    PLUSS_FAIL("parfor: iteration " + std::to_string(shared->failed_at) + " failed: " + detail::thrown_text(shared->error));
  }
}

// parfor over 0, 1, ..., n - 1.
template <class Body>
void parfor(std::int64_t n, Body body, const ParforOptions& options = {}) {
  parfor(std::int64_t{0}, n, std::move(body), options);
}

// fn(i) (or fn(i, seed)) for i = 0, 1, ..., n - 1, run as parfor does, with the results in order: a Series when fn
// returns a number, a std::vector of the results otherwise.
template <class Fn>
auto parmap(std::int64_t n, Fn fn, const ParforOptions& options = {}) {
  PLUSS_CHECK(n >= 0, "parmap: n must be 0 or more, got " + std::to_string(n));
  using Result = std::decay_t<decltype([&] {
    if constexpr (std::is_invocable_v<Fn&, std::int64_t, std::uint64_t>) return fn(std::int64_t{}, std::uint64_t{});
    else return fn(std::int64_t{});
  }())>;
  static_assert(!std::is_void_v<Result>, "parmap: fn must return a value; use parfor for work that returns nothing");
  std::vector<std::optional<Result>> slots(static_cast<std::size_t>(n));
  parfor(n, [&](std::int64_t i, std::uint64_t seed) {
    if constexpr (std::is_invocable_v<Fn&, std::int64_t, std::uint64_t>) slots[static_cast<std::size_t>(i)].emplace(fn(i, seed));
    else slots[static_cast<std::size_t>(i)].emplace(fn(i));
  }, options);
  std::vector<Result> results;
  results.reserve(slots.size());
  for (auto& slot : slots) results.push_back(std::move(*slot));
  if constexpr (std::is_arithmetic_v<Result> && !std::is_same_v<Result, bool>) {
    return pluss::make_series(std::move(results));
  } else {
    return results;
  }
}

// A value that a spawned task will produce. get() waits for it (raising the task's error, if it failed); ready() says
// whether it has finished; wait_for(seconds) waits at most that long; cancel() stops a task that has not started.
// Copies share one task.
template <class T>
class Future {
 public:
  Future() = default;

  // The task's value, waiting for it if needed. A task that has not started yet runs here, at once, so a task that
  // waits for another task never waits behind it in the queue.
  T get() const {
    auto& s = state();
    s.run_here();
    std::unique_lock<std::mutex> lock(s.mutex);
    s.finished.wait(lock, [&] { return s.status == Status::Done || s.status == Status::Cancelled; });
    PLUSS_CHECK(s.status != Status::Cancelled, "Future::get: the task was cancelled before it ran");
    if (s.error) PLUSS_FAIL("spawn: the task failed: " + detail::thrown_text(s.error));
    if constexpr (!std::is_void_v<T>) return *s.value;
  }

  bool ready() const {
    auto& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    return s.status == Status::Done || s.status == Status::Cancelled;
  }

  // Waits until the task has finished, or at most `seconds`; says whether it finished.
  bool wait_for(double seconds) const {
    auto& s = state();
    std::unique_lock<std::mutex> lock(s.mutex);
    return s.finished.wait_for(lock, std::chrono::duration<double>(seconds),
                               [&] { return s.status == Status::Done || s.status == Status::Cancelled; });
  }

  // Stops the task if it has not started; says whether it did. A task already running or finished is not touched.
  bool cancel() const {
    auto& s = state();
    std::lock_guard<std::mutex> lock(s.mutex);
    if (s.status != Status::Queued) return false;
    s.status = Status::Cancelled;
    s.finished.notify_all();
    return true;
  }

  bool valid() const noexcept { return state_ != nullptr; }

 private:
  enum class Status { Queued, Running, Done, Cancelled };
  struct State {
    std::mutex mutex;
    std::condition_variable finished;
    Status status = Status::Queued;
    std::function<T()> work;
    std::optional<std::conditional_t<std::is_void_v<T>, bool, T>> value;
    std::exception_ptr error;
    bool taken = false;  // next() has handed this one out

    // Runs the task on the calling thread if no thread has started it yet.
    void run_here() {
      {
        std::lock_guard<std::mutex> lock(mutex);
        if (status != Status::Queued) return;
        status = Status::Running;
      }
      execute();
    }

    void execute() {
      std::exception_ptr caught;
      std::optional<std::conditional_t<std::is_void_v<T>, bool, T>> result;
      {
        detail::WorkerMark mark;
        try {
          if constexpr (std::is_void_v<T>) {
            work();
            result.emplace(true);
          } else {
            result.emplace(work());
          }
        } catch (...) {
          caught = std::current_exception();
        }
      }
      {
        std::lock_guard<std::mutex> lock(mutex);
        value = std::move(result);
        error = caught;
        status = Status::Done;
        work = nullptr;
      }
      finished.notify_all();
    }
  };

  State& state() const {
    PLUSS_CHECK(state_ != nullptr, "Future: this future has no task; get one from spawn(...)");
    return *state_;
  }

  std::shared_ptr<State> state_;

  template <class Fn>
  friend auto spawn(Fn fn) -> Future<std::invoke_result_t<Fn&>>;
  template <class U>
  friend std::size_t next(std::vector<Future<U>>& futures);
};

// Runs fn() in the background and returns at once; the Future gives its value when it is ready.
template <class Fn>
auto spawn(Fn fn) -> Future<std::invoke_result_t<Fn&>> {
  using T = std::invoke_result_t<Fn&>;
  Future<T> future;
  future.state_ = std::make_shared<typename Future<T>::State>();
  future.state_->work = std::move(fn);
  auto state = future.state_;
  detail::TaskPool::instance().submit([state] {
    {
      std::lock_guard<std::mutex> lock(state->mutex);
      if (state->status != Future<T>::Status::Queued) return;  // cancelled, or run by a waiting get()
      state->status = Future<T>::Status::Running;
    }
    state->execute();
  });
  return future;
}

// Waits until every future given has finished (or was cancelled).
template <class... Futures>
void wait(const Futures&... futures) {
  (futures.wait_for(1e12), ...);
}

template <class T>
void wait(const std::vector<Future<T>>& futures) {
  for (const auto& future : futures) future.wait_for(1e12);
}

// The position of a future that has finished and that next() has not given before, waiting for one if none has:
// results are taken in the order they finish. Raises an error when every future was already given.
template <class T>
std::size_t next(std::vector<Future<T>>& futures) {
  while (true) {
    bool left = false;
    for (std::size_t i = 0; i < futures.size(); ++i) {
      auto& s = futures[i].state();
      std::lock_guard<std::mutex> lock(s.mutex);
      if (s.taken) continue;
      left = true;
      if (s.status == Future<T>::Status::Done || s.status == Future<T>::Status::Cancelled) {
        s.taken = true;
        return i;
      }
    }
    PLUSS_CHECK(left, "next: every future has already been given; there is nothing left to wait for");
    std::this_thread::sleep_for(std::chrono::microseconds(200));
  }
}

}  // namespace pluss::tils
