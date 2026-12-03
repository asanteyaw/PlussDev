# Slot::corr_with

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
SlotValue Slot::corr_with(const Slot& other, pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson, std::int64_t min_count = 1)

SlotValue Slot::corr_with(const Slot& other, pluss::table::ShelfCorrMethod method, std::int64_t min_count, const Policy::Kinds& kinds)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**other**

Second frame, shelf, or scalar operand supplied for binary combination, comparison, alignment, or join-style work.

**method**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**min_count**

Minimum non-null observations required before a grouped or rolling summary is considered valid.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

## Returns

`SlotValue`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.corr_with();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.corr_with();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="corr.html">
    <span class="label">Previous</span>
    <span class="title">corr</span>
  </a>
  <a class="next-link" href="count.html">
    <span class="label">Next</span>
    <span class="title">count</span>
  </a>
</div>
