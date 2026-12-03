# Slot::shift

[Back to Slot API Reference](../../slot_api_reference)

## Signature

```cpp
Slot Slot::shift(std::int64_t periods = 1)
```

## What It Does

This is part of the time-aware surface and expects timeline or time-index semantics.

## Parameters

**periods**

Number of row or time steps to shift forward or backward. Positive values usually move data down or later; negative values move it up or earlier.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.shift();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="shape.html">
    <span class="label">Previous</span>
    <span class="title">shape</span>
  </a>
  <a class="next-link" href="shuffle.html">
    <span class="label">Next</span>
    <span class="title">shuffle</span>
  </a>
</div>
