# Slot::between

[Back to Slot API Reference](../../slot_api_reference)

## Signatures

```cpp
Slot Slot::between(const Slot& lo, const Slot& hi, bool include_left, bool include_right)

Slot Slot::between(const Slot& lo, const Slot& hi, bool include_left, bool include_right, const Policy::Kinds& kinds)

Slot Slot::between(const Slot& lo, const Slot& hi, bool inclusive = true)

Slot Slot::between(const Slot& lo, const Slot& hi, bool inclusive, const Policy::Kinds& kinds)

Slot Slot::between(double lo, double hi, bool include_left, bool include_right)

Slot Slot::between(double lo, double hi, bool include_left, bool include_right, const Policy::Kinds& kinds)

Slot Slot::between(double lo, double hi, bool inclusive = false)

Slot Slot::between(double lo, double hi, bool inclusive, const Policy::Kinds& kinds)

Slot Slot::between(std::string_view lo, std::string_view hi, bool include_left, bool include_right)

Slot Slot::between(std::string_view lo, std::string_view hi, bool include_left, bool include_right, const Policy::Kinds& kinds)

Slot Slot::between(std::string_view lo, std::string_view hi, bool inclusive = true)

Slot Slot::between(std::string_view lo, std::string_view hi, bool inclusive, const Policy::Kinds& kinds)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**lo**

Lower/upper boundary used by this overload.

**hi**

Lower/upper boundary used by this overload.

**include_left**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**include_right**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

**kinds**

Parameter used by this overload. The examples below show the supported call shapes and how the argument changes behavior.

**inclusive**

Boolean switch that changes how this overload behaves. Read the method notes and examples to see the effect of `true` versus `false`.

## Returns

`Slot`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 3. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 4. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 5. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 6. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 7. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 8. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 9. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 10. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 11. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 12. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto slot = pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)});

auto out = slot.between();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="astype.html">
    <span class="label">Previous</span>
    <span class="title">astype</span>
  </a>
  <a class="next-link" href="bfill.html">
    <span class="label">Next</span>
    <span class="title">bfill</span>
  </a>
</div>
