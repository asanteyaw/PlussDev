# CatalogTimeSeriesAccessor::bounded

[Back to CatalogTimeSeriesAccessor API Reference](../../catalog_ts_accessor_api_reference)

## Signature

```cpp
Catalog CatalogTimeSeriesAccessor::bounded(const pluss::table::WindowBoundsFn& bounds, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, const pluss::table::WindowOptions& options = {})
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

## Returns

`Catalog`
    Value produced by this call.

## Examples

Example 1. Pass an explicit options object to control the operation.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.bounded({}, pluss::table::DataFrame::WindowStatistic::Mean, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="asfreq.html">
    <span class="label">Previous</span>
    <span class="title">asfreq</span>
  </a>
  <a class="next-link" href="calendar.html">
    <span class="label">Next</span>
    <span class="title">calendar</span>
  </a>
</div>
