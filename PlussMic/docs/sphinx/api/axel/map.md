<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: a37f73d8ae7a -->

# Axel::map

[Back to Axel API Reference](../../axel_api_reference)

## Signature

```pluss-reference
Axel Axel::map(const std::function<SlotValue(const SlotValue&)>& fn) const;
```

## What It Does

Applies a callback to each non-null value in every field of every registry,
then returns a new Axel. The depth order, field names, state labels, and
depth labels are retained. Null cells remain null without invoking the
callback. This is the value-wise counterpart of `Atlas::map` and
`Archive::map`.

To transform whole registries, use [`map_registries()`](map_registries.md).

## Parameters

| Parameter | Meaning |
| --- | --- |
| `fn` | Called once for each non-null value. It must return a defined `SlotValue`. |

## Returns

An `Axel` with the same structure and the mapped values.

## Examples

Example 1. Visit each non-null value without changing it.

```cpp
auto axel = pluss::scribble::Axel({
    pluss::scribble::Registry({
        {"value", pluss::scribble::Slot({pluss::make_series(1.0), pluss::make_series(2.0)})},
    }),
});
int visited = 0;
auto same = axel.map([&](const pluss::scribble::SlotValue& value) {
    ++visited;
    return value;
});
std::cout << visited;
```

### Output

```text
2
```

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="labels.html">
    <span class="label">Previous</span>
    <span class="title">labels</span>
  </a>
  <a class="next-link" href="map_registries.html">
    <span class="label">Next</span>
    <span class="title">map_registries</span>
  </a>
</div>
