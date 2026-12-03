<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 64e3025a7c19 -->

# Slot::add

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```pluss-reference
Slot Slot::add(double other) const;
Slot Slot::add(const Slot& other) const;
```

## What It Does

Adds a number to every numeric cell, or adds numeric cells in two Slots
elementwise. The result remains a Slot, and explicit null cells stay null.

## Parameters

| Parameter | Meaning |
| --- | --- |
| `other` | A number or a numeric Slot of compatible length. |

## Returns

A new Slot containing the sums.

## Examples

Example 1. Add a constant to each cell.

```cpp
auto data = pluss::scribble::Slot({pluss::make_series(1.0),
                                   std::monostate{},
                                   pluss::make_series(3.0)});
auto result = data.add(2.0);
std::cout << result.value(0).to_dbl();
```

## Notes

Mixed numeric and text cells, or incompatible numeric types, raise
`pluss::Error`; the operation does not silently coerce them.

<div class="pluss-inline-prev-next">
  <a class="next-link" href="astype.html"><span class="label">Next</span><span class="title">astype</span></a>
</div>
