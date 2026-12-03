# Stream::round

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
Stream Stream::round(std::int64_t decimals = 0)
```

## What It Does

This is part of the time-aware surface and expects timeline or time-index semantics.

## Parameters

**decimals**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.round();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="ror.html">
    <span class="label">Previous</span>
    <span class="title">ror</span>
  </a>
  <a class="next-link" href="rpow.html">
    <span class="label">Next</span>
    <span class="title">rpow</span>
  </a>
</div>
