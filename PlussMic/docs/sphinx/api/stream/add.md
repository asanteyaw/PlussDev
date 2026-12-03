<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 36cd460f95af -->

# Stream::add

[Back to Stream API Reference](../../stream_api_reference)

## Signatures

```pluss-reference
Stream Stream::add(double other) const;
Stream Stream::add(const Stream& other) const;
```

## What It Does

Adds a number to every numeric value, or adds two numeric streams elementwise.
The computation uses Shelf and the result remains a Stream. Null positions are
preserved.

## Parameters

| Parameter | Meaning |
| --- | --- |
| `other` | A number or a numeric Stream of compatible length. |

## Returns

A new Stream containing the sums.

## Examples

Example 1. Add a constant to each value.

```cpp
auto data = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0}));
auto result = data.add(2.0);
std::cout << result.as_series().host<double>()[0];
```

## Notes

Other payload kinds or incompatible lengths raise `pluss::Error`.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="abs.html"><span class="label">Previous</span><span class="title">abs</span></a>
  <a class="next-link" href="as_duration.html"><span class="label">Next</span><span class="title">as_duration</span></a>
</div>
