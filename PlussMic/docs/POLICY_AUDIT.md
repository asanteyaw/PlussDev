# PlussMic operation-policy audit

Status: design inventory, not a change of public defaults. Source: the local
`data_manip_design_QA.md` discussion, including its earlier 22-family inventory,
later consolidated families, storage chapters, and final matrix. The discussion
supplies useful *questions*; PlussMic's own
Table, Kindle, and Scribble contracts determine the answers. The 1D
method-name gate is closed, while the shared-signature and behavior audit
remains open. A first, narrow slice of 2D work exists; it does not establish
2D policy or method parity.

## Existing contracts to preserve while deciding

- Shelf, Stream, and Slot each contain one observation per 1D position. A Slot
  cell holds one scalar value or null, and cell kinds may differ. Structural
  absence is a 2D/3D domain issue, not another 1D cell kind.
- `ObservationState.h` distinguishes value, null, and absent. NaN and infinity
  are values. `RaggedPolicy` already chooses domain, alignment, null/absence
  behavior, materialization, loss, and support for Catalog. Its adapters from
  older options must be reconciled, not bypassed.
- Shelf has `AlignOptions`, `StatisticOptions`, `WindowOptions`, rank/null
  rules, and method-specific options. Catalog has `Align`, `AlignBy`,
  `CatalogReduceOptions`, and `TabelizePolicy`. Public method names shared by
  the families remain shared, and invalid inputs raise `pluss::Error`.
- Table's rectangular case must retain an identity/contiguous fast path. A
  general domain planner cannot allocate a row mapping for that case.
- Use Kindle vocabulary: Catalog **keys** are columns and **entries** are rows.
  Use Scribble vocabulary: Registry **fields** are columns and **states** are
  rows. Target reusable axis names are Kindle `Axis::Key/Entry` and Scribble
  `Axis::Field/State`; Kindle's first Catalog reductions now use `Axis::Entry/Key`.
- Axis reductions lower rank by one (Shelf/Stream/Slot to value wrappers;
  DataFrame/Catalog/Registry to Shelf/Stream/Slot;
  Atlas/Archive/Axel to DataFrame/Catalog/Registry). Dimension-raising
  expansion reverses this map. Window/group/resample operations retaining
  their axes are separate contracts. The first 1D and Catalog methods have
  migrated; other 2D and 3D methods still need the same coordinated migration.

## Shared questions

| Dimension | PlussMic question | Initial position |
| --- | --- | --- |
| Alignment | What output positions/labels exist? | Reuse current options; plan identity/range/gather/sparse mappings centrally. |
| Matching | Position or label? What if labels repeat? | Preserve explicit current choice; reject ambiguous duplicates initially. |
| Observation | Does null, absence, NaN, or infinity participate? | Decide separately; no automatic conflation. |
| Scope | Do rows move together or fields independently? | Row-coherent for relational frame operations; independent only when named. |
| Broadcasting | Scalar, singleton, axis, or none? | Only documented modes; never infer a ragged Cartesian expansion. |
| Kind | Strict, compatible, promoted, or parsed? | Use typed kernels; no silent mixed text-to-number conversion. |
| Output | Original, aligned, selected, compact, or expanded domain? | Record per operation; preserve labels unless reset explicitly. |
| Ordering | Original, key-sorted, or stable permutation? | Keep row relationships and make null/absence placement explicit. |
| Duplicates | Reject, occurrence, or Cartesian? | Reject ambiguous label alignment now; design reusable maps for later. |
| Bounds | Is the requested label/position outside the logical domain, or is its cell absent? | A valid row with an absent field is not an out-of-range row. |
| Errors | Reject, produce null, or use an IEEE value for a mathematical or conversion failure? | Choose by operation and dtype; failures raised by PlussMic use `pluss::Error`. |

These are internal semantic dimensions, not fields to put in one public
`OperationOptions`. Existing narrow option types stay the user-facing API.

## Storage and execution checks from the same discussion

