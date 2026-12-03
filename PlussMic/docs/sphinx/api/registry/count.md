# Registry::count

[Back to Registry API Reference](../../registry_api_reference)

## Signatures

```cpp
Slot Registry::count(Axis axis = Axis::State)

Slot Registry::count(Axis axis, const Policy::Kinds& kinds)
```

## What It Does

Returns a size/count summary for the current object without changing it.

## Parameters

**axis**

Axis selector. On `DataFrame`, `0` usually means rows/cases and `1` means features/columns.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Compute `count` and inspect the resulting summary value or summary object.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.count();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Compute `count` and inspect the resulting summary value or summary object.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.count();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="corr.html">
    <span class="label">Previous</span>
    <span class="title">corr</span>
  </a>
  <a class="next-link" href="count_kinds.html">
    <span class="label">Next</span>
    <span class="title">count_kinds</span>
  </a>
</div>
