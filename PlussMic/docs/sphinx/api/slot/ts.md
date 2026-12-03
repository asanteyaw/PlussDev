# Slot::ts

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
SlotTimeSeriesAccessor Slot::ts()

SlotTimeSeriesAccessor Slot::ts(const Policy::Kinds& kinds)
```

## What It Does

This is part of the time-aware surface and expects timeline or time-index semantics.

## Parameters

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`SlotTimeSeriesAccessor`
    Value produced by this call.

## Examples

Example 1. Call the simplest overload.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.ts();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.ts();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="truediv.html">
    <span class="label">Previous</span>
    <span class="title">truediv</span>
  </a>
  <a class="next-link" href="type_counts.html">
    <span class="label">Next</span>
    <span class="title">type_counts</span>
  </a>
</div>
