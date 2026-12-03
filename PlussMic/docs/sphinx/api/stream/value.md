<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: a14cec5d62a9 -->

# Stream::value

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```pluss-reference
StreamValue Stream::value() const;
```

## What It Does

Returns a typed view of this stream. It does not reduce or copy its payload. Use
`to_dbl()`, `to_int()`, `to_str()`, or `host()` when the stream has exactly one
present value. These extractors reject a multi-value stream and a masked null.

## Returns

`StreamValue` — a view with `kind()`, `stream()`, `payload()`, typed `as_*()`
accessors, and scalar host conversions. Existing Stream reductions still return
Stream, so the view can be requested after a reduction.

## Examples

Example 1. Extract the result of a reduction.

```cpp
auto numbers = pluss::kindle::Stream(pluss::make_series({2.0, 4.0, 6.0}));
std::cout << numbers.mean().value().to_dbl();
```

### Output

```text
4
```

## Notes

- `value()` itself accepts a stream of any length; scalar extraction requires
  exactly one value.
- A null is distinct from NaN and infinity. A masked null cannot be extracted
  as a host scalar.
- Invalid scalar extraction raises `pluss::Error`.