The earlier chapters discuss physical policy as well as operation policy. The
relevant choices are: column-oriented typed payloads; a validity mask that is
optional when all values are valid; domain metadata for absent observations;
separate dtype and physical layout; owned buffers versus borrowed views;
copy-on-write for mutation; mutable builders versus fixed allocation identity;
contiguous versus chunked storage; and explicit lifetime rules for external
memory. Numerical, text, boolean, and categorical payloads need not share one
physical representation. Check optional validity masks, packed booleans,
string offsets, categorical dictionaries, alignment, and allocator choice as
separate physical questions. These are **design checks**, not an instruction to
replace the already working CodeM/CodeN/CodeH storage and MSharp ownership.

For each proposed storage change, compare current behavior and measure
construction, retained memory, sequential scans, random access, mutation,
alias isolation, and cross-platform builds. A 1D method should keep delegating
to Shelf while this evidence is gathered. A packed bitmap/domain or untyped
allocation layer is justified only when its ownership and performance case is
clear; `std::variant` at the *column* boundary is not the same cost as a
variant in every cell.

Ownership, copy-on-write, chunking, intrusive pointers, `std::pmr`, and external
memory need explicit lifetime and alias-isolation contracts. Shared typed
buffers are a possible implementation, not a change to public cell semantics.
Execution may select scalar, SIMD, or parallel kernels after semantic planning;
floating-point reassociation, callback side effects, and chunk boundaries must
not silently change results. Lazy fusion is a separate measured optimization.

## Operation-family checks

