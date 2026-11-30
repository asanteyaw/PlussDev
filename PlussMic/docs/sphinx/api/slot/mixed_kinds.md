<!-- pluss-hand-authored -->

# Mixed kinds

[Back to Slot API Reference](../../slot_api_reference)

A slot can hold numbers, text, times and durations side by side. Most
operations only make sense for one kind at a time, so by default a slot that
mixes kinds refuses them: `sum()`, `cumsum()`, `sort()` and the rest raise a
`pluss::Error` instead of guessing what a text cell should mean in a sum or
where it belongs in an ordering. When you know how the kinds should be treated,
pass a choice from `scribble::Policy` as the last argument of the same
method. Equality (`eq`, `ne`) is the exception: it needs no choice, because a
cell of another kind is simply not equal.

A slot that holds a single kind gives the same result with or without a
choice, so code that passes one keeps working when the data turns out to be
clean.

## Signatures

Every operation below has its usual signature plus one more overload that takes
the choice as its last argument, for example:

```cpp
SlotValue Slot::sum(const scribble::Policy::Kinds& kinds) const
Slot Slot::cumsum(bool skip_nulls, const scribble::Policy::Kinds& kinds) const
Slot Slot::sort(bool ascending, bool nulls_last, const scribble::Policy::Kinds& kinds) const
```

| Family | Methods taking a choice |
|---|---|
| Reductions | `sum` `prod` `count` `mean` `median` `var` `std` `se` `skew` `kurtosis` `percentiles` `min` `max` `csmin` `csmax` `mode` |
| Value transforms | `abs` `clip` `log` `exp` `round` `cumsum` `cumprod` `cummin` `cummax` `scan` `window` `weigh`, and `add` `sub` `mul` `div` `truediv` `floordiv` `mod` `pow` with their reflected forms, with a number or a slot |
| Measurements | `rank` `bucketize` `between` `compare` `lt` `le` `gt` `ge` `isfinite` `duplicated`, and `land` `lor` `lxor` with their reflected forms; `between`, `compare`, `lt`, `le`, `gt` and `ge` also with text and with slot bounds |
| Ordering and selection | `sort` `arrange` `top` `bottom` |
| Paired statistics | `corr` `corr_with` `covar` `matmul` |
| Others | `bounded` (value transform), `describe`, `group`, `mode` |
| Accessors | `nt` `tl` `ts`, then any of their methods (below) |

## The choice

A choice is a `scribble::Policy::Kinds` value with four fields:

| Field | Default | Meaning |
|---|---|---|
| `mixed` | `scribble::Policy::Mixed::Strict` | how the kinds are handled (below) |
| `kind` | `SlotKind::Series` | the kind `scribble::Policy::Mixed::Only` works on |
| `order` | empty | the kind order for `scribble::Policy::Mixed::ByKind`; kinds not named follow in the order Series, Timeline, Duration, Note |
| `others` | `scribble::Policy::Others::Natural` | what happens to the cells `scribble::Policy::Mixed::Only` leaves out (below) |

| `mixed` | Effect |
|---|---|
| `scribble::Policy::Mixed::Strict` | a mixed slot raises `pluss::Error`, exactly as without a choice |
| `scribble::Policy::Mixed::Only` | work on the cells of `kind` and the null cells |
| `scribble::Policy::Mixed::ByKind` | work within each kind separately; for `sort`, `arrange`, `rank`, `duplicated` and `mode` |

Ready-made choices cover the common cases: `scribble::Policy::series_only`,
`scribble::Policy::note_only`, `scribble::Policy::timeline_only` and
`scribble::Policy::duration_only` (work on the cells of one kind), and
`scribble::Policy::by_kind` (order or compare within each kind).

What happens to the cells `scribble::Policy::Mixed::Only` leaves out:

