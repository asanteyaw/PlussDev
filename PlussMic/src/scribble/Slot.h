#pragma once

#include "common/FillValue.h"

#include <concepts>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "MSharp/IntrusivePtr.h"
#include "kindle/Stream.h"
#include "pluss/codem/codem.h"
#include "pluss/coden/coden.h"
#include "pluss/codeh/codeh.h"

namespace pluss::scribble {

namespace detail {
class SlotImpl;
struct SlotKindAccess;
struct RegistryAccess;
// How one cell is stored when it stands alone: null or one Pluss value. Internal; the public cell is SlotValue.
using SlotCell = std::variant<std::monostate, pluss::Series, pluss::Note, pluss::Timeline, pluss::Duration>;
struct PackedSlotSnapshot {
  std::vector<std::uint64_t> refs;
  std::array<std::vector<std::byte>, 17> numeric;
  std::vector<std::string> text;
  std::vector<std::pair<std::int64_t, std::string>> timestamps;
  std::vector<std::int64_t> durations;
  std::vector<SlotCell> fallback;
};
struct PackedSlotView {
  std::span<const std::uint64_t> refs;
  std::array<std::span<const std::byte>, 17> numeric;
  std::span<const std::string> text;
  std::span<const std::pair<std::int64_t, std::string>> timestamps;
  std::span<const std::int64_t> durations;
  std::span<const SlotCell> fallback;
};
enum class CellKind : std::uint8_t;  // defined below, with SlotKind
}
enum class SlotKind : std::uint8_t;

class Slot;

namespace detail {
// Scribble's own code reads and builds cells here; users read cells through SlotValue (value(), callbacks).
const std::vector<SlotCell>& slot_cells(const Slot& slot);
const SlotCell& slot_at(const Slot& slot, std::int64_t i);
std::optional<PackedSlotView> slot_packed_view(const Slot& slot);
Slot make_packed_slot(PackedSlotSnapshot snapshot);
Slot make_slot(std::vector<SlotCell> cells);
Slot make_slot(std::initializer_list<SlotCell> cells);
Slot make_slot(SlotCell cell);
CellKind slot_state(const Slot& slot);  // what a slot's cells show (internal; Slot::kind() is the payload)
std::string payload_name(SlotKind kind);  // "Series", "Note", "Timeline", "Duration", "Mixed"
// The cells Slot::mix makes from plain C++ values (see Slot::MixValue).
SlotCell mix_cell(bool value);
SlotCell mix_cell(std::int8_t value);
SlotCell mix_cell(std::int16_t value);
SlotCell mix_cell(std::int32_t value);
SlotCell mix_cell(std::int64_t value);
SlotCell mix_cell(std::uint8_t value);
SlotCell mix_cell(std::uint16_t value);
SlotCell mix_cell(std::uint32_t value);
SlotCell mix_cell(std::uint64_t value);
SlotCell mix_cell(float value);
SlotCell mix_cell(double value);
SlotCell mix_cell(std::string_view text);
}

class SlotCastAccessor;
class SlotNoteAccessor;
class SlotTimelineAccessor;
class SlotValue;
class Registry;
class SlotGroupBuilder;
class SlotGrouped;
class SlotTimeSeriesAccessor;

// A slot's payload: one of the four Pluss payloads every column has (Series, Note, Timeline, Duration), or Mixed,
// the scribble-only fifth payload of a slot whose cells differ in kind. Nulls are missing values inside a payload,
// never a payload; a slot built cell by cell whose cells show no kind (only nulls, or none) is Mixed.
enum class SlotKind : std::uint8_t {
  Series = 0,
  Note,
  Timeline,
  Duration,
  Mixed
};

namespace detail {
// Internal: what cells show while a slot's payload is worked out. Null (a null cell, or only null cells) and Empty
// (no cells) are states, never payloads; SlotKind is the public answer.
enum class CellKind : std::uint8_t { Empty = 0, Null, Series, Note, Timeline, Duration, Mixed };
constexpr CellKind cell_kind(SlotKind kind) noexcept {
  switch (kind) {
    case SlotKind::Series: return CellKind::Series;
    case SlotKind::Note: return CellKind::Note;
    case SlotKind::Timeline: return CellKind::Timeline;
    case SlotKind::Duration: return CellKind::Duration;
    case SlotKind::Mixed: return CellKind::Mixed;
  }
  return CellKind::Mixed;
}
}  // namespace detail

// Scribble-only policy: how an operation treats a Slot whose cells hold more than
// one kind. Shared PlussMic policies live in pluss::mic::Policy; this one has no
// meaning for the table and kindle stacks, whose columns hold one kind.
namespace Policy {

// How the cell kinds of a mixed Slot are handled.
//   Strict  a mixed Slot raises pluss::Error (the default, as without options)
//   Only    work on the cells of one kind (`kind`) and the null cells
//   ByKind  order or compare within each kind separately (sort, arrange, rank,
//           duplicated); kinds follow `order`
enum class Mixed : std::uint8_t { Strict, Only, ByKind };

// What happens to the cells an Only operation leaves out.
//   Natural  the method family's rule: value transforms keep them in place,
//            measurements give null, sort places them after, top/bottom and
//            reductions leave them out
//   Keep     keep them unchanged in place (value transforms, sort)
//   Null     replace them with null
//   Drop     remove them; the result holds only the chosen cells
enum class Others : std::uint8_t { Natural, Keep, Null, Drop };

struct Kinds {
  Mixed mixed{Mixed::Strict};
  SlotKind kind{SlotKind::Series};
  // ByKind order; empty means Series, Timeline, Duration, Note.
  std::vector<SlotKind> order{};
  Others others{Others::Natural};

