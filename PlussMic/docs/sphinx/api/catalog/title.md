# Catalog::title

[Back to Catalog API Reference](../../catalog_api_reference)

## Signatures

```cpp
Catalog Catalog::title(std::string title)

std::string Catalog::title()
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**title**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Catalog`
    Value produced by this call.

`std::string`
    Rendered string result.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.title();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Call the simplest overload.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.title();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="tfidf.html">
    <span class="label">Previous</span>
    <span class="title">tfidf</span>
  </a>
  <a class="next-link" href="title_.html">
    <span class="label">Next</span>
    <span class="title">title_</span>
  </a>
</div>