| Family | Substance to adopt or adapt | PlussMic check before 2D code |
| --- | --- | --- |
| Metadata and inspection | Distinguish physical element count, logical domain size, null count, absent count, shared physical memory, and column lengths. | Confirm `size`, field sizes, row bounds, and raggedness against actual domains; do not infer outer-domain size from maximum field length. |
| Unary and scalar | Preserve positions; distinguish null propagation from explicit fill; choose kind/result dtype. | 1D Shelf delegation must keep Stream labels, Slot nulls, and return family. |
| Binary arithmetic and comparison | Separate alignment, matching, broadcasting, kind promotion, unmatched-state behavior, and invalid math behavior. | Compare current Shelf/Stream behavior and `RaggedPolicy::Elementwise`; choose 2D default deliberately, including divide-by-zero and failed conversion. |
| Broadcasting | Scalar, singleton, and explicit field/row-axis broadcast are different operations; raggedness does not imply cyclic or Cartesian repetition. | State shape and axis constraints and reuse the binary alignment plan; test mismatches and singleton values. |
| Logical | Three-valued truth rules can differ from blanket null propagation. | Establish a Kleene truth table for true/false/null and a distinct rule for absent cells before `land`/`lor`/`lxor` 2D methods. |
| Reductions | Column scope differs from row scope; specify `min_count`, `ddof`, empty identities, and valid counts. | Reuse Shelf statistics and Catalog reduce options; test all-null and empty inputs. |
| Scans | Preserve order/domain; define skip versus propagation and whether the accumulator continues after null. | Complete Stream/Slot `scan` parity, including null masks, mixed kinds, and output at a null position. |
| Windows | Observation-count, logical-position, and time/index-range bases differ; specify closure, center, minimum support, and EWM decay clock. | Reuse Shelf `WindowOptions` where they match; test whether gaps count, and do not claim time windows equal count windows. |
| Shift, lag, and diff | Specify whether values, positions, or labels move; distinguish value shift from index shift and define inserted states. | Complete 1D shift tests; 2D output domain and `diff`/`pct_change` participation must be explicit. |
| Selection and filtering | Row-coherent versus independent scope; bounds, null/absent mask rule, and label retention. `head`/`tail` need explicit frame scope. | A 1D mask has no absent cell; 2D aligned masks can. Share selection plan and distinguish out-of-range from absent field cells. |
| Conditional | Target domain, mask unknown, replacement kind, and unmatched replacement. | `where` preserves target identity; `filter` selects a subset; `combine_first` may expand the domain. |
| Missing-data edits | `fillnull`/`fillnan` preserve domain; `fill_absent` creates observations; drop rules, fill limits, and forward/backward/interpolation basis differ. | Keep 1D null/nonfinite semantics separate; no 1D `fill_absent`. Test positional versus label-distance fill and whether domain growth was requested. |
| Sorting and ranking | One stable permutation for frame rows; separate null and absence placement, tie order, rank method, and optional index reset. | 1D `arrange`/`sort` parity precedes frame sorting; row-coherent sorting uses one permutation. |
| Deduplication | Scope, first/last/none, and equality of null, NaN, and absence need independent rules from arithmetic equality. | Test 1D distinct/duplicated first; record 2D missing equality and row subset before implementation. |
| Grouped operations | Missing key drop/separate/error, group order, and agg/transform/filter/apply output shape. | Reuse reduction contracts; absent field values are not invented group members. |
| Statistical relationships | Pairwise versus listwise valid observations, paired means, `ddof`, minimum support, and sample-count provenance. | Complete 1D `corr`/`covar` semantics; pairwise covariance need not be positive semidefinite. |
| Combining and joins | Horizontal concat may retain independent fields; vertical concat offsets domains without false row association. Relational join has separate key matching, cardinality, null/absent keys, and semi/anti/cross modes. | A duplicate-key join may multiply rows; it is not just alignment. Decide defaults separately from binary arithmetic. |
| Reshaping | Transpose, melt, stack, pivot, and explode need kind, identity, and absence rules. | Heterogeneous transpose may reject, promote, or use a mixed output; never stringify silently. Melt can enumerate existing observations; pivot rejects duplicate keys unless aggregation is requested. |
| Index and reindex | Alignment finds correspondence; reindex changes an object's domain. `reset_index` may reset global rows or independently compact fields. | Reuse domain maps; reject ambiguous duplicate labels now and preserve row associations. Design for occurrence/Cartesian matching later. |
| Sampling and top-k | Row-coherent versus independent draws; insufficient population, replacement, seed, weighted-domain alignment, ties, and missing placement. | Share selection and sorting plans; a short field must not silently change the sample size or break paired rows. |
| Time-series and calendar | Independent/union/intersection/explicit calendars; as-of direction and tolerance; exact-match, closed/label/origin/offset, timezone and DST, elapsed versus calendar periods. | Put temporal rules in a focused planner rather than overloading ordinary alignment; test uneven frequencies and boundary cases. |
| Conversion and rectangularization | Strict/outer/inner/positional-pad have different meanings; dense output may need separate presence and validity masks to round-trip. | Do not advertise an unimplemented converter. For formats with shared row counts, preserve domain metadata or explicitly report information loss. |
| User-defined callbacks | Declare scalar/same-domain/subset/arbitrary output shape, scope, ownership, exception behavior, and purity before choosing execution. | Typed column callbacks may reuse Stream/Shelf; mixed row views expose value/null/absent. Arbitrary lengths may remain ragged; side-effecting callbacks are not blindly parallelized. |
| Mutation | Replace/update/extend/strict mode, matching, type rule, domain growth, copy-on-write. | Sparse insertion does not imply creating valid intervening values; aliases must remain isolated. |
| Persistence | Preserve payload, validity, domain, order, labels, and kind without silent loss. | Round-trip null and absence distinctly; report lossy formats and version representation changes. |

The rows are a **coverage ledger**, not a promise that each proposed method or
option already exists. Every implemented method maps to a family and gets a
recorded output-domain, state, kind, identity, and error contract. A family
with no current public method remains a design gate rather than a speculative
API addition.

## Conflicts and decisions still open

1. The discussion's `BinaryOptions` example uses absence-as-null, while its
   final native-ragged matrix uses preserve-absence. Current
   `RaggedPolicy::defaults(Elementwise)` chooses null. Preserve current code
   until tests expose the behavior and the compatibility choice is explicit.
2. The discussion proposes default outer alignment; Shelf defaults to
   positional `AlignBy::Pos`, and Catalog has multiple alignment choices.
   One universal default would erase useful existing semantics. Decide per
   family and operand shape.
3. The discussion proposes `NativeRagged`, `PandasCompatible`, and `Strict`
   profiles. They are **not** an adopted public API. A profile could set
   family defaults later, with explicit options taking precedence and no
   process-wide mutable switch. Compatibility needs its own tests.