  void validate(std::string_view where) const;
};

// Work on the number cells only.
inline const Kinds series_only{Mixed::Only, SlotKind::Series};
// Order or compare within each kind.
inline const Kinds by_kind{Mixed::ByKind};
// Work on the text, time or duration cells only (nt(), tl(), comparisons with text).
inline const Kinds note_only{Mixed::Only, SlotKind::Note};
inline const Kinds timeline_only{Mixed::Only, SlotKind::Timeline};
inline const Kinds duration_only{Mixed::Only, SlotKind::Duration};

} // namespace Policy

// One Slot cell: null or one Series, Note, Timeline or Duration value (the Pluss types; a cell never holds a native
// C++ value, and a null is part of its Slot's ptype). It is what a cell is going in (Slot({...}),
// push, callbacks) and coming out (value(), reductions, callbacks). Reading it as the wrong kind, or reading a null
// as a value, raises pluss::Error naming the kind it holds.
class SlotValue {
public:
  SlotValue() = default;  // undefined (no cell at all), distinct from a null cell
  SlotValue(pluss::null_t);  // a null cell: Slot({1.5, "two", pluss::series::null})  NOLINT(google-explicit-constructor)
  SlotValue(pluss::Series value);    // NOLINT(google-explicit-constructor)
  SlotValue(pluss::Note value);      // NOLINT(google-explicit-constructor)
  SlotValue(pluss::Timeline value);  // NOLINT(google-explicit-constructor)
  SlotValue(pluss::Duration value);  // NOLINT(google-explicit-constructor)
  // Internal: a stored cell.
  explicit SlotValue(detail::SlotCell cell);

  bool defined() const noexcept;
  bool is_null() const;
  // The cell's payload; a null cell has none (check is_null() first), so asking raises pluss::Error.
  SlotKind kind() const;
  pluss::Series as_series() const;
  pluss::Note as_note() const;
  pluss::Timeline as_timeline() const;
  pluss::Duration as_duration() const;
  pluss::table::ShelfValue::HostAny host() const;
  double to_dbl() const;
  std::int64_t to_int() const;
  std::string to_str() const;

private:
  friend class Slot;
  friend class Registry;
  friend struct detail::SlotKindAccess;
  friend struct detail::RegistryAccess;
  const detail::SlotCell& cell() const;
  detail::CellKind state() const;  // internal: the cell's kind, or Null

  std::optional<detail::SlotCell> value_{};
};

class Slot {
public:
  // One value for Slot::mix: a C++ number (a Series cell of the number's own dtype), text (an ISO 8601 date or
  // date-time is a Timeline cell, an ISO 8601 duration such as "PT1H30M" a Duration cell, any other text a Note
  // cell), a Pluss value, or pluss::series::null. It exists only to be read by mix: a Slot cell itself is always a
  // Pluss value.
  class MixValue {
  public:
    template <typename T>
      requires std::is_arithmetic_v<T>
    MixValue(T value) : value_(number(value)) {}  // NOLINT(google-explicit-constructor)
    MixValue(const char* text);                  // NOLINT(google-explicit-constructor)
    MixValue(std::string_view text);             // NOLINT(google-explicit-constructor)
    MixValue(const std::string& text);           // NOLINT(google-explicit-constructor)
    MixValue(SlotValue value);                   // NOLINT(google-explicit-constructor)
    MixValue(pluss::Series value);               // NOLINT(google-explicit-constructor)
    MixValue(pluss::Note value);                 // NOLINT(google-explicit-constructor)
    MixValue(pluss::Timeline value);             // NOLINT(google-explicit-constructor)
    MixValue(pluss::Duration value);             // NOLINT(google-explicit-constructor)
    MixValue(pluss::null_t);                     // NOLINT(google-explicit-constructor)

  private:
    friend class Slot;
    // Each C++ number type maps to the fixed-width one of the same signedness and size.
    template <typename T>
    static detail::SlotCell number(T value) {
      if constexpr (std::is_same_v<T, bool>) return detail::mix_cell(value);
      else if constexpr (std::is_floating_point_v<T>) {
        if constexpr (sizeof(T) <= sizeof(float)) return detail::mix_cell(static_cast<float>(value));
        else return detail::mix_cell(static_cast<double>(value));
      } else if constexpr (std::is_signed_v<T>) {
        if constexpr (sizeof(T) == sizeof(std::int8_t)) return detail::mix_cell(static_cast<std::int8_t>(value));
        else if constexpr (sizeof(T) == sizeof(std::int16_t)) return detail::mix_cell(static_cast<std::int16_t>(value));
        else if constexpr (sizeof(T) == sizeof(std::int32_t)) return detail::mix_cell(static_cast<std::int32_t>(value));
        else return detail::mix_cell(static_cast<std::int64_t>(value));
      } else {
        if constexpr (sizeof(T) == sizeof(std::uint8_t)) return detail::mix_cell(static_cast<std::uint8_t>(value));
        else if constexpr (sizeof(T) == sizeof(std::uint16_t)) return detail::mix_cell(static_cast<std::uint16_t>(value));
        else if constexpr (sizeof(T) == sizeof(std::uint32_t)) return detail::mix_cell(static_cast<std::uint32_t>(value));
        else return detail::mix_cell(static_cast<std::uint64_t>(value));
      }
    }
    SlotValue value_;
  };

  // A Slot from plain values, each made a Pluss cell (see MixValue):
  // Slot::mix({"kofi", "2025-11-11", 2.34, "PT1H", pluss::series::null}) holds a Note, a Timeline, a Float64
  // Series, a Duration and a null.
  static Slot mix(std::initializer_list<MixValue> values);

