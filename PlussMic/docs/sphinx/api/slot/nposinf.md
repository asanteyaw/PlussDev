<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 828891d2ef3f -->

# Slot::nposinf

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```pluss-reference
std::int64_t Slot::nposinf() const;
```

## What It Does

Counts positive infinity cells in this one-dimensional object. Each Slot cell holds one scalar Pluss value or null. Homogeneous cells use the Stream/Shelf path; mixed cells are checked by kind without coercion.

## Returns

`std::int64_t` — the number of Slot cells matching this category.

## Examples

Example 1. Count positive infinity cells.

```cpp
#include <limits>

auto values = pluss::scribble::Slot({pluss::make_series(1.0),
                                      pluss::make_series(std::numeric_limits<double>::infinity()), pluss::make_note("text")});
std::cout << values.nposinf();
```

### Output

```text
1
```

## Notes

- Null, NaN, positive infinity, and negative infinity are distinct categories.
- An undefined Slot raises `pluss::Error`.

## See Also

- [nnull](./nnull.md), [nnan](./nnan.md), [nneginf](./nneginf.md).
