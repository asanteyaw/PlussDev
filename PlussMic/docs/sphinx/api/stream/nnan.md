<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 074b2cd3d07f -->

# Stream::nnan

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```pluss-reference
std::int64_t Stream::nnan() const;
```

## What It Does

Counts NaN cells in this one-dimensional object. This delegates to Shelf's count and honors the Stream validity mask.

## Returns

`std::int64_t` — the number of stream positions matching this category.

## Examples

Example 1. Count NaN cells.

```cpp
#include <limits>

auto values = pluss::kindle::Stream(pluss::make_series({1.0, std::numeric_limits<double>::quiet_NaN()}));
std::cout << values.nnan();
```

### Output

```text
1
```

## Notes

- Null, NaN, positive infinity, and negative infinity are distinct categories.
- An undefined Stream raises `pluss::Error`.

## See Also

- [nnull](./nnull.md), [nposinf](./nposinf.md), [nneginf](./nneginf.md).
