# Stream::group

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
StreamGroupBuilder Stream::group(const pluss::table::ShelfGroupOptions& options = {})
```

## What It Does

Use this when you want a summary view instead of carrying the full input forward unchanged.

## Parameters

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

## Returns

`StreamGroupBuilder`
    Value produced by this call.

## Examples

Example 1. Pass an explicit options object to control the operation.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.group();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="ge.html">
    <span class="label">Previous</span>
    <span class="title">ge</span>
  </a>
  <a class="next-link" href="gt.html">
    <span class="label">Next</span>
    <span class="title">gt</span>
  </a>
</div>
