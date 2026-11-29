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

One-dimensional values have one cell at every position from zero to `size()-1`.
Uneven field lengths and structural absence belong to Catalog and Registry, not
Stream or Slot. A Slot cell contains exactly one scalar Pluss value or null; its
kind can differ from the next cell's kind. Public operations retain common names
such as `add` and `cumsum`, return their own family, and report invalid input
with `pluss::Error`.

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
- Stream delegates compatible operations directly to Shelf and wraps the result
  as Stream, preserving the documented label and metadata rules.
- A homogeneous Slot delegates directly to Shelf and wraps the result as Slot.
  A mixed Slot validates the operation's kind rule, groups compatible values as
  needed, delegates directly to Shelf, and scatters results back to cell order.
  There is no Slot-through-Stream detour.
- Catalog delegates rectangular, compatible operations to DataFrame. When a
  ragged domain prevents that fast path, Catalog uses the shared alignment and
  observation policies to coordinate batches of Stream operations. Stream is
  its typed 1D execution engine; Catalog owns the 2D plan and reassembles the
  result. Reuse vectorized Stream and Shelf kernels rather than making a
  per-cell 2D implementation.
- Registry first performs mixed-kind and structural bookkeeping. It delegates
  compatible ragged operations to Catalog; for work Catalog cannot represent,
  Registry uses the same shared policies to coordinate batches of Slot
  operations. Slot is its mixed 1D execution engine. Registry reassembles the
  fields and observation domains without copying Catalog or Slot kernels.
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

Before 2D methods grow, centralize the decisions in focused common policy
files, with declarations in `*.h` and non-template implementations in `*.cpp`:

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
   `pluss::Error` for unsupported operations. Update the parity audit from
   name gaps to semantic contracts.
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
   gaps, labels, row relationships, and identity fast paths. Do not impose
   sparse overhead on rectangular DataFrame.
4. **Mixed Slot storage.** Retain the present hybrid while benchmarking
   direct, Shelf-backed, and compact tagged paths for construction, scans,
   arithmetic, access, slicing, and mutation on each platform. Tune only from
   measured workloads; preserve the public value interface and copy-on-write
   behavior.
5. **Three-dimensional parity.** Extend the same domains and policies through
   Atlas, Archive, and Axel, including depth alignment and lossless persistence.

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
