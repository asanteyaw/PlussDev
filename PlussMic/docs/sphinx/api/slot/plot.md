# Slot::plot

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
pluss::kindle::StreamPlotAccessor Slot::plot()

pluss::kindle::StreamPlotAccessor Slot::plot(const pluss::table::DataFramePlotOptions& options)
```

## What It Does

This opens the plotting accessor for the current data object.

## Parameters

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

## Returns

`pluss::kindle::StreamPlotAccessor`
    Value produced by this call.

## Examples

Example 1. Call the simplest overload.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.plot();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Pass an explicit options object to control the operation.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.plot();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="percentiles.html">
    <span class="label">Previous</span>
    <span class="title">percentiles</span>
  </a>
  <a class="next-link" href="pow.html">
    <span class="label">Next</span>
    <span class="title">pow</span>
  </a>
</div>
