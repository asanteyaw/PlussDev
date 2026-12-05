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

## Practical Examples

### Example 1

Evaluate a user-defined numerical integral for several decay rates. Each rate needs thousands of function evaluations, so the independent calculations have enough work to justify scheduling them. Numeric results are collected in a Series in the same order as the rates.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <cmath>
#include <cstdint>
#include <iostream>

double response(double rate) {
  constexpr int steps = 20000;
  const double dx = 8.0 / steps;
  double area = 0.0;
  for (int j = 0; j < steps; ++j) {
    const double x = (j + 0.5) * dx;
    area += std::exp(-rate * x) * dx;
  }
  return area;
}

int main() {
  auto areas = pluss::tils::parmap(4, [](std::int64_t i) {
    return response(0.25 * static_cast<double>(i + 1));
  });
  const auto values = areas.items<double>();
  std::cout << "rates: " << values.size() << '\n';
  std::cout << "area decreases: " << std::boolalpha
            << (values[0] > values[1] && values[1] > values[2] && values[2] > values[3]) << '\n';
}
```

**Output**

```text
rates: 4
area decreases: true
```

### Example 2

Text results stay in a `std::vector<std::string>`, with one entry per input index.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <iostream>
#include <string>

int main() {
  auto names = pluss::tils::parmap(3, [](std::int64_t i) {
    return std::string("run-") + std::to_string(i);
  });
  for (const auto& name : names) std::cout << name << '\n';
}
```

**Output**

```text
run-0
run-1
run-2
```

### Example 3

A callable returning a Pluss Series yields a vector of Series values. The caller can examine each result after all tasks finish.

```cpp
#include <pluss/pluss.h>
#include <pluss/tils/kit/parallel.h>
#include <iostream>

int main() {
  auto rows = pluss::tils::parmap(4, [](std::int64_t i) {
    const double x = static_cast<double>(i);
    return pluss::make_series({x, x + 1.0});
  });
  std::cout << "rows: " << rows.size() << '\n';
  std::cout << "last sum: " << rows.back().sum().item<double>() << '\n';
}
```

**Output**

```text
rows: 4
last sum: 7
```

### Example 4

The seed assigned to each index stays stable when the worker limit changes. Returning numeric seed-derived values also demonstrates that `parmap` preserves index order.

```cpp
#include <pluss/tils/kit/parallel.h>
#include <cstdint>
#include <iostream>

int main() {
  auto run = [](std::int64_t workers) {
    return pluss::tils::parmap(10,
        [](std::int64_t, std::uint64_t seed) { return double(seed % 1000); },
        {.workers = workers, .seed = 19});
  };
  const auto first = run(1).items<double>();
  const auto second = run(4).items<double>();
  std::cout << "same results: " << std::boolalpha << (first == second) << '\n';
}
```

**Output**

```text
same results: true
```
