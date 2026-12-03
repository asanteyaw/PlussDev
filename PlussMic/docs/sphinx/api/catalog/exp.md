# Catalog::exp

[Back to Catalog API Reference](../../catalog_api_reference)

## Signature

```cpp
Catalog Catalog::exp()
```

## What It Does

Applies an elementwise cleanup or transformation while preserving the surrounding alignment, labels, and payload family whenever possible.

## Parameters

`None`

## Returns

`Catalog`
    Value produced by this call.

## Examples

Example 1. Apply `exp` elementwise and inspect the returned result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.exp();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="equals.html">
    <span class="label">Previous</span>
    <span class="title">equals</span>
  </a>
  <a class="next-link" href="extend.html">
    <span class="label">Next</span>
    <span class="title">extend</span>
  </a>
</div>
