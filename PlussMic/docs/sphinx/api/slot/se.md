# Slot::se

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
SlotValue Slot::se(pluss::table::ErrorTarget target = pluss::table::ErrorTarget::Mean, const pluss::table::StatisticOptions& options = {})

SlotValue Slot::se(pluss::table::ErrorTarget target, const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**target**

Target payload family chosen by this cast overload.

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`SlotValue`
    Value produced by this call.

## Examples

Example 1. Pass an explicit options object to control the operation.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.se();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Pass an explicit options object to control the operation.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.se();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="scribbelize.html">
    <span class="label">Previous</span>
    <span class="title">scribbelize</span>
  </a>
  <a class="next-link" href="select.html">
    <span class="label">Next</span>
    <span class="title">select</span>
  </a>
</div>
