# Catalog::percentiles

[Back to Catalog API Reference](../../catalog_api_reference)

## Signature

```cpp
Catalog Catalog::percentiles(pluss::RangeView<double> points = {0.25, 0.5, 0.75}, std::int64_t min_count = 1)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**points**

Requested evaluation-point count for density-style plots. Higher values make smoother curves at higher compute cost.

**min_count**

Minimum non-null observations required before a grouped or rolling summary is considered valid.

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

auto out = ct.percentiles();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="payloads.html">
    <span class="label">Previous</span>
    <span class="title">payloads</span>
  </a>
  <a class="next-link" href="pivot.html">
    <span class="label">Next</span>
    <span class="title">pivot</span>
  </a>
</div>
