# PlussMic parity audit: table vs kindle vs scribble

Status: 1D method-name inventory closed with five documented Slot structural
differences (2026-11-29). `Shelf::framerize` is named `Stream::catify` and
`Slot::regify` because the outputs are Catalog and Registry. The reference-page
comparison finds names; focused differential tests compare representative
same-name behavior against Shelf. Signature and behavior parity are separate
checks. The method-by-method signature and semantic audit remains open. Items
marked "decision" need the maintainer.

The source headers have gained methods faster than their handwritten reference
pages. The old page counts below are historical inventory measurements, not a
claim that every current public method has a matching page. Documentation
coverage needs a separate source-to-doc audit before publishing parity claims.

The adopted storage, domain, and policy direction is recorded in
`ARCHITECTURE_BLUEPRINT.md`.

## Implementation progress

- The final 11 Stream name gaps from the Shelf comparison are implemented:
  `describe`, `extract`, `group`, `info`, `info_string`, `name`,
  `named`, `put`, `sort`, and `unname`. Compatible work delegates to Shelf;
  `group` exposes a Stream-aware result wrapper, and `catify` creates a
  one-key Catalog. The latter replaces `framerize` with Kindle language.
- Of the final 17 Slot name gaps, 12 have 1D meaning and are implemented:
  `describe`, `dtype`, `extract`, `group`, `info`, `info_string`,
  `plot`, `put`, `select`, `sort`, and `ts`. `regify` replaces `framerize` with
  Scribble language. Homogeneous operations delegate to
  Shelf or Stream's grouped/time-series wrapper and return Slot where the
  result is one-dimensional. Mixed `put` and `select` preserve each cell's kind
  and null state. Mixed ordering, grouping, plotting, and time-series analysis
  reject incompatible kinds with `pluss::Error`.
- The other five Slot names are intentional structural differences: `align`,
  `label`, `name`, `named`, and `unname`. A Slot has positional cells, without
  an independent observation-label axis or field name; Registry owns field
  names and the state axis. Adding these to Slot would duplicate Registry
  metadata or invent labels for a 1D cell sequence. The shared names remain
  available at the 2D owner where they have meaning.

- The first 1D compatibility step adds `StreamValue` through `Stream::value()`
  and `SlotValue` through `Slot::value(i)`. They provide typed Pluss payload
  access and scalar host extraction; an explicit Slot null stays distinct from
  an undefined value. Stream extraction also rejects a masked null.
- Scalar reducers now return `StreamValue` and `SlotValue`; `Slot::Value` and
  `at()` remain the public per-cell compatibility interface. The new reduction
  return types require a release compatibility note and a source-to-doc audit.
- One-dimensional expansions (`extract`, Note splitting and matching, and
  time-series block/calendar methods) return `Catalog` from Stream and
  `Registry` from Slot. Grouped aggregations also return their matching 2D
  family. `catify` and `regify` lift a 1D object into its matching 2D family.
- `Stream::var`/`std` and `Slot::var`/`std` accept `StatisticOptions`;
  fractional sampling and separate `between` endpoint flags match Shelf.
  Scalar `map` skips null observations in all three 1D families. The
  method-by-method signature and semantic audit still needs the remaining
  intentional differences classified before 1D behavior parity is claimed.
- The 2D method expansion has begun with `abs`, `clip`, `log`, and `exp` on
  Catalog and Registry. They delegate through Stream and Slot respectively,
  preserving ragged key/field lengths and nonnumeric columns. This is an
  initial slice of 2D parity, not a completed 2D contract.
- Named `add` and `cumsum` now delegate through Shelf and wrap their results as
  Stream or Slot. A nullable homogeneous Slot builds a masked Shelf directly,
  retaining its null cells. A mixed numeric/text Slot rejects these numeric
  operations.
- Stream and homogeneous Slot now expose the shared numeric method names
  `sub`, `mul`, `div`, `mod`, `pow`, `round`, `prod`, `median`, `cumprod`,
  `cummin`, and `cummax` in addition to `add` and `cumsum`. `isfinite` is
  numeric-only. Stream arithmetic uses Shelf operations and retains its label
  and metadata conventions. Slot returns Slot, retaining explicit null cells.