| Family | `Natural` (default) | `Keep` | `Null` | `Drop` |
|---|---|---|---|---|
| Reductions | do not contribute | same | same | same |
| Value transforms | stay unchanged, in place | stay unchanged, in place | become null | are removed |
| Measurements | become null | raises `pluss::Error` | become null | are removed |
| `sort`, `arrange` | follow the ordered cells, in their original order | same as `Natural` | become null and sort with the nulls | are removed |
| `top`, `bottom` | are never selected | raises `pluss::Error` | raises `pluss::Error` | same as `Natural` |

With a second slot (`add`, `gt`, `corr` and the like), only positions where both
cells hold the chosen kind (or null) take part. A chosen cell facing a cell of
another kind gives null.

## Accessors

`nt`, `tl` and `ts` take the choice too, and every method called through them
then works on the cells of the accessor's kind:

```cpp
SlotNoteAccessor Slot::nt(const scribble::Policy::Kinds& kinds) const
SlotTimelineAccessor Slot::tl(const scribble::Policy::Kinds& kinds) const
SlotTimeSeriesAccessor Slot::ts(const scribble::Policy::Kinds& kinds) const
```

The choice must name the accessor's kind (`note_only`, `timeline_only`,
`series_only`); any other kind raises `pluss::Error`. Methods that change the
cells (`nt().upper()`, `nt().strip()`, `tl().floor()`, `tl().tz()`,
`ts().diff()`, `ts().rolling()`) are value transforms. Methods that measure them
(`nt().length()`, `nt().starts()`, `nt().matches()`, `tl().year()`,
`tl().weekday_name()`, `tl().fmt()`) are measurements. Methods that expand a
cell into several fields (`nt().split()`, `nt().findall()`, `ts().lag_block()`)
give null in every field for the other cells. `ts().align_to()` and
`ts().sort()` return the chosen cells only. A `ts()` argument that lines up with
the values (`axis`, `groups`, `source_axis`) is taken at the same cells.

Null cells always stay with the chosen kind, so they follow the same rules as in
a slot of one kind: reductions skip them, `cumsum` keeps them null, and `sort`
puts them after the values. `csmin()` and `csmax()` report positions in the
original slot.

## Examples

Example 1. A slot of sensor readings with two status notes and one missing reading. Without a choice, `sum()` refuses the mix; with `series_only` it adds the three numbers.

```cpp
using namespace pluss::scribble;
namespace policy = pluss::scribble::Policy;

auto readings = Slot({
    pluss::make_series(4.0), pluss::make_note("sensor offline"), pluss::make_series(1.0),
    Slot::Value{}, pluss::make_series(9.0), pluss::make_note("recalibrated")});

try {
  auto total = readings.sum();
} catch (const pluss::Error& e) {
  std::string msg(e.message());
  std::cout << msg.substr(0, msg.find('\n')) << "\n";
}

std::cout << "sum   " << readings.sum(policy::series_only).to_dbl() << "\n";
std::cout << "mean  " << readings.mean(policy::series_only).to_dbl() << "\n";
std::cout << "count " << readings.count(true, policy::series_only).to_int() << "\n";
```

### Output

```text
Slot::sum: every non-null cell must be numeric Series (pass pluss::scribble::Policy::series_only to use only the number cells of a mixed Slot)
sum   14
mean  4.66667
count 3
```

The error names the choice to pass. With it, the sum and mean use 4, 1 and 9, and `count()` reports three number cells: the missing reading and the two notes do not count.

Example 2. A value transform and a measurement with the same choice.

```cpp
using namespace pluss::scribble;
namespace policy = pluss::scribble::Policy;

auto readings = Slot({
    pluss::make_series(4.0), pluss::make_note("sensor offline"), pluss::make_series(1.0),
    Slot::Value{}, pluss::make_series(9.0), pluss::make_note("recalibrated")});

std::cout << readings.cumsum(true, policy::series_only) << "\n";
std::cout << readings.rank(pluss::table::RankTieRule::Average, pluss::table::RankNullRule::Keep,
                           true, false, policy::series_only);
```

