# Slot::count

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
SlotValue Slot::count(bool count_true = true)

SlotValue Slot::count(bool count_true, const Policy::Kinds& kinds)
```

## What It Does

Returns a size/count summary for the current object without changing it.

## Parameters

**count_true**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`SlotValue`
    Value produced by this call.

## Examples

Example 1. Compute `count` and inspect the resulting summary value or summary object.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.count();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Compute `count` and inspect the resulting summary value or summary object.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.count();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="corr_with.html">
    <span class="label">Previous</span>
    <span class="title">corr_with</span>
  </a>
  <a class="next-link" href="covar.html">
    <span class="label">Next</span>
    <span class="title">covar</span>
  </a>
</div>
