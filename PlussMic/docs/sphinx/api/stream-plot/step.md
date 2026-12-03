# StreamPlotAccessor::step

[Back to StreamPlotAccessor API Reference](../../stream_plot_accessor_api_reference)

## Signatures

```cpp
pluss::pl::Studio StreamPlotAccessor::step()

pluss::pl::Studio StreamPlotAccessor::step(const pluss::table::StepPlotOptions& options)

pluss::pl::Studio StreamPlotAccessor::step(const Stream& x)

pluss::pl::Studio StreamPlotAccessor::step(const Stream& x, const pluss::table::StepPlotOptions& options)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

**x**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`pluss::pl::Studio`
    Value produced by this call.

## Examples

Example 1. Call the simplest overload.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0}));
auto plot = stream.plot();

auto out = plot.step();
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Pass an explicit options object to control the operation.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0}));
auto plot = stream.plot();

auto out = plot.step({});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 3. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0}));
auto plot = stream.plot();

auto out = plot.step({});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 4. Pass an explicit options object to control the operation.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0}));
auto plot = stream.plot();

auto out = plot.step({}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="scatter.html">
    <span class="label">Previous</span>
    <span class="title">scatter</span>
  </a>
  <a class="next-link" href="violin.html">
    <span class="label">Next</span>
    <span class="title">violin</span>
  </a>
</div>
