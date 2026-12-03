# Catalog::pivot_table

[Back to Catalog API Reference](../../catalog_api_reference)

## Signature

```cpp
Catalog Catalog::pivot_table(std::string_view label_key, std::string_view key_key, std::string_view value_key, pluss::table::DataFrame::GroupOp op = pluss::table::DataFrame::GroupOp::Mean, bool dropnull_keys = true)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**label_key**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**key_key**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**value_key**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**op**

Operation key or value that chooses the aggregation, comparison, or fill behavior for the call.

**dropnull_keys**

When `true`, rows with null pivot/group keys are excluded before reshaping.

## Returns

`Catalog`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.pivot_table();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="pivot.html">
    <span class="label">Previous</span>
    <span class="title">pivot</span>
  </a>
  <a class="next-link" href="place.html">
    <span class="label">Next</span>
    <span class="title">place</span>
  </a>
</div>
