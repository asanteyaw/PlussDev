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

## Example 1: Independent output slots

```cpp
#include <pluss/tils/kit/parallel.h>
#include <vector>

int main() {
  std::vector<double> squared(100);
  pluss::tils::parfor(100, [&](std::int64_t i) {
    squared[static_cast<std::size_t>(i)] = static_cast<double>(i * i);
  });
}
```

## Example 2: Keep global indices in a subrange

```cpp
#include <pluss/tils/kit/parallel.h>
#include <vector>

int main() {
  std::vector<int> marked(12, 0);
  pluss::tils::parfor(4, 8, [&](std::int64_t i) {
    marked[static_cast<std::size_t>(i)] = 1;
  }, {.workers = 2});
  // Exactly indices 4, 5, 6, and 7 are marked.
}
```

## Example 3: Stable seeds for simulation runs

```cpp
#include <pluss/tils/kit/parallel.h>
#include <cstdint>
#include <vector>

int main() {
  std::vector<std::uint64_t> seeds(32);
  pluss::tils::parfor(32, [&](std::int64_t i, std::uint64_t seed) {
    seeds[static_cast<std::size_t>(i)] = seed;
  }, {.seed = 2026});
  // Each index receives the same seed if this run is repeated with a different worker count.
}
```
