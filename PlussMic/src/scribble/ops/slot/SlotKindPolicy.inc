// Mixed-kind handling for Slot (pluss::scribble::Policy). Included from Slot.cpp
// inside namespace pluss::scribble, before the Slot operations that use it.
//
// A Policy::Kinds choice either leaves an operation strict (a mixed Slot raises
// pluss::Error), restricts it to one kind (Only), or runs it within each kind
// (ByKind). Only works on the cells of the chosen kind together with the null
// cells, so Shelf's null rules apply exactly as on a homogeneous Slot. The
// cells left out are handled per method family:
//   reductions        they never contribute ("others" does not apply)
//   value transforms  Natural/Keep: unchanged in place; Null: null; Drop: removed
//   measurements      Natural/Null: null; Drop: removed; Keep is an error
//   sort/arrange      Natural/Keep: after the ordered cells, in original order;
//                     Null: become nulls and sort with them; Drop: removed
//   top/bottom        never selected (Natural/Drop); Keep and Null are errors
//   binary, paired    positions where both operands hold the kind (or null)
//                     take part; a chosen-kind cell facing another kind is null
// A Slot that already holds one kind takes the plain method, so a policy never
// changes the result for a homogeneous Slot.

namespace Policy {

void Kinds::validate(std::string_view where) const {
  // A policy chooses one of the four payloads; Mixed is what it sorts out, never a choice.
  const auto valid_kind = [](SlotKind k) { return k != SlotKind::Mixed; };
  if (mixed == Mixed::Only)
    PLUSS_CHECK(valid_kind(kind),
                std::string(where) + ": Policy::Kinds kind must be Series, Note, Timeline or Duration");
  for (std::size_t i = 0; i < order.size(); ++i) {
    PLUSS_CHECK(valid_kind(order[i]),
                std::string(where) + ": Policy::Kinds order may only name Series, Note, Timeline and Duration");
    for (std::size_t j = 0; j < i; ++j)
      PLUSS_CHECK(order[i] != order[j], std::string(where) + ": Policy::Kinds order names a kind twice");
  }
}

} // namespace Policy

namespace {

enum class SlotFamily : std::uint8_t { Reduce, Transform, Measure, Order, Select };

const char* slot_others_name(Policy::Others others) {
  switch (others) {
    case Policy::Others::Natural: return "Natural";
    case Policy::Others::Keep: return "Keep";
    case Policy::Others::Null: return "Null";
    case Policy::Others::Drop: return "Drop";
  }
  return "?";
}

// Resolve Natural to the family's rule and reject combinations without meaning.
Policy::Others slot_others(const Policy::Kinds& kinds, SlotFamily family, std::string_view where) {
  const auto others = kinds.others;
  switch (family) {
    case SlotFamily::Reduce:
      return Policy::Others::Drop;
    case SlotFamily::Transform:
      return others == Policy::Others::Natural ? Policy::Others::Keep : others;
    case SlotFamily::Measure:
      PLUSS_CHECK(others != Policy::Others::Keep,
                  std::string(where) + ": Policy::Others::Keep has no meaning here (the result is a "
                  "measurement of the chosen cells); use Null or Drop");
      return others == Policy::Others::Natural ? Policy::Others::Null : others;
    case SlotFamily::Order:
      return others == Policy::Others::Natural ? Policy::Others::Keep : others;
    case SlotFamily::Select:
      PLUSS_CHECK(others == Policy::Others::Natural || others == Policy::Others::Drop,
                  std::string(where) + ": Policy::Others::" + slot_others_name(others) +
                  " has no meaning here (only chosen cells are selected)");
      return Policy::Others::Drop;
  }
  return others;
}

void slot_reject_by_kind(const Policy::Kinds& kinds, std::string_view where) {
  PLUSS_CHECK(kinds.mixed != Policy::Mixed::ByKind,
              std::string(where) + ": Policy::Mixed::ByKind applies to sort, arrange, rank and "
              "duplicated; use Policy::Mixed::Only here");
}

bool slot_single_kind(CellKind k) { return k != CellKind::Mixed; }

} // namespace

namespace detail {

// Packed-storage access for the mixed-kind bookkeeping. Every helper reads cell
// kinds from the packed tags and moves whole buffers, so a Slot cell is never
// built as a separate Pluss object on the policy path.
struct SlotKindAccess {
  static const SlotImpl& impl(const Slot& slot) { return slot.impl_ref_(); }
  static Slot wrap(pluss::msharp::intrusive_ptr<SlotImpl> impl) { return Slot(std::move(impl)); }
};

} // namespace detail