- Slot predicates, nonfinite filtering/filling, distinct/frequency operations,
  casts, and `nt`/`tl` accessors now use Shelf directly for homogeneous kinds;
  they no longer detour through Stream. Mixed Slot operations retain per-cell
  handling or group same-kind cells for direct Shelf calls. The Slot/Shelf
  bridge copies numeric bytes without Float64 staging, preserving UInt64 and
  other exact dtypes.
- Large Slots now store a compact tag and offset per cell with numeric, text,
  timeline, and duration values grouped by kind. `Slot::Value` remains the
  public compatibility type, materialized on cell access. Small Slots keep the
  direct value vector to avoid grouped-buffer setup. Homogeneous Shelf results
  enter packed Slot storage directly, without first constructing one scalar
  Pluss object per cell. Mixed operations that need arbitrary per-cell access
  still materialize values. The 100,000-cell benchmark improved nullable
  numeric fill from about 59 to 48 ms and Note-to-Timeline conversion from
  about 316 to 184 ms in the local build; construction, access, and mutation
  comparisons still need a dedicated baseline before this is a final storage
  decision.
- Packed copy-on-write append now copies the grouped buffers and appends one
  encoded cell without materializing the full value vector. The local
  100,000-cell benchmark measures that copy-and-append at roughly 21–28 ms;
  this is an absolute measurement, not a speedup claim against the old layout.
- The reproducible storage comparison is in `SLOT_STORAGE_BENCHMARK.md`, with
  source in `test/slot_storage_benchmark.cpp` and the full local CSV next to
  the report. It measures construction, cold and warm reads, full traversal,
  and retained memory for six cell mixes. Packed Slot sharply reduces memory
  before per-cell access, while its scalar reads and construction are slower;
  full traversal can use more memory than a direct vector because accessed
  cells remain cached. Keep the hybrid representation and treat the 32-cell
  threshold as provisional rather than claiming a universal winner.
- Slot now has the shared numeric `abs`, `clip`, `log`, `exp`, `var`, and `std`
  names and delegates homogeneous inputs to Shelf. Wrong-kind numeric input
  still raises `pluss::Error`.
- Stream and Slot now expose Shelf's `count`, `any`, `all`, `mode`, `rank`, and
  `duplicated` methods. Stream retains its label for row-aligned results; Slot
  returns Slot. Boolean reductions use Shelf's null rules. Mixed Slot rejects
  operations without an agreed cross-kind rule rather than coercing cells.
- The next statistical family now delegates directly to Shelf in both 1D
  models: `percentiles`, `csmin`, `csmax`, `se`, `skew`, `kurtosis`, and `scan`.
  `csmin` and `csmax` return the case labels at the extrema, matching Shelf;
  `scan` preserves row positions and explicit nulls. Mixed Slot statistics
  reject implicit kind conversion.
- Stream now exposes `append`, `shift`, `arrange`, and `interp`, and accepts
  Shelf's fill limit on `ffill` and `bfill`. Sorting and appending carry case
  labels with their values. Slot exposes the same row operations: homogeneous
  kinds delegate to Shelf; mixed `shift`, `ffill`, and `bfill` move or fill one
  whole cell at a time without coercing its kind. Mixed ordering has no shared
  cross-kind comparison and raises `pluss::Error`.
- Mixed Slot's length-preserving Shelf batch and scatter path is now one
  private helper used by `cast`: it groups Series by dtype and other compatible
  kinds, preserves null positions, validates result lengths, and restores cell
  order. Future elementwise mixed methods should use this helper where their
  kind rules permit; reductions and reordering need separate contracts.
- `bucketize` now delegates directly to Shelf for numeric Stream and
  homogeneous numeric Slot. It returns Stream or Slot, keeps the 1D length,
  and inherits Shelf's edge validation and null result for out-of-range cells.
  Mixed text/numeric Slot is rejected with `pluss::Error`.
- The count-based `window` method now delegates to Shelf in both 1D families,
  including Shelf's null skipping and `min_periods` rules. Time-based windows
  and richer window options remain separate contracts.
