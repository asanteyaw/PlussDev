# CatalogTimeSeriesAccessor::window

[Back to CatalogTimeSeriesAccessor API Reference](../../catalog_ts_accessor_api_reference)

## Signatures

```cpp
Catalog CatalogTimeSeriesAccessor::window(pluss::RangeView<pluss::table::DataFrame::WindowSpec> specs, bool keep_input = true)

CatalogTsWindowAccessor CatalogTimeSeriesAccessor::window(std::string_view duration, pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**specs**

Collection of structured operation specs. Each element describes one requested summary, derive, transform, group, or placement rule depending on the method.

**keep_input**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**duration**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**closure**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Catalog`
    Value produced by this call.

`CatalogTsWindowAccessor`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});
auto ts = ct.ts();

auto out = ts.window({}, true);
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

auto out = ts.window("2D", pluss::table::DataFrame::WindowClosure::Right);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="weigh.html">
    <span class="label">Previous</span>
    <span class="title">weigh</span>
  </a>
  <a class="next-link" href="zscore_rolling.html">
    <span class="label">Next</span>
    <span class="title">zscore_rolling</span>
  </a>
</div>
