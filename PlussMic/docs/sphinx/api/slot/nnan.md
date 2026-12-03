<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 074b2cd3d07f -->

# Slot::nnan

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```pluss-reference
std::int64_t Slot::nnan() const;
```

## What It Does

Counts NaN cells in this one-dimensional object. Each Slot cell holds one scalar Pluss value or null. Homogeneous cells use the Stream/Shelf path; mixed cells are checked by kind without coercion.

## Returns

`std::int64_t` — the number of Slot cells matching this category.

## Examples

Example 1. Count NaN cells.

```cpp
#include <limits>

auto values = pluss::scribble::Slot({pluss::make_series(1.0),
                                      pluss::make_series(std::numeric_limits<double>::quiet_NaN()), pluss::make_note("text")});
std::cout << values.nnan();
```

### Output

```text
1
```

## Notes

- Null, NaN, positive infinity, and negative infinity are distinct categories.
- An undefined Slot raises `pluss::Error`.

## See Also

- [nnull](./nnull.md), [nposinf](./nposinf.md), [nneginf](./nneginf.md).
