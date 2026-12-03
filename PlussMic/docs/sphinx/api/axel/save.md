<!-- pluss-hand-authored -->

# Axel::save

[Back to Axel API Reference](../../axel_api_reference)

## Signature

```pluss-reference
void Axel::save(std::string_view filepath) const;
```

## What It Does

Writes a native, versioned Axel snapshot to `filepath`. The snapshot retains
the depth order and labels, each Registry's field order, cell values and kinds,
nulls, ragged field lengths, state labels, title, and carried policies.
`to_json()` is a readable description and is not a persistence format.

## Parameters

| Parameter | Meaning |
| --- | --- |
| `filepath` | Destination file. An existing file is replaced. |

## Returns

Nothing. A file error or an undefined Axel raises `pluss::Error`.

## Examples

Example 1. Save an Axel for a later session.

```cpp
auto axel = pluss::scribble::Axel({
    pluss::scribble::Registry({{"value", pluss::scribble::Slot({pluss::make_series(3.0)})}}),
});
axel.save("observations.plax");
```

## See Also

[`Axel::load`](load.md)
