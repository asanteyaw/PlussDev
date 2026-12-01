<!-- pluss-hand-authored -->
<!-- pluss-signature-hash: e742ad1ddcf5 -->

# DataFrame::tally

[Back to DataFrame API Reference](../../dataframe_api_reference)

## Signatures

```cpp
DataFrameView DataFrame::tally(std::int64_t top_n = 0, bool dropnull = true, bool render = false) const
DataFrameView DataFrame::tally(pluss::RangeView<std::string_view> features, std::int64_t top_n = 0, bool dropnull = true, bool render = false) const
DataFrameView DataFrame::tally(std::string_view feature, std::int64_t top_n = 0, bool dropnull = true, bool render = false) const
```

## What It Does

Counts how many rows share each distinct combination of values across `features`,
returning a compact frame with one row per distinct combination plus a `"count"`
column, sorted by count descending. Ties are ordered by the key values themselves,
ascending: numbers as numbers, text alphabetically, with a missing value first.
This is the `DataFrame`-returning sibling of [`freq()`](freq.md): `freq()`
returns a `Shelf` with structured labels, while `tally()` keeps each
key feature as its own separate output column, which reads more naturally when
there's more than one key feature to inspect.

Key columns keep their source feature's type: a numeric key stays numeric and a
text key stays text.

## Parameters

**features** (`pluss::RangeView<std::string_view>`, required on that overload)

Which features form the key whose distinct combinations are counted. The
single-feature overload (`tally(feature, ...)`) is shorthand for a one-element list.
The no-`features` overload counts over **every** feature on the frame.

**top_n** (`std::int64_t`, default `0`)

Keep only the `top_n` highest-count rows after sorting. `0` (the default) keeps
every row.

**dropnull** (`bool`, default `true`)

When `true`, a row with a missing value in any key feature is excluded before
counting. When `false`, a missing value is counted as a value of its own and stays
missing in the result.

**render** (`bool`, default `false`)

Display toggle for the returned `DataFrameView`, identical to [`head()`](head.md)'s
`render` parameter.

## Returns

`DataFrameView`
    One row per distinct key combination, one column per key feature (with the
    feature's own type) plus `"count"`, sorted by count descending, ties by key
    ascending.

## Examples

Example 1. Tally over two named features.

```cpp
using namespace pluss::table;

auto orders = DataFrame({
    {"city",    Shelf(pluss::make_note({"Accra", "Accra", "Tema", "Tema", "Accra"}))},
    {"product", Shelf(pluss::make_note({"A", "B", "A", "B", "A"}))},
    {"sales",   Shelf(pluss::make_series({100.0, 120.0, 90.0, 150.0, 95.0}))},
});
std::cout << orders;
```

### Output (before)

```text
============================
     | city   product  sales
----------------------------
0    | Accra  A        100  
1    | Accra  B        120  
2    | Tema   A        90   
3    | Tema   B        150  
4    | Accra  A        95   
----------------------------
[5 cs x 3 feat]
```

```cpp
auto by_pair = orders.tally(std::vector<std::string>{"city", "product"});
std::cout << by_pair;
```

### Output (after)

```text
============================
     | city   product  count
----------------------------
0    | Accra  A        2    
1    | Accra  B        1    
2    | Tema   A        1    
3    | Tema   B        1    
----------------------------
[4 cs x 3 feat]
```

`(Accra, A)` occurs twice (cases `0` and `4`), so it sorts first with `count = 2`.
The three remaining combinations each occur once, tied at `count = 1`, so they're
ordered by `(city, product)`: `Accra|B`, then `Tema|A`, then `Tema|B`.
`sales` is untouched by this call; it isn't one of the tallied key features.

Example 2. Tally a single feature.

```cpp
auto by_city = orders.tally("city");
std::cout << by_city;
```

### Output

```text
===================
     | city   count
-------------------
0    | Accra  3    
1    | Tema   2    
-------------------
[2 cs x 2 feat]
```

Example 3. Tally over every feature, including a numeric one.

```cpp
auto by_row = orders.tally();
std::cout << by_row;
std::cout << by_row.dtypes();
```

### Output

```text
===================================
     | city   product  sales  count
-----------------------------------
0    | Accra  A        95     1    
1    | Accra  A        100    1    
2    | Accra  B        120    1    
3    | Tema   A        90     1    
4    | Tema   B        150    1    
-----------------------------------
[5 cs x 4 feat]
features  dtype
--------  --------
city  Note<utf8>
product  Note<utf8>
sales  Series<float64>
count  Series<int64>
```

Every combination of `(city, product, sales)` is unique here, so every row's count
is `1` and the order comes from the keys. Within `Accra`/`A`, `95` comes before
`100` because `sales` is compared as a number, and it is still a `float64`
feature in the result.

Example 4. Count missing values with `dropnull = false`.

```cpp
auto visits = DataFrame({
    {"city", Shelf(pluss::make_note({"Accra", "", "Accra", "Tema", ""}),
                   pluss::make_series(std::vector<bool>{true, false, true, true, false}))},
});
std::cout << visits.tally("city", 0, false);
std::cout << visits.tally("city");
```

### Output

```text
===================
     | city   count
-------------------
0    | NULL   2    
1    | Accra  2    
2    | Tema   1    
-------------------
[3 cs x 2 feat]
===================
     | city   count
-------------------
0    | Accra  2    
1    | Tema   1    
-------------------
[2 cs x 2 feat]
```

With `dropnull = false`, the two missing cities are counted together as one value;
it ties with `Accra` at `2` and comes first, because a missing value sorts before
any value. The cell is missing in the result, not text. With the default
`dropnull = true`, those two rows are left out.

## Notes

- `top_n` truncation happens **after** sorting by count descending, so it always
  keeps the highest-count rows, never an arbitrary prefix.
- A missing value and a text value that reads `"NULL"` are different values and
  are counted separately.

## See Also

- [`DataFrame::freq`](freq.md): the `Shelf`-returning sibling, keeping the grouped
  keys in structured labels instead of separate columns.
- [`DataFrame::duplicated`](duplicated.md), [`DataFrame::repeated`](repeated.md):
  flag individual rows by the same composite-key convention, rather than counting
  combinations.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="take.html">
    <span class="label">Previous</span>
    <span class="title">take</span>
  </a>
  <a class="next-link" href="title.html">
    <span class="label">Next</span>
    <span class="title">title</span>
  </a>
</div>
