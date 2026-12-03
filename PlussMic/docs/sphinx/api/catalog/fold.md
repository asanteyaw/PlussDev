# Catalog::fold

[Back to Catalog API Reference](../../catalog_api_reference)

## Signature

```cpp
Stream Catalog::fold(const std::function<Stream(const Catalog&)>& fn, pluss::table::ResultShape shape = pluss::table::ResultShape::Reduce)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**fn**

Callback function used by this overload. The callable signature shown in the type tells you what input is provided and what you must return.

**shape**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.fold();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="flow.html">
    <span class="label">Previous</span>
    <span class="title">flow</span>
  </a>
  <a class="next-link" href="freq.html">
    <span class="label">Next</span>
    <span class="title">freq</span>
  </a>
</div>