  Slot();
  // A whole Pluss column as a Slot of one kind, as Shelf takes one (a Slot has no case labels):
  // Slot(pluss::make_series({1, 2, 3})), with an optional validity mask marking null cells.
  Slot(const pluss::Series& data, std::optional<pluss::Series> validity_mask = std::nullopt);
  Slot(const pluss::Note& data, std::optional<pluss::Series> validity_mask = std::nullopt);
  Slot(const pluss::Timeline& data, std::optional<pluss::Series> validity_mask = std::nullopt);
  Slot(const pluss::Duration& data, std::optional<pluss::Series> validity_mask = std::nullopt);
  // Cells one by one, each its own Pluss value or null: Slot({series_cell, note_cell, pluss::series::null}).
  explicit Slot(std::vector<SlotValue> cells);
  Slot(std::initializer_list<SlotValue> cells);
  static Slot from_shelf(const pluss::table::Shelf& shelf);
  Slot(const Slot& other);
  Slot(Slot&& other) noexcept;
  Slot& operator=(const Slot& other);
  Slot& operator=(Slot&& other) noexcept;
  ~Slot();

  bool defined() const noexcept;
  bool unique() const noexcept;

  std::int64_t size() const;
  // Cache token: identifies this stored data as of now, not what it contains (as Stream's stamp). A copy of the slot has the
  // same stamp while nothing was edited; a slot rebuilt from equal values has its own. Only meaningful while a copy of the
  // slot is kept alive, because it folds in the handle's address.
  std::uint64_t stamp() const;
  std::int64_t ncases() const;
  bool empty() const;
  std::pair<std::int64_t, std::int64_t> shape() const;
  // The slot's payload: Series, Note, Timeline, Duration, or Mixed when its cells differ in kind (nulls are missing
  // values inside a payload). A slot made from a typed column keeps that column's payload even when empty or all null.
  SlotKind kind() const;
  std::string ptype() const;
  Slot dtype() const;
  // The one cell of a one-cell Slot, as Shelf::value() and Stream::value() box theirs. A cell of a longer Slot is
  // picked out first (slice, take, head, ...).
  SlotValue value() const;

  Slot push(const SlotValue& value) const;
  Slot& push_(const SlotValue& value);
  Slot head(std::int64_t n = 5) const;
  Slot tail(std::int64_t n = 5) const;
  Slot view(std::int64_t start, std::int64_t stop) const;
  Slot top(std::int64_t n) const;
  Slot bottom(std::int64_t n) const;
  Slot slice(std::int64_t start, std::int64_t stop) const;
  Slot take(std::span<const std::int64_t> indices) const;
  Slot sample(std::int64_t n) const;
  Slot sample(std::int64_t n, std::uint64_t random_state, bool replace = false) const;
  template <std::floating_point Float>
  Slot sample(Float frac) const { return sample_fraction_(static_cast<double>(frac), std::nullopt, false); }
  template <std::floating_point Float>
  Slot sample(Float frac, std::uint64_t random_state, bool replace = false) const {
    return sample_fraction_(static_cast<double>(frac), random_state, replace);
  }
  Slot shuffle(std::optional<std::uint64_t> random_state = std::nullopt) const;
  Slot append(const Slot& other) const;
  Slot shift(std::int64_t periods = 1) const;
  Slot arrange(bool ascending = true, bool nulls_last = true) const;
  Slot sort(bool ascending = true, bool nulls_last = true) const;
  Slot interp(std::int64_t limit = -1) const;
  // Value replacement in a numeric slot, as Shelf and Stream replace values (a null `to` makes the cell missing).
  Slot replace(double from, double to) const;
  Slot replace(double from, pluss::null_t to) const;
  Slot replace(pluss::null_t from, double to) const;
  Slot ffill(std::int64_t limit = -1) const;
  Slot bfill(std::int64_t limit = -1) const;
  Slot filter(const std::function<bool(const SlotValue&)>& predicate) const;
  Slot filter(const pluss::table::Shelf& bool_mask) const;
  Slot transform(const std::function<SlotValue(const SlotValue&)>& fn) const;
  Slot map(const std::function<SlotValue(const SlotValue&)>& fn) const;
  Slot flow(const std::function<Slot(const Slot&)>& fn) const;
  Slot fold(const std::function<Slot(const Slot&)>& fn,
            pluss::table::ResultShape shape = pluss::table::ResultShape::Reduce) const;
  Slot transform(const std::function<Slot(const Slot&)>& fn,
                 pluss::table::ResultShape shape = pluss::table::ResultShape::Preserve) const;
  SlotGroupBuilder group(const pluss::table::ShelfGroupOptions& options = {}) const;
  SlotGroupBuilder group(const pluss::table::ShelfGroupOptions& options, const Policy::Kinds& kinds) const;
  Slot describe(bool render = false) const;
  Slot describe(bool render, const Policy::Kinds& kinds) const;
  Registry extract(std::string_view pattern,
      pluss::msharp::RangeView::Of<std::string_view> names = {}) const;
  Registry regify(std::string_view field = {}) const;
  std::string info_string() const;
  void info() const;
  void info(std::ostream& os) const;
  pluss::kindle::StreamPlotAccessor plot() const;
  pluss::kindle::StreamPlotAccessor plot(const pluss::table::DataFramePlotOptions& options) const;
  SlotTimeSeriesAccessor ts() const;
  SlotTimeSeriesAccessor ts(const Policy::Kinds& kinds) const;
  Slot put(const pluss::table::Shelf& bool_mask, const Slot& value) const;
  Slot put(const pluss::table::Shelf& bool_mask, double value) const;
  Slot put(const pluss::table::Shelf& bool_mask, std::string_view value) const;
  Slot put(const pluss::table::Shelf& bool_mask, pluss::null_t value) const;
  static Slot select(pluss::msharp::RangeView::Of<pluss::table::Shelf> conditions,
                     pluss::msharp::RangeView::Of<Slot> choices,
                     const Slot& default_value);
  Slot concat(const Slot& other) const;
  std::unordered_map<std::string, std::int64_t> type_counts() const;

