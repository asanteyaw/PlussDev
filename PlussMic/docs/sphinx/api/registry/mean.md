# Registry::mean

[Back to Registry API Reference](../../registry_api_reference)

## Signatures

```cpp
Slot Registry::mean()

Slot Registry::mean(Axis axis)

Slot Registry::mean(const RegistryReduceOptions& options)
```

## What It Does

Use this when you want a summary view instead of carrying the full input forward unchanged.

## Parameters

**axis**

Axis selector. On `DataFrame`, `0` usually means rows/cases and `1` means features/columns.

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Compute `mean` and inspect the resulting summary value or summary object.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.mean();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Compute `mean` and inspect the resulting summary value or summary object.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.mean();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 3. Pass an explicit options object to control the operation.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.mean();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="maxstate.html">
    <span class="label">Previous</span>
    <span class="title">maxstate</span>
  </a>
  <a class="next-link" href="median.html">
    <span class="label">Next</span>
    <span class="title">median</span>
  </a>
</div>
