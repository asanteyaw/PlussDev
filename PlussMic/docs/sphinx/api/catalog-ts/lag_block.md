# CatalogTimeSeriesAccessor::lag_block

[Back to CatalogTimeSeriesAccessor API Reference](../../catalog_ts_accessor_api_reference)

## Signature

```cpp
Catalog CatalogTimeSeriesAccessor::lag_block(pluss::RangeView<std::int64_t> lags)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**lags**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Catalog`
    Value produced by this call.

## Examples

Example 1. Pass several integer positions together.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.lag_block({});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="lag.html">
    <span class="label">Previous</span>
    <span class="title">lag</span>
  </a>
  <a class="next-link" href="le.html">
    <span class="label">Next</span>
    <span class="title">le</span>
  </a>
</div>