- `view`, `top`, `bottom`, seeded `sample`, `shuffle`, and `repeated` now have
  1D names in both families. Stream delegates selection to Shelf and carries
  paired labels through the selected row order. Mixed Slot uses Shelf to plan
  sampled indices, then takes whole cells; ordering and repeated-value tests
  require a comparable homogeneous kind and reject mixed input.
- Paired `corr`, `corr_with`, `covar`, and `matmul`, plus weighted and bounded
  numeric windows, now delegate directly to Shelf. The paired methods retain
  Shelf's label alignment and null rules for Stream; Slot requires numeric
  homogeneous cells and returns `SlotValue` for scalar payloads.
- The *name inventory* is resolved, including the five documented Slot
  structural differences above. The differential matrix in
  `test/scribble_model_tests.cpp` checks kind, length, null mask, values,
  labels, scalar results, NaN, infinity, and `pluss::Error` across representative
  operations. Existing focused tests cover sampling, paired statistics,
  callbacks, grouping, bucketize, and windows. The 1D gate is **not complete**:
  every same-name signature and semantic contract still needs a method-by-method
  comparison. Early 2D work is restricted to shared domain and policy
  primitives; a 2D operation must first verify the 1D contracts it uses.

## The rule

The table stack (Shelf / DataFrame / Atlas) is the specification. Kindle
(Stream / Catalog / Archive) and scribble (Slot / Registry / Axel) mimic it:
same names, signatures, semantics, output shapes. They drift only where their
nature blocks it, and every drift is recorded here with its reason.

Generality ladder (ascending): table, kindle, scribble.
- table: rectangular, one type per column. Advantage: performance.
- kindle: one type per Stream; Catalog owns uneven key lengths.
- scribble: mixed cell kinds in a Slot; Registry owns uneven field lengths.

Each Slot cell contains exactly one scalar Pluss value or an explicit null.
Slot itself is a 1D sequence; Registry handles fields of uneven length.
Consequently `nnull`, `nnan`, `nposinf`, and `nneginf` count distinct cells;
a cell cannot contribute to two of these categories.

Nothing table can do should be impossible in kindle or scribble unless nature
forbids it. User advice for the docs: rectangular and same-typed, use table;
same-typed columns but uneven, use kindle; mixed, use scribble.

Shared operations keep the same method name at all three 1D types (`add`,
`cumsum`, and so on). A homogeneous Slot follows the corresponding Stream and
Shelf operation for its payload kind. A mixed Slot needs a method-specific
rule for each supported combination; it must not silently coerce unlike
payloads. Unsupported combinations and other API validation failures raise
`pluss::Error`, including wrong-kind and null scalar extraction. The existing
2D axis vocabulary remains distinct: features/cases in DataFrame,
keys/entries in Catalog, and fields/states in Registry.

| Level | table | kindle | scribble |
|-------|-------|--------|----------|
| column | Shelf (175 pages) | Stream (85) | Slot (55) |
| frame | DataFrame (201) | Catalog (117) | Registry (90) |
| stack | Atlas (53) | Archive (62) | Axel (50) |

## Level 1: Shelf vs Stream vs Slot

### Same-name requirement
- Operators do not replace the named Shelf methods. Stream and Slot need the
  same method names where their value kinds allow the operation; each method
  must use Shelf semantics and return its own family. Distinct family-only
  operations remain possible, but must have an explicit reason and tests.
- Text methods (`strip lstrip rstrip lower upper casefold titlecase length starts
  ends has matches fullmatch replace pad chars encode normalize split partition
  indicate`): Stream exposes them through `nt()`, as Shelf does (the direct
  Shelf forms are the older spelling). Slot also has `nt()`.
- Label methods (`name named unname`) are present on Stream; its separate
  observation-label accessor remains available.

### Stream capability inventory and remaining semantic checks
- Reductions and summaries: `describe info info_string` are present.
- Counting nulls and non-finite: `isfinite` is now present; counters were
  already present and need cross-family semantic checks.
- Cumulative: `cumsum cummin cummax cumprod` are present; `csmin` and `csmax`
  now return the extreme case labels, as Shelf does.
- Ordering: `arrange`, `top`, `bottom`, and value-returning `sort` are present.
  Shelf's sort builder is a deliberate API shape difference to review.
