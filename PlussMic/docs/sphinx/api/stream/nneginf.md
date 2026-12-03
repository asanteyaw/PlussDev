<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 08526cb99cbf -->

# Stream::nneginf

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```pluss-reference
std::int64_t Stream::nneginf() const;
```

## What It Does

Counts negative infinity cells in this one-dimensional object. This delegates to Shelf's count and honors the Stream validity mask.

## Returns

`std::int64_t` — the number of stream positions matching this category.

## Examples

Example 1. Count negative infinity cells.

```cpp
#include <limits>

auto values = pluss::kindle::Stream(pluss::make_series({1.0, -std::numeric_limits<double>::infinity()}));
std::cout << values.nneginf();
```

### Output

```text
1
```

## Notes

- Null, NaN, positive infinity, and negative infinity are distinct categories.
- An undefined Stream raises `pluss::Error`.

## See Also

- [nnull](./nnull.md), [nnan](./nnan.md), [nposinf](./nposinf.md).
