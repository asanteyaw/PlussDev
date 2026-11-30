<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 4c7d0d457c15 -->

# Slot::sum

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```cpp
SlotValue Slot::sum() const
```

## What It Does

Returns a `SlotValue` holding the sum of the slot's values.

## Parameters

`None`

## Returns

`SlotValue` holding the scalar result. Use `to_dbl()` or `to_int()` to read it, or `payload()` for the Pluss value.

## Examples

Example 1. Sum three values.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});
auto out = slot.sum();
std::cout << out.to_int();
```

### Output

```text
6
```

## Notes

- Always collapses to exactly one value.
- Delegates through the compatible typed Shelf operation; numeric reductions require a homogeneous numeric Slot.
- Requires the slot to be defined — an undefined `Slot` throws
  `"Slot: undefined handle"`.

## See Also

- [`Slot::mean`](mean.md), [`Slot::min`](min.md), [`Slot::max`](max.md):
  the sibling reduction methods.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="slice.html">
    <span class="label">Previous</span>
    <span class="title">slice</span>
  </a>
  <a class="next-link" href="tabelize.html">
    <span class="label">Next</span>
    <span class="title">tabelize</span>
  </a>
</div>
