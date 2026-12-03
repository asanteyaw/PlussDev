# CatalogTimelineAccessor::span

[Back to CatalogTimelineAccessor API Reference](../../catalog_timeline_accessor_api_reference)

## Signatures

```cpp
Catalog CatalogTimelineAccessor::span(const Catalog& other, const pluss::table::TimelineSpanOptions& options = {})

Catalog CatalogTimelineAccessor::span(const Catalog& other, pluss::table::TimeUnit unit)

Catalog CatalogTimelineAccessor::span(const pluss::Timeline& other, const pluss::table::TimelineSpanOptions& options = {})

Catalog CatalogTimelineAccessor::span(const pluss::Timeline& other, pluss::table::TimeUnit unit)

Catalog CatalogTimelineAccessor::span(const Stream& other, const pluss::table::TimelineSpanOptions& options = {})

Catalog CatalogTimelineAccessor::span(const Stream& other, pluss::table::TimeUnit unit)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**other**

Second frame, shelf, or scalar operand supplied for binary combination, comparison, alignment, or join-style work.

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

**unit**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Catalog`
    Value produced by this call.

## Examples

Example 1. Pass an explicit options object to control the operation.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "ts"_k = pluss::kindle::Stream(pluss::make_timeline("2024-01-01T09:10:00Z")),
});
auto timelines = ct.tl();

auto out = timelines.span({}, {});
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
    "ts"_k = pluss::kindle::Stream(pluss::make_timeline("2024-01-01T09:10:00Z")),
});
auto timelines = ct.tl();

auto out = timelines.span({}, pluss::table::TimeUnit::Nanos);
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
    "ts"_k = pluss::kindle::Stream(pluss::make_timeline("2024-01-01T09:10:00Z")),
});
auto timelines = ct.tl();

auto out = timelines.span({}, {});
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
    "ts"_k = pluss::kindle::Stream(pluss::make_timeline("2024-01-01T09:10:00Z")),
});
auto timelines = ct.tl();

auto out = timelines.span({}, pluss::table::TimeUnit::Nanos);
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
    "ts"_k = pluss::kindle::Stream(pluss::make_timeline("2024-01-01T09:10:00Z")),
});
auto timelines = ct.tl();

auto out = timelines.span({}, {});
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
    "ts"_k = pluss::kindle::Stream(pluss::make_timeline("2024-01-01T09:10:00Z")),
});
auto timelines = ct.tl();

auto out = timelines.span({}, pluss::table::TimeUnit::Nanos);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="shift.html">
    <span class="label">Previous</span>
    <span class="title">shift</span>
  </a>
  <a class="next-link" href="time.html">
    <span class="label">Next</span>
    <span class="title">time</span>
  </a>
</div>
