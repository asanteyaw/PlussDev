<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 6e54f34f1e29 -->

# Catalog::mean

[Back to Catalog API Reference](../../catalog_api_reference)

## Signatures

```cpp
Stream Catalog::mean() const
Stream Catalog::mean(pluss::kindle::Axis axis) const
Stream Catalog::mean(const pluss::kindle::CatalogReduceOptions& options) const
```

## What It Does

Computes arithmetic means either per key (`Axis::Entry`) or across the selected
keys at each aligned entry (`Axis::Key`). Both modes return a Stream.

The default is `Axis::Entry`, which yields one result per key.

## Notes

- Cross-key reduction requires `Series` streams.
- `skipnull`, `align`, `align_by`, and `fill_scalar` are controlled by
  `CatalogReduceOptions`.

## See Also

- [`Catalog::sum`](sum.md)
- [`Catalog::var`](var.md)
- [`Catalog::std`](std.md)

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="maxentries.html">
    <span class="label">Previous</span>
    <span class="title">maxentries</span>
  </a>
  <a class="next-link" href="merge.html">
    <span class="label">Next</span>
    <span class="title">merge</span>
  </a>
</div>
