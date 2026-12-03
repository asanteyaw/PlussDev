# Registry::any

[Back to Registry API Reference](../../registry_api_reference)

## Signatures

```cpp
Slot Registry::any(Axis axis, bool skipnull = true)

Slot Registry::any(bool skipnull = true)
```

## What It Does

Reduces boolean-like values across the current object and returns whether every value or at least one value satisfies the requested truth test.

## Parameters

**axis**

Axis selector. On `DataFrame`, `0` usually means rows/cases and `1` means features/columns.

**skipnull**

When `true`, missing values are skipped during the reduction. When `false`, missing state can affect the result.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.any();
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

auto out = rg.any();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="all.html">
    <span class="label">Previous</span>
    <span class="title">all</span>
  </a>
  <a class="next-link" href="arrange.html">
    <span class="label">Next</span>
    <span class="title">arrange</span>
  </a>
</div>
