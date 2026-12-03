<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 59f60fb6476b -->

# Stream::cumsum

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```pluss-reference
Stream Stream::cumsum(bool skip_nulls = true) const;
```

## What It Does

Computes a running sum through Shelf and returns a Stream. With the default,
null cells remain null while later values continue the sum. With
`skip_nulls = false`, every value after the first null is null.

## Parameters

| Parameter | Meaning |
| --- | --- |
| `skip_nulls` | Whether the sum resumes after a null cell. |

## Returns

A new Stream with one running total per position.

## Examples

Example 1. Calculate running totals.

```cpp
auto data = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0}));
auto totals = data.cumsum();
std::cout << totals.as_series().host<double>()[2];
```

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="clip.html"><span class="label">Previous</span><span class="title">clip</span></a>
  <a class="next-link" href="defined.html"><span class="label">Next</span><span class="title">defined</span></a>
</div>
