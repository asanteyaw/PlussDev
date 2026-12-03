# ArchiveTimeSeriesAccessor::resample

[Back to ArchiveTimeSeriesAccessor API Reference](../../archive_ts_accessor_api_reference)

## Signature

```cpp
ArchiveTsResampler ArchiveTimeSeriesAccessor::resample(std::string_view freq, std::int64_t step = 1)
```

## What It Does

This is part of the time-aware surface and expects timeline or time-index semantics.

## Parameters

**freq**

Bin or calendar frequency such as `"1h"`, `"D"`, `"W"`, or `"M"`.

**step**

Positive frequency multiplier. For example, `6` with hourly frequency means six-hour bins.

## Returns

`ArchiveTsResampler`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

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

auto out = ts.resample("2D", 1);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="log_returns.html">
    <span class="label">Previous</span>
    <span class="title">log_returns</span>
  </a>
  <a class="next-link" href="returns.html">
    <span class="label">Next</span>
    <span class="title">returns</span>
  </a>
</div>
