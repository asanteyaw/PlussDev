# Catalog::lengthen

[Back to Catalog API Reference](../../catalog_api_reference)

## Signature

```cpp
Catalog Catalog::lengthen(pluss::RangeView<std::string_view> id_keys = {}, pluss::RangeView<std::string_view> value_keys = {}, std::string key_name = "feature", std::string value_name = "value", bool fresh_labels = true)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**id_keys**

Feature or field names supplied as a lightweight view over several strings.

**value_keys**

Feature or field names supplied as a lightweight view over several strings.

**key_name**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**value_name**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**fresh_labels**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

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

auto out = ct.lengthen();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="length.html">
    <span class="label">Previous</span>
    <span class="title">length</span>
  </a>
  <a class="next-link" href="load.html">
    <span class="label">Next</span>
    <span class="title">load</span>
  </a>
</div>
