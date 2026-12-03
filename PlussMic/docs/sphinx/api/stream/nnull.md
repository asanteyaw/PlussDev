<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 3b5fffa39dca -->

# Stream::nnull

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```pluss-reference
std::int64_t Stream::nnull() const;
```

## What It Does

Counts explicit null cells in this one-dimensional object. This delegates to Shelf's count and honors the Stream validity mask.

## Returns

`std::int64_t` — the number of stream positions matching this category.

## Examples

Example 1. Count explicit null cells.

```cpp
auto values = pluss::kindle::Stream(pluss::make_series({1.0, 2.0}), pluss::make_series(std::vector<bool>{true, false}));
std::cout << values.nnull();
```

### Output

```text
1
```

## Notes

- Null, NaN, positive infinity, and negative infinity are distinct categories.
- An undefined Stream raises `pluss::Error`.

## See Also

- [nnan](./nnan.md), [nposinf](./nposinf.md), [nneginf](./nneginf.md).
