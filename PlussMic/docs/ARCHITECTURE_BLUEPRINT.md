# PlussMic architecture blueprint

Status: adopted design direction, implemented in stages. The Table family is the
semantic benchmark for operations that apply to all three families. This document
specifies the common model; it does not claim that every operation already follows it.

## The three levels

| Level | Typed, rectangular | Typed, ragged | Mixed, ragged |
| --- | --- | --- | --- |
| One-dimensional | Shelf | Stream | Slot |
| Two-dimensional | DataFrame | Catalog | Registry |
| Three-dimensional | Atlas | Archive | Axel |

Use each family's own language in contracts and documentation: **Catalog keys
are columns and entries are rows**; **Registry fields are columns and states
are rows**. Table uses features and cases. The target public axis types are
`kindle::Axis::{Key,Entry}` and `scribble::Axis::{Field,State}`; Table already
has `table::Axis::{Feature,Case}`. An axis is a reusable direction for
selection, ordering, reduction, and other operations, rather than a
reduction-specific type. Kindle now uses `Axis::Entry/Key` for its first
Catalog reduction methods; apply the same axis vocabulary as 2D parity grows.

One-dimensional values have one cell at every position from zero to `size()-1`.
Uneven field lengths and structural absence belong to Catalog and Registry, not
Stream or Slot. A Slot cell contains exactly one scalar Pluss value or null; its
kind can differ from the next cell's kind. Public operations retain common names
such as `add` and `cumsum`, retain their family when dimensionality is
preserved, and report invalid input with `pluss::Error`.

### Dimensional return contract

An **axis reduction** removes exactly one dimension; a **dimension-raising
expansion** adds exactly one. The result remains in the same Table, Kindle, or
Scribble family. This rule concerns dimensionality, not merely a change in
element count. A window, grouped aggregate, or resample that retains its axis
is a dimension-preserving operation with its own result contract.

| Family | 1D reduction → scalar | 2D reduction → 1D | 3D reduction → 2D |
| --- | --- | --- | --- |
| Table | Shelf → ShelfValue | DataFrame → Shelf | Atlas → DataFrame |
| Kindle | Stream → StreamValue | Catalog → Stream | Archive → Catalog |
| Scribble | Slot → SlotValue | Registry → Slot | Axel → Registry |

Dimension-raising expansion follows each row in reverse. Axis names describe
what is consumed: `Catalog::sum(Axis::Key)` consumes keys and returns a Stream
indexed by entries; `Catalog::sum(Axis::Entry)` consumes entries and returns a
Stream indexed by keys. The equivalent Registry axes are Field and State.
Preserve the surviving axis's identities and null/absent semantics.

The current implementation only partly follows this rule. Shelf, Stream, and
Slot scalar reductions and the first Catalog axis reductions follow it; other
2D and 3D reductions still need a coordinated source, tests, examples, and docs
migration and an explicit release compatibility note.

## Four independent questions

1. **Physical storage:** where are payloads, validity bits, and labels held?
2. **Observation domain:** at which logical positions does a field exist?
3. **Operation policy:** how are domains, nulls, kinds, and ordering treated?
4. **Execution:** which typed kernel runs, and can it avoid copies or alignment?

An existing observation can be valid or null. An observation outside a field's
domain is absent. NaN and infinities are numeric values, not nulls or absence.
Relational "no partner" is a provenance fact that can materialize as a null; it
must not erase the distinction between an input null and an absent input.

| State | Domain contains position | Validity | Meaning |
| --- | --- | --- | --- |
| Value | yes | valid | One payload, including possible NaN or infinity |
| Null | yes | invalid | Existing observation without a value |
| Absent | no | not applicable | No observation at that position |

For a frame, each field is conceptually `(name, domain, payload, validity,
kind/dtype)`. Rectangular Table is the fast case where every field shares one
dense domain. A mixed Slot additionally has per-cell kind information.

## Storage and delegation

- Keep the column-level variant in Shelf and Stream. It selects one typed Pluss
  payload for the whole column and is not the per-cell variant cost described in
  the design discussion.
