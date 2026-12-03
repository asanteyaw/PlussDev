# Registry parity with Catalog and DataFrame: plan

Status: PLAN (2026-12-01). Registry is the 2D scribble type: **fields** are
columns, **states** are rows, each field a Slot (mixed cell kinds, explicit
nulls), fields may differ in length. Follows `ARCHITECTURE_BLUEPRINT.md`
(storage and delegation, domains, policy vocabulary, acceptance gates),
`POLICY_AUDIT.md` (operation-family checks, decision register) and
`PARITY_AUDIT.md` (level 2), and reuses everything `CATALOG_PARITY_PLAN.md`
settled. Registry invents no second ragged model.

## The checklist every pass is checked against

Each pass (R0 to R12) ends with a row in the *Pass ledger* below that answers
every item. A "no" blocks the pass.

| # | Source | Check |
|---|---|---|
| C1 | Blueprint, storage and delegation | Registry does its **mixed-kind and structural bookkeeping first**, then delegates: compatible work to **Catalog** (and through it DataFrame/Stream/Shelf), work Catalog cannot represent to **batches of Slot operations** (Slot's own Kinds policy, its grouped Shelf batch/scatter). No per-cell 2D loop, no copy of Catalog or Slot kernels. |
| C2 | Blueprint, delegation | No public `kindelize()`/`tabelize()` round trip just to reuse a kernel: the internal Catalog view shares typed payloads (Slot's Shelf view); the way back shares them too. Each new conversion path is measured (identity, ragged, mixed). |
| C3 | Blueprint, return contract | Results stay scribble: 2D→2D is Registry, an axis reduction is a **Slot** (`Axis::State` default, consumes states, Slot over fields; `Axis::Field` consumes fields, Slot over states), a 1D scalar is SlotValue, an expansion of a Slot is a Registry, of a Registry an Axel. Only `tabelize` returns a DataFrame and only `kindelize` a Catalog. |
| C4 | Blueprint, four questions | Value, null and absent stay distinct: a state a field does not reach is **absent**, an existing null cell is **null**, NaN and infinity are values. Absence never materializes without an opt-in. |
| C5 | Blueprint, five contracts | Each method declares (in its pass notes) domain and row identity, value/null/absent/nonfinite participation, kind and result kind, output shape, errors (`pluss::Error` only). |
| C6 | Blueprint, domains | Row identity is Catalog's D2: a row is a state position from the head, or a state label when every field has labels. Row ops move whole rows; a field without the state stays absent there (sparse domains, no null padding). |
| C7 | Blueprint, policy vocabulary | One policy system, the Catalog one: `mic::Policy::Ragged` resolved as *passed > carried (`rg.ragged(p)`) > the method kind's defaults*, and **no default pads**. `tabelize()` is the user's explicit opt-in (pads nulls; takes fill values). Fill values are `mic::FillValue`, Registry-wide or per field. |
| C8 | Parity audit, Slot drift | Kind questions use the scribble-only `scribble::Policy::Kinds` (Strict default: a mixed field raises where kinds matter; Only; ByKind; Others). Registry carries one like the ragged policy (`rg.kinds(k)`), same resolution order. Never a silent text-to-number conversion. Equality needs no kinds policy (another kind is not equal). |
| C9 | Policy audit, family checks | The operation family's own row in `POLICY_AUDIT.md` is answered (Kleene logic, scan null rule, window basis, group/join key nulls, heterogeneous transpose, duplicate labels rejected, ...). |
| C10 | Parity audit, the rule | Same names and signatures as DataFrame/Catalog; drift only where nature forces it, recorded below with its reason. Registry vocabulary: fields/states (`fieldaxis`, `nstate`, `sloc`); `labels()` manages **state labels**. |
| C11 | Acceptance gates | Tests: rectangular one-kind Registry equals the Catalog (and DataFrame) result; ragged rules; mixed-field rules; null vs absent vs NaN; copy-on-write isolation. Targeted test binaries only, through `build-cppenv-tests`. A representative timing next to Catalog's. |
| C12 | Maintainer rules | Throw `pluss::Error` only; method names one word (two at most); reuse first, one place; no hardcoded fallbacks or clamps; docs after all upgrades. |

## Where Registry stands (2026-12-01)

393-line header. It has construction/IO, field selection (`fields`,
`fieldaxis`, `drop`, `rename`), per-field `head/tail/slice/sloc/take`
(each field cut by its own positions, so on ragged fields not the same rows),
`sample` (refuses ragged), `abs clip log exp`, the null/nonfinite predicates
and fills, `distinct freq ndistinct`, cell edits (`set push keep morph take
concat`), `cast()`, `nt()`, `tl()`, `kindelize`, `tabelize`, `show`.

Missing against Catalog (top level, about 150 names): every reduction (`sum`
... `describe`, no `scribble::Axis` yet), arithmetic and comparison (scalar
and Registry-with-Registry), cumulative/rank/scan/shift/interp, row ops
(`arrange top bottom filter sort drop_duplicates mask put view zoom split`),
reshape (`assign insert transpose pivot stack melt tally ...`), `sql`,
`group`, `ts`, `join/merge`, `labels`, `loc`, `ragged()`, `equals copy`,
metadata (`dtypes ptypes title info_string height width`).

Structural gaps found while reading:

- **No state labels.** RegistryImpl stores names and Slots only;
  `Catalog::scribbelize` (via `Stream::scribbelize`) and `Registry::kindelize`
  drop entry labels. A labelled Catalog loses its row identity in Registry.
- **No carried policy**, no per-field kinds profile, so nothing to resolve.
- `kindelize()` requires every field to be one kind; there is no partial
  (typed fields through Catalog, mixed fields through Slot) route.

## R0 — the bookkeeping layer (before any method)

This is the "additional bookkeeping before delegating" the blueprint asks for,
built once and used by every later pass.

1. **State labels.** RegistryImpl gains one optional label Shelf per field
   (Catalog's per-stream label, by nature). `Catalog::scribbelize` and
   `Registry::kindelize` carry them both ways without copying payloads.
   `labels()` (R1) reads and edits them.
2. **Field profile.** For each field: its kinds (from Slot's packed tags, no
   cell materialization), dtype when one kind, null count, length, labelled.
   Classifies the field as *typed* (one kind plus nulls: Catalog-representable)
   or *mixed*. Cached on the immutable impl (copy-on-write makes the cache
   safe; any `_` mutation drops it).
3. **Carried policies.** `ragged(policy)`, `ragged()`, `ragged(std::nullopt)`
   and `kinds(policy)`, `kinds()`, `kinds(std::nullopt)`; results carry both
   (one `carry` helper, used at every result site, as Catalog's
   `carry_policy`).
4. **The router** (internal, one place):
   - *All fields typed* → build the Catalog view (Slot's Shelf view + label →
     Stream, no copy), pass the carried ragged policy, run the Catalog method,
     bring the result back (Stream → Slot shares the Shelf; labels to the
     label store), re-carry policies.
   - *Some fields mixed, per-field operation* → typed fields go through the
     Catalog view in one call; each mixed field goes through its Slot method
     with the resolved Kinds policy; results are reassembled in field order.
   - *Row-coherent operation* (selection, order, grouping, reshape, joins):
     the **position proxy**. Each field is represented in the Catalog view by
     an Int64 Stream of its own positions carrying its labels; typed fields
     the operation reads (sort keys, group keys, predicates) are included as
     themselves; a mixed field the operation reads is replaced by a typed
     proxy that Slot computes under the Kinds policy (ByKind rank for order,
     the Only-kind cells for a value read, kind tags for kind-aware equality).
     Catalog's policy-aware row engine runs once; each field is then gathered
     with `Slot::take` on the positions that came back (a null position is an
     absent cell materialized by the policy; a fill value enters the Slot as
     a cell of any kind). Catalog's alignment, domain, absent, materialize,
     loss and fills therefore apply to Registry unchanged, and mixed cells
     never pass through a typed column.
5. **Measurements.** Catalog view build and the way back on rectangular
   typed, ragged typed and mixed Registries (100k states x 11 fields), next
   to the F0 table.

## Families and order (mirrors Catalog's F1–F12)

| Pass | Family | Notes specific to Registry |
|---|---|---|
| R1 | Metadata, `labels()` | `dtypes`/`ptypes` give a Slot per field; a mixed field reports `mixed` (dtype per cell stays `Slot::dtype`). `height width length title info_string count_kinds`. `labels()` = state labels with Catalog's surface. |
| R2 | Per-field elementwise | Arithmetic/comparison with a scalar, `cum*`, `rank`, `scan`, `shift`, `interp`, `replace`, `round`, `pow`, `fillnull_`. Typed fields: Catalog. Mixed fields: Slot with Kinds (Strict raises, naming the field; `series_only` computes the numbers and keeps the rest per Others). Nonnumeric typed fields pass through as in Catalog. |
| R3 | Reductions | Add `scribble::Axis { State, Field }`. `Axis::State` (default): each field reduced alone → Slot over fields (a SlotValue per field, kinds may differ: `min` of a text field is text). `Axis::Field` (across fields) → Slot over states, Catalog's agreed baseline (outer, head, valid cells only; absent contributes nothing); mixed fields contribute per the Kinds policy. `describe percentiles mode corr covar` → Registry. |
| R4 | Registry with Registry | Catalog's D1 through the router: fields by name, states by label or head position, absence preserved by default. Mixed operands use Slot's binary rules (equality across kinds is false, arithmetic follows Kinds). |
| R5 | Row-coherent selection and order | Position proxy. Fix existing `head/tail/slice/take/sloc/sample` to D2 rows (today per-field positions; `sample` refuses ragged). `filter` predicates may read mixed fields through Kinds. |
| R6 | Structure and reshape | `transpose` **allows mixed kinds** (agreed earlier: a Registry field is a Slot), so it is native: states become fields, absence moves with the cell. `stack melt pivot pivot_table tally contingency assign insert place reorder extend unify align aggregate factor flow fold unsqueeze (Axel)`. |
| R7 | SQL | Catalog's design: one-table view and per-field tables `(state, value)`. A mixed field has no SQL column type; it is offered under the Kinds policy (Only → that kind's cells, others null) or refused by name. |
| R8 | Grouping | Position proxy for group keys (mixed group keys: kind is part of the key, as equality is kind-aware); value fields reduced as in R3. |
| R9 | Sort builder | Position proxy; mixed sort keys need `by_kind` (Strict raises, naming the field). |
| R10 | Time series | Timeline-axis work on typed fields via Catalog; a mixed field joins via `timeline_only`/`series_only`. |
| R11 | Small gaps | `loc` (labels), `nt().extract`, `tl().span`, `split` (four forms), `copy`, `equals`. |
| R12 | Audit | Return rule, D2 rows, every policy family per method (the Catalog audit table extended with a Kinds column), docs gate. |

## Decisions

- **DR1 (taken from the blueprint, not new).** Registry reuses Catalog's
  D1–D5, the policy system and opt-in padding unchanged; it adds only kind
  bookkeeping.
- **DR2 (user, earlier).** `Registry::transpose` does not raise on mixed
  kinds.
- **DR3 (proposed).** Registry carries a Kinds policy next to the ragged one
  (`rg.kinds(scribble::Policy::by_kind)`), so a whole pipeline on a mixed
  Registry need not repeat it per call. Per-call overloads take it as the
  last argument, as Slot's do.
- **DR5 (user, 2026-12-01).** Registry has no `plot`/`plot3d`: plots need
  one-kind columns, so a user plots `rg.kindelize()` (Catalog plotting, which
  handles ragged fields). Recorded as a nature difference.
- **DR6 (proposed).** A Registry result over fields (`ptypes`, `dtypes`, and
  the R3 per-field reductions) is a Slot in `fields()` order: a Slot has no
  label axis (a recorded Slot structural difference), so it cannot carry the
  field names the way Catalog's Stream carries key labels.
- **DR4 (proposed).** Row identity when only some fields are labelled: as
  Catalog (labels only when every field has them; otherwise positions).

## Pass ledger

| Pass | C1 | C2 | C3 | C4 | C5 | C6 | C7 | C8 | C9 | C10 | C11 | C12 | Notes |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| R0 | yes | yes | yes | yes | yes | yes | yes | yes | n/a | yes | yes | yes | see R0 notes |

### R0 notes (2026-12-01)

All bookkeeping lives in `detail::RegistryAccess` (`scribble/RegistryAccess.h`,
`ops/registry/RegistryRouter.inc`); methods call it and build nothing by hand.

- `make`/`fields`/`carry`: build a Registry from fields (name, Slot, labels)
  carrying the source's policies; read one back.
- `each` (structural edits), `values` (cell transforms that keep positions:
  labels stay; a changed length on a labelled field raises), `reshaped` (a new
  domain: labels dropped), `filtered` (drops: labels leave with their cells),
  `cells` (one field at positions), `grow` (push/concat: a labelled field
  refuses, the new states have no labels).
- `ragged`/`kinds`: passed > carried > defaults.
- `catalog`/`registry`: the Catalog view and back; payloads shared, labels and
  the ragged policy carried.
- `rows`: the router. Typed registries run the Catalog operation on the view;
  mixed ones run it on position proxies (each field's positions and labels),
  then `gather` takes each field's cells. Absent Fill is applied by the
  registry (a fill cell of any kind, a number in the field's dtype); Null,
  ForwardFill, BackwardFill come out of Catalog's engine unchanged;
  Interpolate on a registry with mixed fields raises with the reason.
- Storage: RegistryImpl gained per-field state labels and the two carried
  policies; copy-on-write now copies them (it used to keep names and slots only).
- Rewired through the helpers: `fields(list)`, `drop`, `rename`, `map`,
  `combine`, `clear`, `prune`, `abs clip log exp`, the predicates and fills,
  the drop family, `distinct freq ndistinct`, `set`, `push`, `keep`, `take`,
  `concat`, `kindelize`, `Catalog::scribbelize`. As the router's proof, `head`,
  `tail`, `slice`, `sloc`, `take`, `sample` now follow D2 rows (they cut each
  field by its own positions before; `sample` refused ragged registries).
- Public additions: `ragged(policy)`, `ragged()`, `ragged(std::nullopt)`,
  `kinds(policy)`, `kinds()`, `kinds(std::nullopt)`.
- Tests: new `plussmic_scribble_registry_tests` (`test_bookkeeping`,
  `test_router_rows`). Existing scribble, catalog, nonfinite, temporal,
  axis-match, display-filter and locus suites pass.
- Measured (100,000 states x 11 fields, best of seven, local build):
  `kindelize` 0.009 ms, there and back 0.03 ms; `head(10)` rectangular
  0.10 ms (Catalog 0.05), ragged 1.6 ms, with one mixed field 3.0 ms
  (proxies + Catalog's row engine + gather).

| R1 | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | yes | see R1 notes |

### R1 notes (2026-12-01)

In `ops/registry/RegistryMetadata.inc`, all through the bookkeeping layer.

- `height width length` (Catalog's size words), `title`/`title_` (kept by
  copies), `info`, `info_string`, `scribbelize` (identity).
- `ptypes`: each field's Slot ptype. A null is a missing value inside one
  kind, so Series cells with nulls are "Series"; only cells of differing kinds
  are "Mixed" (user's ruling, 2026-12-01; an earlier note here had it wrong).
  A one-kind field with nulls is also Stream-compatible (nulls are the
  Stream's validity mask), so it takes the Catalog path. `dtypes`:
  `ptype<dtype>` with the dtype the non-null cells share, else `mixed`. Both
  are Slots in `fields()` order (DR6).
- `count_kinds`: a Registry, one state per field labelled by name; Slot's
  counters, so mixed fields count too. The report frame is built in one place
  for all three stacks (`table::detail::kind_counts_frame` gained a counts
  overload).
- `labels()`: Catalog's label surface. Queries run Catalog's accessor on the
  router's view and return Slots; edits run as row operations (typed: on the
  Catalog view; mixed: on positions), so `sort`, `align`, `set`, `reset` move
  whole mixed cells. `set(field)` reads the field's real values (a mixed label
  field needs a kinds policy: Strict raises); `align(labels, fill)` takes any
  kind of fill (made on positions, filled by the registry).
- Router additions (used here, reused later): `view` (what an operation runs
  on) and `rows` (runs it, brings it back); read fields' real values; a key
  the operation creates comes back as a new field; `RowsOptions` (ragged,
  reads, kinds, fill, positions); `slot`, `stream`, `per_field`, `typed(Slot)`.
- Found and fixed: `Catalog::dtypes` wrote `Series<Series[float64]>` (Stream's
  dtype already names the kind); it now writes what DataFrame writes, and the
  test checks equality with DataFrame instead of a prefix.
- Tests: `test_metadata_and_labels`.

| R2 | yes | yes | yes | yes | yes | n/a | n/a | yes | yes | yes | yes | yes | see R2 notes |

### R2 notes (2026-12-01)

Per-field elementwise operations, in `ops/registry/RegistryElementwise.inc`. One helper, `RegistryAccess::fieldwise`,
runs every one of them: the typed fields go through Catalog in a single call (so Catalog stays the one definition of
each operation), a field of mixed kinds through its Slot method under the resolved kinds policy.

- **Surface (46 operations, the plain form of each, and a form taking `Policy::Kinds` where the operation reads
  kinds):** `add sub mul div truediv floordiv mod pow` and their `r` forms, `round`, `abs log exp clip`, `eq ne lt
  le gt ge` (number or text; `lt`/`gt` take `strict`), `cumsum cumprod cummin cummax`, `scan`, `rank`, `shift`,
  `ffill bfill`, `interp` and `replace` (three forms) taking the fields they apply to, `fillnull_`. The table is
  `tools/gen_registry_fieldwise.py`; the declarations in `registry.h` and the implementations are generated from it.
- **Contracts (C5).** Domain: each field keeps its states, labels and length; nothing is aligned or padded, and the
  ragged policy is not consulted (no field is lined up with another). Participation: nulls follow Shelf's rule for the
  operation, NaN and infinity are values; an absent state does not exist inside a field. Kinds: arithmetic gives
  Series, comparisons Bool, as Catalog; Note, Timeline and Duration fields pass through numeric operations; a field
  that mixes kinds raises under Strict, naming the field, or works on the chosen kind's cells under `series_only`
  (other cells per Slot's Others rule: kept in place for value transforms, null for measurements). Shape: a Registry
  with the same fields in the same order. Errors: `pluss::Error`.
- **Family rules (C9).** Unary and scalar: positions preserved, null propagates, labels stay. Scans and cumulative:
  `skip_nulls` as Shelf (the accumulator continues past a null). Shift: values move, labels stay, vacated states are
  null, the field keeps its length (Catalog's rule, whole cells for a mixed field). Missing-data edits: `fillnull`
  never grows a domain, `interp`/`ffill`/`bfill` work by position (no label distance), as Catalog; a number fill
  leaves non-number fields alone, and on a mixed field it fills every missing cell. Equality needs no policy.
  Registry-with-Registry arithmetic (alignment) is R4.
- **Slot gaps closed on the way:** numeric `Slot::replace` (three forms, plain and with a kinds policy) and
  `Slot::interp(limit, kinds)`; before, Slot had no numeric `replace`. `Registry::abs/clip/log/exp` used to leave a
  mixed field unchanged without saying so; they now follow the same rule as the rest. `Registry::fillnull` now
  follows Catalog (a number no longer raises on a Note field).
- **Measured (100,000 states x 10 fields, best of seven):** `add(1.0)` Catalog 1.75 ms, Registry 1.72 ms;
  `cumsum` 6.7 and 7.1 ms; adding one mixed field of 100,000 cells (`series_only`) costs about 0.3 ms more.
- **Tests:** `test_fieldwise_operations` checks 28 operations against Catalog by stream fingerprint on a ragged
  registry with nulls, a NaN, labels and a Note field, then the mixed-field rules (raise naming the field,
  `series_only`, carried and per-call policies agree, whole-cell operations need none), field selection for
  `interp`/`replace`, `fillnull` on mixed and Note fields, and in-place `fillnull_`.

| R3 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see R3 notes |
| R4 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see R4 notes |
| R5 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see R5 notes |
| R6 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see R6 notes |
| R7 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see R7 notes |
| R8 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see R8 notes |
| R9 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see R9 notes |
| R10 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see R10 notes |
| R11 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see R11 notes |
| R12 | yes | yes | yes | yes | yes | n/a | yes | yes | yes | yes | yes | yes | see METHOD_PARITY_AUDIT.md, "R12" |

### R3 notes (2026-12-01)

Reductions, in `ops/registry/RegistryReduce.inc` (declarations and code generated from one table by
`tools/gen_registry_reduce.py`; `percentiles describe corr covar mode` by hand beside it).

- **Surface.** `Axis { State, Field }` (new, `scribble::Axis`), `RegistryReduceOptions { axis, skipnull, unbiased,
  ragged, kinds }`. `sum mean min max var std` take nothing, an axis or the options (as Catalog's); `count median
  prod csmin csmax skew kurtosis se any all` take the axis and their own arguments, plus a form taking a kinds policy.
  `percentiles describe corr covar` give a Registry of the numeric fields (states labelled by field name for
  `corr`/`covar`); `mode` gives each field its own modes, any kind.
- **Return shape (DR6, settled in use).** `Axis::State` (the default) is a Slot with one value per field in
  `fields()` order (a Slot has no labels, so the order is the identity; the values may differ in kind). `Axis::Field`
  is a Slot with one value per state.
- **Contracts (C5).** *State axis*: each field is reduced by its own Slot method, so `min`/`max`/`count` of a text field
  are text/number, a numeric reduction of text raises naming the field; a mixed field raises under Strict, or the kinds
  policy picks its cells (nulls never contribute). `skipnull = false` gives null for a field with a missing value
  (Slot reductions always skip them; the rule is applied once, in the helper). *Field axis*: the agreed baseline
  (positions from the head, outer domain, only existing valid values contribute, an absent state contributes nothing)
  through Catalog's own cross-key reduction on a numeric view of the fields; a ragged policy (passed, or carried)
  chooses the states; a text field is refused, naming it; a mixed field contributes its chosen cells, its other cells
  counting as missing. NaN and infinity are values. Errors: `pluss::Error`, naming the field.
- **Family rules (C9).** Reductions: the empty identity, `min_count` (skew, kurtosis) and the valid count follow Shelf;
  the variance denominator is `unbiased` for now (a named `ddof` waits for the Table-wide change). Registry's
  `corr_with` is not offered: its result is per common field, which a Slot cannot name.
- **Side by side (`tils::parfor`).** Per-field work is independent, so it runs side by side when that pays
  (`RegistryAccess::fan`, used by every per-field reduction and `mode`). The rule is a formula over named constants,
  from measurements (10 threads, `sum`, best of seven): fan out when there are at least two fields that share no Slot
  (a Slot's caches are not shared between threads), they hold at least 2^19 cells in all, average at least 2^13 cells
  each (handing out a field costs about what reducing 8,000 cells does), and either each is smaller than 2^20 cells
  (above that a Series reduction spreads over the cores by itself) or there are at least as many fields as threads.
  An error in one field is collected, not thrown inside the loop, so the message (the first field's, in field order,
  naming it) is the same either way.

  | shape | plain loop | Registry::sum |
  |---|---|---|
  | 64 fields x 100 cells | 0.152 ms | 0.089 ms (one thread: too small) |
  | 1000 x 1,000 | 2.21 ms | 1.46 ms (one thread) |
  | 400 x 16,000 | 1.90 ms | 1.37 ms |
  | 1000 x 20,000 | 5.38 ms | 3.82 ms |
  | 8 x 100,000 | 0.095 ms | 0.070 ms |
  | 100 x 100,000 | 1.58 ms | 0.81 ms |
  | 16 x 1,000,000 | 2.17 ms | 1.15 ms |
  | 4 x 5,000,000 | 1.52 ms | 1.54 ms (each already spreads itself) |

  An earlier rule using only the total cell count was slower than the loop for 1000 x 1,000, which is how the
  per-field term was found.
- **Tests.** `test_reductions`: State and Field axes against Catalog (including `skew` and the population variance),
  a ragged policy passed and carried, text fields (min/max/count work, sum raises naming the field), mixed fields
  (Strict raises, `series_only` and a carried policy compute, across fields their other cells count as missing),
  `skipnull = false`, the Registry-shaped results, 64 fields x 40,000 cells side by side against one at a time, fields
  sharing one Slot, an error among many fields, and an empty registry.

### R4 notes (2026-12-01)

Registry with Registry, in `ops/registry/RegistryBinary.inc` (generated by `tools/gen_registry_binary.py`; `equals`
by hand) over `RegistryAccess::binary`.

- **Surface.** `add sub mul div truediv floordiv mod pow le ge` take `(other)`, `(other, policy)` and `(other, policy,
  kinds)`; `lt gt` are strict; `eq ne` (and `compare`, = `ne`) take no kinds (equality across kinds is false);
  `land rand lor ror lxor rxor` take `(other)`, `(other, kinds)`, `(other, policy)` and `(other, policy, kinds)`; Catalog's logic family gained its `(other, policy)` form in the same pass, so the family matches the arithmetic and comparison ones.
  `equals` is true when fields (in order), kinds, cells, null masks and state labels all match.
- **Contract (C5).** Fields are matched by name; the result keeps the left order, then fields only on the right; a
  one-sided field is kept as is (as Catalog does). Typed pairs go through one Catalog call, with the left's carried
  ragged policy applied literally (a passed policy wins). Mixed pairs are aligned by position proxies through
  `kindle::detail::align_streams` (new `kindle/AlignPair.h`, a thin view of Catalog's own alignment) so state labels,
  Null/Fill/Pad/Tail/Exact policies behave exactly as in Catalog; cells are then gathered with the fill cell and handed
  to Slot's binary rules under the Kinds policy (Strict raises naming the field).
- **Deferred.** `update`, `conform` and `matmul` come with the structure pass (R6). `equals` has no tolerance overload.
- **Side by side.** Catalog's own per-key binary loop now runs keys with `tils::parfor` (errors collected per key,
  the first raised in key order, as one at a time), through the rule now shared in `common/FanOut.h`
  (`fan_out_worth`; Registry's `fan` uses it too). 1000 keys x 20,000: `Catalog::add` 5.7 ms (was about 12 ms);
  100 keys x 100,000: 2.07 ms (was 3.74 ms). Known cost: the Registry typed path converts each field to a stream and
  back, `Registry::add` 10.3 ms on the 1000 x 20,000 shape; trimming the conversions is a later optimization.
- **Tests.** `test_binary_operations` (Catalog parity by fingerprint, field order, no default padding, label matching,
  the four policies, carried vs passed, mixed pairs under each Kinds setting, `equals`) and
  `test_catalog_binary_wide` (64 keys side by side against one at a time, and the error naming the first key).

### R5 notes (2026-12-02)

Row-coherent selection and order, in `ops/registry/RegistryRows.inc`; `head tail slice sloc take sample` were already
on the router (R0) and are covered by the same tests now.

- **Surface.** `filter where query arrange top bottom drop_duplicates duplicated repeated mask put put_ shuffle
  reshuffle view zoom observe split shownull`. A condition or flags are a Slot of booleans (or a `pluss::Series` for
  `filter`/`where`); `query` takes a function from the Registry to such a Slot. `duplicated`/`repeated` give a Slot over
  states. `reshuffle`/`split`/`shownull` take `scribble::Axis` (State = Catalog's Entry, Field = Key). Operations that
  read field values (`arrange top bottom drop_duplicates duplicated repeated`) have a form taking a kinds policy.
- **Contract (C5).** Every operation is Catalog's own row engine through `RegistryAccess::rows`: a typed registry
  runs on its Catalog view (fingerprint-identical to Catalog in the tests), a registry with mixed fields runs on each
  field's positions plus the values of the fields it reads (kinds resolved by `read_kind`), so the cells of a state
  stay together and absence stays absence. A mixed field read without a kinds policy raises naming it (Strict).
  `mask` writes a null cell, never a fill (`RowsOptions::keep_nulls`). `split` runs Catalog's split once and brings both
  halves back with the new `RegistryAccess::back`.
- **Needs fields of one kind each (raises, naming what to do).** `put`/`put_` (they write values), `shownull` across
  states, `observe`. `shownull(Axis::Field)` works on any kind.
- **Catalog fix found on the way.** `Catalog::observe` raised on ragged, unlabelled catalogs (it ran a description of a
  row through the row mapping). It now returns DataFrame's dtype/value table directly, a key with no entry at the row
  showing `<absent>`; Registry::observe delegates.
- **Not in this pass.** `sort` and its builder (R9; Registry has no top-level `sort` yet, only `labels().sort`),
  `loc`, `copy` and the `SplitOptions` form of `split` (R11).
- **DR7 (settled 2026-12-02).** `dropnull/dropnan/dropinf...` drop whole states like Catalog and DataFrame (with their
  `(fields, all)` and `DropOptions` forms); see METHOD_PARITY_AUDIT.md.
- **Tests.** `test_row_operations`: 19 operations against Catalog by fingerprint on a ragged registry (including a
  seeded shuffle and split), `put_` into one field, `query`, then a registry with a mixed field: filter, arrange, top,
  view, drop_duplicates, shuffle (same seed, same order, rows whole), split, a mixed sort key under Strict and
  `series_only`, `mask` writing nulls across mixed fields, and the refusals above.

See `METHOD_PARITY_AUDIT.md` (2026-12-02): the same-behavior audit across DataFrame, Catalog and Registry, with the
duplicates found and decisions DR7 to DR10.

### R6 notes (2026-12-02)

Structure and reshape, in `ops/registry/RegistryReshape.inc`. The rule applied throughout: a method that takes a
DataFrame name does what DataFrame's does, plus only the ragged and mixed-kind extras.

- **Field edits are native and read no cells, so any kind goes:** `insert place reorder` run DataFrame's own order
  operation on a one-row stand-in (as Catalog does), so the order and the errors are DataFrame's; `align` is
  `labels().align`; `assign` (R-side, with `set`) was added with the `set` change.
- **Reshapes run on Catalog's row engine:** `extend unify update conform matmul stack lengthen pivot pivot_table
  contingency tally aggregate factor`. A registry of one-kind fields is handed over whole and the result brought back
  (an absent state stays absent); a field of mixed kinds raises there, naming itself. Every one is tested against the same
  call on the equivalent Catalog.
- **`transpose` is native and takes any kinds** (DR2): Catalog's own transpose runs on each field's positions (its row
  identity, labels and absent entries), then each position reads the cell of the field its label names, so a new field
  holds cells of several kinds and is labelled by the old field names.
- **`flow`, `fold`, `unsqueeze`** are DataFrame's: `flow(fn)` hands the registry on, `fold(fn, shape)` returns a Slot
  and checks Reduce/Preserve, `unsqueeze()` gives an Axel of this one registry.
- **Deleted (decisions DR8, DR9):** `size()` and `width()` (use `nfields`/`nstate`), `keep`, `morph`, `take(field, ...)`,
  `prune`, `clear`, `push`, `concat` and their in-place forms (each was one Slot method plus `set`; `extend` replaces
  push/concat). `set_` is private on Catalog and Registry (DataFrame has none); `set(name) = value` and `set(names) = ...`
  delegate to it.
- **Not in this pass:** `add_prefix`/`add_suffix` (DataFrame has them; Catalog does not either: a Catalog gap first).

### R7 notes (2026-12-03)

SQL, in `ops/registry/RegistrySql.inc`. Surface: `registry.sql()`, `registry.sql(RegistrySqlOptions)` and
`registry.sql().prepare(statement)`; there is no `prep_sql` (removed from DataFrame and Catalog, where `sql()` covers it).

- **It is Catalog's SQL.** The registry becomes a Catalog and runs through `Catalog::sql`, so the rules are Catalog's: the
  whole registry is one rectangular table (`df`, `ct` or `rg`) under the ragged policy (passed, else carried, else Strict)
  when the statement names it; each field the statement names is also a table of its own (`entry`, `value`) holding only
  that field's states, so a ragged registry is queried without padding (the JOINs are the alignment). Results are Registries.
- **A field of mixed kinds** cannot be one typed column, so it is a table of its own with `entry`, `kind` (NULL for a null
  cell), `number`, `text`, `time`, `duration` (NULL where the cell is another kind; time and duration are the cell's text).
  A cell with several values raises, naming the field and the state. In the whole-registry table a mixed field is left out
  unless a kinds policy (passed in the options or carried) reads it; if the statement then fails, the error says so.
- **Options.** `RegistrySqlOptions { sql, sources (other Registries, by name), ragged, kinds }`; `sql` is everything
  DataFrame's SQL takes. The only change outside Registry: `CatalogSqlOptions::frames`, extra named tables, which win over a
  key of the same name.
- **Tests.** `test_sql`: a join of two fields of different lengths and a one-field query agree with Catalog by
  fingerprint; the whole registry as `df`, `ct` and `rg`; ragged fields refuse to be one table; the mixed-field table
  (kind, number, text, NULLs, a join with a typed field); the kinds policy passed and carried; a prepared statement with a
  parameter; another registry as a source.

### R8 notes (2026-12-03)

Grouping, in `ops/registry/RegistryGroup.inc`: `registry.group()`, `group(options)`, `group(options, ragged)`,
`group(options, ragged, kinds)`, then `.by(field | {fields} | RangeView)` giving a `RegistryGrouped` with DataFrame's
grouped methods: `agg transform filter yield mode_ties split` and the terminals `count ndistinct sum mean median min max
std var mode` (each: all value fields, one field, a list). It runs on Catalog's grouping, so the rules are Catalog's (a
state without every group field belongs to no group; each value field is reduced over its own states; the ragged policy
passed or carried applies; `filter` takes one flag per group).

- **A group field of mixed kinds** is encoded with its kind ("Series:1", "Note:1": the number 1 and the text "1" are two
  groups, a null key joins none), grouped as one text key, and decoded in the result back to the cells it was made from,
  so the key field is still of mixed kinds. `split()` names a group by the kind-tagged text.
- **A mixed value field** is read under the kinds policy (passed to `group`, or carried with `kinds(policy)`); with none
  it is left out of the reduction, and naming it raises, naming the field.
- **Tests.** `test_grouping`: sum, count, mean, max, ndistinct, agg, transform, yield, filter, sorted groups and split agree
  with Catalog by fingerprint; mixed group keys (two groups, the null key dropped, each group's own sum, the key field
  still mixed); mixed value fields with and without a kinds policy; an unknown group field raises.

### R9 notes (2026-12-03)

The sort builder, in `ops/registry/RegistrySort.inc`: `registry.sort(ascending, nulls_last)` is DataFrame's builder
(`by then within asc desc nulls_first nulls_last`, terminals `order yield head tail`), with two extra overloads taking the
ragged policy and the kinds policy. The builder records its steps and a terminal replays them on Catalog's builder over
the values of the fields they name (read through the router under the kinds policy), so every field's states move
together and absence stays absent.

- **`arrange(specs)`** is DataFrame's overload that Catalog lacked; it is on Catalog now (`sort().by(specs).yield()`) and on
  Registry (with a kinds form). `arrange(fields, ascending, nulls_last)` (R5) agrees with the builder.
- **A mixed sort field** is read under the kinds policy (passed to `sort`, to `arrange`, or carried with `kinds(policy)`):
  the chosen kind sorts, the other cells count as missing (nulls, last by default), and the field stays whole. Under
  Strict it raises, naming the field.
- **Tests.** `test_sort_builder`: `by`, `desc`, `then`, descending default, `head`, `tail`, `order`, `arrange(specs)`,
  `by(specs)`, nulls last and first agree with Catalog's builder by fingerprint; mixed sort fields under Strict, passed
  and carried policies.

### R10 notes (2026-12-03)

Time series, in `ops/registry/RegistryTs.inc`: `registry.ts()` and `registry.ts(RegistryTsOptions)` give a
`RegistryTimeSeriesAccessor` with every method of Catalog's accessor (54), plus `RegistryTsWindowAccessor` (from
`window(duration)`) and `RegistryTsResampler` (from `resample(...)`). The accessor's methods are generated from Catalog's
declarations by `tools/gen_registry_ts.py` (Stream becomes Slot, Catalog becomes Registry); the window and resampler
classes and the plumbing are by hand.

- **How it runs.** The registry becomes a Catalog of its fields, Catalog's own accessor runs, and the result (which holds the
  time-series fields only) comes back as a Registry. Each numeric field is its own series; a ragged registry is handled field
  by field on its own states, nothing padded.
- **Options.** `RegistryTsOptions { axis, group, anchor, kinds }`: the first three are field names (Catalog's
  `CatalogTsOptions`), `kinds` says how a field of mixed kinds is read. A mixed field takes part only under a kinds policy
  (passed here, or carried with `kinds(policy)`); with none it is left out of the series. Field selection is `fields(...).ts()`.
- **Inherited behavior worth knowing.** The binary methods (`add`, `sub`, ...) pair rows by the timeline *labels*; the
  duration `window` needs a group field in the options. Both are Catalog's and DataFrame's, and Registry is the same.
- **Tests.** `test_time_series`: returns, log_returns, diff, lag, lead, rolling, expanding, ewm, zscore_rolling, fill_gaps,
  ragged fields, `add`/`sub` by time labels, grouped window sum and mean, resample, selected fields, and mixed fields with and
  without a kinds policy agree with Catalog's accessor by fingerprint.

### R11 notes (2026-12-03)

The small gaps, and `search()`.

- **`search()`** on Catalog (`CatalogSearchAccessor`, `ops/catalog/CatalogSearch.inc`) and Registry (`RegistrySearchAccessor`) is
  DataFrame's `case_study()` for ragged fields and mixed kinds, and it replaces `loc` (removed from Catalog, never added to
  Registry): `at(row)`, `slice`, `take` (span, list, range), `labels(value | values | slot)`, `span(start, stop)` (both ends
  included), `where(flags)`, `pick(CasePick)`. It runs DataFrame's case selection on the row frame with the labels' named
  levels rebuilt, so `pick` works on them and the result keeps the levels it has left. `slice`, `take`, `filter` and `where`
  stay as they were; `search()`'s `slice`, `take` and `where` call them, and the docs say they offer parts of what
  `search()` offers.
- **What raggedness adds:** `present(keys, all = true)` and `absent(keys, all = true)` select the rows the named keys do or do not
  reach (an absent entry is not a null; a null entry is reached).
- **What mixed kinds add (Registry):** `kind(field, SlotKind)` selects the rows where the field has a cell of that kind (a null
  cell has none).
- **`nt()` expansions:** `findall split partition indicate extract` on Registry, one field each (as DataFrame's), through
  Catalog's note accessor; a field of mixed kinds raises.
- **`tl().span`:** six overloads (a slot, a timeline, another registry; options or a unit), through Catalog's timeline accessor.
- **`copy()`** (a registry with its own copies of every field) and **`split(frac, SplitOptions)`** (DataFrame's options: axis,
  shuffle, seed).
- **Tests.** Catalog: `test_catalog_search` (at, take, slice, where, present, absent, nulls versus absence) and `pick` against
  DataFrame's on named levels; the earlier `loc` tests run through `search().labels` and `search().span`. Registry:
  `test_small_gaps` and `test_search` (parity with Catalog's accessor, mixed-kind `kind`, labels and spans).


## R12 follow-up: DataFrame-only methods, joins, Catalog's extras

- **Registry `astype` (all fields, or named), `transform`, `select`, `corr_with`;** Catalog `astype` with per-key dtypes. Committed.
- **`bucketize` (all numeric), `encode`, `unstack`, `match`** on Catalog and Registry, as DataFrame's (`CatalogFrameMatch`,
  `Registry::FrameMatch`). `unstack` of a ragged catalog raises.
- **Joins:** Registry `join(spec, options)`, `merge`, `join_detailed`, `match_keys`, `audit_keys`; DataFrame's `join(other, suffix)`,
  `combine(other)` and `combine(other, CombineSpec)` on both types (Registry's default suffix is `_right`).
  Catalog's key-pair `combine(lhs, rhs, op, ...)` was renamed `derive` (the name now belongs to DataFrame's `combine(other)`);
  docs `api/catalog/combine.md` and `catalog_api_reference.md` still describe the old meaning and need the docs pass.
- **Catalog's extras on Registry:** `isabsent`, `fillabsent` (a mixed field is left as it is), `reduce`, the text helpers
  (`clean keywords featurize tfidf stats similarity grep`; a named mixed field raises, other fields are kept when the helper extends
  the catalog), `identity`, `fingerprint` (covers mixed fields), `cache_stats`/`clear_cache` (forwarders), `from_json`,
  `load_labeled`, `save_streams`/`load_streams` (mixed raises). Tests: `test_catalog_extras`.
- **No toned-down forms because DataFrame's are private:** Catalog and Registry have `bucketize(key|keys, ...)` beside the
  all-numeric form (DataFrame's per-feature overloads stay private; the new forms do not use them). A Registry mixed field is
  binned on its numbers under a passed or carried kinds policy (all-fields form leaves it alone with none; naming it raises).
  `unstack` of a ragged catalog (and registry) works key by key on each key's own entries, naming results
  `<key><separator><level value>`.
- **`corr_with` over several catalogs/registries** (`frame_0`, `frame_1`, ... as DataFrame's), and **`stamp`** on Slot and
  Registry (as Stream's and Catalog's).
- **Library fix found on the way:** Catalog's copy-on-write clone (`mut_impl_`) dropped the named label levels, so any in-place
  edit (assign, set...) lost them; it now keeps them.
