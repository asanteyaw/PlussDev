# Catalog::extend

[Back to Catalog API Reference](../../catalog_api_reference)

## Signature

```cpp
Catalog Catalog::extend(const Catalog& other, pluss::table::FrameMatchRule keys = pluss::table::FrameMatchRule::Unite, bool fresh_labels = false, bool reject_repeated_labels = false)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**other**

Second frame, shelf, or scalar operand supplied for binary combination, comparison, alignment, or join-style work.

**keys**

Collection of slot or stream names to keep, drop, or rewrite together.

**fresh_labels**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**reject_repeated_labels**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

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

auto out = ct.extend();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="exp.html">
    <span class="label">Previous</span>
    <span class="title">exp</span>
  </a>
  <a class="next-link" href="factor.html">
    <span class="label">Next</span>
    <span class="title">factor</span>
  </a>
</div>
