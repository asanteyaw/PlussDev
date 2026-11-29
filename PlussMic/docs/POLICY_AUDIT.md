# PlussMic operation-policy audit

Status: design inventory, not a change of public defaults. Source: the local
`data_manip_design_QA.md` discussion, especially its operation-family sections
and final matrix. The discussion supplies useful *questions*; PlussMic's own
Table, Kindle, and Scribble contracts determine the answers. The 1D parity gate
comes before any new 2D implementation.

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
physical representation. These are **design checks**, not an instruction to
replace the already working CodeM/CodeN/CodeH storage and MSharp ownership.

For each proposed storage change, compare current behavior and measure
construction, retained memory, sequential scans, random access, mutation,
alias isolation, and cross-platform builds. A 1D method should keep delegating
to Shelf while this evidence is gathered. A packed bitmap/domain or untyped
allocation layer is justified only when its ownership and performance case is
clear; `std::variant` at the *column* boundary is not the same cost as a
variant in every cell.

## Operation-family checks

| Family | Substance to adopt or adapt | PlussMic check before 2D code |
| --- | --- | --- |
| Unary and scalar | Preserve positions; distinguish null propagation from explicit fill; choose kind/result dtype. | 1D Shelf delegation must keep Stream labels, Slot nulls, and return family. |
| Binary arithmetic and comparison | Separate alignment, matching, broadcasting, kind promotion, and unmatched-state behavior. | Compare current Shelf/Stream behavior and `RaggedPolicy::Elementwise`; choose 2D default deliberately. |
| Logical | Three-valued truth rules can differ from blanket null propagation. | Establish truth table for value/null/absent before `land`/`lor`/`lxor` parity. |
| Reductions | Column scope differs from row scope; specify `min_count`, `ddof`, empty identities, and valid counts. | Reuse Shelf statistics and Catalog reduce options; test all-null and empty inputs. |
| Scans | Preserve order/domain; choose null skip versus propagation and state after null. | Complete Stream/Slot `scan` parity, including null masks and mixed kinds. |
| Windows | Observation-count versus logical-position versus time-range basis; closure, center, minimum support. | Reuse Shelf `WindowOptions`; avoid claiming time windows equal count windows. |
| Shift and diff | Specify whether values, positions, or labels move and where nulls appear. | Complete 1D shift tests; 2D output domain must be explicit. |
| Selection and filtering | Row-coherent versus independent scope; null/absent mask reject, accept, or error; label retention. | A 1D mask has no absent cell; 2D aligned masks can. Share selection plan. |
| Conditional | Target domain, mask unknown, replacement kind, and unmatched replacement. | `where` must preserve target identity unless a named alignment says otherwise. |
| Missing-data edits | `fillnull`/`fillnan` preserve domain; `fill_absent` can grow it; drop rules and fill limits differ. | Keep 1D null/nonfinite semantics separate; no 1D `fill_absent`. |
| Sorting | One stable permutation for frame rows; separate null and absence placement; optional index reset. | 1D `arrange`/`sort` parity precedes frame sorting. |
| Deduplication | Scope, first/last/none, and equality of null, NaN, and absence need independent rules. | Test 1D distinct/duplicated first; record 2D missing equality before implementation. |
| Grouped operations | Missing key drop/separate/error, group order, and agg/transform/filter/apply output shape. | Reuse reduction contracts; absent field values are not invented group members. |
| Statistical relationships | Pairwise versus listwise valid observations, paired means, `ddof`, minimum support. | Complete 1D `corr`/`covar` semantics; do not imply pairwise covariance is always PSD. |
| Combining and joins | Concat and relational join have different contracts; align axes, validate cardinality and duplicate keys. | Default null/absent key matching needs a separate decision; joins cannot use binary arithmetic defaults. |
| Reshaping | Transpose, melt, stack, and reindex need kind and absence output rules. | Mixed transpose may need union kind or rejection; never stringify silently. |
| Mutation | Replace/update/extend/strict mode, matching, type rule, domain growth, copy-on-write. | Sparse insertion does not imply creating valid intervening values. |
| Persistence | Preserve payload, validity, domain, order, labels, and kind without silent loss. | Round-trip null and absence distinctly; report lossy formats. |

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

## Centralization without a giant policy object

Keep `RaggedPolicy` as the existing Kindle boundary and convert its options
through one adapter into shared plans. Start with alignment, observation, and
kind primitives. As an operation family is implemented, place its reusable
decision logic in a focused `*Policy.h/.cpp` or nearby common module: selection,
ordered operations, missing data, grouping/joins, statistics, reshape, and
mutation. One planner may reuse another's domain map; it should not duplicate
domain matching. The method executes a typed Shelf kernel or a grouped Slot
kernel and wraps/scatters the result. This retains direct Shelf delegation for
1D and a contiguous fast path for rectangular Table.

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
- Persistence round-trips domain and validity; copy-on-write isolates aliases.
  Benchmarks check the rectangular identity path and representative ragged and
  mixed workloads before replacing storage or dispatch.
