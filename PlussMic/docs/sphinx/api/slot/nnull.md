<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 3b5fffa39dca -->

# Slot::nnull

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```pluss-reference
std::int64_t Slot::nnull() const;
```

## What It Does

Counts explicit null cells in this one-dimensional object. Each Slot cell holds one scalar Pluss value or null. Homogeneous cells use the Stream/Shelf path; mixed cells are checked by kind without coercion.

## Returns

`std::int64_t` — the number of Slot cells matching this category.

## Examples

Example 1. Count explicit null cells.

```cpp
auto values = pluss::scribble::Slot({pluss::make_series(1.0),
                                      std::monostate{}, pluss::make_note("text")});
std::cout << values.nnull();
```

### Output

```text
1
```

## Notes

- Null, NaN, positive infinity, and negative infinity are distinct categories.
- An undefined Slot raises `pluss::Error`.

## See Also

- [nnan](./nnan.md), [nposinf](./nposinf.md), [nneginf](./nneginf.md).
