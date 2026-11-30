<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: fde1e2db1e7f -->

# Slot::max

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```cpp
SlotValue Slot::max() const
```

## What It Does

Returns a `SlotValue` holding the maximum of the slot's
values.

## Parameters

`None`

## Returns

`SlotValue` holding the scalar result. Use `to_dbl()` or `to_int()` to read it, or `payload()` for the Pluss value.

## Examples

Example 1. Find the maximum of three values.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});
auto out = slot.max();
std::cout << out.to_int();
```

### Output

```text
3
```

## Notes

- Always collapses to exactly one value.
- Delegates through the compatible typed Shelf operation; numeric reductions require a homogeneous numeric Slot.
- Requires the slot to be defined — an undefined `Slot` throws
  `"Slot: undefined handle"`.

## See Also

- [`Slot::min`](min.md): the mirror reduction.
- [`Slot::sum`](sum.md), [`Slot::mean`](mean.md): the other reductions.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="kindelize.html">
    <span class="label">Previous</span>
    <span class="title">kindelize</span>
  </a>
  <a class="next-link" href="mean.html">
    <span class="label">Next</span>
    <span class="title">mean</span>
  </a>
</div>
