# Catalog::unify

[Back to Catalog API Reference](../../catalog_api_reference)

## Signatures

```cpp
Catalog Catalog::unify(pluss::RangeView<std::string_view> left_on, const Catalog& right, pluss::RangeView<std::string_view> right_on = {}, std::string_view how = "common", std::string right_suffix = "_right", std::string_view validate = "many_to_many")

Catalog Catalog::unify(std::string_view left_on, const Catalog& right, std::string_view right_on = "", std::string_view how = "common", std::string right_suffix = "_right", std::string_view validate = "many_to_many")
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

`Catalog`
    Value produced by this call.

## Examples

Example 1. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.unify();
```

### Output

```text
The call completes and returns the contract described under Output.
```
Example 2. Use the overload whose parameter combination matches the data you already have and the amount of control you want over the result.

```cpp
using namespace pluss::kindle::literals;
auto ct = pluss::kindle::Catalog({
    "id"_k = pluss::kindle::Stream(pluss::make_series({1, 2, 3})),
    "city"_k = pluss::kindle::Stream(pluss::make_note({"Accra", "Tema", "Kumasi"})),
});

auto out = ct.unify();
```

### Output

```text
The call completes and returns the contract described under Output.
```


<div class="pluss-inline-prev-next">
  <a class="prev-link" href="ts.html">
    <span class="label">Previous</span>
    <span class="title">ts</span>
  </a>
  <a class="next-link" href="unique.html">
    <span class="label">Next</span>
    <span class="title">unique</span>
  </a>
</div>
