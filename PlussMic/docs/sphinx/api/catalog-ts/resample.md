# CatalogTimeSeriesAccessor::resample

[Back to CatalogTimeSeriesAccessor API Reference](../../catalog_ts_accessor_api_reference)

## Signatures

```cpp
Catalog CatalogTimeSeriesAccessor::resample(const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::ResampleOp op)

Catalog CatalogTimeSeriesAccessor::resample(std::string_view freq, pluss::subsp::stats::ts::ResampleOp op, std::int64_t step = 1)

Catalog CatalogTimeSeriesAccessor::resample(std::string_view time_key, const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::ResampleOp op)

Catalog CatalogTimeSeriesAccessor::resample(std::string_view time_key, std::string_view freq, pluss::subsp::stats::ts::ResampleOp op, std::int64_t step = 1)

CatalogTsResampler CatalogTimeSeriesAccessor::resample(const pluss::Timeline::ResampleOptions& options)

CatalogTsResampler CatalogTimeSeriesAccessor::resample(std::string_view freq, std::int64_t step = 1)

CatalogTsResampler CatalogTimeSeriesAccessor::resample(std::string_view time_key, const pluss::Timeline::ResampleOptions& options)

CatalogTsResampler CatalogTimeSeriesAccessor::resample(std::string_view time_key, std::string_view freq, std::int64_t step = 1)
```

## What It Does

This is part of the time-aware surface and expects timeline or time-index semantics.

## Parameters

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

**op**

Operation key or value that chooses the aggregation, comparison, or fill behavior for the call.

**freq**

Bin or calendar frequency such as `"1h"`, `"D"`, `"W"`, or `"M"`.

**step**

Positive frequency multiplier. For example, `6` with hourly frequency means six-hour bins.

**time_key**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Catalog`
    Value produced by this call.

`CatalogTsResampler`
    Value produced by this call.

## Examples

Example 1. Pass an explicit options object to control the operation.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.resample({}, {});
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

auto out = ts.resample("2D", {}, 1);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 3. Pass an explicit options object to control the operation.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.resample("units", {}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 4. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.resample("units", "2D", {}, 1);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 5. Pass an explicit options object to control the operation.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.resample({});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 6. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.resample("2D", 1);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 7. Pass an explicit options object to control the operation.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.resample("units", {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 8. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.resample("units", "2D", 1);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="ne.html">
    <span class="label">Previous</span>
    <span class="title">ne</span>
  </a>
  <a class="next-link" href="returns.html">
    <span class="label">Next</span>
    <span class="title">returns</span>
  </a>
</div>
