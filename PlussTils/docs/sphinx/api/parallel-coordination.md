# Coordinating parallel work

[Back to Parallel API Reference](parallel.md) · [Parallel guide](../manual/tils-parallel.md)

## wait and next

```pluss-reference
template<class... Futures> void wait(const Futures&... futures);
template<class T> void wait(const std::vector<Future<T>>& futures);
template<class T> std::size_t next(std::vector<Future<T>>& futures);
```

`wait` blocks until each supplied future is finished or cancelled. It is a barrier only: call each future's `get()` to retrieve its value or discover its error. The vector overload accepts a homogeneous list. `next` waits for a finished or cancelled future that it has not handed out before, marks it handed out, and returns its vector index. Call `get()` on that element to retrieve or inspect its outcome. Once all elements have been handed out, `next` raises `pluss::Error`. If several are ready, it scans from index zero and returns the first; it does not record exact completion order.

## threads and ParforOptions

```pluss-reference
std::int64_t threads();
void threads(std::int64_t count);
```

`threads()` reports the shared pool size; by default the pool uses the machine's reported hardware concurrency, with at least one thread. `threads(count)` resizes the pool process-wide and requires `count >= 1`. Work already queued is retained. Changing this setting affects later parallel calls and other code using the same pool, so set it during application setup rather than in each loop.

| `ParforOptions` field | Default | Effect |
|---|---|---|
| `workers` | `0` | Maximum pool workers for this loop; zero means the pool size. A positive request is capped at the pool size. |
| `chunk` | `0` | Iterations claimed together by a worker; zero selects a chunk size from the work count and available workers. |
| `seed` | unset | Base seed for per-index seeds; unset uses `rng_seed()`. |

`workers` and `chunk` cannot be negative. These options apply to `parfor` and `parmap`; `spawn` schedules one task and does not take them. A fixed base seed makes the seed for each index independent of scheduling, but reproducibility also requires the callable's own computation to be deterministic for that seed.

## Example 1: Collect whichever result is ready

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>
#include <vector>

int main() {
  std::vector<pluss::tils::Future<int>> jobs;
  for (int i = 0; i < 3; ++i) jobs.push_back(pluss::tils::spawn([i] { return i * i; }));
  for (std::size_t n = 0; n < jobs.size(); ++n) {
    const auto index = pluss::tils::next(jobs);
    std::cout << "job " << index << ": " << jobs[index].get() << '\n';
  }
}
```

## Example 2: Barrier and explicit error inspection

```cpp
#include <pluss/tils/kit/parallel.h>
#include <vector>

int main() {
  std::vector<pluss::tils::Future<int>> jobs;
  jobs.push_back(pluss::tils::spawn([] { return 5; }));
  jobs.push_back(pluss::tils::spawn([] { return 8; }));
  pluss::tils::wait(jobs);
  return jobs[0].get() + jobs[1].get() == 13 ? 0 : 1;
}
```

## Example 3: Pool size versus one loop's worker limit

```cpp
#include <pluss/tils/kit/parallel.h>

int main() {
  pluss::tils::threads(4);  // Shared pool setting.
  pluss::tils::parfor(100, [](std::int64_t) {
    // Independent work.
  }, {.workers = 2, .chunk = 5});  // Only this loop uses at most two workers.
}
```
