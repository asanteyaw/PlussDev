<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: b8f5e4667b89 -->

# Catalog::std

[Back to Catalog API Reference](../../catalog_api_reference)

## Signatures

```cpp
Stream Catalog::std() const
Stream Catalog::std(pluss::kindle::Axis axis) const
Stream Catalog::std(const pluss::kindle::CatalogReduceOptions& options) const
```

## What It Does

Returns a Stream of standard deviations, either one result per key (`Axis::Entry`)
or one result per aligned entry across the selected numeric keys (`Axis::Key`).

## Options

`CatalogReduceOptions::unbiased` controls whether sample (`ddof = 1`) or population
(`ddof = 0`) standard deviation is used.

## See Also

- [`Catalog::var`](var.md)
- [`Catalog::mean`](mean.md)

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="stats.html">
    <span class="label">Previous</span>
    <span class="title">stats</span>
  </a>
  <a class="next-link" href="sum.html">
    <span class="label">Next</span>
    <span class="title">sum</span>
  </a>
</div>