namespace {

using detail::SlotKindAccess;

std::vector<CellKind> slot_cell_kinds(const Slot& base) {
  return SlotKindAccess::impl(base).cell_kinds();
}

Slot slot_take(const Slot& base, std::span<const std::int64_t> positions) {
  const auto& impl = SlotKindAccess::impl(base);
  if (impl.is_packed()) return SlotKindAccess::wrap(impl.gather(positions));
  return base.take(positions);
}

// Cells at `positions`, as a one-kind Slot built from a gathered Shelf when the
// cells share one kind (the fast path), else gathered cell by cell.
Slot slot_subset(const Slot& base, std::span<const std::int64_t> positions) {
  if (auto shelf = SlotKindAccess::impl(base).gather_shelf(positions)) return Slot::from_shelf(*shelf);
  return slot_take(base, positions);
}

Slot slot_nulls(std::size_t n) {
  return detail::make_slot(std::vector<detail::SlotCell>(n, std::monostate{}));
}

struct SlotKindPart {
  Slot part{};
  std::span<const std::int64_t> positions{};
  bool whole{false};
  std::shared_ptr<const detail::SlotImpl::KindPartCache> hold{};  // keeps `positions` alive
};

std::size_t slot_kind_index(CellKind kind) {
  switch (kind) {
    case CellKind::Series: return 0;
    case CellKind::Note: return 1;
    case CellKind::Timeline: return 2;
    case CellKind::Duration: return 3;
    default: PLUSS_FAIL("Slot: a mixed-kind choice must name Series, Note, Timeline or Duration");
  }
}

// The cells of `kind` and the null cells, in order. `whole` when the Slot holds
// nothing else (then the part is the Slot itself). The split is cached on the
// Slot, so repeated operations on the same mixed Slot pay for it once.
SlotKindPart slot_kind_part(const Slot& base, CellKind kind) {
  PLUSS_CHECK(base.defined(), "Slot: undefined handle");
  SlotKindPart out;
  const auto k = detail::slot_state(base);
  if (k == kind || k == CellKind::Null || k == CellKind::Empty) {
    out.part = base;
    out.whole = true;
    return out;
  }
  const auto& impl = SlotKindAccess::impl(base);
  auto& cached = impl.kind_part_cache_[slot_kind_index(kind)];
  if (!cached) {
    auto entry = std::make_shared<detail::SlotImpl::KindPartCache>();
    entry->positions = impl.kind_positions(kind);
    entry->part = slot_subset(base, entry->positions);
    cached = std::move(entry);
  }
  out.hold = cached;
  out.positions = cached->positions;
  out.part = cached->part;
  return out;
}

bool slot_one_payload_kind(CellKind k) {
  return k == CellKind::Series || k == CellKind::Note || k == CellKind::Timeline || k == CellKind::Duration;
}

// Write `result` (computed on the cells at `positions`) into the Slot's shape:
// keep the other cells, or start from nulls.
Slot slot_write(const Slot& base, std::span<const std::int64_t> positions, const Slot& result,
                bool keep, std::span<const std::int64_t> blocked = {}) {
  const auto& impl = SlotKindAccess::impl(base);
  const auto n = static_cast<std::size_t>(base.size());
  if (blocked.empty() && slot_one_payload_kind(detail::slot_state(result)) && (!keep || impl.is_packed()))
    return SlotKindAccess::wrap(impl.merge(positions, result.tabelize(), keep, n));
  std::vector<detail::SlotCell> out = keep ? detail::slot_cells(base)
                                      : std::vector<detail::SlotCell>(n, std::monostate{});
  for (const auto position : blocked) out[static_cast<std::size_t>(position)] = std::monostate{};
  for (std::size_t j = 0; j < positions.size(); ++j)
    out[static_cast<std::size_t>(positions[j])] = detail::slot_at(result, static_cast<std::int64_t>(j));
  return detail::make_slot(std::move(out));
}

// Put a result computed on the part back into the Slot's shape.
Slot slot_kind_scatter(const Slot& base, const SlotKindPart& kp, const Slot& result,
                       Policy::Others others, std::string_view where) {
  if (kp.whole || others == Policy::Others::Drop) return result;
  PLUSS_CHECK(result.size() == static_cast<std::int64_t>(kp.positions.size()),
              std::string(where) + ": result length differs from the chosen cells");
  return slot_write(base, kp.positions, result, others == Policy::Others::Keep);
}

struct SlotKindPair {
  Slot left{};
  Slot right{};
  std::vector<std::int64_t> positions{};  // both cells of the kind (or null)
  std::vector<std::int64_t> blocked{};    // left of the kind, right another kind
  bool whole{false};
};

SlotKindPair slot_kind_pair(const Slot& left, const Slot& right, CellKind kind, std::string_view where) {
  PLUSS_CHECK(left.defined() && right.defined(), std::string(where) + ": undefined handle");
  PLUSS_CHECK(left.size() == right.size(),
              std::string(where) + ": both Slots must have the same length (" +
              std::to_string(left.size()) + " and " + std::to_string(right.size()) + ")");
  SlotKindPair out;
  const auto fits = [kind](CellKind k) {
    return k == kind || k == CellKind::Null || k == CellKind::Empty;
  };
  if (fits(detail::slot_state(left)) && fits(detail::slot_state(right))) {
    out.left = left;
    out.right = right;
    out.whole = true;
    return out;
  }
  const auto a = slot_cell_kinds(left);
  const auto b = slot_cell_kinds(right);
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (a[i] != kind && a[i] != CellKind::Null) continue;
    if (b[i] == kind || b[i] == CellKind::Null) out.positions.push_back(static_cast<std::int64_t>(i));
    else out.blocked.push_back(static_cast<std::int64_t>(i));
  }
  out.left = slot_subset(left, out.positions);
  out.right = slot_subset(right, out.positions);
  return out;
}

// The kinds policy names public payloads; the bookkeeping above reads internal cell states.
SlotKindPart slot_kind_part(const Slot& base, SlotKind kind) { return slot_kind_part(base, detail::cell_kind(kind)); }
SlotKindPair slot_kind_pair(const Slot& left, const Slot& right, SlotKind kind, std::string_view where) {
  return slot_kind_pair(left, right, detail::cell_kind(kind), where);
}

Slot slot_kind_pair_scatter(const Slot& base, const SlotKindPair& pair, const Slot& result,
                            Policy::Others others, std::string_view where) {
  if (pair.whole || others == Policy::Others::Drop) return result;
  PLUSS_CHECK(result.size() == static_cast<std::int64_t>(pair.positions.size()),
              std::string(where) + ": result length differs from the chosen cells");
  const bool keep = others == Policy::Others::Keep;
  if (pair.blocked.empty()) return slot_write(base, pair.positions, result, keep);
  // Blocked cells become null: write them as part of the result.
  auto positions = pair.positions;
  positions.insert(positions.end(), pair.blocked.begin(), pair.blocked.end());
  const auto padded = result.append(slot_nulls(pair.blocked.size()));
  return slot_write(base, positions, padded, keep);
}

// csmin/csmax report a position in the part; translate it to the Slot.
SlotValue slot_kind_position(const SlotKindPart& kp, const SlotValue& value) {
  if (kp.whole || value.is_null()) return value;
  const auto local = value.to_int();
  PLUSS_CHECK(local >= 0 && local < static_cast<std::int64_t>(kp.positions.size()),
              "Slot: extreme position outside the chosen cells");
  const auto dtype = value.as_series().scalar_type();
  return SlotValue(detail::SlotCell(
      pluss::make_series(std::vector<std::int64_t>{kp.positions[static_cast<std::size_t>(local)]})
          .to(dtype)));
}

