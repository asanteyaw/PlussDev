# Stream::weigh

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
Stream Stream::weigh(pluss::RangeView<double> weights, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, std::int64_t min_count = 1)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**weights**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**statistic**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**min_count**

Minimum non-null observations required before a grouped or rolling summary is considered valid.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.weigh();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="view.html">
    <span class="label">Previous</span>
    <span class="title">view</span>
  </a>
  <a class="next-link" href="window.html">
    <span class="label">Next</span>
    <span class="title">window</span>
  </a>
</div>
