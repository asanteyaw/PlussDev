# Stream::window

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
Stream Stream::window(std::int64_t width, pluss::table::ShelfWindowOp op, std::int64_t min_periods = 1)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**width**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**op**

Operation key or value that chooses the aggregation, comparison, or fill behavior for the call.

**min_periods**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.window();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="weigh.html">
    <span class="label">Previous</span>
    <span class="title">weigh</span>
  </a>
  <a class="next-link" href="with_label.html">
    <span class="label">Next</span>
    <span class="title">with_label</span>
  </a>
</div>
