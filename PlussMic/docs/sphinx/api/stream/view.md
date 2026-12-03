# Stream::view

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
Stream Stream::view(std::int64_t start, std::int64_t stop)
```

## What It Does

Returns a smaller preview cut from the current object so you can inspect rows or depth items without carrying the full payload forward.

## Parameters

**start**

Inclusive starting position of the slice.

**stop**

Exclusive ending position of the slice.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.view();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="var.html">
    <span class="label">Previous</span>
    <span class="title">var</span>
  </a>
  <a class="next-link" href="weigh.html">
    <span class="label">Next</span>
    <span class="title">weigh</span>
  </a>
</div>
