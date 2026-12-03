# Stream::all

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
StreamValue Stream::all(bool skipnull = true)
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

auto out = stream.all();
```

### Output

```text
true
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="add.html">
    <span class="label">Previous</span>
    <span class="title">add</span>
  </a>
  <a class="next-link" href="any.html">
    <span class="label">Next</span>
    <span class="title">any</span>
  </a>
</div>
