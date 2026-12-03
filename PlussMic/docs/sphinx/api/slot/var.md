# Slot::var

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
SlotValue Slot::var(bool unbiased = true)

SlotValue Slot::var(bool unbiased, const Policy::Kinds& kinds)

SlotValue Slot::var(const pluss::table::StatisticOptions& options)

SlotValue Slot::var(const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds)
```

## What It Does

Use this when you want a summary view instead of carrying the full input forward unchanged.

## Parameters

**unbiased**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**options**

Typed loader, renderer, SQL, plotting, or policy options for this overload.

## Returns

`SlotValue`
    Value produced by this call.

## Examples

Example 1. Compute `var` and inspect the resulting summary value or summary object.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.var();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Compute `var` and inspect the resulting summary value or summary object.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.var();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 3. Pass an explicit options object to control the operation.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.var();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 4. Pass an explicit options object to control the operation.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.var();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="value.html">
    <span class="label">Previous</span>
    <span class="title">value</span>
  </a>
  <a class="next-link" href="view.html">
    <span class="label">Next</span>
    <span class="title">view</span>
  </a>
</div>
