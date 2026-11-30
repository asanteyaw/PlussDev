<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: be2d7de169a7 -->

# Stream::ndistinct

[Back to Stream API Reference](../../stream_api_reference)

## Signature

```cpp
StreamValue Stream::ndistinct(DistinctOptions options = {}) const
```

## What It Does

Returns the **count** of distinct values as a `StreamValue` backed by a one-element `Series[int64]` stream — the
same `options` and same `dropnull` semantics as [`distinct()`](distinct.md), but returning
just the count instead of the distinct values themselves.

```{important} Read the scalar count
`ndistinct()` returns `StreamValue`; call `.to_int()` for the count or `.stream()` for the backing one-element Stream.
```

## Parameters

**options** (`DistinctOptions`, defaults to `{}`)

`dropnull` (default `true`) controls whether a `NULL` value counts as one of the
distinct values being counted — identical semantics to [`distinct()`](distinct.md).

## Returns

`StreamValue` holding the scalar result. Use `to_dbl()` or `to_int()` to read it, or `stream()` to access its one-element Stream.

## Examples

Example 1. Count distinct values, `NULL` excluded by default.

```cpp
auto mask = pluss::make_series(std::vector<bool>{true, true, true, true, false});
auto stream = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 2.0, 3.0, 1.0}), mask);

std::cout << stream.ndistinct().to_int();
```

### Output

```text
3
```

Example 2. Including `NULL` as its own distinct value adds one to the count.

```cpp
auto mask = pluss::make_series(std::vector<bool>{true, true, true, true, false});
auto stream = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 2.0, 3.0, 1.0}), mask);

std::cout << stream.ndistinct(pluss::kindle::DistinctOptions{.dropnull = false}).to_int();
```

### Output

```text
4
```

## Notes

- Returns a `StreamValue` backed by one value, regardless of the receiver's size.
- Same `dropnull` semantics as [`distinct()`](distinct.md): a `NULL` source value, when
  counted, always contributes exactly `1` to the total, not one per occurrence.

## See Also

- [`Stream::distinct`](distinct.md): the values themselves, rather than just their count.
- [`Stream::freq`](freq.md): each distinct value paired with its own occurrence count.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="min.html">
    <span class="label">Previous</span>
    <span class="title">min</span>
  </a>
  <a class="next-link" href="notinf.html">
    <span class="label">Next</span>
    <span class="title">notinf</span>
  </a>
</div>