std::vector<CellKind> slot_kind_order(const Policy::Kinds& kinds) {
  std::vector<CellKind> order;
  for (const auto k : kinds.order) order.push_back(detail::cell_kind(k));
  for (const auto k : {CellKind::Series, CellKind::Timeline, CellKind::Duration, CellKind::Note})
    if (std::find(order.begin(), order.end(), k) == order.end()) order.push_back(k);
  return order;
}

// Positions of each kind (nulls excluded), in the ByKind order, plus the nulls.
struct SlotKindGroups {
  std::vector<std::pair<CellKind, std::vector<std::int64_t>>> groups;
  std::vector<std::int64_t> nulls;
};

SlotKindGroups slot_kind_groups(const Slot& base, const Policy::Kinds& kinds) {
  SlotKindGroups out;
  for (const auto k : slot_kind_order(kinds)) out.groups.push_back({k, {}});
  const auto cell = slot_cell_kinds(base);
  for (std::size_t i = 0; i < cell.size(); ++i) {
    if (cell[i] == CellKind::Null) {
      out.nulls.push_back(static_cast<std::int64_t>(i));
      continue;
    }
    for (auto& [kind, positions] : out.groups)
      if (kind == cell[i]) positions.push_back(static_cast<std::int64_t>(i));
  }
  return out;
}

// True when the plain method gives the policy's answer: Strict, or a Slot that
// holds only the chosen kind (Only) or only one kind (ByKind). No bookkeeping.
bool slot_policy_strict(const Slot& base, const Policy::Kinds& kinds, std::string_view where) {
  if (kinds.mixed == Policy::Mixed::Strict) return true;
  kinds.validate(where);
  const auto k = detail::slot_state(base);
  if (k == CellKind::Empty || k == CellKind::Null) return true;
  if (kinds.mixed == Policy::Mixed::ByKind) return slot_single_kind(k);
  return k == detail::cell_kind(kinds.kind);
}

// A Bool Slot of length n holding `fill`, with `result` (Bool, possibly with
// nulls) written at `positions`.
Slot slot_bool_scatter(std::size_t n, bool fill, std::span<const std::int64_t> positions,
                       const Slot& result, std::span<const std::int64_t> null_positions = {}) {
  std::vector<std::uint8_t> flags(n, fill ? 1 : 0);
  std::vector<bool> valid(n, true);
  bool any_null = false;
  if (!positions.empty()) {
    const auto shelf = result.tabelize();
    const auto values = shelf.as_series().to(pluss::codem::ScalarType::Bool).host<bool>();
    const auto has_mask = pluss::table::detail::has_mask(shelf);
    const auto mask = has_mask ? pluss::table::detail::validity_mask(shelf)->host<bool>() : std::vector<bool>{};
    for (std::size_t j = 0; j < positions.size(); ++j) {
      const auto at = static_cast<std::size_t>(positions[j]);
      if (has_mask && !mask[j]) {
        valid[at] = false;
        any_null = true;
      } else {
        flags[at] = values[j] ? 1 : 0;
      }
    }
  }
  for (const auto p : null_positions) {
    valid[static_cast<std::size_t>(p)] = false;
    any_null = true;
  }
  auto series = pluss::series::zeros({static_cast<std::int64_t>(n)}, pluss::codem::ScalarType::Bool);
  std::memcpy(series.raw_data(), flags.data(), n);
  return Slot::from_shelf(pluss::table::Shelf(
      series, any_null ? std::optional<pluss::Series>(validity_mask_from_valid(valid)) : std::nullopt));
}

// Equality on a mixed Slot never needs a policy: a cell of another kind is
// simply not equal. `compare_part` compares a homogeneous part.
template <typename ComparePart>
Slot slot_mixed_equality(const Slot& base, CellKind kind, bool not_equal, ComparePart&& compare_part) {
  const auto kp = slot_kind_part(base, kind);
  const auto result = kp.part.empty() ? kp.part : compare_part(kp.part);
  return slot_bool_scatter(static_cast<std::size_t>(base.size()), not_equal, kp.positions, result);
}

Slot slot_mixed_equality_pair(const Slot& left, const Slot& right, pluss::table::ShelfBinaryCompareOp op) {
  PLUSS_CHECK(left.size() == right.size(),
              "Slot::compare: both Slots must have the same length (" + std::to_string(left.size()) +
              " and " + std::to_string(right.size()) + ")");
  const bool not_equal = op == pluss::table::ShelfBinaryCompareOp::Ne;
  const auto a = slot_cell_kinds(left);
  const auto b = slot_cell_kinds(right);
  std::vector<std::int64_t> all_positions;
  Slot results;
  bool first = true;
  std::vector<std::int64_t> both_null;
  for (const auto kind : {CellKind::Series, CellKind::Note, CellKind::Timeline, CellKind::Duration}) {
    std::vector<std::int64_t> positions;
    for (std::size_t i = 0; i < a.size(); ++i)
      if ((a[i] == kind && (b[i] == kind || b[i] == CellKind::Null)) || (a[i] == CellKind::Null && b[i] == kind))
        positions.push_back(static_cast<std::int64_t>(i));
    if (positions.empty()) continue;
    const auto part = slot_subset(left, positions).compare(slot_subset(right, positions), op);
    results = first ? part : results.append(part);
    first = false;
    all_positions.insert(all_positions.end(), positions.begin(), positions.end());
  }
  for (std::size_t i = 0; i < a.size(); ++i)
    if (a[i] == CellKind::Null && b[i] == CellKind::Null) both_null.push_back(static_cast<std::int64_t>(i));
  return slot_bool_scatter(a.size(), not_equal, all_positions, results, both_null);
}

bool slot_is_equality(pluss::table::ShelfBinaryCompareOp op) {
  return op == pluss::table::ShelfBinaryCompareOp::Eq || op == pluss::table::ShelfBinaryCompareOp::Ne;
}

} // namespace

