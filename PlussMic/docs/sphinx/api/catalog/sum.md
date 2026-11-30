<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 72f9ad4b5627 -->

# Catalog::sum

[Back to Catalog API Reference](../../catalog_api_reference)

## Signatures

```cpp
Stream Catalog::sum() const
Stream Catalog::sum(pluss::kindle::Axis axis) const
Stream Catalog::sum(const pluss::kindle::CatalogReduceOptions& options) const
```

## What It Does

Reduces numeric streams in one of two ways:

- `Axis::Entry` (the default) reduces each stream independently and returns a Stream
  with one result per key.
- `Axis::Key` reduces across keys at each entry and returns a Stream with one result
  per aligned entry.

For cross-key reduction, `Catalog` aligns the selected streams with its table bridge and
then delegates the numeric reduction to the table stack.

## Options

`CatalogReduceOptions` supports:

- `axis`: `Axis::Entry` or `Axis::Key`
- `align`: how unequal stream lengths are handled for cross-key reduction
- `align_by`: positional vs label alignment for cross-key reduction
- `skipnull`: whether `NULL` values are ignored
- `fill_scalar`: optional scalar fill applied before cross-key reduction

## Examples

```cpp
using namespace pluss::kindle::literals;

auto ct = pluss::kindle::Catalog({
    "a"_k = pluss::kindle::Stream(pluss::make_series({1.0, 2.0, 3.0})),
    "b"_k = pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0})),
});

auto by_key = ct.sum();
auto by_entry = ct.sum(pluss::kindle::Axis::Key);
```

## Notes

- Cross-key reduction currently requires `Series` streams.
- With `Axis::Key`, ragged stream lengths are governed by `align`.

## See Also

- [`Catalog::mean`](mean.md)
- [`Catalog::min`](min.md)
- [`Catalog::max`](max.md)
- [`Catalog::var`](var.md)
- [`Catalog::std`](std.md)

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="std.html">
    <span class="label">Previous</span>
    <span class="title">std</span>
  </a>
  <a class="next-link" href="tabelize.html">
    <span class="label">Next</span>
    <span class="title">tabelize</span>
  </a>
</div>
