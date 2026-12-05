# Parallel work: parfor, parmap and tasks

```{raw} html
<meta name="pluss-doc-kind" content="guide">
```

[Back to PlussTils](../index.md) · [PlussTils Core Manual](core.md)

For signatures and individual contracts, see the [Parallel API Reference](../api/parallel.md).

Every Series operation already spreads its own work over the cores. These utilities are for the other kind of parallel work: many independent pieces run at once, such as the paths of a simulation, the models of a parameter sweep, or files loaded while a model fits.

```cpp
#include <pluss/tils/kit/parallel.h>   // or <pluss/tils.h>, which includes it
```

## How it works

| Function | What it does |
|---|---|
| `void pluss::tils::parfor(std::int64_t n, Body body, const pluss::tils::ParforOptions& options = {})` | runs `body(i)` for `i = 0 .. n - 1`, many at a time, and returns when all have run |
| `void pluss::tils::parfor(std::int64_t begin, std::int64_t end, Body body, const pluss::tils::ParforOptions& options = {})` | the same for `i = begin .. end - 1` |
| `auto pluss::tils::parmap(std::int64_t n, Fn fn, const pluss::tils::ParforOptions& options = {})` | `fn(i)` for every `i`, with the results in order: a Series when `fn` returns a number, a `std::vector` of the results otherwise |
| `pluss::tils::Future<T> pluss::tils::spawn(Fn fn)` | runs `fn()` in the background and returns at once |
| `T pluss::tils::Future<T>::get() const` | the task's value, waiting for it; raises the task's error if it failed |
| `bool pluss::tils::Future<T>::ready() const` | whether the task has finished |
| `bool pluss::tils::Future<T>::wait_for(double seconds) const` | waits at most that long; says whether the task finished |
| `bool pluss::tils::Future<T>::cancel() const` | stops a task that has not started; says whether it did |
| `void pluss::tils::wait(const Futures&... futures)` | waits until every task given has finished |
| `std::size_t pluss::tils::next(std::vector<pluss::tils::Future<T>>& futures)` | the position of a completed task not handed out before; if several are ready, the lowest vector index wins |
| `std::int64_t pluss::tils::threads()` | how many threads run the work (all cores by default) |
| `void pluss::tils::threads(std::int64_t count)` | sets that number |

The options of a loop:

| Field | Default | Meaning |
|---|---|---|
| `workers` | `0` (all of `threads()`) | at most this many threads work on the loop at once |
| `chunk` | `0` (chosen from `n` and the threads) | how many iterations a thread takes at a time |
| `seed` | unset (`pluss::tils::rng_seed()`) | the base the iterations' seeds are made from |

The iterations of a loop must not depend on one another: they run in no particular order, several at once. Each one should write only its own results, for example its own element of a vector made before the loop, or return its result through `parmap`.

`body` takes the iteration's index, or the index and that iteration's **seed**. The seed is made from the loop's base seed and the index alone, so an iteration gets the same random numbers on every run, whichever thread runs it and however many threads there are. A simulation run in parallel therefore gives the same answer every time.

Inside the work, Series operations run on the thread they are called from, so the pieces do not compete for the cores. A `parfor` started inside parallel work runs its iterations one after another, where it is.

## Example 1: A simulation in parallel

Ten thousand price paths, each one a Series computation of its own, run on every core. Each path takes its own seed, so the result is the same on every run and with any number of threads.

```cpp
#include <pluss/pluss.h>
#include <pluss/tils.h>
#include <iostream>
#include <vector>

namespace tils = pluss::tils;

// One path of a stock price: 252 daily steps from 100, with the path's own random numbers.
double final_price(std::uint64_t seed) {
  const auto steps = pluss::series::randn({252}, pluss::ScalarType::Float64, seed) * 0.01;
  return 100.0 * steps.cumsum(0).exp().items<double>().back();
}

int main() {
  const std::int64_t paths = 10000;
  std::vector<double> prices(paths);
  // Each iteration writes only its own slot, and takes its own seed from the base seed 7 and its index.
  tils::parfor(paths, [&](std::int64_t i, std::uint64_t seed) { prices[i] = final_price(seed); }, {.seed = 7});

  const auto all = pluss::make_series(prices);
  std::cout << "paths: " << all.numel() << "\n";
  std::cout << "mean final price: " << all.mean().item<double>() << "\n";
  std::cout << "share above 110: " << (all > 110.0).to(pluss::ScalarType::Float64).mean().item<double>() << "\n";
}
```