### Output

```text
0  4
1  sensor offline
2  5
3  NULL
4  14
5  recalibrated
ptype: Mixed (Series, Note)

0  2
1  NULL
2  1
3  NULL
4  3
5  NULL
ptype: Series
```

`cumsum` is a value transform: the running total moves across the number cells (4, 5, 14) while the notes stay where they were and the missing reading stays null. `rank` is a measurement: a note has no rank, so its position is null.

Example 3. Choosing what happens to the cells left out of a value transform.

```cpp
using namespace pluss::scribble;
namespace policy = pluss::scribble::Policy;

auto readings = Slot({
    pluss::make_series(4.0), pluss::make_note("sensor offline"), pluss::make_series(1.0),
    Slot::Value{}, pluss::make_series(9.0), pluss::make_note("recalibrated")});

auto blank = policy::Kinds{policy::Mixed::Only, SlotKind::Series, {}, policy::Others::Null};
auto drop = policy::Kinds{policy::Mixed::Only, SlotKind::Series, {}, policy::Others::Drop};

std::cout << readings.mul(10.0, blank) << "\n";
std::cout << readings.mul(10.0, drop);
```

### Output

```text
0  40
1  NULL
2  10
3  NULL
4  90
5  NULL
ptype: Series

0  40
1  10
2  NULL
3  90
ptype: Series
```

With `scribble::Policy::Others::Null` the notes become empty cells and the slot keeps its length. With `scribble::Policy::Others::Drop` they are removed, leaving only the four cells that were numbers or null.

Example 4. Sorting one kind, then sorting within each kind.

```cpp
using namespace pluss::scribble;
namespace policy = pluss::scribble::Policy;

auto stock = Slot({
    pluss::make_note("pears"), pluss::make_series(12.0), pluss::make_note("apples"),
    pluss::make_series(3.0), Slot::Value{}, pluss::make_series(7.0)});

std::cout << stock.sort(true, true, policy::series_only) << "\n";
std::cout << stock.sort(true, true, policy::by_kind) << "\n";
std::cout << stock.sort(true, true, policy::Kinds{policy::Mixed::ByKind, SlotKind::Series, {SlotKind::Note}});
```

### Output

```text
0  3
1  7
2  12
3  NULL
4  pears
5  apples
ptype: Mixed (Series, Note)

0  3
1  7
2  12
3  apples
4  pears
5  NULL
ptype: Mixed (Series, Note)

0  apples
1  pears
2  3
3  7
4  12
5  NULL
ptype: Mixed (Note, Series)
```

`series_only` orders the numbers, places the null after them and then lists the notes in the order they had. `by_kind` orders the numbers, then the notes alphabetically, with the null last. Naming `SlotKind::Note` in `order` puts the notes first.

Example 5. Equality needs no choice.

```cpp
using namespace pluss::scribble;
namespace policy = pluss::scribble::Policy;

auto readings = Slot({
    pluss::make_series(4.0), pluss::make_note("sensor offline"), pluss::make_series(1.0),
    Slot::Value{}, pluss::make_series(9.0), pluss::make_note("recalibrated")});

std::cout << readings.eq(9.0) << "\n";
std::cout << readings.ne("recalibrated");
```

### Output

```text
0  false
1  false
2  false
3  NULL
4  true
5  false
ptype: Series

0  true
1  true
2  true
3  NULL
4  true
5  false
ptype: Series
```

A note is never equal to 9, so `eq(9.0)` is false at the note positions, and a note is equal to text only when the text matches. The missing reading stays null.

Example 6. Adding another slot position by position.

