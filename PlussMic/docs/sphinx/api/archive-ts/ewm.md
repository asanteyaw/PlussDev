# ArchiveTimeSeriesAccessor::ewm

[Back to ArchiveTimeSeriesAccessor API Reference](../../archive_ts_accessor_api_reference)

## Signature

```cpp
Archive ArchiveTimeSeriesAccessor::ewm(double alpha, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, bool adjusted = true, bool bias_corrected = true, std::int64_t min_count = 1, bool ignore_nulls = false)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**alpha**

Exponential smoothing factor in `(0, 1]`; larger values give more weight to recent observations.

**statistic**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**adjusted**

When `true`, normalize by the finite geometric weight sum; when `false`, use the recursive form.

**bias_corrected**

When `true`, apply finite-sample bias correction to exponentially weighted variance.

**min_count**

Minimum non-null observations required before a grouped or rolling summary is considered valid.

**ignore_nulls**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

## Returns

`Archive`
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

auto out = ts.ewm(0.0, pluss::table::DataFrame::WindowStatistic::Mean, true, true, 1, true);
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="diff.html">
    <span class="label">Previous</span>
    <span class="title">diff</span>
  </a>
  <a class="next-link" href="expanding.html">
    <span class="label">Next</span>
    <span class="title">expanding</span>
  </a>
</div>
