# Catalog parity with DataFrame: plan

Status: PLAN (2026-11-30). Follows `ARCHITECTURE_BLUEPRINT.md` (delegation,
domains, policy vocabulary) and `PARITY_AUDIT.md` (level 2). Registry follows
Catalog once Catalog's ragged behaviour is settled.

## Rules every method follows

- **Execution.** A rectangular, type-compatible Catalog may hand the whole
  operation to DataFrame when DataFrame does it as one row-coherent step (sort
  by keys, filter rows, drop duplicate rows, pivot, transpose, joins). A
  per-key operation runs each Stream through Stream to Shelf (that is what
  DataFrame does per column anyway, so no round trip is needed). A ragged
  Catalog coordinates Stream batches through the shared plans
  (`pluss::mic::Policy::Ragged`, `RaggedLayout`, `ObservationDomain`,
  `AlignmentMap`); no per-cell 2D loops.
- **Five contracts declared per method** (blueprint): domain and row identity;
  value/null/absent/nonfinite participation; kind and result dtype; output
  shape; errors (`pluss::Error` only).
- **Absent is not null.** An entry a key does not have is absent; an existing
  invalid entry is null; NaN and infinity are values.
- **Return ranks.** A per-key reduction (`Axis::Entry`, the default) returns a
  Stream with key identities; a cross-key reduction (`Axis::Key`) returns a
  Stream over entries, following the agreed reduction baseline.
- **Results stay in their stack (maintainer rule, 2026-11-30).** Catalog never
  returns a DataFrame (or a Shelf). Interop with DataFrame happens inside a
  method; the result is always a kindle type. Reductions lower the rank by one
  (2D to Stream, 1D to StreamValue); expansions raise it (1D to Catalog, 2D to
  Archive); 2D-to-2D methods return Catalog. The same holds for Registry
  (Slot, SlotValue, Registry, Axel).
- **Conversions must be cheap.** Because many Catalog methods will delegate to
  DataFrame internally, `tabelize`, `kindelize` and `scribbelize` (and the
  internal equivalents) must avoid copies on the identity and rectangular
  paths: share typed payloads and validity, allocate only for gathers or
  padding the policy actually asks for. Each conversion gets a benchmark
  (rectangular identity, label-aligned, ragged-padded) before methods rely on
  it.
- **No silent text-to-number conversion.** Numeric methods skip non-numeric
  keys (pass them through) exactly as the existing Catalog unary methods do.

## Families (the 99 DataFrame names Catalog lacks)

| # | Family | Methods | Needs a decision? |
|---|---|---|---|
| F1 | Metadata and accessors | `dtypes ptypes features feataxis labels ncases nfeatures height width title title_ info_string shownull matrix kindelize count(axis)` | no (map to keys/entries vocabulary) |
| F2 | Per-key elementwise | `floordiv rfloordiv truediv rtruediv mod rmod ge le compare(scalar) length replace interp shift rank scan fillnull_ encode` | no (each key independently, domain preserved) |
| F3 | Per-key and cross-key reductions | `all any count median prod se skew kurtosis csmin csmax percentiles mode describe corr covar corr_with` | partly: shape of `mode`, `percentiles`, `describe` (D3) |
| F4 | Catalog with Catalog | `add sub mul div ... land lor lxor rand ror rxor compare eq ... matmul update equals conform` | yes: alignment default (D1) |
| F5 | Row-coherent selection and order | `arrange top bottom drop_duplicates duplicated repeated mask put put_ place reshuffle view zoom case_study observe split match copy` | yes: what a row is in a ragged Catalog (D2) |
| F6 | Structure and reshape | `assign insert extend lengthen reorder unify align stack unstack pivot pivot_table transpose factor contingency tally aggregate flow fold unsqueeze` | partly: ragged transpose and pivot (D4) |
| F7 | SQL | `sql prep_sql` | yes (D5) |

## Decisions (D1, D2, D4 agreed 2026-11-30 as proposed; D3, D5 agreed with the return rule)