  Slot isnull() const;
  Slot notnull() const;
  Slot invalid() const;
  // Each cell contains one scalar Pluss value or null. NaN and infinity are
  // values, not missing cells (see table/NonFinite.h).
  Slot isnan() const;
  Slot notnan() const;
  Slot isinf() const;
  Slot isposinf() const;
  Slot isneginf() const;
  Slot notinf() const;
  Slot isfinite() const;
  std::int64_t nnull() const;
  std::int64_t nnan() const;
  std::int64_t nposinf() const;
  std::int64_t nneginf() const;
  Slot dropnan() const;
  Slot dropinf() const;
  Slot dropposinf() const;
  Slot dropneginf() const;
  Slot dropinvalid() const;
  Slot fillinvalid(const pluss::mic::FillValue& value) const;
  Slot fillnan(const pluss::mic::FillValue& value) const;
  Slot fillinf(const pluss::mic::FillValue& value) const;
  Slot fillposinf(const pluss::mic::FillValue& value) const;
  Slot fillneginf(const pluss::mic::FillValue& value) const;
  Slot fillnull(double value) const;
  Slot fillnull(const pluss::mic::FillValue& value) const { return value.dispatch([&](const auto& v) { return fillnull(v); }); }
  Slot fillnull(std::string_view value) const;
  Slot fillnull(const char* value) const {
    return fillnull(std::string_view{value != nullptr ? value : ""});
  }
  Slot fillnull(const pluss::Timeline& value) const;
  Slot fillnull(const pluss::Duration& value) const;
  Slot& fillnull_(double value);
  Slot& fillnull_(const pluss::mic::FillValue& value) { return value.dispatch([&](const auto& v) -> Slot& { return fillnull_(v); }); }
  Slot& fillnull_(std::string_view value);
  Slot& fillnull_(const pluss::Timeline& value);
  Slot& fillnull_(const pluss::Duration& value);
  Slot dropnull() const;
  Slot distinct(pluss::kindle::DistinctOptions options = {}) const;
  Slot freq(pluss::kindle::FreqOptions options = {}) const;
  SlotValue ndistinct(pluss::kindle::DistinctOptions options = {}) const;
  SlotCastAccessor cast() const;
  SlotCastAccessor cast(const pluss::table::ShelfCastOptions& options) const;
  Slot astype(pluss::codem::ScalarType dtype) const;
  SlotNoteAccessor nt() const;
  SlotNoteAccessor nt(const Policy::Kinds& kinds) const;
  SlotTimelineAccessor tl() const;
  SlotTimelineAccessor tl(const Policy::Kinds& kinds) const;
  SlotValue sum() const;
  SlotValue prod() const;
  SlotValue count(bool count_true = true) const;
  SlotValue any(bool skipnull = true) const;
  SlotValue all(bool skipnull = true) const;
  SlotValue mean() const;
  SlotValue median() const;
  Slot percentiles(pluss::msharp::RangeView::Double points = {0.25, 0.5, 0.75},
                   std::int64_t min_count = 1) const;
  Slot mode(bool drop_nulls = true) const;
  Slot rank(pluss::table::RankTieRule ties = pluss::table::RankTieRule::Average,
            pluss::table::RankNullRule nulls = pluss::table::RankNullRule::Keep,
            bool ascending = true,
            bool percentage = false) const;
  Slot duplicated(bool keep_first = true, bool keep_last = false) const;
  Slot repeated() const;
  SlotValue var(bool unbiased = true) const;
  SlotValue var(const pluss::table::StatisticOptions& options) const;
  SlotValue std(bool unbiased = true) const;
  SlotValue std(const pluss::table::StatisticOptions& options) const;
  SlotValue min() const;
  SlotValue max() const;
  SlotValue csmin() const;
  SlotValue csmax() const;
  Slot abs() const;
  Slot clip(double min_value, double max_value) const;
  Slot log() const;
  Slot exp() const;
  Slot add(double other) const;
  Slot add(const Slot& other) const;
  Slot radd(double other) const;
  Slot radd(const Slot& other) const;
  Slot sub(double other) const;
  Slot sub(const Slot& other) const;
  Slot rsub(double other) const;
  Slot rsub(const Slot& other) const;
  Slot mul(double other) const;
  Slot mul(const Slot& other) const;
  Slot rmul(double other) const;
  Slot rmul(const Slot& other) const;
  Slot div(double other) const;
  Slot div(const Slot& other) const;
  Slot rdiv(double other) const;
  Slot rdiv(const Slot& other) const;
  Slot truediv(double other) const;
  Slot truediv(const Slot& other) const;
  Slot rtruediv(double other) const;
  Slot rtruediv(const Slot& other) const;
  Slot floordiv(double other) const;
  Slot floordiv(const Slot& other) const;
  Slot rfloordiv(double other) const;
  Slot rfloordiv(const Slot& other) const;
  Slot mod(double other) const;
  Slot mod(const Slot& other) const;
  Slot rmod(double other) const;
  Slot rmod(const Slot& other) const;
  Slot pow(double other) const;
  Slot pow(const Slot& other) const;
  Slot rpow(double other) const;
  Slot rpow(const Slot& other) const;
  Slot round(std::int64_t decimals = 0) const;
  Slot compare(double other, pluss::table::ShelfBinaryCompareOp op) const;
  Slot compare(std::string_view other, pluss::table::ShelfBinaryCompareOp op) const;
  Slot compare(const Slot& other, pluss::table::ShelfBinaryCompareOp op) const;
  Slot eq(double other) const;
  Slot eq(std::string_view other) const;
  Slot eq(const Slot& other) const;
  Slot ne(double other) const;
  Slot ne(std::string_view other) const;
  Slot ne(const Slot& other) const;
  Slot lt(double other) const;
  Slot lt(std::string_view other) const;
  Slot lt(const Slot& other) const;
  Slot le(double other) const;
  Slot le(std::string_view other) const;
  Slot le(const Slot& other) const;
  Slot gt(double other) const;
  Slot gt(std::string_view other) const;
  Slot gt(const Slot& other) const;
  Slot ge(double other) const;
  Slot ge(std::string_view other) const;
  Slot ge(const Slot& other) const;
  Slot land(const Slot& other) const;
  Slot rand(const Slot& other) const;
  Slot lor(const Slot& other) const;
  Slot ror(const Slot& other) const;
  Slot lxor(const Slot& other) const;
  Slot rxor(const Slot& other) const;
  Slot between(double lo, double hi, bool inclusive = false) const;
  Slot between(double lo, double hi, bool include_left, bool include_right) const;
  Slot between(std::string_view lo, std::string_view hi, bool inclusive = true) const;
  Slot between(std::string_view lo, std::string_view hi, bool include_left, bool include_right) const;
  Slot between(const Slot& lo, const Slot& hi, bool inclusive = true) const;
  Slot between(const Slot& lo, const Slot& hi, bool include_left, bool include_right) const;
  Slot bucketize(pluss::msharp::RangeView::Double bins,
                 pluss::msharp::RangeView::Int labels = {},
                 bool right = true,
                 bool include_lowest = true) const;
  Slot window(std::int64_t width, pluss::table::ShelfWindowOp op,
              std::int64_t min_periods = 1) const;
  Slot weigh(pluss::msharp::RangeView::Double weights,
             pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
             std::int64_t min_count = 1) const;
  Slot bounded(const pluss::table::WindowBoundsFn& bounds,
               pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
               const pluss::table::WindowOptions& options = {}) const;
  Slot cumsum(bool skip_nulls = true) const;
  Slot cumprod(bool skip_nulls = true) const;
  Slot cummin(bool skip_nulls = true) const;
  Slot cummax(bool skip_nulls = true) const;
  Slot scan(pluss::table::ScanStatistic statistic, bool skip_nulls = true) const;
  SlotValue se(pluss::table::ErrorTarget target = pluss::table::ErrorTarget::Mean,
          const pluss::table::StatisticOptions& options = {}) const;
  SlotValue skew(std::int64_t min_count = 3) const;
  SlotValue kurtosis(std::int64_t min_count = 4) const;
  double corr(const Slot& other,
              pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson) const;
  SlotValue corr_with(const Slot& other,
                 pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson,
                 std::int64_t min_count = 1) const;
  SlotValue covar(const Slot& other, const pluss::table::StatisticOptions& options = {}) const;
  SlotValue matmul(const Slot& other) const;


