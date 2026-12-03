<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 8706286a5397 -->

# std_depth

[Back to Archive API Reference](../../archive_api_reference)

## Signature

```pluss-reference
Catalog Archive::std_depth(const ArchiveDepthReduceOptions& options = {}) const;
```

## What It Does

Reduces an Archive across its depth into one Catalog. For each key, it computes standard deviation from available numeric values; set `entries.unbiased = false` for population standard deviation at each aligned entry. A key missing from a date contributes nothing under the default outer alignment. Null cells are skipped by default; an absent entry and an existing null remain distinct.

An Archive may have unequal key lengths inside one date, different key sets or entry counts across dates, or both. This operation coordinates Catalogs by collecting each key's Stream values across dates. It uses the same Catalog path even when the slices are rectangular. Use Atlas directly for a known strict cube.

## Options

| Option | Default | Meaning |
| --- | --- | --- |
| `keys` | `Align::Outer` | Choose the key domain across dates: outer, inner, first date, last date, or strict. |
| `matching` | `Auto` | Match entries by label when every participating Stream has labels; otherwise by position. An inconsistent mix requires an explicit choice. |
| `entries.align` | `Align::Outer` | Choose the entry domain for each key. |
| `entries.skipnull` | `true` | Skip existing nulls; `false` propagates them. |
| `entries.min_streams` | `1` | Minimum number of contributing dates for a result. |
| `entries.unbiased` | `true` | Sample statistic for variance and standard deviation. |

Other `CatalogReduceOptions` fields, including head or tail alignment and explicit fill, apply per key. The `entries.axis` field must remain `Axis::Key`.

## Returns

A Catalog whose keys follow the chosen key domain. Each key contains a Stream of sample standard deviation values. The number of entries follows the alignment policy for that key.

## Example

Example 1. Reduce two dates with unequal key lengths.

```cpp
using pluss::kindle::Archive;
using pluss::kindle::Catalog;
using pluss::kindle::Stream;

Archive panel({
    Catalog({{"price", Stream(pluss::make_series({1.0, 2.0}))}}),
    Catalog({{"price", Stream(pluss::make_series({3.0, 4.0, 5.0}))}}),
});
auto result = panel.std_depth();
```

The `price` Stream contains about 1.414, about 1.414, null in the first three positions. For sample variance and standard deviation, the third position has one contributor and is null.

## See Also

- [aggregate_depth](aggregate_depth.md) for a custom reduction over all Catalog slices.
- [tabelize](tabelize.md) for an explicit conversion to a strict Atlas.

