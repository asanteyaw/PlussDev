# StreamPlotAccessor::area

[Back to StreamPlotAccessor API Reference](../../stream_plot_accessor_api_reference)

## Signatures

```cpp
pluss::pl::Studio StreamPlotAccessor::area()

pluss::pl::Studio StreamPlotAccessor::area(const pluss::table::AreaPlotOptions& options)

pluss::pl::Studio StreamPlotAccessor::area(const Stream& x)

pluss::pl::Studio StreamPlotAccessor::area(const Stream& x, const pluss::table::AreaPlotOptions& options)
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

auto out = plot.area();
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

auto out = plot.area({});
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

auto out = plot.area({});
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

auto out = plot.area({}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="act.html">
    <span class="label">Previous</span>
    <span class="title">act</span>
  </a>
  <a class="next-link" href="auto_plot.html">
    <span class="label">Next</span>
    <span class="title">auto_plot</span>
  </a>
</div>
