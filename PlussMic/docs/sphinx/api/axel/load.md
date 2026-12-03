<!-- pluss-hand-authored -->

# Axel::load

[Back to Axel API Reference](../../axel_api_reference)

## Signature

```pluss-reference
Axel Axel::load(std::string_view filepath);
```

## What It Does

Restores a native Axel snapshot written by `save`. The file must use a
supported snapshot version. Damaged, truncated, or unsupported files raise
`pluss::Error`.

## Parameters

| Parameter | Meaning |
| --- | --- |
| `filepath` | Path to a native Axel snapshot. |

## Returns

The restored `Axel`.

## Examples

Example 1. Load a saved Axel and inspect its depth.

```cpp
auto axel = pluss::scribble::Axel::load("observations.plax");
std::cout << axel.depth();
```

## See Also

[`Axel::save`](save.md)
