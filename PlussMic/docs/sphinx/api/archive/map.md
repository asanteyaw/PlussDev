# Archive::map

[Back to Archive API Reference](../../archive_api_reference)

## Signature

```cpp
Archive Archive::map(const std::function<StreamValue(const StreamValue&)>& fn)
```

## What It Does

Adds, replaces, filters, or rewrites part of the current object while preserving the surrounding alignment model. Methods ending with `_` perform the change in place.

## Parameters

**fn**

Callback function used by this overload. The callable signature shown in the type tells you what input is provided and what you must return.

## Returns

`Archive`
    Value produced by this call.

## Examples

Example 1. Apply a user function and inspect the transformed result.

```cpp
using namespace pluss::kindle::literals;
auto c0 = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0})),
});
auto c1 = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({30.0, 40.0})),
});
auto archive = pluss::kindle::Archive({c0, c1});

auto out = archive.map();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="loc.html">
    <span class="label">Previous</span>
    <span class="title">loc</span>
  </a>
  <a class="next-link" href="map_catalogs.html">
    <span class="label">Next</span>
    <span class="title">map_catalogs</span>
  </a>
</div>
