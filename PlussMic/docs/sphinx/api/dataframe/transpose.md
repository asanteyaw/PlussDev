<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: 242181ddd853 -->

# DataFrame::transpose

[Back to DataFrame API Reference](../../dataframe_api_reference)

## Signature

```cpp
DataFrameView DataFrame::transpose(bool render = false) const
```

## What It Does

Flips rows and features: each original **case** becomes a new **feature** (named
after that case's original label), and each original **feature name** becomes a new
**case label**. Values keep their type, and a missing value stays missing.

Every feature holds one kind of value, so `transpose()` needs every feature to hold
the same kind: all numbers, all text, all timestamps or all durations. Numbers of
different dtypes are promoted to one dtype (an `int64` feature next to a `float64`
feature gives `float64` values). Features of different kinds cannot be transposed,
because a case would become a feature holding, say, a number and a text value
together; `transpose()` raises `pluss::Error` instead. Select the features of one
kind first, or use a `Registry`, which holds mixed kinds.

## Parameters

**render** (`bool`, default `false`)

Display toggle for the returned `DataFrameView`, identical in behavior to
[`head()`](head.md)'s `render` parameter.

## Returns

`DataFrameView`
    A new frame where the original feature names are the case labels and the
    original case labels are the feature names, with values of the original kind.

## Errors

`pluss::Error` when the features hold different kinds (for example, one numeric
feature and one text feature).

## Examples

Example 1. Transpose a small numeric frame.

```cpp
using namespace pluss::table;

auto orders_small = DataFrame({
    {"units",      Shelf(pluss::make_series({2, 5, 1}))},
    {"unit_price", Shelf(pluss::make_series({1200.0, 45.5, 0.0}), pluss::make_series(std::vector<bool>{true, true, false}))},
});

auto flipped = orders_small.transpose();
std::cout << flipped;
std::cout << flipped.dtypes();
```

### Output

```text
=============================
           | 0     1     2   
-----------------------------
units      | 2     5     1   
unit_price | 1200  45.5  NULL
-----------------------------
[2 cs x 3 feat]
features  dtype
--------  --------
0  Series<float64>
1  Series<float64>
2  Series<float64>
```

The original two features (`units`, `unit_price`) are now the case labels; the
original three cases (default labels `0`, `1`, `2`) are now the feature names.
`units` holds `int64` values and `unit_price` holds `float64` values, so every new
feature is `float64`. `unit_price`'s missing third value is still missing in
feature `2`.

Example 2. Features of different kinds raise.

```cpp
using namespace pluss::table;

auto people = DataFrame({
    {"age",     Shelf(pluss::make_series({41, 29, 35}))},
    {"job",     Shelf(pluss::make_note({"admin", "tech", "retired"}))},
    {"balance", Shelf(pluss::make_series({900.0, 0.0, 1200.0}), pluss::make_series(std::vector<bool>{true, false, true}))},
});

try {
    auto flipped = people.transpose();
} catch (const pluss::Error& e) {
    std::cout << e.message();
}
```

### Output

```text
DataFrame::transpose: feature 'job' holds Note values and 'age' holds Series; a transposed feature would mix kinds. Transpose features of one kind, or use a Registry for mixed kinds
```

Feature `0` would have to hold `41`, `"admin"` and `900` together. Selecting the
numeric features first gives a frame that transposes:

```cpp
std::cout << people.features({"age", "balance"}).transpose();
```

### Output

```text
==========================
        | 0     1     2   
--------------------------
age     | 41    29    35  
balance | 900   NULL  1200
--------------------------
[2 cs x 3 feat]
```

## Notes

- The new feature names come from the original case labels; if those labels would
  collide as feature names (for example, duplicate case labels), they are
  disambiguated automatically.
- `transpose()` composes with `render` exactly like `head()` and `tail()` do.

## See Also

- [`DataFrame::stack`](stack.md) / [`DataFrame::unstack`](unstack.md): reshape between
  wide and long form.
- [`DataFrame::to_string`](to_string.md): a plain-text rendering of the frame without
  swapping rows and features.
- [`DataFrame::head`](head.md): another `DataFrameView`-returning method sharing the
  same `render` toggle.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="transform.html">
    <span class="label">Previous</span>
    <span class="title">transform</span>
  </a>
  <a class="next-link" href="truediv.html">
    <span class="label">Next</span>
    <span class="title">truediv</span>
  </a>
</div>
