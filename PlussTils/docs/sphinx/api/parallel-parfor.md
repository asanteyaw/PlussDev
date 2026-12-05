# parfor

[Back to Parallel API Reference](parallel.md) · [Parallel guide](../manual/tils-parallel.md)

## Signatures

```pluss-reference
template<class Body> void parfor(std::int64_t n, Body body, const ParforOptions& options = {});
template<class Body> void parfor(std::int64_t begin, std::int64_t end, Body body, const ParforOptions& options = {});
```

`parfor(n, ...)` visits the indices `[0, n)`. The two-bound overload visits `[begin, end)` without renumbering them. It returns only after the work it started has finished. An empty or reversed range returns without invoking the body. For `parmap`, a negative count is an error; `parfor` uses its empty-range rule.

## Parameters

| Parameter | Meaning |
|---|---|
| `n` | Exclusive end of a zero-based range. |
| `begin`, `end` | Half-open index range; the values passed to `body` are the original indices. |
| `body` | Callable taking `(std::int64_t index)` or `(std::int64_t index, std::uint64_t seed)`. It returns no collected value. |
| `options` | Worker limit, chunk size, and optional base seed; see [coordination](parallel-coordination.md). |

The body must not rely on another iteration finishing first. A sound pattern is to allocate an output container before calling `parfor`, then let iteration `i` write only slot `i`. Shared counters, `push_back` on a shared vector, and writes to the same object require synchronization supplied by the caller. A captured object must outlive the call; because `parfor` waits before returning, a local output vector is safe if no other thread mutates it.

When called from a pool worker, the loop runs on that worker without opening another layer of parallel work. A loop limited to one worker also runs sequentially. The calling thread participates in ordinary parallel loops.

## Errors

Negative `workers` or `chunk` is rejected. If an iteration throws, unfinished work is stopped where possible; the call raises a `pluss::Error` that includes the failing index and the original error text. Some iterations already in flight may finish. Do not assume the output container is fully populated after failure.

## Practical Examples

### Example 1

Estimate π with a user-defined Monte Carlo trial. Each trial gets an independent seed and writes to its own result slot. The final reduction happens after `parfor` returns.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

double estimate_pi(std::uint64_t seed, int samples) {
  std::mt19937_64 generator(seed);
  std::uniform_real_distribution<double> unit(0.0, 1.0);
  int inside = 0;
  for (int n = 0; n < samples; ++n) {
    const double x = unit(generator);
    const double y = unit(generator);
    inside += x * x + y * y <= 1.0;
  }
  return 4.0 * inside / samples;
}

int main() {
  std::vector<double> estimates(64);
  pluss::tils::parfor(64, [&](std::int64_t i, std::uint64_t seed) {
    estimates[static_cast<std::size_t>(i)] = estimate_pi(seed, 4000);
  }, {.seed = 2026});

  double total = 0.0;
  for (double estimate : estimates) total += estimate;
  const double pi = total / estimates.size();
  std::cout << "trials: " << estimates.size() << '\n';
  std::cout << "error below 0.02: " << std::boolalpha
            << (std::abs(pi - 3.141592653589793) < 0.02) << '\n';
}
```

**Output**

```text
trials: 64
error below 0.02: true
```

### Example 2

The two-bound form keeps global indices intact. Only positions 4 through 7 change.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>
#include <vector>

int main() {
  std::vector<int> marked(12, 0);
  pluss::tils::parfor(4, 8, [&](std::int64_t i) {
    marked[static_cast<std::size_t>(i)] = 1;
  }, {.workers = 2});
  for (int value : marked) std::cout << value;
  std::cout << '\n';
}
```

**Output**

```text
000011110000
```

### Example 3

Changing the worker limit does not change a trial's assigned seed. This is useful for reproducing simulation results on a different machine.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <cstdint>
#include <iostream>
#include <vector>

int main() {
  std::vector<std::uint64_t> first(32), second(32);
  pluss::tils::parfor(32, [&](std::int64_t i, std::uint64_t seed) {
    first[static_cast<std::size_t>(i)] = seed;
  }, {.workers = 1, .seed = 2026});
  pluss::tils::parfor(32, [&](std::int64_t i, std::uint64_t seed) {
    second[static_cast<std::size_t>(i)] = seed;
  }, {.workers = 4, .seed = 2026});
  std::cout << "same seeds: " << std::boolalpha << (first == second) << '\n';
}
```

**Output**

```text
same seeds: true
```
