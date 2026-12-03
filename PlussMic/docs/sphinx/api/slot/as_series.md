# Slot::as_series

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```cpp
pluss::Series Slot::as_series()
```

## What It Does

Converts or reinterprets the current payload as another public Pluss type so downstream operations route through the right text, numeric, or temporal surface.

## Parameters

`None`

## Returns

`pluss::Series`
    Value produced by this call.

## Examples

Example 1. Convert the current object into the `series` representation before continuing with another type-specific workflow.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.as_series();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="as_note.html">
    <span class="label">Previous</span>
    <span class="title">as_note</span>
  </a>
  <a class="next-link" href="as_timeline.html">
    <span class="label">Next</span>
    <span class="title">as_timeline</span>
  </a>
</div>