// Reductions.
#define PLUSS_SLOT_KINDS_REDUCE(type, method, params, args)                     \
  type Slot::method(PLUSS_SLOT_KINDS_UNPACK params) const {                     \
    if (slot_policy_strict(*this, kinds, "Slot::" #method)) return method args; \
    slot_reject_by_kind(kinds, "Slot::" #method);                               \
    return slot_kind_part(*this, kinds.kind).part.method args;                  \
  }
#define PLUSS_SLOT_KINDS_UNPACK(...) __VA_ARGS__

PLUSS_SLOT_KINDS_REDUCE(SlotValue, sum, (const Policy::Kinds& kinds), ())
PLUSS_SLOT_KINDS_REDUCE(SlotValue, prod, (const Policy::Kinds& kinds), ())
PLUSS_SLOT_KINDS_REDUCE(SlotValue, count, (bool count_true, const Policy::Kinds& kinds), (count_true))
PLUSS_SLOT_KINDS_REDUCE(SlotValue, mean, (const Policy::Kinds& kinds), ())
PLUSS_SLOT_KINDS_REDUCE(SlotValue, median, (const Policy::Kinds& kinds), ())
PLUSS_SLOT_KINDS_REDUCE(SlotValue, var, (bool unbiased, const Policy::Kinds& kinds), (unbiased))
PLUSS_SLOT_KINDS_REDUCE(SlotValue, var,
                        (const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds),
                        (options))
PLUSS_SLOT_KINDS_REDUCE(SlotValue, std, (bool unbiased, const Policy::Kinds& kinds), (unbiased))
PLUSS_SLOT_KINDS_REDUCE(SlotValue, std,
                        (const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds),
                        (options))
PLUSS_SLOT_KINDS_REDUCE(SlotValue, se,
                        (pluss::table::ErrorTarget target, const pluss::table::StatisticOptions& options,
                         const Policy::Kinds& kinds),
                        (target, options))
PLUSS_SLOT_KINDS_REDUCE(SlotValue, skew, (std::int64_t min_count, const Policy::Kinds& kinds), (min_count))
PLUSS_SLOT_KINDS_REDUCE(SlotValue, kurtosis, (std::int64_t min_count, const Policy::Kinds& kinds),
                        (min_count))
PLUSS_SLOT_KINDS_REDUCE(Slot, percentiles,
                        (pluss::msharp::RangeView::Double points, std::int64_t min_count,
                         const Policy::Kinds& kinds),
                        (points, min_count))
PLUSS_SLOT_KINDS_REDUCE(SlotValue, min, (const Policy::Kinds& kinds), ())
PLUSS_SLOT_KINDS_REDUCE(SlotValue, max, (const Policy::Kinds& kinds), ())

#undef PLUSS_SLOT_KINDS_REDUCE

SlotValue Slot::csmin(const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::csmin")) return csmin();
  slot_reject_by_kind(kinds, "Slot::csmin");
  const auto kp = slot_kind_part(*this, kinds.kind);
  return slot_kind_position(kp, kp.part.csmin());
}

SlotValue Slot::csmax(const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::csmax")) return csmax();
  slot_reject_by_kind(kinds, "Slot::csmax");
  const auto kp = slot_kind_part(*this, kinds.kind);
  return slot_kind_position(kp, kp.part.csmax());
}

// Value transforms and measurements on one operand.
#define PLUSS_SLOT_KINDS_UNARY(family, method, params, args)                    \
  Slot Slot::method(PLUSS_SLOT_KINDS_UNPACK params) const {                     \
    if (slot_policy_strict(*this, kinds, "Slot::" #method)) return method args; \
    slot_reject_by_kind(kinds, "Slot::" #method);                               \
    const auto others = slot_others(kinds, family, "Slot::" #method);           \
    const auto kp = slot_kind_part(*this, kinds.kind);                          \
    return slot_kind_scatter(*this, kp, kp.part.method args, others, "Slot::" #method); \
  }

PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, abs, (const Policy::Kinds& kinds), ())
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, clip,
                       (double min_value, double max_value, const Policy::Kinds& kinds),
                       (min_value, max_value))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, log, (const Policy::Kinds& kinds), ())
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, exp, (const Policy::Kinds& kinds), ())
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, round, (std::int64_t decimals, const Policy::Kinds& kinds),
                       (decimals))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, interp, (std::int64_t limit, const Policy::Kinds& kinds), (limit))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, replace, (double from, double to, const Policy::Kinds& kinds), (from, to))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, replace, (double from, pluss::null_t to, const Policy::Kinds& kinds), (from, to))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, replace, (pluss::null_t from, double to, const Policy::Kinds& kinds), (from, to))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, cumsum, (bool skip_nulls, const Policy::Kinds& kinds),
                       (skip_nulls))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, cumprod, (bool skip_nulls, const Policy::Kinds& kinds),
                       (skip_nulls))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, cummin, (bool skip_nulls, const Policy::Kinds& kinds),
                       (skip_nulls))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, cummax, (bool skip_nulls, const Policy::Kinds& kinds),
                       (skip_nulls))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, scan,
                       (pluss::table::ScanStatistic statistic, bool skip_nulls, const Policy::Kinds& kinds),
                       (statistic, skip_nulls))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, window,
                       (std::int64_t width, pluss::table::ShelfWindowOp op, std::int64_t min_periods,
                        const Policy::Kinds& kinds),
                       (width, op, min_periods))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, weigh,
                       (pluss::msharp::RangeView::Double weights, pluss::table::WindowStatistic statistic,
                        std::int64_t min_count, const Policy::Kinds& kinds),
                       (weights, statistic, min_count))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Measure, bucketize,
                       (pluss::msharp::RangeView::Double bins, pluss::msharp::RangeView::Int labels,
                        bool right, bool include_lowest, const Policy::Kinds& kinds),
                       (bins, labels, right, include_lowest))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Measure, between,
                       (double lo, double hi, bool inclusive, const Policy::Kinds& kinds),
                       (lo, hi, inclusive))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Measure, between,
                       (double lo, double hi, bool include_left, bool include_right,
                        const Policy::Kinds& kinds),
                       (lo, hi, include_left, include_right))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Measure, compare,
                       (double other, pluss::table::ShelfBinaryCompareOp op, const Policy::Kinds& kinds),
                       (other, op))
PLUSS_SLOT_KINDS_UNARY(SlotFamily::Measure, isfinite, (const Policy::Kinds& kinds), ())

