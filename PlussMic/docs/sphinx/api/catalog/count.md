# Catalog::count

[Back to Catalog API Reference](../../catalog_api_reference)

## Signature

```cpp
Stream Catalog::count(Axis axis = Axis::Entry)
```

## What It Does

Returns a size/count summary for the current object without changing it.

## Parameters

**axis**

Axis selector. On `DataFrame`, `0` usually means rows/cases and `1` means features/columns.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Compute `count` and inspect the resulting summary value or summary object.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.count();
```

### Output

```text
3
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="corr_with.html">
    <span class="label">Previous</span>
    <span class="title">corr_with</span>
  </a>
  <a class="next-link" href="count_kinds.html">
    <span class="label">Next</span>
    <span class="title">count_kinds</span>
  </a>
</div>
