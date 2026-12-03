# Slot::bucketize

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
Slot Slot::bucketize(pluss::RangeView<double> bins, pluss::RangeView<std::int64_t> labels = {}, bool right = true, bool include_lowest = true)

Slot Slot::bucketize(pluss::RangeView<double> bins, pluss::RangeView<std::int64_t> labels, bool right, bool include_lowest, const Policy::Kinds& kinds)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**bins**

Strictly increasing interval edges used to define bucket boundaries.

**labels**

Optional integer labels assigned to the output buckets. Leave empty to let PlussMic use `0, 1, 2, ...`.

**right**

When `true`, intervals are right-closed. When `false`, they are left-closed and right-open.

**include_lowest**

When `true`, the first bucket also includes its left edge.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Pass several integer positions together.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.bucketize();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Pass several integer positions together.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.bucketize();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="bounded.html">
    <span class="label">Previous</span>
    <span class="title">bounded</span>
  </a>
  <a class="next-link" href="cast.html">
    <span class="label">Next</span>
    <span class="title">cast</span>
  </a>
</div>