  // Mixed-kind overloads: the same operation with a Policy::Kinds choice for a
  // Slot that holds more than one kind. With Policy::Kinds{} (Strict) each is
  // identical to the overload without it.
  SlotValue sum(const Policy::Kinds& kinds) const;
  SlotValue prod(const Policy::Kinds& kinds) const;
  SlotValue count(bool count_true, const Policy::Kinds& kinds) const;
  SlotValue mean(const Policy::Kinds& kinds) const;
  SlotValue median(const Policy::Kinds& kinds) const;
  SlotValue var(bool unbiased, const Policy::Kinds& kinds) const;
  SlotValue var(const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds) const;
  SlotValue std(bool unbiased, const Policy::Kinds& kinds) const;
  SlotValue std(const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds) const;
  SlotValue se(pluss::table::ErrorTarget target, const pluss::table::StatisticOptions& options,
               const Policy::Kinds& kinds) const;
  SlotValue skew(std::int64_t min_count, const Policy::Kinds& kinds) const;
  SlotValue kurtosis(std::int64_t min_count, const Policy::Kinds& kinds) const;
  Slot percentiles(pluss::msharp::RangeView::Double points, std::int64_t min_count, const Policy::Kinds& kinds) const;
  SlotValue min(const Policy::Kinds& kinds) const;
  SlotValue max(const Policy::Kinds& kinds) const;
  SlotValue csmin(const Policy::Kinds& kinds) const;
  SlotValue csmax(const Policy::Kinds& kinds) const;
  Slot mode(bool drop_nulls, const Policy::Kinds& kinds) const;
  Slot abs(const Policy::Kinds& kinds) const;
  Slot clip(double min_value, double max_value, const Policy::Kinds& kinds) const;
  Slot log(const Policy::Kinds& kinds) const;
  Slot exp(const Policy::Kinds& kinds) const;
  Slot round(std::int64_t decimals, const Policy::Kinds& kinds) const;
  Slot interp(std::int64_t limit, const Policy::Kinds& kinds) const;
  Slot replace(double from, double to, const Policy::Kinds& kinds) const;
  Slot replace(double from, pluss::null_t to, const Policy::Kinds& kinds) const;
  Slot replace(pluss::null_t from, double to, const Policy::Kinds& kinds) const;
  Slot cumsum(bool skip_nulls, const Policy::Kinds& kinds) const;
  Slot cumprod(bool skip_nulls, const Policy::Kinds& kinds) const;
  Slot cummin(bool skip_nulls, const Policy::Kinds& kinds) const;
  Slot cummax(bool skip_nulls, const Policy::Kinds& kinds) const;
  Slot scan(pluss::table::ScanStatistic statistic, bool skip_nulls, const Policy::Kinds& kinds) const;
  Slot window(std::int64_t width, pluss::table::ShelfWindowOp op, std::int64_t min_periods,
              const Policy::Kinds& kinds) const;
  Slot weigh(pluss::msharp::RangeView::Double weights, pluss::table::WindowStatistic statistic,
             std::int64_t min_count, const Policy::Kinds& kinds) const;
  Slot add(double other, const Policy::Kinds& kinds) const;
  Slot add(const Slot& other, const Policy::Kinds& kinds) const;
  Slot radd(double other, const Policy::Kinds& kinds) const;
  Slot radd(const Slot& other, const Policy::Kinds& kinds) const;
  Slot sub(double other, const Policy::Kinds& kinds) const;
  Slot sub(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rsub(double other, const Policy::Kinds& kinds) const;
  Slot rsub(const Slot& other, const Policy::Kinds& kinds) const;
  Slot mul(double other, const Policy::Kinds& kinds) const;
  Slot mul(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rmul(double other, const Policy::Kinds& kinds) const;
  Slot rmul(const Slot& other, const Policy::Kinds& kinds) const;
  Slot div(double other, const Policy::Kinds& kinds) const;
  Slot div(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rdiv(double other, const Policy::Kinds& kinds) const;
  Slot rdiv(const Slot& other, const Policy::Kinds& kinds) const;
  Slot truediv(double other, const Policy::Kinds& kinds) const;
  Slot truediv(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rtruediv(double other, const Policy::Kinds& kinds) const;
  Slot rtruediv(const Slot& other, const Policy::Kinds& kinds) const;
  Slot floordiv(double other, const Policy::Kinds& kinds) const;
  Slot floordiv(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rfloordiv(double other, const Policy::Kinds& kinds) const;
  Slot rfloordiv(const Slot& other, const Policy::Kinds& kinds) const;
  Slot mod(double other, const Policy::Kinds& kinds) const;
  Slot mod(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rmod(double other, const Policy::Kinds& kinds) const;
  Slot rmod(const Slot& other, const Policy::Kinds& kinds) const;
  Slot pow(double other, const Policy::Kinds& kinds) const;
  Slot pow(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rpow(double other, const Policy::Kinds& kinds) const;
  Slot rpow(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rank(pluss::table::RankTieRule ties, pluss::table::RankNullRule nulls, bool ascending,
            bool percentage, const Policy::Kinds& kinds) const;
  Slot bucketize(pluss::msharp::RangeView::Double bins, pluss::msharp::RangeView::Int labels,
                 bool right, bool include_lowest, const Policy::Kinds& kinds) const;
  Slot between(double lo, double hi, bool inclusive, const Policy::Kinds& kinds) const;
  Slot between(double lo, double hi, bool include_left, bool include_right, const Policy::Kinds& kinds) const;
  Slot compare(double other, pluss::table::ShelfBinaryCompareOp op, const Policy::Kinds& kinds) const;
  Slot compare(const Slot& other, pluss::table::ShelfBinaryCompareOp op, const Policy::Kinds& kinds) const;
  Slot lt(double other, const Policy::Kinds& kinds) const;
  Slot lt(const Slot& other, const Policy::Kinds& kinds) const;
  Slot le(double other, const Policy::Kinds& kinds) const;
  Slot le(const Slot& other, const Policy::Kinds& kinds) const;
  Slot gt(double other, const Policy::Kinds& kinds) const;
  Slot gt(const Slot& other, const Policy::Kinds& kinds) const;
  Slot ge(double other, const Policy::Kinds& kinds) const;
  Slot ge(const Slot& other, const Policy::Kinds& kinds) const;
  Slot isfinite(const Policy::Kinds& kinds) const;
  Slot duplicated(bool keep_first, bool keep_last, const Policy::Kinds& kinds) const;
  Slot sort(bool ascending, bool nulls_last, const Policy::Kinds& kinds) const;
  Slot arrange(bool ascending, bool nulls_last, const Policy::Kinds& kinds) const;
  Slot top(std::int64_t n, const Policy::Kinds& kinds) const;
  Slot bottom(std::int64_t n, const Policy::Kinds& kinds) const;
  double corr(const Slot& other, pluss::table::ShelfCorrMethod method, const Policy::Kinds& kinds) const;
  SlotValue corr_with(const Slot& other, pluss::table::ShelfCorrMethod method, std::int64_t min_count,
                      const Policy::Kinds& kinds) const;
  SlotValue covar(const Slot& other, const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds) const;
  SlotValue matmul(const Slot& other, const Policy::Kinds& kinds) const;
  Slot compare(std::string_view other, pluss::table::ShelfBinaryCompareOp op, const Policy::Kinds& kinds) const;
  Slot lt(std::string_view other, const Policy::Kinds& kinds) const;
  Slot le(std::string_view other, const Policy::Kinds& kinds) const;
  Slot gt(std::string_view other, const Policy::Kinds& kinds) const;
  Slot ge(std::string_view other, const Policy::Kinds& kinds) const;
  Slot between(std::string_view lo, std::string_view hi, bool inclusive, const Policy::Kinds& kinds) const;
  Slot between(std::string_view lo, std::string_view hi, bool include_left, bool include_right, const Policy::Kinds& kinds) const;
  Slot between(const Slot& lo, const Slot& hi, bool inclusive, const Policy::Kinds& kinds) const;
  Slot between(const Slot& lo, const Slot& hi, bool include_left, bool include_right, const Policy::Kinds& kinds) const;
  Slot land(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rand(const Slot& other, const Policy::Kinds& kinds) const;
  Slot lor(const Slot& other, const Policy::Kinds& kinds) const;
  Slot ror(const Slot& other, const Policy::Kinds& kinds) const;
  Slot lxor(const Slot& other, const Policy::Kinds& kinds) const;
  Slot rxor(const Slot& other, const Policy::Kinds& kinds) const;
  Slot bounded(const pluss::table::WindowBoundsFn& bounds, pluss::table::WindowStatistic statistic,
               const pluss::table::WindowOptions& options, const Policy::Kinds& kinds) const;

  // Conversion for bridge paths (throws when slot is not stream-compatible).
  pluss::kindle::Stream kindelize() const;
  Slot scribbelize() const;
  // 1D counterpart to Registry::tabelize()/Axel::tabelize().
  pluss::table::Shelf tabelize() const;

  pluss::Series as_series() const;
  pluss::Note as_note() const;
  pluss::Timeline as_timeline() const;
  pluss::Duration as_duration() const;

  std::string to_string() const;
  std::string to_json() const;

  // The name label, as a Shelf and a Stream carry one: information about where the slot came from, which
  // Registry::fields(name) sets to the field's name and printing shows ("Name: field_0, ptype: Series"). The registry's
  // field name is what names a field; a slot put into a registry leaves its label behind.
  bool named() const;
  std::string name() const;
  Slot name(std::string value) const;
  Slot unname() const;

private:
  friend class Registry;
  friend class SlotValue;
  friend struct detail::SlotKindAccess;
  friend struct detail::RegistryAccess;
  friend class SlotCastAccessor;
  using Value = detail::SlotCell;
  // Internal: what the cells show (Empty and Null are states, not payloads); kind() is the public answer.
  detail::CellKind state() const;
  friend const std::vector<detail::SlotCell>& detail::slot_cells(const Slot& slot);
  friend const detail::SlotCell& detail::slot_at(const Slot& slot, std::int64_t i);
  friend std::optional<detail::PackedSlotView> detail::slot_packed_view(const Slot& slot);
  friend Slot detail::make_packed_slot(detail::PackedSlotSnapshot snapshot);
  friend Slot detail::make_slot(std::vector<detail::SlotCell> cells);
  friend Slot detail::make_slot(std::initializer_list<detail::SlotCell> cells);
  friend Slot detail::make_slot(detail::SlotCell cell);
  friend detail::CellKind detail::slot_state(const Slot& slot);
  explicit Slot(pluss::msharp::intrusive_ptr<detail::SlotImpl> impl);
  explicit Slot(std::vector<Value> cells);
  static Slot of(Value cell);
  static std::vector<Value> cells_of(std::span<const SlotValue> cells);
  // Indexed cell access is internal: the public cell is SlotValue (value(), callbacks).
  const std::vector<Value>& values() const;
  const Value& at(std::int64_t i) const;
  SlotValue value(std::int64_t i) const;
  bool streamable() const;
  void ensure_streamable(std::string_view where = "Slot") const;
  Slot sample_fraction_(double frac, std::optional<std::uint64_t> random_state, bool replace) const;
  Slot cast(pluss::table::ShelfCastTarget target,
            const pluss::table::ShelfCastOptions& options) const;
  const detail::SlotImpl& impl_ref_() const;
  detail::SlotImpl& mut_impl_();
  // A result that picks out some of this slot's cells (head, slice, take, filter, the drop* family) keeps its name
  // label, as a Shelf's and a Stream's do.
  Slot keep_name_(Slot out) const;

  pluss::msharp::intrusive_ptr<detail::SlotImpl> impl_{nullptr};
  // The name label (see named()): kept on the handle, so naming a slot never copies its cells.
  std::optional<std::string> name_{};
};

class SlotGroupBuilder {
public:
  explicit SlotGroupBuilder(Slot value, pluss::table::ShelfGroupOptions options = {});
  SlotGrouped by(const Slot& key) const;
  SlotGrouped by(const pluss::table::Shelf& key) const;
private:
  friend class Slot;
  // Cells of the base Slot the values came from (mixed-kind policy); the key
  // is taken at the same positions. Empty: the values are the whole Slot.
  std::vector<std::int64_t> positions_{};
  Slot value_{};
  pluss::table::ShelfGroupOptions options_{};
};

class SlotGrouped {
public:
  explicit SlotGrouped(pluss::kindle::StreamGrouped grouped);
  Registry agg(pluss::msharp::RangeView::Of<pluss::table::ShelfGroupSpec> specs) const;
  Registry agg(std::initializer_list<pluss::table::ShelfGroupSpec> specs) const;
  Slot transform(pluss::table::GroupOp op) const;
  Slot filter(const pluss::Series& keep) const;
  Slot filter(const pluss::table::Shelf& keep) const;
  Registry count() const;
  Registry ndistinct() const;
  Registry sum() const;
  Registry mean() const;
  Registry median() const;
  Registry min() const;
  Registry max() const;
  Registry std() const;
  Registry var() const;
  Registry mode() const;
private:
  pluss::kindle::StreamGrouped grouped_;
};

class SlotTimeSeriesAccessor {
public:
  explicit SlotTimeSeriesAccessor(Slot base);
  SlotTimeSeriesAccessor(Slot base, Policy::Kinds kinds);
  Slot returns(std::int64_t periods = 1) const;
  Slot log_returns(std::int64_t periods = 1) const;
  Slot diff(std::int64_t periods = 1) const;
  Slot lag(std::int64_t periods = 1) const;
  Slot lead(std::int64_t periods = 1) const;
  Slot rolling(std::int64_t window,
               pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
               const pluss::table::WindowOptions& options = {}) const;
  Slot rolling(const Slot& axis, std::string_view duration,
               pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
               const pluss::table::StatisticOptions& options = {},
               pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Slot rolling(const Slot& axis, const Slot& groups, std::string_view duration,
               pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
               const pluss::table::StatisticOptions& options = {},
               pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Slot timed(const Slot& axis, std::int64_t duration_nanos,
             pluss::table::TimeWindowStatistic statistic = pluss::table::TimeWindowStatistic::Mean,
             const pluss::table::StatisticOptions& options = {},
             pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Slot grouped(const Slot& groups, std::int64_t window,
               pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
               const pluss::table::WindowOptions& options = {}) const;
  Slot expanding(pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
                 const pluss::table::StatisticOptions& options = {}) const;
  Slot ewm(double alpha,
           pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
           bool adjusted = true, bool bias_corrected = true,
           std::int64_t min_count = 1, bool ignore_nulls = false) const;
  Slot zscore_rolling(std::int64_t window, std::int64_t min_periods = 1,
                      double epsilon = 1e-12) const;
  Slot fill_gaps(pluss::subsp::stats::ts::GapFillMode mode =
                     pluss::subsp::stats::ts::GapFillMode::Forward,
                 std::optional<double> constant = std::nullopt) const;
  Slot align_to(const Slot& source_axis, const Slot& target_axis,
                pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Slot align_to(const Slot& source_axis, const Slot& target_axis,
                pluss::table::TsAlignMode mode,
                pluss::subsp::stats::ts::GapFillMode fill_mode,
                std::optional<double> constant = std::nullopt) const;
  Registry lag_block(pluss::msharp::RangeView::Int lags) const;
  Registry rolling_block(pluss::msharp::RangeView::Int windows,
                                       const pluss::table::TsRollingBlockOptions& options = {}) const;
  Registry calendar(const Slot& axis) const;
  Slot sort(const Slot& axis, bool ascending = true, bool nulls_last = true) const;
private:
  pluss::kindle::StreamTimeSeriesAccessor stream_ts() const;
  Slot base_;
  std::optional<Policy::Kinds> kinds_{};
};

class SlotCastAccessor {
public:
  explicit SlotCastAccessor(Slot base, pluss::table::ShelfCastOptions options = {});

  Slot series() const;
  Slot note() const;
  Slot timeline() const;
  Slot duration() const;

private:
  Slot base_{};
  pluss::table::ShelfCastOptions options_{};
};

class SlotNoteAccessor {
public:
  explicit SlotNoteAccessor(Slot base);
  SlotNoteAccessor(Slot base, Policy::Kinds kinds);

  Slot strip() const;
  Slot strip(std::string_view chars) const;
  Slot lstrip() const;
  Slot lstrip(std::string_view chars) const;
  Slot rstrip() const;
  Slot rstrip(std::string_view chars) const;
  Slot lower() const;
  Slot upper() const;
  Slot casefold() const;
  Slot titlecase() const;
  Slot length() const;
  Slot starts(std::string_view prefix) const;
  Slot ends(std::string_view suffix) const;
  Slot has(std::string_view needle,
           const pluss::table::TextOptions& options = {}) const;
  Slot count(std::string_view pattern) const;
  Slot count(std::string_view pattern,
             const pluss::table::TextOptions& options) const;
  Slot matches(std::string_view pattern, bool full = false) const;
  Slot fullmatch(std::string_view pattern) const;
  Registry findall(std::string_view pattern) const;
  Registry findall(std::string_view pattern,
                                  const pluss::table::TextOptions& options) const;
  Registry split(std::string_view delimiter,
                                std::int64_t limit = -1,
                                std::string prefix = "part") const;
  Registry split(std::string_view pattern,
                                const pluss::table::TextOptions& options) const;
  Registry partition(std::string_view separator,
                                    std::string prefix = "part") const;
  Slot pad(std::int64_t width,
           pluss::table::TextAlign align = pluss::table::TextAlign::Left,
           char fill = ' ') const;
  Slot chars(std::int64_t start,
             std::optional<std::int64_t> stop = std::nullopt,
             std::int64_t step = 1) const;
  Slot normalize(pluss::table::UnicodeForm form = pluss::table::UnicodeForm::NFC) const;
  Slot encode(std::string_view encoding = "base64") const;
  Registry indicate(std::string_view delimiter = "|",
                                   std::string prefix = "") const;
  Slot replace(std::string_view from, std::string_view to) const;
  Slot replace(std::string_view from,
               std::string_view to,
               const pluss::table::TextOptions& options) const;

private:
  Slot base_{};
  std::optional<Policy::Kinds> kinds_{};
};

class SlotTimelineAccessor {
public:
  explicit SlotTimelineAccessor(Slot base);
  SlotTimelineAccessor(Slot base, Policy::Kinds kinds);

  Slot isnat() const;
  Slot valid() const;
  Slot year() const;
  Slot month() const;
  Slot day() const;
  Slot hour() const;
  Slot minute() const;
  Slot second() const;
  Slot weekday() const;
  Slot yearday() const;
  Slot quarter() const;
  Slot week() const;
  Slot weekend() const;
  Slot month_start() const;
  Slot month_end() const;
  Slot leap() const;
  Slot weekday_name() const;
  Slot month_name() const;
  Slot fmt(std::string_view pattern) const;
  Slot iso() const;
  Slot epoch(pluss::table::TimeUnit unit = pluss::table::TimeUnit::Nanos) const;
  Slot floor(std::string_view unit) const;
  Slot ceil(std::string_view unit) const;
  Slot round(std::string_view unit) const;
  Slot date() const;
  Slot time() const;
  Slot shift(std::int64_t periods, std::string_view freq) const;
  Slot period(std::string_view freq) const;
  Slot tz(std::string_view name) const;
  Slot localize(const pluss::table::TimelineLocalizeOptions& options = {}) const;
  Slot utc() const;

private:
  Slot base_{};
  std::optional<Policy::Kinds> kinds_{};
};

std::ostream& operator<<(std::ostream& os, const Slot& slot);

} // namespace pluss::scribble
