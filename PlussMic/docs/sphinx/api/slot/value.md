<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 72e4e6081321 -->

# Slot::value

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```pluss-reference
SlotValue Slot::value(std::int64_t i) const;
```

## What It Does

Returns a typed view of one cell at zero-based position `i`. Unlike `at()`,
which exposes the stored variant, `value()` lets you ask for the cell's kind,
test for an explicit null, or extract a typed Pluss value. Scalar host
conversions require a non-null cell containing exactly one value.

## Parameters

| Parameter | Meaning |
| --- | --- |
| `i` | Zero-based cell index; out-of-range indices throw. |

## Returns

`SlotValue` — a view with `defined()`, `is_null()`, `kind()`, `payload()`, typed
`as_*()` accessors, and scalar host conversions. An explicit null is defined,
but `is_null()` is true and `host()` throws.

## Examples

Example 1. Read a numeric cell and distinguish a null.

```cpp
auto cells = pluss::scribble::Slot({pluss::make_series(7), std::monostate{}});
std::cout << cells.value(0).to_int() << " "
          << std::boolalpha << cells.value(1).is_null();
```

### Output

```text
7 true
```

Example 2. Read cells of different kinds from the same Slot.

```cpp
auto mixed = pluss::scribble::Slot({pluss::make_series(3),
                                    pluss::make_note("Accra")});
std::cout << mixed.value(0).to_int() << " " << mixed.value(1).to_str();
```

### Output

```text
3 Accra
```

## Notes

- `as_series()`, `as_note()`, `as_timeline()`, and `as_duration()` check the
  cell's kind before returning its Pluss payload.
- Mixed Slots are handled cell by cell. A numeric cell and a text cell can be
  extracted with their respective typed methods from the same Slot.
- `at()` and `values()` remain available for code that uses the raw variant.
- Invalid index, null scalar extraction, and wrong-kind extraction raise
  `pluss::Error`.