```text
paths: 10000
mean final price: 101.251
share above 110: 0.2753
```

## Example 2: One result per iteration

`parmap` collects what each iteration returns, in order. Numbers become one Series; any other result, here a Series per iteration, comes back as a `std::vector`.

```cpp
#include <pluss/pluss.h>
#include <pluss/tils.h>
#include <iostream>

namespace tils = pluss::tils;

int main() {
  // One result per iteration, in order: numbers come back as a Series.
  const auto squares = tils::parmap(6, [](std::int64_t i) { return double(i * i); });
  std::cout << squares << "\n";

  // Anything else comes back as a std::vector, here one Series per iteration.
  const auto rows = tils::parmap(3, [](std::int64_t i) { return pluss::make_series({double(i), double(i) + 0.5}); });
  std::cout << "rows: " << rows.size() << ", last row sum: " << rows[2].sum().item<double>() << "\n";
}
```

```text
pluss::Series(shape=[6], strides=[1], dtype=float64, platform=cpu, numel=6, contiguous=true)
data=[0, 1, 4, 9, 16, 25]
rows: 3, last row sum: 4.5
```

## Example 3: Tasks in the background

`spawn` schedules a piece of work and returns at once; `get()` waits for its value. `next()` hands back a completed task as soon as one is available, so results can be used without waiting for every task. If several have already completed when you call `next()`, it selects the first one in the vector; it does not maintain a timestamped completion queue.

```cpp
#include <pluss/pluss.h>
#include <pluss/tils.h>
#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

namespace tils = pluss::tils;

int main() {
  // Three jobs of different lengths, started together.
  std::vector<tils::Future<std::string>> jobs;
  for (int units : {3, 1, 2}) {
    jobs.push_back(tils::spawn([units] {
      std::this_thread::sleep_for(std::chrono::milliseconds(100 * units));  // stands in for real work
      return "job of " + std::to_string(units) + " units";
    }));
  }
  // next() hands back a ready job; several ready jobs are scanned in vector order.
  for (std::size_t k = 0; k < jobs.size(); ++k) {
    const auto done = tils::next(jobs);
    std::cout << "finished: " << jobs[done].get() << " (job " << done << ")\n";
  }
  auto total = tils::spawn([] { return pluss::series::arange(1, 101).sum().item<std::int64_t>(); });
  std::cout << "sum of 1..100: " << total.get() << "\n";
}
```

```text
finished: job of 1 units (job 1)
finished: job of 2 units (job 2)
finished: job of 3 units (job 0)
sum of 1..100: 5050
```

## Example 4: An iteration that fails

An error in one iteration stops the iterations that have not started yet, and the loop raises it, naming the iteration.

```cpp
#include <pluss/pluss.h>
#include <pluss/tils.h>
#include <iostream>
#include <vector>

namespace tils = pluss::tils;

int main() {
  std::vector<double> inverse(10);
  try {
    tils::parfor(10, [&](std::int64_t i) {
      if (i == 4) PLUSS_FAIL("division by zero for row " + std::to_string(i));
      inverse[i] = 1.0 / double(i + 1);
    });
  } catch (const pluss::Error& e) {
    std::cout << e.message() << "\n";
  }
}
```

```text
parfor: iteration 4 failed: division by zero for row 4
```

A task that fails raises its error when its value is asked for: `get()` says `spawn: the task failed:` followed by the task's own message.

## Pitfalls

