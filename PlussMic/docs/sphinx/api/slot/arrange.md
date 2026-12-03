# Slot::arrange

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
Slot Slot::arrange(bool ascending = true, bool nulls_last = true)

Slot Slot::arrange(bool ascending, bool nulls_last, const Policy::Kinds& kinds)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**ascending**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**nulls_last**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.arrange();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.arrange();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="append.html">
    <span class="label">Previous</span>
    <span class="title">append</span>
  </a>
  <a class="next-link" href="as_duration.html">
    <span class="label">Next</span>
    <span class="title">as_duration</span>
  </a>
</div>
