#pragma once

// Internal: the one place Registry does its bookkeeping before it delegates (ARCHITECTURE_BLUEPRINT.md, storage and
// delegation). Every Registry method builds results, carries state labels and policies, resolves policies, reaches
// Catalog and gathers rows through these functions; none of it is repeated in a method. Not public API.

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "CodeM/core/Errors.h"
#include "common/FanOut.h"
#include "common/FillValue.h"
#include "common/Policy.h"
#include "kindle/AlignPair.h"
#include "kindle/catalog.h"
#include "scribble/registry.h"
#include "table/Shelf.h"

#include <pluss/tils/kit/parallel.h>

namespace pluss::scribble::detail {

// One field as Registry stores it: its name, its cells and its state labels (none when unlabelled).
struct RegistryField {
  std::string name;
  Slot slot;
  std::optional<pluss::table::Shelf> label{};
};

// Defined with Slot's kind rules (SlotKindPolicy.inc): `base` read as one kind, positions unchanged.
Slot read_kind(const Slot& base, const Policy::Kinds& kinds, std::string_view where);

// The choices a row operation passes to the router.
struct RowsOptions {
  std::optional<pluss::mic::Policy::Ragged> ragged{};  // passed to the call (else carried, else defaults)
  std::vector<std::string> reads{};                     // fields whose values the operation reads
  std::optional<Policy::Kinds> kinds{};                 // passed to the call, for reading mixed fields
  std::optional<pluss::mic::FillValue> fill{};          // a call's own fill for new rows (labels().align)
  bool positions{false};                                // run on positions even when every field is typed
  bool keep_nulls{false};                               // a position the operation nulled stays a null cell (mask), not a fill
};

// One per-field operation (arithmetic with a scalar, cumulative, rank, shift, fills...): no alignment, each field keeps
// its states and labels. The typed fields run through Catalog in one call; a field whose cells differ in kind runs
// its Slot method under the resolved kinds policy (Strict raises, naming the field, when the operation reads kinds).
struct FieldwiseOp {
  std::string where;                                                           // "Registry::add"
  std::function<pluss::kindle::Catalog(const pluss::kindle::Catalog&)> typed;  // the Catalog call
  std::function<Slot(const Slot&, const Policy::Kinds&)> mixed;                // the Slot call, for mixed fields
  bool reads_kinds{true};      // false: the operation moves or compares whole cells and needs no policy
  std::vector<std::string> only{};  // the fields it applies to (every field when empty); the others pass through
};

// One reduction: Axis::State gives each field's own value (a Slot method, run side by side when that pays),
// Axis::Field the Catalog's cross-key reduction over the fields' numbers.
struct ReduceOp {
  std::string where;  // "Registry::sum"
  Axis axis{Axis::State};
  bool skipnull{true};  // false: a field with a missing value gives null
  std::function<SlotValue(const Slot&, const Policy::Kinds&)> state;  // one field, reduced down its states
  std::function<pluss::kindle::Stream(const pluss::kindle::Catalog&)> across;  // the fields at each state
  bool numeric_across{true};  // across fields the cells must be numbers (count may be of any kind)
  std::optional<pluss::mic::Policy::Ragged> ragged{};
  std::optional<Policy::Kinds> kinds{};
};

// One operation between two registries. Fields match by name (a field on one side only is kept unchanged: left fields
// in order, then right-only fields); each pair of fields lines its states up by the ragged policy (passed, else the
// left registry's carried one, else Catalog's default: by label when both are labelled, else by position from the head,
// an absent state staying absent) and then runs the operation. A pair of one-kind fields goes through Catalog in one
// call; a pair with a field of mixed kinds is aligned on positions and runs through Slot under the kinds policy.
struct BinaryOp {
  std::string where;  // "Registry::add"
  std::function<pluss::kindle::Catalog(const pluss::kindle::Catalog&, const pluss::kindle::Catalog&,
                                       const std::optional<pluss::mic::Policy::Ragged>&)> typed;
  std::function<Slot(const Slot&, const Slot&, const Policy::Kinds&)> mixed;
  bool reads_kinds{true};  // false: whole cells are compared (eq, ne) and no kinds policy is needed
};

// What a row operation sees: the Catalog to run on and the key holding each read field's values. `positions` is
// true when field keys hold each field's positions (a registry with mixed fields): an operation that fills new rows
// then fills with kAbsent, and the router puts the real fill in.
struct RowView {
  static constexpr double kAbsent = -1.0;
  pluss::kindle::Catalog catalog;
  std::optional<pluss::mic::Policy::Ragged> passed;
  bool positions{false};
  std::unordered_map<std::string, std::string> reads{};
  bool fills{false};  // the router applies the ragged policy's fills itself
  std::optional<pluss::mic::Policy::Ragged> policy{};
  // The key of `field`'s values in `catalog`.
  std::string key(std::string_view field) const;
};

struct RegistryAccess {
  using Ragged = pluss::mic::Policy::Ragged;
  using FieldFn = std::function<std::optional<RegistryField>(RegistryField)>;
  using RowOp = std::function<pluss::kindle::Catalog(const RowView&)>;

