# Registry::ffill

[Back to Registry API Reference](../../registry_api_reference)

## Signature

```cpp
Registry Registry::ffill()
```

## What It Does

This is part of the missing-data cleanup path and is usually applied before summaries, grouping, or export.

## Parameters

`None`

## Returns

`Registry`
    Value produced by this call.

## Examples

Example 1. Call the simplest overload.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.ffill();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="factor.html">
    <span class="label">Previous</span>
    <span class="title">factor</span>
  </a>
  <a class="next-link" href="fieldaxis.html">
    <span class="label">Next</span>
    <span class="title">fieldaxis</span>
  </a>
</div>
