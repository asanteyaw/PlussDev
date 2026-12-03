# Registry::pivot_table

[Back to Registry API Reference](../../registry_api_reference)

## Signature

```cpp
Registry Registry::pivot_table(std::string_view label_field, std::string_view field_field, std::string_view value_field, pluss::table::DataFrame::GroupOp op = pluss::table::DataFrame::GroupOp::Mean, bool dropnull_fields = true)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**label_field**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**field_field**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**value_field**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**op**

Operation key or value that chooses the aggregation, comparison, or fill behavior for the call.

**dropnull_fields**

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

auto out = rg.pivot_table();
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
