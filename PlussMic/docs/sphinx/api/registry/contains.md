# Registry::contains

[Back to Registry API Reference](../../registry_api_reference)

## Signature

```cpp
bool Registry::contains(std::string_view key)
```

## What It Does

This is part of the text-processing surface for note-backed or text-oriented data.

## Parameters

**key**

Name of the target slot or stream.

## Returns

`bool`
    Boolean status or membership result.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.contains();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="conform.html">
    <span class="label">Previous</span>
    <span class="title">conform</span>
  </a>
  <a class="next-link" href="contains_all.html">
    <span class="label">Next</span>
    <span class="title">contains_all</span>
  </a>
</div>
