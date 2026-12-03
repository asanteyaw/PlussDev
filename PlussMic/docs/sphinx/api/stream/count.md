# Stream::count

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
StreamValue Stream::count(bool count_true = true)
```

## What It Does

Returns a size/count summary for the current object without changing it.

## Parameters

**count_true**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

## Returns

`StreamValue`
    Value produced by this call.

## Examples

Example 1. Compute `count` and inspect the resulting summary value or summary object.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.count();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="corr_with.html">
    <span class="label">Previous</span>
    <span class="title">corr_with</span>
  </a>
  <a class="next-link" href="covar.html">
    <span class="label">Next</span>
    <span class="title">covar</span>
  </a>
</div>
