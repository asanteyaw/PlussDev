# Slot::info

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
void Slot::info()

void Slot::info(std::ostream& os)
```

## What It Does

This renders a human-readable view for inspection instead of creating a new analytic object.

## Parameters

**os**

Destination output stream used instead of the default display or print target.

## Returns

`void`
    Performs the side effect and returns no value.

## Examples

Example 1. Call the simplest overload.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.info();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Write the output to a caller-provided stream.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.info();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="head.html">
    <span class="label">Previous</span>
    <span class="title">head</span>
  </a>
  <a class="next-link" href="info_string.html">
    <span class="label">Next</span>
    <span class="title">info_string</span>
  </a>
</div>
