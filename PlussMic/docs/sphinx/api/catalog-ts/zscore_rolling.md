# CatalogTimeSeriesAccessor::zscore_rolling

[Back to CatalogTimeSeriesAccessor API Reference](../../catalog_ts_accessor_api_reference)

## Signature

```cpp
Catalog CatalogTimeSeriesAccessor::zscore_rolling(std::int64_t window, std::int64_t min_periods = 1, double epsilon = 1e-12)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**window**

Positive fixed case count in each moving window.

**min_periods**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**epsilon**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Catalog`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.zscore_rolling(1, 1, 0.0);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="window.html">
    <span class="label">Previous</span>
    <span class="title">window</span>
  </a>
</div>
