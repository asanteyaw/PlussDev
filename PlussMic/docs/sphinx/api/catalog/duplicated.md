# Catalog::duplicated

[Back to Catalog API Reference](../../catalog_api_reference)

## Signature

```cpp
Stream Catalog::duplicated(bool keep_first = true, bool keep_last = false)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**keep_first**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**keep_last**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.duplicated();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="dtypes.html">
    <span class="label">Previous</span>
    <span class="title">dtypes</span>
  </a>
  <a class="next-link" href="eloc.html">
    <span class="label">Next</span>
    <span class="title">eloc</span>
  </a>
</div>
