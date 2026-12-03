# Catalog::contains

[Back to Catalog API Reference](../../catalog_api_reference)

## Signature

```cpp
bool Catalog::contains(std::string_view key)
```

## What It Does

This is part of the text-processing surface for note-backed or text-oriented data.

## Parameters

**key**

Name of the target slot or stream.

## Returns

`bool`
    Boolean status or membership result.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.contains();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="conform.html">
    <span class="label">Previous</span>
    <span class="title">conform</span>
  </a>
  <a class="next-link" href="contingency.html">
    <span class="label">Next</span>
    <span class="title">contingency</span>
  </a>
</div>
