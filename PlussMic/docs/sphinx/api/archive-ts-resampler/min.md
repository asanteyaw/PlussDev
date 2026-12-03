# ArchiveTsResampler::min

[Back to ArchiveTsResampler API Reference](../../archive_ts_resampler_api_reference)

## Signature

```cpp
Archive ArchiveTsResampler::min()
```

## What It Does

Use this when you want a summary view instead of carrying the full input forward unchanged.

## Parameters

`None`

## Returns

`Archive`
    Value produced by this call.

## Examples

Example 1. Compute `min` and inspect the resulting summary value or summary object.

```cpp
using namespace pluss::kindle::literals;
auto c0 = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0})),
});
auto c1 = pluss::kindle::Catalog({
    "metric"_k = pluss::kindle::Stream(pluss::make_series({30.0, 40.0})),
});
auto archive = pluss::kindle::Archive({c0, c1});
auto ts = archive.ts();
auto resampler = ts.resample("1D");

auto out = resampler.min();
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="mean.html">
    <span class="label">Previous</span>
    <span class="title">mean</span>
  </a>
  <a class="next-link" href="nearest.html">
    <span class="label">Next</span>
    <span class="title">nearest</span>
  </a>
</div>
