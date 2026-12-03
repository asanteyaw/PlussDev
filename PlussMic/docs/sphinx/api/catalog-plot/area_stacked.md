# CatalogPlotAccessor::area_stacked

[Back to CatalogPlotAccessor API Reference](../../catalog_plot_accessor_api_reference)

## Signatures

```cpp
pluss::pl::Studio CatalogPlotAccessor::area_stacked()

pluss::pl::Studio CatalogPlotAccessor::area_stacked(const CatalogAreaStackedPlotOptions& options)

pluss::pl::Studio CatalogPlotAccessor::area_stacked(pluss::RangeView<std::string_view> y_keys)

pluss::pl::Studio CatalogPlotAccessor::area_stacked(pluss::RangeView<std::string_view> y_keys, const CatalogAreaStackedPlotOptions& options)

pluss::pl::Studio CatalogPlotAccessor::area_stacked(std::initializer_list<std::string_view> y_keys)

pluss::pl::Studio CatalogPlotAccessor::area_stacked(std::initializer_list<std::string_view> y_keys, const CatalogAreaStackedPlotOptions& options)

pluss::pl::Studio CatalogPlotAccessor::area_stacked(std::string_view x_key, const CatalogAreaStackedPlotOptions& options)

pluss::pl::Studio CatalogPlotAccessor::area_stacked(std::string_view x_key, pluss::RangeView<std::string_view> y_keys)

pluss::pl::Studio CatalogPlotAccessor::area_stacked(std::string_view x_key, pluss::RangeView<std::string_view> y_keys, const CatalogAreaStackedPlotOptions& options)

pluss::pl::Studio CatalogPlotAccessor::area_stacked(std::string_view x_key, std::initializer_list<std::string_view> y_keys)

pluss::pl::Studio CatalogPlotAccessor::area_stacked(std::string_view x_key, std::initializer_list<std::string_view> y_keys, const CatalogAreaStackedPlotOptions& options)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

**y_keys**

Feature or field names supplied as a lightweight view over several strings.

**x_key**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`pluss::pl::Studio`
    Value produced by this call.

## Examples

Example 1. Call the simplest overload.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked();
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
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked({});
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
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked({"units", "price"});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 4. Pass an explicit options object to control the operation.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked({"units", "price"}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 5. Pass several feature names inline.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked({"units", "price"});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 6. Pass several feature names inline.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked({"units", "price"}, {});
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
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked("units", {});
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
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked("units", {"units", "price"});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 9. Pass an explicit options object to control the operation.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked("units", {"units", "price"}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 10. Pass several feature names inline.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked("units", {"units", "price"});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 11. Pass several feature names inline.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "x"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "y"_k = pluss::kindle::Stream(pluss::make_series({4.0, 5.0, 6.0})),
});
auto plot = ct.plot();

auto out = plot.area_stacked("units", {"units", "price"}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="area.html">
    <span class="label">Previous</span>
    <span class="title">area</span>
  </a>
  <a class="next-link" href="auto_plot.html">
    <span class="label">Next</span>
    <span class="title">auto_plot</span>
  </a>
</div>