```cpp
using namespace pluss::scribble;
namespace policy = pluss::scribble::Policy;

auto readings = Slot({
    pluss::make_series(4.0), pluss::make_note("sensor offline"), pluss::make_series(1.0),
    Slot::Value{}, pluss::make_series(9.0), pluss::make_note("recalibrated")});

auto offsets = Slot({
    pluss::make_series(0.5), pluss::make_series(0.5), pluss::make_note("n/a"),
    pluss::make_series(0.5), pluss::make_series(0.5), pluss::make_series(0.5)});

std::cout << readings.add(offsets, policy::series_only);
```

### Output

```text
0  4.5
1  sensor offline
2  NULL
3  NULL
4  9.5
5  recalibrated
ptype: Mixed (Series, Note)
```

Where both cells are numbers the offset is added (4.5, 9.5). A note on the left stays where it was. At position 2 the reading is a number but the offset is a note, so the sum has no meaning and the result is null.

Example 7. On a slot that holds only numbers, the choice changes nothing.

```cpp
using namespace pluss::scribble;
namespace policy = pluss::scribble::Policy;

auto clean = Slot({pluss::make_series(3.0), pluss::make_series(1.0), pluss::make_series(2.0)});

std::cout << clean.cumsum() << "\n";
std::cout << clean.cumsum(true, policy::series_only);
```

### Output

```text
0  3
1  4
2  6
ptype: Series

0  3
1  4
2  6
ptype: Series
```

Both lines are identical: a choice only matters when the kinds are mixed.

Example 8. Text operations on the text cells of a mixed slot.

```cpp
using namespace pluss::scribble;
namespace policy = pluss::scribble::Policy;

auto labels = Slot({
    pluss::make_note("north gate"), pluss::make_series(12.0), pluss::make_note("east wing"),
    Slot::Value{}, pluss::make_series(7.0)});

std::cout << labels.nt(policy::note_only).upper() << "\n";
std::cout << labels.nt(policy::note_only).length();
```

### Output

```text
0  NORTH GATE
1  12
2  EAST WING
3  NULL
4  7
ptype: Mixed (Note, Series)

0  10
1  NULL
2  9
3  NULL
4  NULL
ptype: Series
```

`upper()` changes the text and leaves the numbers and the empty cell where they were. `length()` measures text, so the number cells have no length and come back null.

Example 9. A time-series step over the number cells, skipping a note.

```cpp
using namespace pluss::scribble;
namespace policy = pluss::scribble::Policy;

auto meter = Slot({
    pluss::make_series(100.0), pluss::make_series(130.0), pluss::make_note("meter swapped"),
    pluss::make_series(175.0), pluss::make_series(190.0)});

std::cout << meter.ts(policy::series_only).diff();
```

### Output

```text
0  NULL
1  30
2  meter swapped
3  45
4  15
ptype: Mixed (Series, Note)
```

`diff()` runs across the readings as if the note were not there: 130 - 100 = 30, then 175 - 130 = 45 across the note, then 15. The note keeps its place, and the first reading has no predecessor, so it is null.

## Notes

- The default is strict: without a choice, a text cell is never read as a
  number and a mixed slot is never put in an invented order.
- A slot with no cells of the chosen kind still works: value transforms return
  it unchanged, and reductions follow the same rule as an empty numeric column
  (for example `sum()` raises `pluss::Error` because there is nothing to add).
- Operations that take a second slot need both slots to have the same length.
- `scribble::Policy::Mixed::ByKind` applies to `sort`, `arrange`, `rank`, `duplicated` and
  `mode` (each kind's modes, nulls left out); on any other method it raises
  `pluss::Error`.

## See Also

- [`Slot::sum`](sum.md), [`Slot::cumsum`](cumsum.md): the plain methods, for
  slots that hold one kind.
- [`Slot::nt`](nt.md), [`Slot::tl`](tl.md): text and time operations.

<div class="pluss-inline-prev-next">
  <a class="prev-link" href="min.html">
    <span class="label">Previous</span>
    <span class="title">min</span>
  </a>
  <a class="next-link" href="ndistinct.html">
    <span class="label">Next</span>
    <span class="title">ndistinct</span>
  </a>
</div>