// Binary operations with a Slot operand.
#define PLUSS_SLOT_KINDS_BINARY(family, method, params, args)                   \
  Slot Slot::method(PLUSS_SLOT_KINDS_UNPACK params) const {                     \
    if (kinds.mixed == Policy::Mixed::Strict ||                                 \
        (slot_policy_strict(*this, kinds, "Slot::" #method) &&                  \
         slot_policy_strict(other, kinds, "Slot::" #method)))                   \
      return method args;                                                       \
    slot_reject_by_kind(kinds, "Slot::" #method);                               \
    const auto others = slot_others(kinds, family, "Slot::" #method);           \
    const auto pair = slot_kind_pair(*this, other, kinds.kind, "Slot::" #method); \
    return slot_kind_pair_scatter(*this, pair,                                  \
        pair.left.method(PLUSS_SLOT_KINDS_RIGHT args), others, "Slot::" #method); \
  }
#define PLUSS_SLOT_KINDS_RIGHT(first, ...) pair.right __VA_OPT__(,) __VA_ARGS__

#define PLUSS_SLOT_KINDS_ARITH(method)                                          \
  PLUSS_SLOT_KINDS_UNARY(SlotFamily::Transform, method, (double other, const Policy::Kinds& kinds), (other)) \
  PLUSS_SLOT_KINDS_BINARY(SlotFamily::Transform, method, (const Slot& other, const Policy::Kinds& kinds), (other))

PLUSS_SLOT_KINDS_ARITH(add)
PLUSS_SLOT_KINDS_ARITH(radd)
PLUSS_SLOT_KINDS_ARITH(sub)
PLUSS_SLOT_KINDS_ARITH(rsub)
PLUSS_SLOT_KINDS_ARITH(mul)
PLUSS_SLOT_KINDS_ARITH(rmul)
PLUSS_SLOT_KINDS_ARITH(div)
PLUSS_SLOT_KINDS_ARITH(rdiv)
PLUSS_SLOT_KINDS_ARITH(truediv)
PLUSS_SLOT_KINDS_ARITH(rtruediv)
PLUSS_SLOT_KINDS_ARITH(floordiv)
PLUSS_SLOT_KINDS_ARITH(rfloordiv)
PLUSS_SLOT_KINDS_ARITH(mod)
PLUSS_SLOT_KINDS_ARITH(rmod)
PLUSS_SLOT_KINDS_ARITH(pow)
PLUSS_SLOT_KINDS_ARITH(rpow)
#undef PLUSS_SLOT_KINDS_ARITH

PLUSS_SLOT_KINDS_BINARY(SlotFamily::Measure, compare,
                        (const Slot& other, pluss::table::ShelfBinaryCompareOp op,
                         const Policy::Kinds& kinds),
                        (other, op))

#define PLUSS_SLOT_KINDS_ORDER_COMPARE(method)                                  \
  PLUSS_SLOT_KINDS_UNARY(SlotFamily::Measure, method, (double other, const Policy::Kinds& kinds), (other)) \
  PLUSS_SLOT_KINDS_BINARY(SlotFamily::Measure, method, (const Slot& other, const Policy::Kinds& kinds), (other))

PLUSS_SLOT_KINDS_ORDER_COMPARE(lt)
PLUSS_SLOT_KINDS_ORDER_COMPARE(le)
PLUSS_SLOT_KINDS_ORDER_COMPARE(gt)
PLUSS_SLOT_KINDS_ORDER_COMPARE(ge)
#undef PLUSS_SLOT_KINDS_ORDER_COMPARE
#undef PLUSS_SLOT_KINDS_BINARY
#undef PLUSS_SLOT_KINDS_RIGHT
#undef PLUSS_SLOT_KINDS_UNARY

// Paired statistics over positions where both operands hold the kind.
double Slot::corr(const Slot& other, pluss::table::ShelfCorrMethod method, const Policy::Kinds& kinds) const {
  if (kinds.mixed == Policy::Mixed::Strict) return corr(other, method);
  kinds.validate("Slot::corr");
  slot_reject_by_kind(kinds, "Slot::corr");
  const auto pair = slot_kind_pair(*this, other, kinds.kind, "Slot::corr");
  return pair.left.corr(pair.right, method);
}

SlotValue Slot::corr_with(const Slot& other, pluss::table::ShelfCorrMethod method, std::int64_t min_count,
                          const Policy::Kinds& kinds) const {
  if (kinds.mixed == Policy::Mixed::Strict) return corr_with(other, method, min_count);
  kinds.validate("Slot::corr_with");
  slot_reject_by_kind(kinds, "Slot::corr_with");
  const auto pair = slot_kind_pair(*this, other, kinds.kind, "Slot::corr_with");
  return pair.left.corr_with(pair.right, method, min_count);
}

SlotValue Slot::covar(const Slot& other, const pluss::table::StatisticOptions& options,
                      const Policy::Kinds& kinds) const {
  if (kinds.mixed == Policy::Mixed::Strict) return covar(other, options);
  kinds.validate("Slot::covar");
  slot_reject_by_kind(kinds, "Slot::covar");
  const auto pair = slot_kind_pair(*this, other, kinds.kind, "Slot::covar");
  return pair.left.covar(pair.right, options);
}

SlotValue Slot::matmul(const Slot& other, const Policy::Kinds& kinds) const {
  if (kinds.mixed == Policy::Mixed::Strict) return matmul(other);
  kinds.validate("Slot::matmul");
  slot_reject_by_kind(kinds, "Slot::matmul");
  const auto pair = slot_kind_pair(*this, other, kinds.kind, "Slot::matmul");
  return pair.left.matmul(pair.right);
}

// Ordering.
Slot Slot::sort(bool ascending, bool nulls_last, const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::sort")) return sort(ascending, nulls_last);
  if (kinds.mixed == Policy::Mixed::ByKind) {
    const auto g = slot_kind_groups(*this, kinds);
    std::optional<Slot> out;
    const auto add = [&](const Slot& piece) { out = out ? out->append(piece) : piece; };
    if (!nulls_last && !g.nulls.empty()) add(slot_take(*this, g.nulls));
    for (const auto& [kind, positions] : g.groups)
      if (!positions.empty()) add(slot_subset(*this, positions).sort(ascending, nulls_last));
    if (nulls_last && !g.nulls.empty()) add(slot_take(*this, g.nulls));
    return out ? *out : Slot(std::vector<detail::SlotCell>{});
  }
  const auto others = slot_others(kinds, SlotFamily::Order, "Slot::sort");
  const auto kp = slot_kind_part(*this, kinds.kind);
  const auto ordered = kp.part.empty() ? kp.part : kp.part.sort(ascending, nulls_last);
  if (others == Policy::Others::Drop) return ordered;
  std::vector<std::int64_t> rest;
  rest.reserve(static_cast<std::size_t>(size()) - kp.positions.size());
  std::size_t j = 0;
  for (std::int64_t i = 0; i < size(); ++i) {
    if (j < kp.positions.size() && kp.positions[j] == i) {
      ++j;
      continue;
    }
    rest.push_back(i);
  }
  if (others == Policy::Others::Null) {
    // The other cells become nulls and sort with the chosen kind's nulls.
    const auto blank = slot_nulls(rest.size());
    if (ordered.empty()) return blank;
    const auto all = kp.part.append(blank);
    return all.sort(ascending, nulls_last);
  }
  const auto tail = slot_take(*this, rest);
  return ordered.empty() ? tail : ordered.append(tail);
}

Slot Slot::arrange(bool ascending, bool nulls_last, const Policy::Kinds& kinds) const {
  return sort(ascending, nulls_last, kinds);
}

Slot Slot::top(std::int64_t n, const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::top")) return top(n);
  slot_reject_by_kind(kinds, "Slot::top");
  (void)slot_others(kinds, SlotFamily::Select, "Slot::top");
  return slot_kind_part(*this, kinds.kind).part.top(n);
}

Slot Slot::bottom(std::int64_t n, const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::bottom")) return bottom(n);
  slot_reject_by_kind(kinds, "Slot::bottom");
  (void)slot_others(kinds, SlotFamily::Select, "Slot::bottom");
  return slot_kind_part(*this, kinds.kind).part.bottom(n);
}

// Measurements that can also run within each kind.
Slot Slot::rank(pluss::table::RankTieRule ties, pluss::table::RankNullRule nulls, bool ascending,
                bool percentage, const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::rank")) return rank(ties, nulls, ascending, percentage);
  if (kinds.mixed == Policy::Mixed::ByKind) {
    const auto g = slot_kind_groups(*this, kinds);
    std::vector<std::int64_t> positions;
    std::optional<Slot> ranks;
    for (const auto& [kind, group] : g.groups) {
      if (group.empty()) continue;
      const auto r = slot_subset(*this, group).rank(ties, nulls, ascending, percentage);
      ranks = ranks ? ranks->append(r) : r;
      positions.insert(positions.end(), group.begin(), group.end());
    }
    if (!ranks) return slot_nulls(static_cast<std::size_t>(size()));
    return slot_write(*this, positions, *ranks, false);
  }
  const auto others = slot_others(kinds, SlotFamily::Measure, "Slot::rank");
  const auto kp = slot_kind_part(*this, kinds.kind);
  return slot_kind_scatter(*this, kp, kp.part.rank(ties, nulls, ascending, percentage), others, "Slot::rank");
}

Slot Slot::duplicated(bool keep_first, bool keep_last, const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::duplicated")) return duplicated(keep_first, keep_last);
  if (kinds.mixed == Policy::Mixed::ByKind) {
    const auto g = slot_kind_groups(*this, kinds);
    std::vector<std::int64_t> positions;
    std::optional<Slot> flags;
    for (const auto& [kind, group] : g.groups) {
      if (group.empty()) continue;
      const auto f = slot_subset(*this, group).duplicated(keep_first, keep_last);
      flags = flags ? flags->append(f) : f;
      positions.insert(positions.end(), group.begin(), group.end());
    }
    // Null cells are equal to each other: they are duplicates of one another.
    std::vector<detail::SlotCell> null_flags;
    for (std::size_t j = 0; j < g.nulls.size(); ++j) {
      const bool kept = (keep_first && !keep_last && j == 0) ||
                        (keep_last && !keep_first && j + 1 == g.nulls.size());
      null_flags.push_back(bool_slot_value(g.nulls.size() > 1 && !kept));
    }
    if (!g.nulls.empty()) {
      const auto nf = Slot(std::move(null_flags));
      flags = flags ? flags->append(nf) : nf;
      positions.insert(positions.end(), g.nulls.begin(), g.nulls.end());
    }
    if (!flags) return *this;
    return slot_write(*this, positions, *flags, false);
  }
  const auto others = slot_others(kinds, SlotFamily::Measure, "Slot::duplicated");
  const auto kp = slot_kind_part(*this, kinds.kind);
  return slot_kind_scatter(*this, kp, kp.part.duplicated(keep_first, keep_last), others, "Slot::duplicated");
}

// ---- Accessors (nt, tl, ts) with a mixed-kind choice. The accessor works on
// the cells of its own kind plus the nulls; the choice says what happens to
// the other cells. Its `kind` must be the accessor's kind (note_only,
// timeline_only, series_only), so a choice never silently means something else.

namespace {

void slot_accessor_check(const Policy::Kinds& kinds, CellKind kind, std::string_view where) {
  kinds.validate(where);
  PLUSS_CHECK(kinds.mixed != Policy::Mixed::ByKind,
              std::string(where) + ": Policy::Mixed::ByKind does not apply to an accessor; use Only");
  PLUSS_CHECK(kinds.mixed == Policy::Mixed::Strict || detail::cell_kind(kinds.kind) == kind,
              std::string(where) + ": the choice must name " + slot_kind_name(kind) + " cells");
}

// An argument aligned with the values (axis, groups) is taken at the same cells.
Slot slot_kind_arg(const Slot& arg, const Slot& base, const SlotKindPart& kp, std::string_view where) {
  if (kp.whole) return arg;
  PLUSS_CHECK(arg.size() == base.size(),
              std::string(where) + ": an aligned argument must have the Slot's length");
  return slot_take(arg, kp.positions);
}

SlotFamily slot_nt_family(std::string_view method) {
  for (const auto* m : {"length", "starts", "ends", "has", "count", "matches", "fullmatch"})
    if (method == m) return SlotFamily::Measure;
  return SlotFamily::Transform;
}

SlotFamily slot_tl_family(std::string_view method) {
  for (const auto* m : {"floor", "ceil", "round", "shift", "tz", "localize", "utc", "date"})
    if (method == m) return SlotFamily::Transform;
  return SlotFamily::Measure;
}

template <typename Op>
Slot slot_kinds_accessor(const Slot& base, const Policy::Kinds& kinds, CellKind kind,
                         SlotFamily family, std::string_view where, Op&& op) {
  const auto others = slot_others(kinds, family, where);
  const auto kp = slot_kind_part(base, kind);
  const auto pk = detail::slot_state(kp.part);
  const auto result = (pk == CellKind::Null || pk == CellKind::Empty)
      ? slot_nulls(static_cast<std::size_t>(kp.part.size()))
      : op(kp);
  if (family == SlotFamily::Select) return result;
  return slot_kind_scatter(base, kp, result, others, where);
}

template <typename Op>
Registry slot_kinds_accessor_registry(const Slot& base, const Policy::Kinds& kinds, CellKind kind,
                                      std::string_view where, Op&& op) {
  const auto others = slot_others(kinds, SlotFamily::Measure, where);
  const auto kp = slot_kind_part(base, kind);
  const auto pk = detail::slot_state(kp.part);
  PLUSS_CHECK(pk != CellKind::Null && pk != CellKind::Empty,
              std::string(where) + ": no " + slot_kind_name(kind) + " cells to expand");
  const auto result = op(kp);
  if (kp.whole || others == Policy::Others::Drop) return result;
  std::vector<std::pair<std::string, Slot>> fields;
  for (const auto& name : result.fields())
    fields.emplace_back(name, slot_write(base, kp.positions, result.fields(name), false));
  return Registry(std::move(fields));
}

} // namespace

SlotNoteAccessor Slot::nt(const Policy::Kinds& kinds) const {
  slot_accessor_check(kinds, CellKind::Note, "Slot::nt");
  if (slot_policy_strict(*this, kinds, "Slot::nt")) return nt();
  return SlotNoteAccessor(*this, kinds);
}

SlotTimelineAccessor Slot::tl(const Policy::Kinds& kinds) const {
  slot_accessor_check(kinds, CellKind::Timeline, "Slot::tl");
  if (slot_policy_strict(*this, kinds, "Slot::tl")) return tl();
  return SlotTimelineAccessor(*this, kinds);
}

SlotTimeSeriesAccessor Slot::ts(const Policy::Kinds& kinds) const {
  slot_accessor_check(kinds, CellKind::Series, "Slot::ts");
  if (slot_policy_strict(*this, kinds, "Slot::ts")) return ts();
  return SlotTimeSeriesAccessor(*this, kinds);
}

SlotNoteAccessor::SlotNoteAccessor(Slot base, Policy::Kinds kinds)
    : base_(std::move(base)), kinds_(std::move(kinds)) {}
SlotTimelineAccessor::SlotTimelineAccessor(Slot base, Policy::Kinds kinds)
    : base_(std::move(base)), kinds_(std::move(kinds)) {}
SlotTimeSeriesAccessor::SlotTimeSeriesAccessor(Slot base, Policy::Kinds kinds)
    : base_(std::move(base)), kinds_(std::move(kinds)) {}

// ---- Text comparisons, logic, bounded windows, describe, group.

#define PLUSS_SLOT_KINDS_ONE(family, method, params, args)                      \
  Slot Slot::method(PLUSS_SLOT_KINDS_UNPACK params) const {                     \
    if (slot_policy_strict(*this, kinds, "Slot::" #method)) return method args; \
    slot_reject_by_kind(kinds, "Slot::" #method);                               \
    const auto others = slot_others(kinds, family, "Slot::" #method);           \
    const auto kp = slot_kind_part(*this, kinds.kind);                          \
    return slot_kind_scatter(*this, kp, kp.part.method args, others, "Slot::" #method); \
  }

PLUSS_SLOT_KINDS_ONE(SlotFamily::Measure, compare,
                     (std::string_view other, pluss::table::ShelfBinaryCompareOp op, const Policy::Kinds& kinds),
                     (other, op))
PLUSS_SLOT_KINDS_ONE(SlotFamily::Measure, lt, (std::string_view other, const Policy::Kinds& kinds), (other))
PLUSS_SLOT_KINDS_ONE(SlotFamily::Measure, le, (std::string_view other, const Policy::Kinds& kinds), (other))
PLUSS_SLOT_KINDS_ONE(SlotFamily::Measure, gt, (std::string_view other, const Policy::Kinds& kinds), (other))
PLUSS_SLOT_KINDS_ONE(SlotFamily::Measure, ge, (std::string_view other, const Policy::Kinds& kinds), (other))
PLUSS_SLOT_KINDS_ONE(SlotFamily::Measure, between,
                     (std::string_view lo, std::string_view hi, bool inclusive, const Policy::Kinds& kinds),
                     (lo, hi, inclusive))
PLUSS_SLOT_KINDS_ONE(SlotFamily::Measure, between,
                     (std::string_view lo, std::string_view hi, bool include_left, bool include_right,
                      const Policy::Kinds& kinds),
                     (lo, hi, include_left, include_right))
PLUSS_SLOT_KINDS_ONE(SlotFamily::Transform, bounded,
                     (const pluss::table::WindowBoundsFn& bounds, pluss::table::WindowStatistic statistic,
                      const pluss::table::WindowOptions& options, const Policy::Kinds& kinds),
                     (bounds, statistic, options))
#undef PLUSS_SLOT_KINDS_ONE

#define PLUSS_SLOT_KINDS_LOGIC(method)                                          \
  Slot Slot::method(const Slot& other, const Policy::Kinds& kinds) const {      \
    if (kinds.mixed == Policy::Mixed::Strict ||                                 \
        (slot_policy_strict(*this, kinds, "Slot::" #method) &&                  \
         slot_policy_strict(other, kinds, "Slot::" #method)))                   \
      return method(other);                                                     \
    slot_reject_by_kind(kinds, "Slot::" #method);                               \
    const auto others = slot_others(kinds, SlotFamily::Measure, "Slot::" #method); \
    const auto pair = slot_kind_pair(*this, other, kinds.kind, "Slot::" #method); \
    return slot_kind_pair_scatter(*this, pair, pair.left.method(pair.right), others, "Slot::" #method); \
  }
PLUSS_SLOT_KINDS_LOGIC(land)
PLUSS_SLOT_KINDS_LOGIC(rand)
PLUSS_SLOT_KINDS_LOGIC(lor)
PLUSS_SLOT_KINDS_LOGIC(ror)
PLUSS_SLOT_KINDS_LOGIC(lxor)
PLUSS_SLOT_KINDS_LOGIC(rxor)
#undef PLUSS_SLOT_KINDS_LOGIC

// between with Slot bounds: positions where the value and both bounds hold the
// chosen kind (or null) take part; a chosen value facing another kind of bound
// gives null.
#define PLUSS_SLOT_KINDS_BETWEEN(params, args)                                  \
  Slot Slot::between(PLUSS_SLOT_KINDS_UNPACK params) const {                    \
    if (kinds.mixed == Policy::Mixed::Strict ||                                 \
        (slot_policy_strict(*this, kinds, "Slot::between") &&                   \
         slot_policy_strict(lo, kinds, "Slot::between") &&                      \
         slot_policy_strict(hi, kinds, "Slot::between")))                       \
      return between args;                                                      \
    slot_reject_by_kind(kinds, "Slot::between");                                \
    const auto others = slot_others(kinds, SlotFamily::Measure, "Slot::between"); \
    PLUSS_CHECK(lo.size() == size() && hi.size() == size(),                     \
                "Slot::between: bounds must have the Slot's length");           \
    const auto a = slot_cell_kinds(*this);                                      \
    const auto b = slot_cell_kinds(lo);                                         \
    const auto c = slot_cell_kinds(hi);                                         \
    const auto in = [&](CellKind k) { return k == detail::cell_kind(kinds.kind) || k == CellKind::Null; }; \
    SlotKindPair pair;                                                          \
    for (std::size_t i = 0; i < a.size(); ++i) {                                \
      if (!in(a[i])) continue;                                                  \
      if (in(b[i]) && in(c[i])) pair.positions.push_back(static_cast<std::int64_t>(i)); \
      else pair.blocked.push_back(static_cast<std::int64_t>(i));                \
    }                                                                           \
    const auto value = slot_subset(*this, pair.positions);                      \
    const auto lo_part = slot_subset(lo, pair.positions);                       \
    const auto hi_part = slot_subset(hi, pair.positions);                       \
    return slot_kind_pair_scatter(*this, pair, value.between(PLUSS_SLOT_KINDS_BETWEEN_ARGS args), \
                                  others, "Slot::between");                     \
  }
#define PLUSS_SLOT_KINDS_BETWEEN_ARGS(l, h, ...) lo_part, hi_part, __VA_ARGS__
PLUSS_SLOT_KINDS_BETWEEN((const Slot& lo, const Slot& hi, bool inclusive, const Policy::Kinds& kinds),
                         (lo, hi, inclusive))
PLUSS_SLOT_KINDS_BETWEEN((const Slot& lo, const Slot& hi, bool include_left, bool include_right,
                          const Policy::Kinds& kinds),
                         (lo, hi, include_left, include_right))
#undef PLUSS_SLOT_KINDS_BETWEEN
#undef PLUSS_SLOT_KINDS_BETWEEN_ARGS

Slot Slot::describe(bool render, const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::describe")) return describe(render);
  slot_reject_by_kind(kinds, "Slot::describe");
  return slot_kind_part(*this, kinds.kind).part.describe(render);
}

SlotGroupBuilder Slot::group(const pluss::table::ShelfGroupOptions& options, const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::group")) return group(options);
  slot_reject_by_kind(kinds, "Slot::group");
  auto kp = slot_kind_part(*this, kinds.kind);
  auto builder = kp.part.group(options);
  builder.positions_.assign(kp.positions.begin(), kp.positions.end());
  return builder;
}

// mode: Only gives the modes of one kind; ByKind gives each kind's modes, in
// the kind order. Null cells belong to no kind, so ByKind needs drop_nulls.
Slot Slot::mode(bool drop_nulls, const Policy::Kinds& kinds) const {
  if (slot_policy_strict(*this, kinds, "Slot::mode")) return mode(drop_nulls);
  if (kinds.mixed == Policy::Mixed::Only) return slot_kind_part(*this, kinds.kind).part.mode(drop_nulls);
  PLUSS_CHECK(drop_nulls, "Slot::mode: Policy::Mixed::ByKind leaves null cells out; pass drop_nulls = true");
  const auto g = slot_kind_groups(*this, kinds);
  std::optional<Slot> out;
  for (const auto& [kind, positions] : g.groups) {
    if (positions.empty()) continue;
    const auto m = slot_subset(*this, positions).mode(true);
    out = out ? out->append(m) : m;
  }
  return out ? *out : Slot(std::vector<detail::SlotCell>{});
}

namespace detail {

// A field read as one kind (a sort key, a group key, labels): a one-kind Slot as is; a mixed one under Only gives
// the chosen kind's cells in place and null elsewhere (positions never move, so rows stay lined up).
Slot read_kind(const Slot& base, const Policy::Kinds& kinds, std::string_view where) {
  PLUSS_CHECK(base.defined(), std::string(where) + ": slot undefined");
  if (slot_single_kind(detail::slot_state(base))) return base;
  PLUSS_CHECK(kinds.mixed == Policy::Mixed::Only,
              std::string(where) + ": the field holds cells of more than one kind; choose one with a kinds policy "
                                   "(for example Policy::series_only)");
  kinds.validate(where);
  PLUSS_CHECK(kinds.others == Policy::Others::Natural || kinds.others == Policy::Others::Null,
              std::string(where) + ": reading a field keeps every position, so the other cells become null "
                                   "(Policy::Others Natural or Null)");
  const auto kp = slot_kind_part(base, kinds.kind);
  return slot_write(base, kp.positions, kp.part, false);
}

}  // namespace detail