- Bounds and binning: `between`, `round`, `bucketize`, and `bounded` are
  present.
- Relations: named `compare`, `eq`, `ne`, `lt`, `le`, `gt`, and `ge`, plus
  `corr`, `corr_with`, `covar`, and `matmul` are present. Comparison semantics for
  nulls, labels, temporal literals, and unequal lengths still need a full audit.
- Windows and fills: `shift`, `interp`, count-based `window`, `weigh`,
  `bounded`, and copy-on-write `fillnull_` are present.
- Shaping and sampling: `append`, `repeated`, `sample`, `shuffle`, `view`, and
  `ncases`, `put`, `extract`, and `group` are present. Named logical
  `rand` is present. `flow`, `fold`, and `transform` use the Shelf callback
  shape contract while returning
  the caller's 1D family. `align` exists with Stream labels and needs semantic
  comparison to Shelf alignment.
- Value box: `StreamValue` and `Stream::value()` exist. Scalar reductions now
  return a StreamValue; finish the source-to-doc audit of the public return
  types.
- Bridges: `kindelize`, `tabelize`, `to_shelf`, `from_shelf`, and `catify` are
  present; `catify` creates a one-key Catalog.

### Possible nature drift in Stream (decisions)
- `corr`, `covar`, `matmul`: two 1D operands may have different lengths.
  Record an explicit alignment rule; uneven fields themselves belong to
  Catalog and Registry.

### Slot (scribble) beyond Stream
Slot has `map`, `select`, `dtype`, `plot`, and `ts`. `label` is intentionally
owned by Registry. Whole-Slot `as_series`, `as_note`,
`as_timeline`, and `as_duration` now require a compatible homogeneous kind;
`scribbelize` is the identity bridge.

Nature drift for Slot (heterogeneous cells) is settled by the scribble-only
mixed-kind policy, `pluss::scribble::Policy` (declared in `Slot.h`, not in the
shared `pluss::mic::Policy`). Each affected Slot method keeps its Shelf
signature and gains one overload taking `Policy::Kinds` as its last argument:
`Mixed::Strict` (default: a mixed Slot raises `pluss::Error`), `Mixed::Only`
(one kind plus nulls) and `Mixed::ByKind` (sort, arrange, rank, duplicated
within each kind; default order Series, Timeline, Duration, Note), with
`Others::Natural/Keep/Null/Drop` for the cells `Only` leaves out. Presets:
`Policy::series_only`, `Policy::by_kind`. Equality (`eq`, `ne`) on a mixed
Slot needs no policy: another kind is not equal. Slot does the kind
bookkeeping on its packed tag/offset buffers (no per-cell materialization),
then delegates the one-kind part to the plain Slot method and hence to Shelf.
A packed Slot now keeps the Shelf it was built from (or the one it last
rebuilt) as its Shelf view, and packs per-cell buffers only when a cell-level
operation needs them; Shelf mutations are copy-on-write and `push_` drops the
view. Mixed Slots cache their per-kind split (positions and the one-kind part) until
`push_`, and the packed value buffers are shared copy-on-write, so writing a
result back copies only the cell references. 100,000-cell check (10% text
cells, best of seven, local build), Shelf / one-kind Slot / repeated mixed
`series_only`: `sum` 0.011/0.012/0.011 ms, `cumsum` 0.69/0.72/0.97, `mul`
0.17/-/0.26, `eq` 0.16/0.17/0.39, `rank` 11.0/-/10.1. The first call on a new
mixed Slot adds the one-time split (about 0.5 to 1.5 ms per kind, including
first-touch allocation). Registry reaches this policy through its planned delegation to Catalog or Slot. The policy covers every Slot operation whose meaning depends on kind:
reductions, value transforms, arithmetic, numeric and text comparisons,
`between` (scalar, text and Slot bounds), logic (`land` family), `bounded`,
`rank`, `bucketize`, `isfinite`, `duplicated`, ordering and selection, paired
statistics, `describe`, `group` (the key is taken at the chosen cells), `mode`
(also ByKind), and the `nt()`, `tl()` and `ts()` accessors (`note_only`,
`timeline_only`, `series_only`). Text `rank` raises in Shelf and Stream too, so
Slot matches the table stack there. The proposal below is
the earlier draft, kept for history:
- Numeric methods (`abs exp log clip std var cumsum ...`) apply to Series cells
  and must define what a Note, Timeline, Duration or NULL cell does. Proposal:
  Series cells compute; other kinds raise `pluss::Error` naming the cell
  position and kind, unless the method has a natural meaning for it (a
  Duration can be summed). Decide per method family and record it.
