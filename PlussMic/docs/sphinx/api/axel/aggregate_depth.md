# Axel::aggregate_depth

[Back to Axel API Reference](../../axel_api_reference)

## Signature

```cpp
Registry Axel::aggregate_depth(const std::function<Registry(const std::vector<Registry>&)>& fn)
```

## What It Does

Use this when you want a summary view instead of carrying the full input forward unchanged.

## Parameters

**fn**

Callback function used by this overload. The callable signature shown in the type tells you what input is provided and what you must return.

## Returns

`Registry`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto r0 = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2)})},
});
auto r1 = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(3), pluss::make_series(4)})},
});
auto axel = pluss::scribble::Axel({r0, r1});

auto out = axel.aggregate_depth();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="next-link" href="cast.html">
    <span class="label">Next</span>
    <span class="title">cast</span>
  </a>
</div>