- **Do not share a result between iterations.** Two iterations adding to one variable, or calling `push_back` on one vector, at the same time corrupt it. Give each iteration its own slot (`results[i] = ...`) or use `parmap`.
- **Use the iteration's seed for random numbers.** A fixed seed written into the body gives every iteration the same numbers; a seed taken from a counter shared by the iterations depends on which thread ran first. The seed passed to the body is neither.
- **Small pieces of work gain little.** Starting work on another thread has a cost, so a loop whose iterations each do very little runs about as fast as a plain loop. `chunk` makes each thread take more iterations at a time.

## Example 5: A bounded parameter sweep

The result container is sized before workers start. Each iteration owns one index, so no lock is needed for these writes. `workers` limits this loop without changing the process-wide pool size. The values are laid out in parameter order, regardless of execution order.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>
#include <vector>

int main() {
  std::vector<double> scores(8);
  pluss::tils::parfor(8, [&](std::int64_t i) {
    const double rate = 0.05 * static_cast<double>(i + 1);
    scores[static_cast<std::size_t>(i)] = rate * rate;
  }, {.workers = 2, .chunk = 2});
  std::cout << scores[0] << ' ' << scores[7] << '\n';
}
```

## Example 6: A subrange without changing indices

The two-bound overload preserves the supplied indices. Here entries outside `[2, 5)` remain untouched. Use it when a worklist already has stable global positions.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <vector>

int main() {
  std::vector<int> state(8, -1);
  pluss::tils::parfor(2, 5, [&](std::int64_t i) {
    state[static_cast<std::size_t>(i)] = static_cast<int>(i * i);
  });
  // state is {-1, -1, 4, 9, 16, -1, -1, -1}.
}
```

## Example 7: Wait, then inspect every failure

`wait` is a synchronization point. It does not retrieve results or surface task failures. Call `get()` on every future whose result matters. A `Future` copy names the same task, and `get()` can be called repeatedly when its result type is copyable.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>
#include <vector>

int main() {
  std::vector<pluss::tils::Future<int>> jobs;
  for (int x : {2, 3, 4}) jobs.push_back(pluss::tils::spawn([x] { return x * x; }));
  pluss::tils::wait(jobs);
  for (const auto& job : jobs) std::cout << job.get() << ' ';
  std::cout << '\n';  // 4 9 16
}
```

## Example 8: Check readiness without blocking

`ready()` is a snapshot, and `wait_for()` can impose a time budget. Neither consumes the future. A task may finish between a readiness check and the next statement; call `get()` when the value is needed.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>

int main() {
  auto answer = pluss::tils::spawn([] { return 42; });
  if (!answer.wait_for(0.01)) std::cout << "still working\n";
  std::cout << answer.get() << '\n';
}
```

## Example 9: Cancellation of queued work

`cancel()` succeeds only before a worker starts the task. A successful cancellation makes `ready()` true, but `get()` raises `pluss::Error` because there is no value. It cannot interrupt a running task. Do not use `cancel()` as a general stop signal.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>

int main() {
  pluss::tils::threads(1);
  auto first = pluss::tils::spawn([] { return 1; });
  auto second = pluss::tils::spawn([] { return 2; });
  if (second.cancel()) std::cout << "second task stayed queued\n";
  std::cout << first.get() << '\n';
}
```

The cancellation outcome can race with the worker. Production code should branch on the returned boolean, as above.

## Choosing the right primitive

| Need | Use | Why |
|---|---|---|
| Side effects in independent, indexed work | `parfor` | You own where each iteration writes. |
| One result per input index | `parmap` | It collects results in index order and chooses Series or vector by result type. |
| A small number of independently started jobs | `spawn` | Each job has its own future and can overlap other work. |
| All jobs finished before a later step | `wait` | It acts as a barrier; follow with `get()` to check errors. |
| Process completed jobs while others run | `next` | It hands out one ready future at a time. |

For a vectorized operation on one Series, call the Series operation directly. These utilities are for independent outer jobs; a parallel wrapper around a single vectorized call usually adds scheduling cost.