- `dtype` reports one dtype per cell, preserving null positions. Mixed values
  do not acquire one invented column dtype.
- `as_series()` etc. on a whole Slot: only when every non-null cell has that
  kind; otherwise throw. The per-cell form is `SlotValue` (see below).

### Value boxes
`ShelfValue`, `StreamValue`, and `SlotValue` exist. A separate compatibility
decision is whether to give all three exactly the same surface as
`ShelfValue` (`kind() as_series() as_note() as_timeline() as_duration() host()
to_dbl() to_int() to_str()`, implicit payload conversions, `defined()`),
with scribble-only drift: a cell may be NULL (`isnull(policy)`, a null constant).
**Done (2026-12-01): `SlotValue` is the one public cell.** `Slot::Value` (the
variant) left the public API; it is the internal `detail::SlotCell`. A cell
goes in as `SlotValue` (`Slot({1.5, "two", pluss::series::null})`, `push`,
`filter`/`transform`/`map` callbacks, Registry `push`/`keep`/`morph`) and comes
out as `SlotValue` (`value()`, reductions, callbacks). It is made implicitly
from Series, Note, Timeline, Duration, any C++ number (its own dtype) and text,
and read with named methods (`kind`, `is_null`, `as_series`... `to_dbl`,
`to_int`, `to_str`); a wrong-kind or null read raises `pluss::Error` naming
the kind. As on Shelf and Stream there is no indexed access: `at(i)`,
`values()` and `value(i)` are internal, `value()` boxes a one-cell Slot, and a
cell of a longer Slot is picked out first (`slot.slice(i, i + 1).value()`).
Scribble's own code reads cells through `detail::slot_cells/slot_at/make_slot`.
A rank-0 Timeline or Duration cell (a scalar fill) is made rank 1 where cells
are made, so `fillnull(pluss::duration::nanos(0))` no longer breaks printing.
The Sphinx pages that show `Slot::Value`/`std::monostate` are updated with the
docs pass.

## Level 2: DataFrame vs Catalog vs Registry

Implementation order after the 1D gate: establish raggedness rules and method
parity in Catalog first. Catalog uses DataFrame only for rectangular,
type-compatible fast paths; its general ragged path preserves each Stream's
domain and dispatches typed work to Shelf. Put alignment, observation-state,
kind, and operation-family planning in shared `PlussMic/src/common` policy
utilities, along with reusable domain and selection helpers. Registry performs
mixed-kind bookkeeping, then uses those same plans and delegates compatible
operations to Catalog. It must not maintain separate raggedness semantics.
The decisions and acceptance gates are in
[`ARCHITECTURE_BLUEPRINT.md`](ARCHITECTURE_BLUEPRINT.md).

DataFrame has 201 pages. Catalog lacks 122 of them by name, Registry lacks 144.
The kindle and scribble classes also have pages DataFrame does not (these are
nature additions, not gaps): Catalog `keys entries eloc nkeys nentries merge
reduce match_keys keywords similarity tfidf stats ...`; Registry `fields
fieldaxis sloc nstate morph keep prune profiles ...`.

Gaps to carry over (grouped; nothing in raggedness blocks them unless noted):
- Arithmetic and comparison: `add sub mul div ... eq ne lt ... land lor lxor`
  and the `r*` forms, `abs exp log pow round clip`.
- Reductions: `all any count prod median mode percentiles se skew kurtosis
  describe info_string scan tally`, null counters, `corr corr_with covar matmul`.
- Cumulative and ordering: `cum* cs* arrange rank top bottom duplicated
  drop_duplicates shift interp`.
- Shaping: `assign insert extend lengthen place put put_ update reorder
  reshuffle shuffle rand repeated stack unstack pivot pivot_table transpose
  unsqueeze zoom mask conform unify copy equals`.