- **D1. Catalog-with-Catalog alignment default.** Proposal: match keys by
  name; entries by position from the head (labels when both sides are fully
  labeled); output domain is the union (outer) of the two keys' entries; a
  position present on one side only stays **absent** in the result (the
  blueprint's native-ragged rule), not null. A key on one side only is kept
  unchanged. Options override domain (inner/left/right/strict), matching
  (position/label), anchor (head/tail) and whether absence materializes as
  null. Note: `RaggedPolicy::defaults(Elementwise)` today turns absence into
  null; the proposal changes that default for Catalog-with-Catalog only.
- **D2. A row in a ragged Catalog.** Proposal: a row is an entry position
  across all keys (head alignment, labels when every key is labeled). Row
  operations permute or select that position in every key at once; a key that
  has no entry at a selected position stays absent there. A permutation
  (`arrange`) can therefore move absence into the middle of a key, which needs
  sparse domains (`ObservationDomain::sparse`); the result keeps them instead
  of padding with nulls. A rectangular Catalog delegates to DataFrame.
- **D3. Shapes of ragged results.** `mode` per key returns a Catalog (each key
  keeps its own number of modes); `percentiles` returns a Catalog with one entry
  per point; `describe` returns a Catalog with one entry per statistic. `corr`
  and `covar` use pairwise-complete positions per key pair and return a
  Catalog (one key per input key, one entry per input key; square by nature).
  Agreed 2026-11-30, with the return rule above.
- **D4. Ragged transpose and pivot.** Proposal: `transpose` turns entries into
  keys and keys into entries; mixed kinds across keys at one entry raise
  `pluss::Error` (a kindle Stream is one kind) and point to Registry. `pivot`
  rejects duplicate (row, column) pairs unless an aggregation is given.
- **D5. SQL.** Proposal: run SQL through the rectangular view (`tabelize` with
  an explicit policy, default Strict so a ragged Catalog raises with the
  reason) and return a Catalog (converted back internally); a native ragged SQL
  engine is out of scope. Agreed 2026-11-30.

## Order of work

F0 first: measure and speed up the conversions (`Catalog::tabelize`,
`DataFrame::kindelize`, and the internal Catalog/DataFrame handle paths) so
the delegations below cost little. Then F1, F2, F3 (no blocking decisions) first; then F4 once D1 is settled; F5 once
D2 is settled (it brings sparse domains into Catalog methods); F6; F7. Each
family lands with tests, a parity-audit update and docs to the Shelf/DataFrame
standard. Registry follows the same order once Catalog's family is done.

## Progress

**F0 conversions (2026-11-30).** 100,000 rows x 11 columns (10 Float64, 1 text),
best of seven, local build:

| Conversion | Before | Now |
|---|---|---|
| `DataFrame::kindelize` | 0.017 ms | 0.017 ms |
| `Catalog::tabelize`, rectangular | 115 ms | 0.056 ms |
| `Catalog::tabelize`, half the keys 1,000 entries shorter (outer, padded) | 130 ms | 3.1 ms |
| `DataFrame::scribbelize` | 3.1 ms | 0.025 ms |
| `Catalog::scribbelize` | 3.1 ms | 0.008 ms |
| `Registry::tabelize` / `kindelize` | 0.10 / 0.008 ms | unchanged |

Changes: label alignment recognises streams that share the anchor's labels
(same payload or one vectorized equality) as the identity, and streams whose
labels are a contiguous run of one base stream (head or tail slices) as range
maps, without hashing them (the outer union order is checked on intervals);
integer labels are hashed as integers instead of text; a positional run is
padded by appending null blocks instead of row-by-row gathering; a Slot built
from a labelled Shelf keeps the label-free Shelf as its view instead of packing
every cell. `test_tabelize_fast_paths` checks the fast paths against
label-by-label alignment (including an anchor whose union order differs from
the longest stream). The padded case is dominated by writing the padded
columns, which a rectangular result needs.

**F1 metadata (done).** `ptypes`, `dtypes` (Stream of strings labelled by
key), `title`/`title_`, `info_string`, `kindelize` (identity), and `height`
(longest key, as `shape()`), `width` (number of keys), `length` (entries the
keys hold, no padding). `count_kinds()` now returns a Catalog. Vocabulary
already mapped by nature: features/keys, nfeatures/nkeys, ncases/nentries,
feataxis/keyaxis. Not mirrored: `matrix` (a rectangle by definition; use
`tabelize`), the case-label accessor `labels` (each key carries its own
labels), and DataFrame's private `shift(features, periods)`.

**F2 per-key elementwise (done).** `truediv rtruediv floordiv rfloordiv mod
rmod`, `ge le` (number and text), `compare(double)`, `replace` (number and
null forms, optional key list), `interp(keys, limit)`, `shift`, `rank`,
`scan`, `fillnull_`. Stream gained Shelf's value `replace` family (15 forms)
along the way. `test_catalog_elementwise_parity` checks every method against
DataFrame on a rectangular catalog (`tabelize().equals(...)`) and per-key
lengths on a ragged one.

**F3 reductions (done).** `count median prod any all csmin csmax skew kurtosis
se` with `Axis::Entry`/`Axis::Key` and `skipnull`; `percentiles describe corr
covar` (Catalog), `mode` (ragged Catalog), `corr_with` (Stream). They run the
DataFrame operation on the tabelized catalog (outer padding is skipped, so a
ragged key or position reduces only existing entries; `skipnull = false`
applies to existing nulls, never to absence). `test_catalog_reduction_parity`
checks values, nulls and labels against DataFrame, and the ragged rules. The
retired private `Catalog::count()` (an alias of `nentries`) was removed to make
room for `count(Axis)`.

**Fill values (2026-11-30).** Every fill method of every stack takes
`mic::FillValue`: any C++ number, text, or one Series, Note, Timeline or
Duration value (`fillinf(0)`, `fillinf(pluss::make_series(0.2))`,
`fillabsent("n/a")`). `fillnull`/`fillnull_` keep their typed overloads and
gain a FillValue one. Naming made consistent with the fill/predicate family:
`fill_absent` is `fillabsent`, `is_absent` is `isabsent`, the `fill_null`
alias is gone, and the domain-wide `is_null`/`is_valid` are folded into
`isnull(policy)`/`notnull(policy)` (with `isabsent`, the three partition the
outer entry domain).

**F4 Catalog with Catalog (done, D1).** `add sub mul div truediv floordiv mod
pow eq ne lt le gt ge compare` (each with an optional `RaggedPolicy`),
`land rand lor ror lxor rxor`, `matmul`, `update`, `equals`, `conform`.
Keys match by name (one-sided keys kept); entries by label when both are
labelled, else head position; by default a result key holds only the entries
both sides have (absence preserved); `absent = Null/Fill` materializes,
`domain = Shortest/Exact` narrows/requires, `alignment = Tail` lines up ends.
A pair whose labels are one a head or tail run of the other is sliced without
hashing. `test_catalog_binary` checks every method against DataFrame on
rectangles and the D1 rules on ragged and labelled catalogs.

**Table speed (2026-11-30).** The table stack is again the fastest:
- DataFrame arithmetic/comparison packed same-dtype columns into a matrix,
  operated, and gathered each column back; per column is faster at every CPU
  shape, and PlussMic is CPU-only, so the matrix path was removed (with its
  dead helpers). Column extraction from a matrix is a strided slice.
- `dataframe_columns_` returns the stored column handles instead of
  re-attaching labels and names per column.
- `Series::add/sub` skip the identity `alpha = 1` multiply when neither
  operand is tracked by reverse mode (the tape stays exactly as before when
  tracked; the PlussQit complex64 reverse-mode linalg case passes).
- `Shelf::slice` copies a numeric block instead of gathering by index.
- Results (100,000 rows x 10 Float64): `DataFrame.add` 12.0 -> 0.35 ms;
  1,000 x 1,000: 109 -> 1.7 ms; `Catalog.add` rectangular 4.8 -> 0.94 ms,
  ragged 37 -> 0.95 ms.

**F5 row-coherent (done, D2).** `arrange`, `top`, `bottom`, `drop_duplicates`
(all keys or named keys), `duplicated`/`repeated` (Stream over rows), `mask`,
`put`, `put_`, `shuffle`, `reshuffle` (Entry: rows, Key: key order), `view`,
`zoom`, `observe`, `split` (Entry or Key), `shownull` (Entry or Key), `copy`.
One row engine: a rectangular catalog delegates to DataFrame and keeps its
label state; a ragged catalog runs the DataFrame operation on the outer-padded
frame and keeps, per key, only its real entries, labelled by row (the row label,
or the padded position when unlabelled), so keys line up again by label.
Duplicate detection adds per-key absence markers so an absent entry never equals
a null one; `shownull` and `put` never treat or fill absence as data.
`test_catalog_rows` checks every method against DataFrame on a rectangle and
the ragged rules. Existing positional `head/tail/slice/take/eloc` already keep
rows coherent; `sort` and `sample` still require equal lengths (to revisit).
Not mirrored: `case_study` (Catalog has `eloc`), `match` (returns the table
FrameMatch type; Catalog has `match_keys`), `place` (moves to F6).

### labels() — entry labels (2026-11-30)

Every 2D type has a `labels()` accessor: DataFrame's case labels, Catalog's
entry labels, Registry's state labels (Registry phase). Catalog's accessor
runs DataFrame's on the row frame (D2), so each method has DataFrame's
meaning; edits that keep rows in place relabel each key's own entries,
edits that move rows (`sort`, `drop`, `align`) move each key's own entries,
and a shorter key stays short. Queries return a Stream. Tested in
`test_catalog_labels` (rectangular parity with DataFrame, ragged rules).

Differences from DataFrame, by nature:

- Catalog entry labels have no named levels (a key's label is one Shelf),
  and `keys()` already lists the key names. So the level methods are not on
  Catalog: `names`, `depth`, `part`, `rename`, `order`, `swap`, `drop(names)`,
  `levels`, and the level-name overloads of `duplicated`/`repeated`.
  `set(keys)` builds one composite label joined by the separator. `codes()`
  returns a Stream.
- `has()` means every key carries entry labels. A Catalog has no default
  integer index (an unlabelled key has no labels), so DataFrame's
  "structured, not a raw axis" question has no Catalog analogue.

## Beyond F7: accessors and the older methods (audit 2026-11-30)

The 99-name list compared top-level methods only. A comparison of the
accessors finds these gaps (DataFrame names Catalog's accessor lacks):

| # | Area | DataFrame has | Catalog has |
|---|---|---|---|
| F8 | Grouping | `group()` gives a grouped frame: `agg count filter max mean median min mode mode_ties ndistinct sum transform var yield` | `group().by(key)` returns a map of Catalogs |
| F9 | Sort builder | `sort()` builder: `by asc desc then nulls_first nulls_last head tail within order yield` | `sort(keys, ascending)` only |
| F10 | Time series | `ts()`: also `rolling_block lag_block ewm expanding window resample asfreq fill_gaps insert_gaps align_to calendar timed weigh zscore_rolling bounded grouped sort` and the comparisons/arithmetic | the first 6 `ts()` methods |
| F11 | Case study, small gaps | `case_study()` (`at labels pick requires slice span take where`), `nt().extract`, `tl().span`, `view().show` | none of these |
| F12 | Older methods | `filter`, `query`, `sort`, `group`, `match`, `encode`, `reshuffle` and the rest that predate this plan | not yet checked against the return rule, the delegation rule (rectangular: DataFrame; ragged: per stream or row engine) or the policies (RaggedPolicy, TabelizePolicy, FillValue) |

F8 to F11 follow the same rules as F1 to F7; F12 is an audit with fixes.

### F6 — structure and reshape (2026-11-30)

Done in `ops/catalog/CatalogReshape.inc`, tested in `test_catalog_reshape`
(rectangular parity with DataFrame; ragged rules):
`assign` (stream, expression, list), `insert`, `place` (new or existing
key), `reorder`, `align`, `extend`, `unify`, `stack`, `lengthen`,
`transpose`, `pivot`, `pivot_table`, `contingency`, `tally`, `aggregate`,
`factor` (a Catalog of `codes` and `levels`), `flow`, `fold`, `unsqueeze`
(an Archive).

- Key edits run DataFrame's rules on a one-row frame of key positions, so
  `insert`/`place`/`reorder` order keys exactly as DataFrame orders features.
- Ragged rules: a moved cell keeps its absence (`stack`, `lengthen`,
  `transpose`); a pivot cell no observed row fed is absent, not null; a row
  missing a key it needs takes no part (`pivot`, `contingency`, `unify`
  join keys); `extend` leaves a key absent in the rows of the side that lacks
  it; `tally` counts a row missing a key as its own combination.
- `transpose` and `tally` are native: DataFrame's versions turn every value
  into text and write a null as the string "NULL" (see below).
- Shared repeated labels now tabelize as DataFrame rows do (identity plan);
  repeated labels matched across keys still raise.

Not on Catalog: `unstack` (it splits a named case-label level; entry labels
have no levels). Not yet mirrored: the options-struct overloads
(`pivot_table(PivotTableOptions)`, `contingency(..., ContingencyOptions)`,
`assign(DeriveSpec)`, `reorder(ReorderSpec)`).

DataFrame findings, not changed (DataFrame behaviour, needs a decision):
`DataFrame::transpose` and `DataFrame::tally` return every value as text and
a null as the text "NULL", so a real null and the string "NULL" are counted
together by `tally`.
