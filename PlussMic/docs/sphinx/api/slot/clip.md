# Slot::clip

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
Slot Slot::clip(double min_value, double max_value)

Slot Slot::clip(double min_value, double max_value, const Policy::Kinds& kinds)
```

## What It Does

Applies an elementwise cleanup or transformation while preserving the surrounding alignment, labels, and payload family whenever possible.

## Parameters

**min_value**

Lower/upper boundary used by this overload.

**max_value**

Lower/upper boundary used by this overload.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Apply `clip` elementwise and inspect the returned result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.clip();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Apply `clip` elementwise and inspect the returned result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.clip();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="cast.html">
    <span class="label">Previous</span>
    <span class="title">cast</span>
  </a>
  <a class="next-link" href="compare.html">
    <span class="label">Next</span>
    <span class="title">compare</span>
  </a>
</div>
