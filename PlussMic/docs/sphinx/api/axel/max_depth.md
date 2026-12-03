# Axel::max_depth

[Back to Axel API Reference](../../axel_api_reference)

## Signature

```cpp
Registry Axel::max_depth(const AxelDepthReduceOptions& options = {})
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

## Returns

`Registry`
    Value produced by this call.

## Examples

Example 1. Pass an explicit options object to control the operation.

```cpp
auto r0 = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2)})},
});
auto r1 = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(3), pluss::make_series(4)})},
});
auto axel = pluss::scribble::Axel({r0, r1});

auto out = axel.max_depth();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="map_registries.html">
    <span class="label">Previous</span>
    <span class="title">map_registries</span>
  </a>
  <a class="next-link" href="mean_depth.html">
    <span class="label">Next</span>
    <span class="title">mean_depth</span>
  </a>
</div>
