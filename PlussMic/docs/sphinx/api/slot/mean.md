<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: ee7684612221 -->

# Slot::mean

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```cpp
SlotValue Slot::mean() const
```

## What It Does

Returns a `SlotValue` holding the arithmetic mean of the
slot's values.

## Parameters

`None`

## Returns

`SlotValue` holding the scalar result. Use `to_dbl()` or `to_int()` to read it, or `payload()` for the Pluss value.

## Examples

Example 1. Average three values.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});
auto out = slot.mean();
std::cout << out.to_dbl();
```

### Output

```text
2
```

## Notes

- Always collapses to exactly one value, and the result is always
  `float64` regardless of the source values' dtype.
- Delegates through the compatible typed Shelf operation; numeric reductions require a homogeneous numeric Slot.
- Requires the slot to be defined — an undefined `Slot` throws
  `"Slot: undefined handle"`.

## See Also

- [`Slot::sum`](sum.md), [`Slot::min`](min.md), [`Slot::max`](max.md): the
  sibling reduction methods.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="max.html">
    <span class="label">Previous</span>
    <span class="title">max</span>
  </a>
  <a class="next-link" href="min.html">
    <span class="label">Next</span>
    <span class="title">min</span>
  </a>
</div>