- Stream delegates compatible operations directly to Shelf and wraps
  dimension-preserving results as Stream, preserving the documented label and
  metadata rules. Axis reductions wrap ShelfValue as StreamValue.
- A homogeneous Slot delegates directly to Shelf and wraps
  dimension-preserving results as Slot; axis reductions produce SlotValue.
  A mixed Slot validates the operation's kind rule, groups compatible values as
  needed, delegates directly to Shelf, and scatters results back to cell order.
  There is no Slot-through-Stream detour.
- Catalog delegates rectangular, compatible operations to DataFrame. When a
  ragged domain prevents that fast path, Catalog uses the shared alignment and
  observation policies to coordinate batches of Stream operations. Stream is
  its typed 1D execution engine; Catalog owns the 2D plan and reassembles the
  result. Reuse vectorized Stream and Shelf kernels rather than making a
  per-cell 2D implementation.
  An axis reduction unwraps the one-dimensional result as Stream.
- Registry first performs mixed-kind and structural bookkeeping. It delegates
  compatible ragged operations to Catalog; for work Catalog cannot represent,
  Registry uses the same shared policies to coordinate batches of Slot
  operations. Slot is its mixed 1D execution engine. Registry reassembles the
  fields and observation domains without copying Catalog or Slot kernels.
  An axis reduction returns Slot.
- At 3D, Archive coordinates Catalog operations for every Archive, including
  ones whose slices happen to form a strict cube. Users who know their data
  are a strict aligned cube choose Atlas directly for its specialized speed.
  Axel should perform mixed-kind bookkeeping first, then delegate representable
  work to Archive; otherwise it
  coordinates Registry operations. Share depth alignment and observation
  policies instead of making a separate ragged-panel engine for each family.
  Plot grids use two distinct alignment stages: Catalog rectangularization
  within each depth slice, then `pluss::mic::Policy::PlotDepthAlignment` across
  the selected slices. The latter chooses label or positional matching and an
  outer, inner, anchored, or strict entry domain. The separate missing-key
  choice defaults to an error; its explicit gap mode keeps the depth position
  and supplies only temporary nonfinite plot values for a missing whole key.
  Entry alignment must not invent a key in the stored Archive.

3D parity is behavioral, not a spelling exercise. For an operation shared with
Atlas, Archive and Axel must preserve Atlas's selection, ordering, output rank,
labels, null and nonfinite handling, and error contract on inputs Atlas can
represent. Archive extends that behavior to ragged key and entry domains;
Axel extends it to mixed kinds through explicit bookkeeping and policy. A
different family name such as `keys` versus `features` counts as the same
operation when it has the same meaning. Verify shared behavior with
differential tests on equivalent strict-cube inputs, then add tests for each
family's extra domains. Do not add duplicate aliases solely to match names.
For example, `map` is value-wise in all three families; Archive's
`map_catalogs` and Axel's `map_registries` are separate whole-slice operations.
Archive should batch Catalog work by key and reuse each depth alignment plan
across compatible operations; Axel should group compatible field kinds and
batch Registry or Archive work before reassembly. Benchmark repeated scans,
reductions, conversion, and memory use on strict and ragged panels. Optimize
coordination overhead without replacing delegation with per-cell 3D loops.
The current Archive reducer gathers Streams by key and delegates the aligned
reduction to Catalog. This is one shared path for sum, mean, minimum, maximum,
variance, and standard deviation. Registry field lookup uses `string_view`
without allocating a temporary string, and Axel's frame traversal reads
Registry handles by reference. A sparse key-first gather was measured and
rejected because it was slower on an eight-key panel and no faster on a
128-key panel. The labeled depth reduction remains slower than Atlas on a
strict cube; further alignment-plan reuse needs measurement before claiming
parity in throughput.

