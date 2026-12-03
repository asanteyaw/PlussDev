# Slot::group

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
SlotGroupBuilder Slot::group(const pluss::table::ShelfGroupOptions& options = {})

SlotGroupBuilder Slot::group(const pluss::table::ShelfGroupOptions& options, const Policy::Kinds& kinds)
```

## What It Does

Use this when you want a summary view instead of carrying the full input forward unchanged.

## Parameters

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`SlotGroupBuilder`
    Value produced by this call.

## Examples

Example 1. Pass an explicit options object to control the operation.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.group();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Pass an explicit options object to control the operation.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.group();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="ge.html">
    <span class="label">Previous</span>
    <span class="title">ge</span>
  </a>
  <a class="next-link" href="gt.html">
    <span class="label">Next</span>
    <span class="title">gt</span>
  </a>
</div>
