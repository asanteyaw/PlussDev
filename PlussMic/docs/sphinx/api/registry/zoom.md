# Registry::zoom

[Back to Registry API Reference](../../registry_api_reference)

## Signature

```cpp
Registry Registry::zoom(std::int64_t state_start, std::int64_t state_stop, std::int64_t field_start, std::int64_t field_stop)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**state_start**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**state_stop**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**field_start**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**field_stop**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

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

auto out = rg.zoom();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="where.html">
    <span class="label">Previous</span>
    <span class="title">where</span>
  </a>
</div>
