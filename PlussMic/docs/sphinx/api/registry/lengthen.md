# Registry::lengthen

[Back to Registry API Reference](../../registry_api_reference)

## Signature

```cpp
Registry Registry::lengthen(pluss::RangeView<std::string_view> id_fields = {}, pluss::RangeView<std::string_view> value_fields = {}, std::string field_name = "feature", std::string value_name = "value", bool fresh_labels = true)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**id_fields**

Feature or field names supplied as a lightweight view over several strings.

**value_fields**

Feature or field names supplied as a lightweight view over several strings.

**field_name**

Field name used to select the target text, stream, or grouping column.

**value_name**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**fresh_labels**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

## Returns

`Registry`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.lengthen();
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