Delegation does not require a public `tabelize()`/`kindelize()` round trip.
Use the shared domain plan and existing typed payload handles directly when
the receiving engine can represent them. Materialize padding, reorder values,
or change kind only when the requested operation actually requires it. A
rectangular identity mapping must preserve typed storage and validity without
text conversion or per-cell reconstruction. Keep public interop methods as
explicit conversions; they may reuse the same fast plan, but an operation
should not convert to another family and back merely to reuse a kernel.
Benchmark identity, aligned-label, ragged-padded, and mixed-kind paths for
allocations, retained memory, and elapsed time before calling delegation fast.
The current Catalog `tabelize` identity path shares typed payloads; other
conversion and 3D delegation routes still need this audit and measurement.
- Keep `Slot::Value` as the public value boundary. The current hybrid keeps
  direct values for small or materialized Slots and compact kind-tag/offset
  references with typed child buffers for larger ones. The measured
  [Slot storage benchmark](SLOT_STORAGE_BENCHMARK.md) shows a large retained
  memory advantage before scalar traversal and a severe cold-read/full-scan
  penalty for packed cells; the 32-cell switch is provisional. Favor grouped
  typed work over repeated scalar materialization and remeasure construction,
  access, mutation, and mixed workloads before tuning the switch or storage.
- An untyped owning buffer with typed access is a possible *internal* allocation
  tool, not a replacement for typed operations. Alignment, lifetime, ownership,
  copy-on-write, and external-memory rules must be proven before using it.

## Domains and alignment

The first 2D implementation stage now provides `ObservationDomain` and
`AlignmentMap` in `src/common`. Dense and range mappings stay implicit; sparse
positions represent interior absence; label matching uses an explicit gather.
Catalog's `tabelize` alignment uses these mappings, and `RaggedLayout` uses the
same domain locator. Validity is applied only after locating an observation.
This establishes a shared primitive for Catalog and Registry; it does not yet
make all Catalog methods sparse-domain aware.

Start with dense, range, and sparse-position domains. Preserve the existing
length/offset path as the dense fast path. Interior gaps require a sparse
domain; unequal lengths alone are not a complete ragged model. A bitmap domain
and rank/select index are later benchmark-driven options.

An alignment plan maps each output position to an optional physical position
in each input. Identity and regular-range plans remain implicit; do not
allocate identity vectors. A shared planner supplies binary operations,
selection, joins, and row-coherent transformations. Sorting a frame by a field
applies one permutation to every field and preserves the relationships among
observations. Sorting each field independently is a separate operation.

Initial duplicate-label contract: reject ambiguous label matching with
`pluss::Error`; design mappings so repeated physical positions can be supported
later. Do not silently choose Cartesian or occurrence matching.

## Policy vocabulary and coverage

Reuse and reconcile the existing Kindle `RaggedPolicy` and Table options before
adding public options. Put shared semantic primitives in a PlussMic common
module. Use narrow, composable option types by operation family rather than one
universal options struct. Keep simple calls such as `a.add(b)`; advanced
overloads state only choices relevant to that operation.

[POLICY_AUDIT.md](POLICY_AUDIT.md) reconciles the discussion's earlier
22-family inventory with its later consolidated matrix and checks every family
against PlussMic's own types and existing rules. It is a
decision inventory, not an instruction to copy proposed defaults. In
particular, 1D Stream and Slot have no structural absence; that state belongs
to their 2D owners. The audit records matching, broadcasting, scope, output
domain, ordering, duplicates, window/shift bases, group and join keys,
reshaping, index/reindex, sampling, calendar/time, conversion, callbacks, and
mutation in addition to alignment, observation state, and kind. A proposed
family does not imply that PlussMic already exposes every named operation.

### Implementation checkpoint before 2D parity

The discussion's operation families and physical-storage proposals are in the
linked audit. Coverage here means **recorded for a PlussMic decision**, not
implemented or adopted as a public default. The current implementation is:

