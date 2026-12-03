# Slot::bounded

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
Slot Slot::bounded(const pluss::table::WindowBoundsFn& bounds, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, const pluss::table::WindowOptions& options = {})

Slot Slot::bounded(const pluss::table::WindowBoundsFn& bounds, pluss::table::WindowStatistic statistic, const pluss::table::WindowOptions& options, const Policy::Kinds& kinds)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**bounds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**statistic**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Pass an explicit options object to control the operation.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.bounded();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Pass an explicit options object to control the operation.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.bounded();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="bottom.html">
    <span class="label">Previous</span>
    <span class="title">bottom</span>
  </a>
  <a class="next-link" href="bucketize.html">
    <span class="label">Next</span>
    <span class="title">bucketize</span>
  </a>
</div>
