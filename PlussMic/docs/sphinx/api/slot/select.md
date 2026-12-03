# Slot::select

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```cpp
Slot Slot::select(pluss::RangeView<pluss::table::Shelf> conditions, pluss::RangeView<Slot> choices, const Slot& default_value)
```

## What It Does

Use this to reduce the current object to the rows or fields that matter for the next step.

## Parameters

**conditions**

Ordered collection used by a select-style overload. Each condition or choice is matched positionally with the others.

**choices**

Ordered collection used by a select-style overload. Each condition or choice is matched positionally with the others.

**default_value**

Fallback value written anywhere the input is missing or unmatched.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.select();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="se.html">
    <span class="label">Previous</span>
    <span class="title">se</span>
  </a>
  <a class="next-link" href="shape.html">
    <span class="label">Next</span>
    <span class="title">shape</span>
  </a>
</div>
