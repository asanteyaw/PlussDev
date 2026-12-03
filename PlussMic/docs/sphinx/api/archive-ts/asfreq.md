# ArchiveTimeSeriesAccessor::asfreq

[Back to ArchiveTimeSeriesAccessor API Reference](../../archive_ts_accessor_api_reference)

## Signature

```cpp
Archive ArchiveTimeSeriesAccessor::asfreq(std::string_view freq, std::int64_t step = 1, pluss::subsp::stats::ts::GapFillMode fill_mode = pluss::subsp::stats::ts::GapFillMode::Forward, std::optional<double> constant = std::nullopt, pluss::subsp::stats::ts::ResampleOp op = pluss::subsp::stats::ts::ResampleOp::Last)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**freq**

Bin or calendar frequency such as `"1h"`, `"D"`, `"W"`, or `"M"`.

**step**

Positive frequency multiplier. For example, `6` with hourly frequency means six-hour bins.

**fill_mode**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**constant**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**op**

Operation key or value that chooses the aggregation, comparison, or fill behavior for the call.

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

auto out = ts.asfreq("2D", 1, {}, {}, {});
std::cout << out;
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="next-link" href="diff.html">
    <span class="label">Next</span>
    <span class="title">diff</span>
  </a>
</div>
