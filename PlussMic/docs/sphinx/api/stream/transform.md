# Stream::transform

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
Stream Stream::transform(const std::function<Stream(const Stream&)>& fn, pluss::table::ResultShape shape = pluss::table::ResultShape::Preserve)
```

## What It Does

Adds, replaces, filters, or rewrites part of the current object while preserving the surrounding alignment model. Methods ending with `_` perform the change in place.

## Parameters

**fn**

Callback function used by this overload. The callable signature shown in the type tells you what input is provided and what you must return.

**shape**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Apply a user function and inspect the transformed result.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.transform();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="top.html">
    <span class="label">Previous</span>
    <span class="title">top</span>
  </a>
  <a class="next-link" href="truediv.html">
    <span class="label">Next</span>
    <span class="title">truediv</span>
  </a>
</div>
