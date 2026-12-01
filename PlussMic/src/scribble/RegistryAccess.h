#pragma once

// Internal: the one place Registry does its bookkeeping before it delegates (ARCHITECTURE_BLUEPRINT.md, storage and
// delegation). Every Registry method builds results, carries state labels and policies, resolves policies, reaches
// Catalog and gathers rows through these functions; none of it is repeated in a method. Not public API.

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "common/FillValue.h"
#include "common/Policy.h"
#include "kindle/catalog.h"
#include "scribble/registry.h"
#include "table/Shelf.h"

namespace pluss::scribble::detail {

// One field as Registry stores it: its name, its cells and its state labels (none when unlabelled).
struct RegistryField {
  std::string name;
  Slot slot;
  std::optional<pluss::table::Shelf> label{};
};

struct RegistryAccess {
  using Ragged = pluss::mic::Policy::Ragged;
  using FieldFn = std::function<std::optional<RegistryField>(RegistryField)>;
  using RowOp = std::function<pluss::kindle::Catalog(const pluss::kindle::Catalog&, const std::optional<Ragged>&)>;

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

  // -- policies --------------------------------------------------------------------------------------------------
  static std::optional<Ragged> ragged(const Registry& registry, const std::optional<Ragged>& passed);
  static Policy::Kinds kinds(const Registry& registry, const std::optional<Policy::Kinds>& passed);

  // -- delegation ------------------------------------------------------------------------------------------------
  // True when every field holds one kind (plus nulls), so the whole Registry is a Catalog.
  static bool typed(const Registry& registry);
  // The Catalog view (typed registries): payloads shared, labels and the ragged policy carried.
  static pluss::kindle::Catalog catalog(const Registry& registry, std::string_view where);
  // Back from Catalog: payloads shared, labels kept, `from`'s policies carried.
  static Registry registry(const pluss::kindle::Catalog& catalog, const Registry& from);
  // A row-coherent operation (selection, order, grouping, reshape): typed registries run `op` on the Catalog view;
  // a registry with mixed fields runs it on position proxies (each field's own positions and labels) and gathers
  // each field's cells from the positions that come back. Catalog's row engine and policy apply unchanged.
  static Registry rows(const Registry& registry, const std::optional<Ragged>& passed, const RowOp& op,
                       std::string_view where);

  // -- cells -----------------------------------------------------------------------------------------------------
  // The cell `fill` makes in `field` (a number takes the field's dtype when the field is one numeric dtype).
  static Slot::Value cell(const pluss::mic::FillValue& fill, const Slot& field, std::string_view where);
  // `slot`'s cells at `positions` (Int64, null where absent); an absent position takes `fill`, else a null cell.
  static Slot gather(const Slot& slot, const pluss::table::Shelf& positions,
                     const std::optional<pluss::mic::FillValue>& fill, std::string_view where);
};

}  // namespace pluss::scribble::detail
