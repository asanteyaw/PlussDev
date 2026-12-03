# Registry::contains_any

[Back to Registry API Reference](../../registry_api_reference)

## Signatures

```cpp
bool Registry::contains_any(std::initializer_list<std::string_view> keys)

bool Registry::contains_any(std::span<const std::string_view> keys)

template <pluss::detail::StringViewNameRange NameRange> bool Registry::contains_any(const NameRange& keys)
```

## What It Does

Uses the public contract shown above to inspect, transform, summarize, or combine the current object without changing the rest of its alignment model unexpectedly.

## Parameters

**keys**

Collection of slot or stream names to keep, drop, or rewrite together.

## Returns

`bool`
    Boolean status or membership result.

`template <pluss::detail::StringViewNameRange NameRange> bool`
    Value produced by this call.

## Examples

Example 1. Pass several feature names inline.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.contains_any();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.contains_any();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 3. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.contains_any();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="contains_all.html">
    <span class="label">Previous</span>
    <span class="title">contains_all</span>
  </a>
  <a class="next-link" href="contingency.html">
    <span class="label">Next</span>
    <span class="title">contingency</span>
  </a>
</div>
