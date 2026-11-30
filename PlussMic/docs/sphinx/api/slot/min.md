<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 7cad1b711f5e -->

# Slot::min

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```cpp
SlotValue Slot::min() const
```

## What It Does

Returns a `SlotValue` holding the minimum of the slot's
values.

## Parameters

`None`

## Returns

`SlotValue` holding the scalar result. Use `to_dbl()` or `to_int()` to read it, or `payload()` for the Pluss value.

## Examples

Example 1. Find the minimum of three values.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});
auto out = slot.min();
std::cout << out.to_int();
```

### Output

```text
1
```

## Notes

- Always collapses to exactly one value.
- Delegates through the compatible typed Shelf operation; numeric reductions require a homogeneous numeric Slot.
- Requires the slot to be defined — an undefined `Slot` throws
  `"Slot: undefined handle"`.

## See Also

- [`Slot::max`](max.md): the mirror reduction.
- [`Slot::sum`](sum.md), [`Slot::mean`](mean.md): the other reductions.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="mean.html">
    <span class="label">Previous</span>
    <span class="title">mean</span>
  </a>
  <a class="next-link" href="mixed_kinds.html">
    <span class="label">Next</span>
    <span class="title">Mixed kinds</span>
  </a>
</div>