- Metadata: `dtypes ptypes labels features feataxis nfeatures ncases height width
  title title_` (partly nature: Catalog is keyed by entry, not feature).
- Relational and SQL: `sql prep_sql query`, `contingency observe factor
  case_study`.
- Higher-order: `flow fold`, `aggregate`.
- Bridges: `kindelize`.

Catalog parity checkpoint: scalar `add`, `radd`, `sub`, `rsub`, `mul`, `rmul`,
`div`, `rdiv`, `pow`, `rpow`, `round`, scalar/text `eq`, `ne`, `lt`, `gt`, and the four cumulative operations now
delegate directly to their numeric Streams. They keep each key's length,
label, validity, and kind; nonnumeric Streams pass through. `tabelize` now
gathers typed payloads for reordered and padded entries, with an identity
handle path when no gathering is needed. The remaining arithmetic, comparison,
axis-wide cumulative, and shape operations above are still open; this is not
a claim of full Catalog parity.

Catalog also has nature-specific `isnull(policy)`, `isabsent()`, `notnull(policy)`, and
`fillabsent(double)`. The predicates produce dense Bool keys over the outer
entry domain, matched by label when all keys are labeled and by position
otherwise. `fillabsent` extends numeric keys to that domain,
filling only positions without a source cell; an existing null stays null.
This differs from `fillnull`, which acts on existing null cells only. Registry
needs the same three-state contract after Catalog's implementation is settled.

Registry additionally lacks (relative to DataFrame, and Catalog has them):
`astype bfill ffill count_kinds filter group info join max mean min plot plot3d
query scribbelize select sort std sum transform ts var where`.

Decisions: SQL over ragged and heterogeneous frames (probably through
`tabelize()`/`kindelize()` bridges with a documented drop/pad rule);
`transpose`/`pivot` over ragged data (output is ragged, valid).

## Level 3: Atlas vs Archive vs Axel

Audit by behavior, not the spelling of family-specific names. A strict cube
that all three families can represent must give the same selection, ordering,
rank, labels, null handling, and error behavior. Archive extends depth
reductions to ragged Catalog slices; Axel additionally handles mixed Slot
values. `Atlas::map`, `Archive::map`, and `Axel::map` are value-wise;
`map_frames`, `map_catalogs`, and `map_registries` are the separate whole-slice
operations. Differential checks cover value mapping, depth-label alignment,
and numeric depth sums on representable cubes.

Archive has coordinated sum, mean, min, max, variance, and standard deviation
across depth, plus explicit conversion to Atlas. Axel now has named numeric
depth reducers with mixed-kind field bookkeeping. Axel also reports ragged
shape bounds, selects depth by text/integer/timestamp label, and reorders
whole registries with their labels. Mixed-kind depth labels are accepted for
lookup and alignment; sorting requires one comparable label kind. Its broader
selection contracts remain open. Scribble plotting is outside the current surface: Table and Kindle own plotting while mixed-kind plotting semantics are undecided. Axel now has a native versioned snapshot for mixed cells, ragged registries, labels, and Registry policies. Archive plotting now separates each
Catalog's entry alignment from cross-depth label or positional grid alignment
for surface and wireframe plots. Named keys must be present in every Catalog by
default; an explicit gap policy preserves depth slices where a key is absent,
provided it exists in at least one Catalog. Atlas remains the specialized strict-cube path;
the current labeled Archive depth reduction is measurably slower. The stack
benchmark records strict and sparse panel baselines so a future optimization
must show a real gain before it is retained.

## Next steps

1. Continue the 1D differential matrix method by method. For each shared name,
   compare signatures, kind requirements, output shape, null and nonfinite
   handling, ordering, and errors. Preserve the five Slot structural exclusions.
2. Use the common 2D domain and alignment primitives in Catalog, then add
   policies and methods by operation family. Verify each dependent Stream
   operation against Shelf before using it in a 2D path.
3. After Catalog's ragged behavior is established, let Registry reuse those
   plans after mixed-kind bookkeeping, delegating compatible work to Catalog
   and other typed batches to Slot.
4. Bring the 2D and 3D documentation into line with the verified contracts.
