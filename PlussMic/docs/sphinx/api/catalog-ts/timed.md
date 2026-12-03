# CatalogTimeSeriesAccessor::timed

[Back to CatalogTimeSeriesAccessor API Reference](../../catalog_ts_accessor_api_reference)

## Signatures

```cpp
Catalog CatalogTimeSeriesAccessor::timed(const Stream& axis, std::int64_t duration_nanos, pluss::table::TimeWindowStatistic statistic = pluss::table::TimeWindowStatistic::Mean, const pluss::table::StatisticOptions& options = {}, pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right)

Catalog CatalogTimeSeriesAccessor::timed(std::int64_t duration_nanos, pluss::table::TimeWindowStatistic statistic = pluss::table::TimeWindowStatistic::Mean, const pluss::table::StatisticOptions& options = {}, pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**axis**

Axis selector. On `DataFrame`, `0` usually means rows/cases and `1` means features/columns.

**duration_nanos**

Positive time-window width expressed in nanoseconds. The interval is open on the left and closed on the current observation.

**statistic**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

**closure**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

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

auto out = ts.timed({}, 1, pluss::table::DataFrame::WindowStatistic::Mean, {}, pluss::table::DataFrame::WindowClosure::Right);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Pass an explicit options object to control the operation.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.timed(1, pluss::table::DataFrame::WindowStatistic::Mean, {}, pluss::table::DataFrame::WindowClosure::Right);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="sub.html">
    <span class="label">Previous</span>
    <span class="title">sub</span>
  </a>
  <a class="next-link" href="weigh.html">
    <span class="label">Next</span>
    <span class="title">weigh</span>
  </a>
</div>