| Contract | Current state | Remaining work |
| --- | --- | --- |
| Value, null, and absent | `ObservationState` distinguishes them; NaN and infinity remain values. | Apply participation and error rules per operation. |
| Physical row domain | `ObservationDomain` supports dense, range, and sparse positions. | Integrate sparse/interior gaps through Catalog and Registry methods. |
| Input mapping | `AlignmentMap` supports implicit positional and explicit gather maps; Catalog conversion uses it. | Centralize multi-input output-domain planning, label matching, anchored domains, and duplicate-label rejection. |
| Ragged options | `pluss::mic::Policy::Ragged` owns existing operation defaults and validation; Kindle adapters exist. | Reconcile every older option and dispatch path, including unsupported combinations. |
| Kind and result type | Existing Shelf, Stream, Slot, and Catalog kernels make local decisions. | Central kind compatibility and promotion plan; no silent mixed text conversion. |
| Family decisions | The audit records selection, masks, ordered work, missing edits, grouping, joins, statistics, reshape, indexing, sampling, time, conversion, callbacks, mutation, and persistence. | Implement focused planners as those method families enter 2D parity; share domain/state/kind primitives instead of duplicating rules. |
| Dimensional returns | 1D scalar reductions and six Catalog reductions follow the rank rule. | Migrate remaining 2D and 3D reducers and their callers. |

The new Catalog and Registry unary `abs`, `clip`, `log`, and `exp` methods are
an initial method slice, not proof of a completed policy layer. No method
family is complete until its domain, observation, kind, shape, and error
contracts are implemented and tested. The audit's open decisions must be
settled for each family before claiming its parity.

Before 2D methods grow, centralize the decisions in focused common policy
files, with declarations in `*.h` and non-template implementations in `*.cpp`:

Shared decisions belong in `pluss::mic::Policy`; rules specific to one family
belong in that family's `Policy` namespace and call shared planners rather
than copying them. Table, Kindle, Scribble, and Bundle should see the same
shared domain and observation contracts. Build the shared primitives first,
then add focused family policies with the methods and tests that need them.

- `AlignmentPolicy`: choose the output domain, resolve positional or label
  matching, and produce reusable input mappings. Identity alignment must stay
  implicit, with no per-row allocation on rectangular inputs.
- `ObservationPolicy`: decide how each operation treats value, null, absent,
  NaN, and infinities. It must not conflate absence with a stored null.
- `KindPolicy`: validate operand kinds and permitted promotion. In particular,
  mixed text must never be silently converted to a number.
- Family planners: centralize selection/masks/bounds, ordered scans/windows/
  shifts, missing-data edits, grouping and joins, statistics, reshaping,
  indexing, sampling, calendar/time matching, dense conversion, callbacks, and
  structural mutation when each family is implemented. Keep their public
  options narrow and map them onto the shared primitives. Do not add one
  universal policy object or a parallel replacement for `RaggedPolicy`.

Keep operation-family choices such as reduction `min_count`, sort null placement,
and fill limits in their existing narrow option types. Reconcile `RaggedPolicy`
with these shared rules instead of duplicating its decisions. DataFrame,
Catalog, and Registry methods should ask the policy layer for a plan and then
execute typed kernels; they should not each reimplement alignment or state
semantics. A policy plan owns no payload and keeps the rectangular fast path.
Use one central mixed-Slot batch/scatter helper for compatible length-preserving
operations; reductions and row reordering use separate result contracts.

Every 2D method should declare five internal contracts before dispatch:
**domain and row identity**, **value/null/absent/nonfinite participation**,
**kind and result dtype**, **output shape**, and **error behavior**. The
operation family also determines whether columns act independently or rows
move coherently. Broadcasting specifies scalar/singleton/axis constraints;
it is not an automatic consequence of ragged alignment. Lookup bounds are
separate from absence at a valid row. Incompatible or invalid operations raise
`pluss::Error`; an operation may produce a null or IEEE value only when its
documented contract explicitly permits it.

Keep the operation trait record internal and small: family, arity, domain
preservation, alignment requirement, state/kind rules, purity, ordering, and
eligibility for SIMD/parallel/chunked execution. A planner can select a fast
kernel without moving the semantic decision into each method. Floating-point
reassociation and callback side effects need their own permissions; a
mathematically associative operation does not automatically permit either.

