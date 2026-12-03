# Slot::describe

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
Slot Slot::describe(bool render = false)

Slot Slot::describe(bool render, const Policy::Kinds& kinds)
```

## What It Does

Use this when you want a summary view instead of carrying the full input forward unchanged.

## Parameters

**render**

When `true`, the returned view can auto-render in temporary terminal contexts. Pass `false` when you want explicit output control.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Choose whether the returned object should auto-render in display contexts.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.describe();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Choose whether the returned object should auto-render in display contexts.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.describe();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="defined.html">
    <span class="label">Previous</span>
    <span class="title">defined</span>
  </a>
  <a class="next-link" href="distinct.html">
    <span class="label">Next</span>
    <span class="title">distinct</span>
  </a>
</div>
