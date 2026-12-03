# CatalogTimeSeriesAccessor::insert_gaps

[Back to CatalogTimeSeriesAccessor API Reference](../../catalog_ts_accessor_api_reference)

## Signatures

```cpp
Catalog CatalogTimeSeriesAccessor::insert_gaps(std::string_view freq, std::int64_t step = 1)

Catalog CatalogTimeSeriesAccessor::insert_gaps(std::string_view time_key, std::string_view freq, std::int64_t step = 1)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**freq**

Bin or calendar frequency such as `"1h"`, `"D"`, `"W"`, or `"M"`.

**step**

Positive frequency multiplier. For example, `6` with hourly frequency means six-hour bins.

**time_key**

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

auto out = ts.insert_gaps("2D", 1);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.insert_gaps("units", "2D", 1);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="gt.html">
    <span class="label">Previous</span>
    <span class="title">gt</span>
  </a>
  <a class="next-link" href="lag.html">
    <span class="label">Next</span>
    <span class="title">lag</span>
  </a>
</div>
