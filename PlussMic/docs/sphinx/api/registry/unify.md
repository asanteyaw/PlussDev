# Registry::unify

[Back to Registry API Reference](../../registry_api_reference)

## Signatures

```cpp
Registry Registry::unify(pluss::RangeView<std::string_view> left_on, const Registry& right, pluss::RangeView<std::string_view> right_on = {}, std::string_view how = "common", std::string right_suffix = "_right", std::string_view validate = "many_to_many")

Registry Registry::unify(std::string_view left_on, const Registry& right, std::string_view right_on = "", std::string_view how = "common", std::string right_suffix = "_right", std::string_view validate = "many_to_many")
```

## What It Does

Use this when you need to merge compatible objects or extend the current one with another input.

## Parameters

**left_on**

Key feature name(s) on the left frame used to match rows during `unify(...)`.

**right**

When `true`, intervals are right-closed. When `false`, they are left-closed and right-open.

**right_on**

Key feature name(s) on the right frame used to match rows during `unify(...)`. Leave empty to reuse the same names as `left_on`.

**how**

Join mode for `DataFrame::unify(...)`.

Supported values:
- `common`: Keep only rows whose key values match on both sides.
- `keep_left`: Preserve left keys and attach right-hand matches where they exist.
- `keep_right`: Preserve right keys and attach left-hand matches where they exist.
- `unite`: Keep the stable union of keys from both frames.
- `cross`: Create the cartesian product; key feature arguments must be empty.
- `left_only`: Keep left rows whose keys do not occur on the right.
- `right_only`: Keep right rows whose keys do not occur on the left.

**right_suffix**

Suffix added to right-hand feature names only when a non-key right feature would otherwise collide with an existing left feature name.

**validate**

Optional key-cardinality check for `DataFrame::unify(...)`.

Supported values:
- `many_to_many`: Allow duplicate key values on both sides. This is the default.
- `one_to_one`: Require each key to appear at most once on both sides.
- `one_to_many`: Require unique keys on the left and allow duplicates on the right.
- `many_to_one`: Allow duplicates on the left and require unique keys on the right.

## Returns

`Registry`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
auto rg = pluss::scribble::Registry({
    {"ids", pluss::scribble::Slot({pluss::make_series(1), pluss::make_series(2), pluss::make_series(3)})},
    {"city", pluss::scribble::Slot({pluss::make_note("Accra"), pluss::make_note("Tema"), pluss::make_note("Kumasi")})},
});

auto out = rg.unify();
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

auto out = rg.unify();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="truediv.html">
    <span class="label">Previous</span>
    <span class="title">truediv</span>
  </a>
  <a class="next-link" href="unique.html">
    <span class="label">Next</span>
    <span class="title">unique</span>
  </a>
</div>
