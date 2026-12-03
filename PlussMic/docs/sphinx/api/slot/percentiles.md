# Slot::percentiles

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
Slot Slot::percentiles(pluss::RangeView<double> points = {0.25, 0.5, 0.75}, std::int64_t min_count = 1)

Slot Slot::percentiles(pluss::RangeView<double> points, std::int64_t min_count, const Policy::Kinds& kinds)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**points**

Requested evaluation-point count for density-style plots. Higher values make smoother curves at higher compute cost.

**min_count**

Minimum non-null observations required before a grouped or rolling summary is considered valid.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.percentiles();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.percentiles();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="nt.html">
    <span class="label">Previous</span>
    <span class="title">nt</span>
  </a>
  <a class="next-link" href="plot.html">
    <span class="label">Next</span>
    <span class="title">plot</span>
  </a>
</div>