| Operation family | Domain rule | Null rule | Absence rule | Scope |
| --- | --- | --- | --- | --- |
| Unary and scalar | preserve input | propagate unless specified | preserve | per field |
| Binary arithmetic | align by documented default | propagate | preserve as absence until explicitly materialized | paired fields |
| Column reduction | input field | skip by default, subject to `min_count` | not applicable | independent |
| Row reduction | aligned frame domain | skip by default | skip by default | row-coherent |
| Scan | preserve input | method-specific skip/propagate | preserve | ordered field |
| Filter | selected domain | predicate rule explicit | never invent values | row-coherent by default |
| Sort | permute domain | explicit null placement | preserve | row-coherent by default |
| Persistence | preserve all states | preserve | preserve | lossless |

This is a short summary. The linked audit covers the other families and the
method-specific choices, including Kleene logic, paired statistics, group-key
nulls, join cardinality, heterogeneous transpose, index identity, calendar
matching, conversion loss, and domain growth.

### Agreed Catalog reduction baseline

For a cross-key reduction (target API `ct.sum(Axis::Key)`), align entries by
position from the head, use the outer/longest entry domain, and reduce only
keys with an existing, valid numeric observation at each entry. An absent key
entry contributes nothing. An existing null is skipped by the current default;
a NaN remains a numeric value and follows the operation's nonfinite rule.
The same participation rule applies to `mean`, `min`, `max`, `var`, `std`, and
`count`, subject to each statistic's support and `ddof` requirements. For
example, keys A=`[1,3]`, B=`[1]`, C=`[4,7,2]` produce cross-key sum
`[6,10,2]`, count `[3,2,1]`, and mean `[2,5,2]`. A sample variance at the
third entry is null because only one key contributes.

`ct.sum(Axis::Key)` returns the reduced **Stream**, with entry identities.
`ct.sum(Axis::Entry)` reduces down each key independently and returns a Stream
with key identities, analogous to Table's case-axis reduction. The no-argument
call defaults to **Entry**. These first Catalog reducers have completed their
return-shape migration; the same rule still needs applying to other 2D methods.

