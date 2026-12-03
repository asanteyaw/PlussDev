# Registry::tally

[Back to Registry API Reference](../../registry_api_reference)

## Signatures

```cpp
Registry Registry::tally(pluss::RangeView<std::string_view> fields, std::int64_t top_n = 0, bool dropnull = true)

Registry Registry::tally(std::int64_t top_n = 0, bool dropnull = true)
```

## What It Does

Use this when you want a summary view instead of carrying the full input forward unchanged.

## Parameters

**fields**

Feature or field names supplied as a lightweight view over several strings.

**top_n**

Optional cap on how many grouped rows to keep after sorting. Use `0` to keep every group.

**dropnull**

When `true`, null grouping keys or null values are excluded where the method supports that policy. When `false`, null participates instead of being removed.

## Returns

`Registry`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.tally();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.tally();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="take.html">
    <span class="label">Previous</span>
    <span class="title">take</span>
  </a>
  <a class="next-link" href="title.html">
    <span class="label">Next</span>
    <span class="title">title</span>
  </a>
</div>
