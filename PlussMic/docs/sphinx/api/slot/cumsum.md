<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 2d788b3b88e5 -->

# Slot::cumsum

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```pluss-reference
Slot Slot::cumsum(bool skip_nulls = true) const;
```

## What It Does

Computes running totals for numeric cells through Shelf. The result remains a
Slot. Explicit null cells remain null; with `skip_nulls = false`, all later
positions also become null.

## Parameters

| Parameter | Meaning |
| --- | --- |
| `skip_nulls` | Whether the running sum resumes after a null. |

## Returns

A new Slot with one running total per cell.

## Examples

Example 1. Compute a running sum across numeric cells.

```cpp
auto data = pluss::scribble::Slot({pluss::make_series(1.0),
                                   std::monostate{},
                                   pluss::make_series(3.0)});
auto totals = data.cumsum();
std::cout << totals.value(2).to_dbl();
```

## Notes

Mixed numeric and text cells raise `pluss::Error`.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="concat.html"><span class="label">Previous</span><span class="title">concat</span></a>
  <a class="next-link" href="defined.html"><span class="label">Next</span><span class="title">defined</span></a>
</div>
