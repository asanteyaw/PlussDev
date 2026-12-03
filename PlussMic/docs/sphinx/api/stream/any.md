# Stream::any

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
StreamValue Stream::any(bool skipnull = true)
```

## What It Does

Reduces boolean-like values across the current object and returns whether every value or at least one value satisfies the requested truth test.

## Parameters

**skipnull**

When `true`, missing values are skipped during the reduction. When `false`, missing state can affect the result.

## Returns

`StreamValue`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.any();
```

### Output

```text
true
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="all.html">
    <span class="label">Previous</span>
    <span class="title">all</span>
  </a>
  <a class="next-link" href="append.html">
    <span class="label">Next</span>
    <span class="title">append</span>
  </a>
</div>
