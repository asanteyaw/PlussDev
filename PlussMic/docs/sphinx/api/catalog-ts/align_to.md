# CatalogTimeSeriesAccessor::align_to

[Back to CatalogTimeSeriesAccessor API Reference](../../catalog_ts_accessor_api_reference)

## Signatures

```cpp
Catalog CatalogTimeSeriesAccessor::align_to(const Stream& target_axis, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact)

Catalog CatalogTimeSeriesAccessor::align_to(const Stream& target_axis, pluss::table::TsAlignMode mode, pluss::table::TsReindexFill fill, std::optional<double> constant = std::nullopt)

Catalog CatalogTimeSeriesAccessor::align_to(std::string_view time_key, const Stream& target_axis, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact)

Catalog CatalogTimeSeriesAccessor::align_to(std::string_view time_key, const Stream& target_axis, pluss::table::TsAlignMode mode, pluss::table::TsReindexFill fill, std::optional<double> constant = std::nullopt)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**target_axis**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**mode**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**fill**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**constant**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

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

auto out = ts.align_to({}, {});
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

auto out = ts.align_to({}, {}, {}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 3. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.align_to("units", {}, {});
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

auto out = ts.align_to("units", {}, {}, {}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="add.html">
    <span class="label">Previous</span>
    <span class="title">add</span>
  </a>
  <a class="next-link" href="asfreq.html">
    <span class="label">Next</span>
    <span class="title">asfreq</span>
  </a>
</div>