4. Reduction identities, scan null handling, mixed numeric promotion, join
   key matching, heterogeneous transpose, and duplicate-label matching are
   method-family decisions, not implicit consequences of the state model.
5. The discussion's untyped allocation, intrusive ownership, bitmap domains,
   chunking, and lazy fusion are performance proposals. Keep typed Shelf
   kernels and the current column-level variant until benchmark and ownership
   evidence supports a change. The packed Slot layout also needs construction,
   access, and mutation baselines before final endorsement.
6. Missing group keys conflict across examples: one defaults absent keys to
   `Error`, while a later table drops them. Null and absent keys require
   independent, tested defaults. Likewise, mask-unknown examples alternate
   between rejection and an error; record one public rule for each method.
7. The discussion sometimes treats an outer domain as the default for all
   binary work, and sometimes treats absence as preserved in that domain.
   These are separate choices. Changing either can alter output length and
   state, so resolve them per operand shape and family with migration notes.
8. Some proposed representations (union columns, masked dense export, calendar
   alignment, compatibility profiles) are capabilities to evaluate, not
   permission to expose an API before its loss, performance, and ownership
   contracts are implemented.

## Two-dimensional decision register

These choices remain open for discussion **before** Catalog gains each
corresponding method. A decision must name the current Table/Kindle/Scribble
behavior, the chosen Catalog default, any Registry difference, and a migration
test; a suggestion in the source discussion is not a default by itself.

| Decision | Alternatives that need an explicit contract |
| --- | --- |
| Binary domain and absence | Positional/label matching; inner/outer/left/right/strict output; preserve absence, materialize null, fill, or error. |
| Field and row broadcast | Scalar, singleton, named axis, or rejection; input label alignment and result shape. |
| Numerical and kind failures | Strict/compatible/promote kinds; error/null/IEEE mathematical result by dtype; no implicit mixed text parse. |
| Reductions and scans | Empty identity, `min_count`, `ddof`, skip/propagate null, and accumulator state after null. |
| Window and lag basis | Existing observations, logical positions, label distance, or time range; closure/center/minimum support/EWM clock. |
| Selection and missing edits | Row-coherent or independent; unknown mask; `head`/`tail` scope; fill-null versus fill-absent growth and fill distance. |
| Ordered and unique work | Stable row permutation, null/absent placement, tie policy, and null/absent/NaN equivalence for deduplication. |
| Group and join keys | Null and absent key behavior independently; group ordering; join cardinality and duplicate-key expansion. |
| Index and reshape | Duplicate-label matching; reset scope; heterogeneous transpose kind; melt absence and pivot duplicate aggregation. |
| Sampling and calendar | Row sampling versus independent fields; short fields/weights; calendar domain, as-of direction, timezone and DST policy. |
| Export and callbacks | Strict/outer/inner/pad conversion; presence/validity retention; callback output domain, lifetime, exceptions, and execution order. |
| Storage and execution | Packed-domain threshold, copy-on-write, chunking, SIMD/parallel reproducibility; benchmark before changing the identity path. |

The cross-key reduction default is **settled**: outer positional alignment
from the head; each entry reduces only keys with an existing valid value.
Absent entries and, by current default, existing nulls contribute nothing.
`[1,3]`, `[1]`, and `[4,7,2]` therefore yield sum `[6,10,2]`. Keep this
default and offer explicit domain, alignment, null, and fill overrides. The
cross-key result is a Stream indexed by entries; the entry-axis result is a
Stream indexed by keys. Catalog `sum`, `mean`, `min`, `max`, `var`, and `std`
have completed this return migration. Keep the no-argument Entry axis default.
Per-key mean padding is a desired opt-in and is not yet implemented; only one
scalar fill exists today. The reduction/scans row above remains open for
statistic-specific support and scan null behavior.

