# Slot::rtruediv

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
Slot Slot::rtruediv(const Slot& other)

Slot Slot::rtruediv(const Slot& other, const Policy::Kinds& kinds)

Slot Slot::rtruediv(double other)

Slot Slot::rtruediv(double other, const Policy::Kinds& kinds)
```

## What It Does

This applies arithmetic across the compatible numeric payloads in the current object.

## Parameters

**other**

Second frame, shelf, or scalar operand supplied for binary combination, comparison, alignment, or join-style work.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.rtruediv();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.rtruediv();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 3. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.rtruediv();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 4. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.rtruediv();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="rsub.html">
    <span class="label">Previous</span>
    <span class="title">rsub</span>
  </a>
  <a class="next-link" href="rxor.html">
    <span class="label">Next</span>
    <span class="title">rxor</span>
  </a>
</div>
