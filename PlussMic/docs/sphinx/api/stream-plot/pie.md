# StreamPlotAccessor::pie

[Back to StreamPlotAccessor API Reference](../../stream_plot_accessor_api_reference)

## Signatures

```cpp
pluss::pl::Studio StreamPlotAccessor::pie()

pluss::pl::Studio StreamPlotAccessor::pie(const pluss::table::PiePlotOptions& options)

pluss::pl::Studio StreamPlotAccessor::pie(const Stream& labels)

pluss::pl::Studio StreamPlotAccessor::pie(const Stream& labels, const pluss::table::PiePlotOptions& options)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

**labels**

Optional integer labels assigned to the output buckets. Leave empty to let PlussMic use `0, 1, 2, ...`.

## Returns

`pluss::pl::Studio`
    Value produced by this call.

## Examples

Example 1. Call the simplest overload.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0}));
auto plot = stream.plot();

auto out = plot.pie();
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

auto out = plot.pie({});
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

auto out = plot.pie({});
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

auto out = plot.pie({}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="line.html">
    <span class="label">Previous</span>
    <span class="title">line</span>
  </a>
  <a class="next-link" href="scatter.html">
    <span class="label">Next</span>
    <span class="title">scatter</span>
  </a>
</div>