  // -- building and reading ------------------------------------------------------------------------------------
  // A Registry of these fields carrying `from`'s policies (pass an undefined Registry to carry none).
  static Registry make(std::vector<RegistryField> fields, const Registry& from);
  static std::vector<RegistryField> fields(const Registry& registry);
  static const std::optional<pluss::table::Shelf>& label(const Registry& registry, std::size_t i);
  // `out` with `from`'s ragged and kinds policies.
  static Registry carry(Registry out, const Registry& from);

  // -- per-field work --------------------------------------------------------------------------------------------
  // Each field through `fn` (nullopt drops it); labels and policies follow. Structural edits use this.
  static Registry each(const Registry& registry, const FieldFn& fn);
  // A cell transform that keeps every position (the label stays); a changed length raises, naming `where`.
  static Registry values(const Registry& registry, const std::function<Slot(const Slot&)>& fn, std::string_view where);
  // A per-field result on a new domain (distinct, freq, a user map that changes length): labels do not apply.
  static Registry reshaped(const Registry& registry, const std::function<Slot(const Slot&)>& fn);
  // A per-field drop (dropnull, dropnan, ...): `plain` on an unlabelled field; on a labelled one the positions
  // where `dropped(slot)` (a Bool Slot as long as the field) is true leave with their labels.
  static Registry filtered(const Registry& registry, const std::function<Slot(const Slot&)>& plain,
                           const std::function<Slot(const Slot&)>& dropped);

  // One field's cells at `indices`, its labels with them (keep, take on one field).
  static Registry cells(const Registry& registry, std::string_view key, std::span<const std::int64_t> indices,
                        std::string_view where);
  // One field replaced by `grown` (push, concat): new states have no labels, so a labelled field refuses.
  static Registry grow(const Registry& registry, std::string_view key, const Slot& grown, std::string_view where);

  // An operation between two registries, see BinaryOp.
  static Registry binary(const Registry& lhs, const Registry& rhs, const BinaryOp& op,
                         const std::optional<Ragged>& policy, const std::optional<Policy::Kinds>& kinds);

  // A reduction, see ReduceOp.
  static Slot reduce(const Registry& registry, const ReduceOp& op);
  // The numbers of every field as a Catalog (a mixed field through the kinds policy; its other cells are missing),
  // for reductions across fields. `skip_text`: leave non-numeric fields out instead of refusing them.
  static pluss::kindle::Catalog numeric_catalog(const Registry& registry, std::string_view where,
                                                const std::optional<Policy::Kinds>& kinds,
                                                const std::optional<Ragged>& ragged, bool numeric_only, bool skip_text);
  // `fn(field)` for every field, in field order: side by side when that pays (see fan_out), else one after another.
  // A field's error is raised here naming the field, the same either way.
  template <typename Result, typename Fn>
  static std::vector<Result> fan(const Registry& registry, std::string_view where, Fn&& fn);
  // Whether to run per-field work side by side: enough fields and cells to pay for it, the fields too small for a
  // Series operation to spread over the cores by itself (or enough fields to keep every core busy), and no two fields
  // sharing one Slot (its caches are not shared between threads).
  static bool fan_out(const std::vector<RegistryField>& fields);
  // A per-field Registry result (percentiles, mode): `fn` gives each field's Slot.
  static Registry per_slot(const Registry& registry, std::string_view where,
                           const std::function<Slot(const Slot&, const Policy::Kinds&)>& fn,
                           const std::optional<Policy::Kinds>& kinds, bool reads_kinds);

  // A per-field operation, see FieldwiseOp.
  static Registry fieldwise(const Registry& registry, const FieldwiseOp& op, const std::optional<Policy::Kinds>& kinds);

