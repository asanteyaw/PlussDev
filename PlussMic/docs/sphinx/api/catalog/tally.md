# Catalog::tally

[Back to Catalog API Reference](../../catalog_api_reference)

## Signatures

```cpp
Catalog Catalog::tally(pluss::RangeView<std::string_view> keys, std::int64_t top_n = 0, bool dropnull = true)

Catalog Catalog::tally(std::int64_t top_n = 0, bool dropnull = true)
```

## What It Does

Use this when you want a summary view instead of carrying the full input forward unchanged.

## Parameters

**keys**

Collection of slot or stream names to keep, drop, or rewrite together.

**top_n**

Optional cap on how many grouped rows to keep after sorting. Use `0` to keep every group.

**dropnull**

When `true`, null grouping keys or null values are excluded where the method supports that policy. When `false`, null participates instead of being removed.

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

auto out = ct.tally();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.tally();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="take.html">
    <span class="label">Previous</span>
    <span class="title">take</span>
  </a>
  <a class="next-link" href="tfidf.html">
    <span class="label">Next</span>
    <span class="title">tfidf</span>
  </a>
</div>
