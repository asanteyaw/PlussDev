<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 1dff75dde6d8 -->

# Catalog::min

[Back to Catalog API Reference](../../catalog_api_reference)

## Signatures

```cpp
Stream Catalog::min() const
Stream Catalog::min(pluss::kindle::Axis axis) const
Stream Catalog::min(const pluss::kindle::CatalogReduceOptions& options) const
```

## What It Does

Returns a Stream of minima, either one result per key (`Axis::Entry`) or one result
per aligned entry across the selected numeric keys (`Axis::Key`).

## Notes

- The default is per-stream reduction.
- Cross-key reduction requires `Series` streams.

## See Also

- [`Catalog::max`](max.md)
- [`Catalog::sum`](sum.md)

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="merge.html">
    <span class="label">Previous</span>
    <span class="title">merge</span>
  </a>
  <a class="next-link" href="minentries.html">
    <span class="label">Next</span>
    <span class="title">minentries</span>
  </a>
</div>
