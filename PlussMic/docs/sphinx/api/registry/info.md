# Registry::info

[Back to Registry API Reference](../../registry_api_reference)

## Signature

```cpp
void Registry::info()
```

## What It Does

This renders a human-readable view for inspection instead of creating a new analytic object.

## Parameters

`None`

## Returns

`void`
    Performs the side effect and returns no value.

## Examples

Example 1. Call the simplest overload.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.info();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="height.html">
    <span class="label">Previous</span>
    <span class="title">height</span>
  </a>
  <a class="next-link" href="info_string.html">
    <span class="label">Next</span>
    <span class="title">info_string</span>
  </a>
</div>