  // -- policies --------------------------------------------------------------------------------------------------
  static std::optional<Ragged> ragged(const Registry& registry, const std::optional<Ragged>& passed);
  static Policy::Kinds kinds(const Registry& registry, const std::optional<Policy::Kinds>& passed);

  // -- delegation ------------------------------------------------------------------------------------------------
  // True when every field holds one kind (plus nulls), so the whole Registry is a Catalog.
  static bool typed(const Registry& registry);
  // True when the field holds one kind (plus nulls): it is a Stream.
  static bool typed(const Slot& field);
  // The Catalog view (typed registries): payloads shared, labels and the ragged policy carried.
  static pluss::kindle::Catalog catalog(const Registry& registry, std::string_view where);
  // Back from Catalog: payloads shared, labels kept, `from`'s policies carried.
  static Registry registry(const pluss::kindle::Catalog& catalog, const Registry& from);
  // A row-coherent operation (selection, order, grouping, reshape, label edits) in two steps. `view` is what the
  // operation runs on: the Catalog view for a typed registry; for a registry with mixed fields, each field as its
  // own positions and labels (plus the values of the fields it reads, kinds resolved by read_kind). `rows` runs
  // `op` on it and brings the result back: a field key's positions gather the field's cells; a key that is not a
  // field (a label made a field) becomes a new field; read-value keys are dropped. Catalog's row engine and
  // policies therefore apply unchanged.
  static RowView view(const Registry& registry, std::string_view where, const RowsOptions& options = {});
  static Registry rows(const Registry& registry, const RowOp& op, std::string_view where,
                       const RowsOptions& options = {});
  // The second step alone: `result` (what the operation made from `view`) as a Registry. An operation with two
  // results (split) runs once and brings each back here.
  static Registry back(const Registry& registry, const RowView& view, const pluss::kindle::Catalog& result,
                       std::string_view where, const RowsOptions& options = {});

  // -- conversions ----------------------------------------------------------------------------------------------
  // A Catalog result's stream as a Slot (labels left with the caller).
  static Slot slot(const pluss::kindle::Stream& stream);
  // A one-kind Slot as a Stream (labels, label sources): a mixed one is read with the kinds policy.
  static pluss::kindle::Stream stream(const Slot& slot, const Policy::Kinds& kinds, std::string_view where);
  // One text per field, in fields() order (ptypes, dtypes).
  static Slot per_field(const Registry& registry, const std::function<std::string(const Slot&)>& text);

  // -- cells -----------------------------------------------------------------------------------------------------
  // The cell `fill` makes in `field` (a number takes the field's dtype when the field is one numeric dtype).
  static detail::SlotCell cell(const pluss::mic::FillValue& fill, const Slot& field, std::string_view where);
  // `slot`'s cells at `positions` (Int64, null where absent); an absent position takes `fill`, else a null cell.
  static Slot gather(const Slot& slot, const pluss::table::Shelf& positions,
                     const std::optional<pluss::mic::FillValue>& fill, std::string_view where);
};

// Side-by-side field work. Each field's outcome is a value or an error text, so the loop itself never throws.
template <typename Result, typename Fn>
std::vector<Result> RegistryAccess::fan(const Registry& registry, std::string_view where, Fn&& fn) {
  const auto all = fields(registry);
  struct Outcome {
    std::optional<Result> value;
    std::string error;
  };
  std::vector<Outcome> outcomes(all.size());
  const auto run = [&](std::int64_t i) {
    const auto& f = all[static_cast<std::size_t>(i)];
    try {
      outcomes[static_cast<std::size_t>(i)].value.emplace(fn(f));
    } catch (const pluss::Error& e) {
      outcomes[static_cast<std::size_t>(i)].error = std::string(where) + ": field '" + f.name + "': " + e.message();
    }
  };
  const auto n = static_cast<std::int64_t>(all.size());
  if (fan_out(all)) pluss::tils::parfor(n, run);
  else for (std::int64_t i = 0; i < n; ++i) run(i);
  std::vector<Result> out;
  out.reserve(all.size());
  for (auto& o : outcomes) {
    if (!o.error.empty()) PLUSS_FAIL(o.error);  // the first field's, in field order
    out.push_back(std::move(*o.value));
  }
  return out;
}

}  // namespace pluss::scribble::detail