The existing `CatalogReduceOptions` allows inner/outer/strict domain choice,
positional or label matching, null propagation, minimum contributing keys,
head/tail positional alignment, a single scalar fill where supported, and a
sample/population variance switch. A **per-key statistic fill** (for example,
each key's own mean before the reduction) is a desired opt-in, not an
implemented option. Design it as a focused preparation rule with clear null,
NaN, and empty-key behavior; keep it out of the default path and avoid
mandatory rectangular padding. New overrides should compose through the
shared planner and retain the no-padding typed fast path whenever possible.

Central policy vocabulary should use separate scoped enums for separate
questions: `Alignment` (`Outer`, `Inner`, `Left`, `Right`, `Strict`), matching
(`Position`, `Label`), positional anchor (`Head`, `Tail`), null handling,
absence handling, nonfinite participation, kind compatibility, output domain,
and operation scope. `Left`/`Right` apply to two-operand alignment; a reduction
across many keys needs an explicit anchor key instead. Every operation accepts
only meaningful enum values and raises `pluss::Error` for unsupported
combinations. The shared internal vocabulary should adapt existing
`Align`, `AlignBy`, and `RaggedPolicy`, with narrow public options for each
operation family, rather than duplicating them or constructing one universal
options object. Per-key fill, nonfinite handling, and additional type rules
remain implementation proposals, not existing user options.

These are design contracts, not blanket changes to established defaults. Before
changing a public default, compare current Table, Kindle, Scribble behavior and
write migration notes. The source discussion gives conflicting defaults in a
few places; this table is the starting point for a single PlussMic decision.
For example, `RaggedPolicy::defaults(Elementwise)` currently turns an absent
operand into a null, whereas the discussion's native-ragged matrix proposes
preserving absence. No 2D default changes until the behavior is tested and a
compatibility decision is recorded.
Policies must never force an implicit text-to-number conversion in mixed Slot.

## Implementation sequence and acceptance gates

1. **Formal contracts.** Specify state, kind, row identity, null/absence, and
   method-family defaults. Add focused tests that distinguish a null from an
   absent observation and from a valid NaN. Keep public names and exceptions.
2. **One-dimensional delegation.** Finish direct Shelf delegation for Stream
   and Slot. Verify kind validation, null masks, labels, return family, and
   `pluss::Error` for unsupported operations. Migrate axis reductions to
   StreamValue/SlotValue with all callers, examples, and docs. Update the
   parity audit from name gaps to semantic contracts.
3. **Domains and alignment.** Introduce dense/range/sparse domains in Catalog
   first, then let Registry reuse the same raggedness rules after its mixed-kind
   bookkeeping. Catalog owns the policy and operation parity for ragged Streams;
   Registry must not independently invent a second ragged model. Catalog may
   delegate a rectangular, type-compatible fast path to DataFrame. General
   ragged operations use alignment, observation-state, kind, and operation-family
   plans centralized in PlussMic common policy utilities. Catalog and Registry
   both call those utilities; neither owns a private copy of the rules. Catalog
   dispatches each typed Stream to Shelf kernels, then retains the resulting
   domains. Registry performs its mixed-kind bookkeeping before dispatching
   through the same plans and compatible Catalog operations, or batch Slot
   operations where Catalog cannot represent the cell kinds. Test interior
   gaps, labels, row relationships, and identity fast paths. Migrate Catalog
   axis reductions to Stream, implement Registry reductions as Slot, and
   introduce the reusable family-specific Axis spellings. Do not impose sparse
   overhead on rectangular DataFrame.
4. **Mixed Slot storage.** Retain the present hybrid while benchmarking
   direct, Shelf-backed, and compact tagged paths for construction, scans,
   arithmetic, access, slicing, and mutation on each platform. Tune only from
   measured workloads; preserve the public value interface and copy-on-write
   behavior.
5. **Three-dimensional parity.** Extend the same domains and policies through
   Atlas, Archive, and Axel, including axis reductions to DataFrame, Catalog,
   and Registry, depth alignment, and lossless persistence.

### Three-dimensional panel contract

Archive has two independent forms of raggedness. A Catalog slice may have keys
with different entry counts *within that date*. Separately, Catalog slices may
have different shapes, key sets, or entry identities *between dates*, even when
each slice is rectangular. An options panel commonly has the second form: the
number of contracts or available fields changes between dates. Archive must
preserve both forms, including when they occur together; it must not require
ragged keys inside a Catalog to represent a changing panel. Depth alignment
first chooses the key domain across dates, then aligns entries for each key
without padding unrelated keys. Axel adds mixed cell kinds where needed.
Atlas remains the strict, same-shape, same-schema cube for
already aligned slices, such as simulation paths, fixed grids, image stacks,
and repeated measurements on a stable cohort.

A changing options panel starts as an Archive. If preprocessing makes every
date share the same key schema, entry count, and observation identities, the
user can explicitly convert it with `Archive::tabelize` and a strict alignment
policy. A strict conversion must fail rather than silently pad or discard data.
The resulting Atlas is the specialized representation for repeated dense cube
operations; Archive continues to coordinate Catalog operations when the panel
remains ragged.

Atlas's narrower contract should buy a measurable advantage on equivalent
dense, aligned workloads. Its
current vector of DataFrames and per-slice validation establish semantics but
do not yet guarantee a faster physical layout. Before 3D parity is accepted,
benchmark construction, retained memory, axis reduction, slicing, and repeated
scans on equivalent dense inputs. Optimize Atlas's storage and dispatch where
those measurements show overhead. Archive and Axel may be more efficient on
sparse or varying-shape inputs because no cube padding is required.

Each stage needs behavioral tests, a representative performance baseline, and
reader-facing docs before the next stage depends on it. Property checks should
cover domain preservation, inner/outer alignment, row-coherent permutation,
copy-on-write isolation, and round-trip persistence. Cross-platform builds
remain a release gate.

## Decisions deferred until evidence exists

Duplicate-label matching beyond rejection; heterogeneous numeric promotion;
null behavior for every scan/window; mixed-kind transpose; bitmap-domain
thresholds; an untyped allocation layer; and lazy expression fusion. Semantic
profiles such as native/compatible/strict remain proposals, never a global
mutable switch: if introduced, explicit method options override them and each
profile gets compatibility tests. None of these proposals is required to
establish the common state and alignment model.