An `Alignment` enum can express `Outer`, `Inner`, `Left`, `Right`, and `Strict`
for operations where they apply. Keep matching (`Position`/`Label`),
head/tail anchor, null rule, absence rule, nonfinite rule, kind compatibility,
and scope in separate scoped enums. `Left`/`Right` refer to two operands;
multi-key reduction uses an explicit anchor key. The public options for a
method expose only valid choices and reject unsupported combinations with
`pluss::Error`. Adapt existing `Align`, `AlignBy`, and `RaggedPolicy` through
the central planner; do not maintain competing policy systems.

### Cross-key reduction opt-ins

| Choice | Existing public path | Extension to design |
| --- | --- | --- |
| Consumed axis | `kindle::Axis::Key/Entry` on first Catalog reducers | Apply the reusable axis to remaining methods; keep Entry the no-argument default. |
| Entry domain | `Align::Outer/Inner/Strict` | Anchor one named key for a multi-key reduction; `Left/Right` only for two-operand plans. |
| Correspondence | `AlignBy::Pos/Label` | Central matching plan for interior gaps and duplicate labels. |
| Positional placement | `RaggedAnchor::Head/Tail` | Explicit label/time-distance rules where needed. |
| Absent key entry | `RaggedEnd::Skip/Null`; optional one `fill_scalar` on the padded path | Per-key fill source (own mean, median, or named value), with defined empty-key behavior. |
| Existing null | `skipnull` true/false | Focused fill/error policies if a method needs them. |
| Minimum support | `min_streams` on the native cross-key path | Specify per-statistic support and result null for insufficient contributors. |
| Variance denominator | `unbiased` true/false | A named `ddof` when the API is migrated. |
| Kind and nonfinite | Cross-key reduction requires Series keys; NaN remains a value | Explicit compatibility/promotion and nonfinite policy only after the numeric contracts and tests exist. |

The option rows are independent decisions. A method accepts the meaningful
subset and rejects impossible combinations; it never silently ignores a
setting. The default outer/head/skip path must remain a direct typed reduction
without padding or a per-entry boxed value loop.

## Centralization without a giant policy object

Keep `RaggedPolicy` as the existing Kindle boundary and convert its options
through one adapter into shared plans. Start with alignment, observation, and
kind primitives. As an operation family is implemented, place its reusable
decision logic in a focused `*Policy.h/.cpp` or nearby common module: selection,
ordered operations, missing data, grouping/joins, statistics, reshape, index,
sampling, time/calendar, conversion, callbacks, and mutation. These are family
modules added when needed, not mandatory files created up front. One planner
may reuse another's domain map; it should not duplicate domain matching. The
method executes a typed Shelf kernel or a grouped Slot kernel and wraps/scatters
the result. This retains direct Shelf delegation for 1D and a contiguous fast
path for rectangular Table. Keep the shared operation trait record internal:
family, arity, output-domain behavior, alignment need, state rule, kind rule,
purity, ordering, and execution eligibility. Mathematical associativity alone
does not authorize floating-point reordering.

## Acceptance checks

- Each 1D shared method returns its own family and matches Shelf for kind,
  values, null mask, label, and error type; mixed Slot outcomes are explicit.
- Value/null/NaN/absent are distinct in 2D; fill-null never grows a domain,
  and fill-absent never overwrites a present value.
- Identity, inner, outer, and strict plans satisfy domain subset/superset
  properties. Duplicate labels fail with `pluss::Error` until supported.
- Selection and sorting keep row relationships; reset labels only on request.
  Mask unknown states, sort null/absence placement, and dedup equality are
  tested independently.
- Window basis/closure, scan null behavior, paired statistical counts, group
  missing keys, join cardinality, and heterogeneous reshape each have focused
  tests before their 2D methods are declared complete.
- Metadata distinguishes physical counts from logical domain counts. Broadcast
  axes and shapes, index/reindex identity, sampling scope and weights, calendar
  boundaries, and UDF output shape have focused tests when those methods exist.
- Dense conversion either preserves presence and validity separately or names
  the exact loss. User callbacks keep ownership and exception behavior clear;
  serial and parallel results match where parallel execution is allowed.
- Persistence round-trips domain and validity; copy-on-write isolates aliases.
  Benchmarks check the rectangular identity path and representative ragged and
  mixed workloads before replacing storage or dispatch.
