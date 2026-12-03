# Stream::bucketize

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
Stream Stream::bucketize(pluss::RangeView<double> bins, pluss::RangeView<std::int64_t> labels = {}, bool right = true, bool include_lowest = true)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**bins**

Strictly increasing interval edges used to define bucket boundaries.

**labels**

Optional integer labels assigned to the output buckets. Leave empty to let PlussMic use `0, 1, 2, ...`.

**right**

When `true`, intervals are right-closed. When `false`, they are left-closed and right-open.

**include_lowest**

When `true`, the first bucket also includes its left edge.

## Returns

`Stream`
    Value produced by this call.

## Examples

Example 1. Pass several integer positions together.

```cpp
auto stream = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0}));

auto out = stream.bucketize();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="bounded.html">
    <span class="label">Previous</span>
    <span class="title">bounded</span>
  </a>
  <a class="next-link" href="cast.html">
    <span class="label">Next</span>
    <span class="title">cast</span>
  </a>
</div>
