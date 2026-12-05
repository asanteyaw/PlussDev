# parmap

[Back to Parallel API Reference](parallel.md) · [Parallel guide](../manual/tils-parallel.md)

## Signature

```pluss-reference
template<class Fn> auto parmap(std::int64_t n, Fn fn, const ParforOptions& options = {});
```

`parmap` invokes `fn` once for each index in `[0, n)` using the same scheduling and optional seed rules as `parfor`. Results are collected in **index order**, even when later indices complete first. A non-`void` return is required. Numeric arithmetic results other than `bool` become a `pluss::Series`; other result types become `std::vector<Result>`. Thus `bool`, text, and Pluss objects use a vector. This choice is made from the callable's result type at compile time, not by examining values at runtime.

| Parameter | Meaning |
|---|---|
| `n` | Number of invocations; must be nonnegative. |
| `fn` | Callable taking an index or an index and per-index seed; must return one value. |
| `options` | Same worker, chunk, and seed controls as `parfor`. |

The callable's captures must be safe for concurrent use. `parmap` owns the result slots, so it removes the need to synchronize ordinary result collection; it does not make arbitrary mutation inside `fn` safe. A thrown exception is reported through `pluss::Error` with the failing index, like `parfor`.

## Example 1: Numeric results become Series

```cpp
#include <pluss/tils/kit/parallel.h>
#include <cstdint>

int main() {
  auto squares = pluss::tils::parmap(5, [](std::int64_t i) {
    return static_cast<double>(i * i);
  });
  // Series values: 0, 1, 4, 9, 16, in index order.
}
```

## Example 2: Text results stay a vector

```cpp
#include <pluss/tils/kit/parallel.h>
#include <string>

int main() {
  auto names = pluss::tils::parmap(3, [](std::int64_t i) {
    return std::string("run-") + std::to_string(i);
  });
  // std::vector<std::string>{"run-0", "run-1", "run-2"}
}
```

## Example 3: A Pluss result per iteration

```cpp
#include <pluss/pluss.h>
#include <pluss/tils/kit/parallel.h>

int main() {
  auto rows = pluss::tils::parmap(4, [](std::int64_t i) {
    const double x = static_cast<double>(i);
    return pluss::make_series({x, x + 1.0});
  });
  // std::vector<pluss::Series>, with row i still at position i.
}
```

## Example 4: Seeded results

```cpp
#include <pluss/tils/kit/parallel.h>
#include <cstdint>

int main() {
  auto seeds = pluss::tils::parmap(10,
      [](std::int64_t, std::uint64_t seed) { return seed; }, {.seed = 19});
  // A Series whose element i is determined by base seed 19 and index i.
}
```
