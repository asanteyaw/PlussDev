#pragma once

#include "common/FillValue.h"
#include "kindle/Join.h"
#include "common/Policy.h"

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <optional>
#include <memory>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "common/StringViewNameRange.h"
#include "MSharp/IntrusivePtr.h"
#include "scribble/Slot.h"
#include "loader/Config.h"
#include "loader/CsvLoader.h"
#include "loader/ExcelLoader.h"

namespace pluss::kindle {
class Catalog;
class CatalogSqlPrepared;
struct CatalogMatch;
struct CatalogReduceOptions;
class CatalogGrouped;
class CatalogSortBuilder;
class CatalogTimeSeriesAccessor;
class CatalogTsResampler;
class Axel;
struct PayloadValues;
struct TabelizePolicy;
}

namespace pluss::table {
class DataFrame;
}

namespace pluss::scribble {

namespace detail {
class RegistryImpl;
struct RegistryAccess;
struct RowView;
}

class RegistrySqlAccessor;
class RegistryGroupBuilder;
class RegistrySortBuilder;
class RegistrySearchAccessor;
class RegistryTimeSeriesAccessor;
class RegistryTsWindowAccessor;
class RegistryTsResampler;
class RegistryGrouped;
class RegistrySqlPrepared;
class RegistryFieldAxisAccessor;
class RegistryLabelAccessor;
class RegistryCastAccessor;
class RegistryNoteAccessor;
class RegistryTimelineAccessor;

// Which axis a reduction consumes. State (the default) reduces down each field and gives one value per field; Field
// reduces across the fields at each state and gives one value per state. (Catalog's Entry and Key, in Registry's words.)
enum class Axis : std::uint8_t {
  State = 0,
  Field = 1,
};

// How a reduction runs: the axis, whether a missing value takes part (skipnull = false makes the result null wherever
// one does), the variance denominator, how states line up across fields (the ragged policy: else the registry's
// carried one, else the agreed baseline: positions from the head, only existing valid values contribute), and which
// cells a field of mixed kinds contributes (the kinds policy: else the registry's carried one, else Strict).
struct RegistryReduceOptions {
  Axis axis{Axis::State};
  bool skipnull{true};
  bool unbiased{true};
  std::optional<pluss::mic::Policy::Ragged> ragged{};
  std::optional<Policy::Kinds> kinds{};
};

// What Registry::sql takes. `sql` is everything DataFrame's SQL takes (its `sources` are ignored: name Registries
// below). The registry is one rectangular table under `ragged` (else the policy the registry carries, else Strict).
struct RegistrySqlOptions {
  pluss::table::DataFrame::SqlOptions sql{};
  std::vector<std::pair<std::string, const class Registry*>> sources{};
  std::optional<pluss::mic::Policy::Ragged> ragged{};
  // How a field of mixed kinds is read in the whole-registry table (else the policy the registry carries, else the
  // field is left out of it).
  std::optional<Policy::Kinds> kinds{};
};

// What Registry::ts takes: the fields that name the time axis, the group and the anchor (Catalog's CatalogTsOptions,
// for fields), and how a field of mixed kinds is read (else the kinds policy the registry carries, else it is left out
// of the series).
struct RegistryTsOptions {
  std::string axis{};
  std::string group{};
  std::string anchor{};
  std::optional<Policy::Kinds> kinds{};
};

class Registry {
public:
  using const_iterator = std::vector<std::string>::const_iterator;

  Registry();
  explicit Registry(std::vector<std::pair<std::string, Slot>> fields);
  Registry(std::initializer_list<std::pair<std::string, Slot>> fields);
  Registry(const Registry& other);
  Registry(Registry&& other) noexcept;
  Registry& operator=(const Registry& other);
  Registry& operator=(Registry&& other) noexcept;
  ~Registry();

  static Registry load(std::string_view source_type, std::string_view filepath);
  static Registry load(std::string_view source_type,
                       std::string_view filepath,
                       const pluss::loader::Config& config);
  static Registry load_csv(std::string_view filepath);
  static Registry load_csv(std::string_view filepath, const pluss::loader::ReadCsvOptions& options);
  static Registry load_csv(std::string_view filepath, const pluss::loader::Config& config);
  static Registry load_txt(std::string_view filepath);
  static Registry load_txt(std::string_view filepath, const pluss::loader::Config& config);
  static Registry load_excel(std::string_view filepath);
  static Registry load_excel(std::string_view filepath, const pluss::loader::ReadExcelOptions& options);
  static Registry load_excel(std::string_view filepath, const pluss::loader::Config& config);
  static Registry load_parquet(std::string_view filepath);
  static Registry load_parquet(std::string_view filepath, const pluss::loader::Config& config);
  static Registry load_json(std::string_view filepath);
  static Registry load_json(std::string_view filepath, const pluss::loader::Config& config);

  bool defined() const noexcept;
  bool unique() const noexcept;

  std::int64_t nstate() const;
  std::int64_t minstate() const;
  std::int64_t maxstate() const;
  std::int64_t nfields() const;
  std::pair<std::int64_t, std::int64_t> shape() const;
  bool empty() const;
  // shape() is (the longest field's state count, the number of fields); nstate, minstate, maxstate and nfields say
  // what each counts.
  // One text per field, in fields() order: the field's kind ("Mixed" when its cells differ in kind), and the kind
  // with its dtype ("Series<float64>").
  Slot ptypes() const;
  Slot dtypes() const;
  // Display title, kept by copies; empty when unset.
  std::string title() const;
  Registry title(std::string title) const;
  Registry& title_(std::string title);
  void info() const;
  std::string info_string() const;
  // One state per field (labelled by the field name) counting its null, NaN, +inf, -inf, finite and total cells.
  Registry count_kinds() const;
  // The state labels: DataFrame's case-label accessor for a Registry (each field carries its own labels).
  RegistryLabelAccessor labels() const;
  // The identity bridge (as Catalog::kindelize on a Catalog).
  Registry scribbelize() const;
  const std::vector<std::string>& fields() const;
  Slot fields(std::string_view key) const;
  Registry fields(std::span<const std::string_view> keys) const;
  Registry fields(std::initializer_list<std::string_view> keys) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Registry fields(const NameRange& keys) const;
  RegistryFieldAxisAccessor fieldaxis() const;
  RegistryCastAccessor cast() const;
  RegistryCastAccessor cast(const pluss::table::ShelfCastOptions& options) const;
  RegistryNoteAccessor nt() const;
  RegistryTimelineAccessor tl() const;
  bool contains(std::string_view key) const;
  bool contains_all(std::span<const std::string_view> keys) const;
  bool contains_all(std::initializer_list<std::string_view> keys) const;
  template <pluss::detail::StringViewNameRange NameRange>
  bool contains_all(const NameRange& keys) const {
    return pluss::detail::with_name_span(keys, [&](auto names) { return contains_all(names); });
  }
  bool contains_any(std::span<const std::string_view> keys) const;
  bool contains_any(std::initializer_list<std::string_view> keys) const;
  template <pluss::detail::StringViewNameRange NameRange>
  bool contains_any(const NameRange& keys) const {
    return pluss::detail::with_name_span(keys, [&](auto names) { return contains_any(names); });
  }
  std::optional<Slot> get(std::string_view key) const;

  // The ragged policy the registry carries (as a catalog carries one): every method that lines fields up uses
  // the policy passed to it, else this one, else its own defaults; results carry it on. ragged(std::nullopt) drops it.
  Registry ragged(const pluss::mic::Policy::Ragged& policy) const;
  Registry ragged(std::nullopt_t) const;
  std::optional<pluss::mic::Policy::Ragged> ragged() const;
  // The kinds policy the registry carries: how methods treat a field whose cells hold more than one kind
  // (Strict, the default, raises). Resolved and carried like ragged().
  Registry kinds(const Policy::Kinds& policy) const;
  Registry kinds(std::nullopt_t) const;
  std::optional<Policy::Kinds> kinds() const;

  // Reductions. Axis::State (the default) reduces down each field: a Slot with one value per field, in fields() order
  // (a Slot has no labels, so the order is the identity), each field reduced by its own kind (min of a text field is
  // text; a numeric reduction of text raises, naming the field). Axis::Field reduces across the fields at each state:
  // a Slot with one value per state, the agreed baseline unless a ragged policy says otherwise.
  // BEGIN generated: reduce (tools/gen_registry_reduce.py)
  Slot sum() const;
  Slot sum(Axis axis) const;
  Slot sum(const RegistryReduceOptions& options) const;
  Slot mean() const;
  Slot mean(Axis axis) const;
  Slot mean(const RegistryReduceOptions& options) const;
  Slot min() const;
  Slot min(Axis axis) const;
  Slot min(const RegistryReduceOptions& options) const;
  Slot max() const;
  Slot max(Axis axis) const;
  Slot max(const RegistryReduceOptions& options) const;
  Slot var() const;
  Slot var(Axis axis) const;
  Slot var(const RegistryReduceOptions& options) const;
  Slot std() const;
  Slot std(Axis axis) const;
  Slot std(const RegistryReduceOptions& options) const;
  Slot count(Axis axis = Axis::State) const;
  Slot count(Axis axis, const Policy::Kinds& kinds) const;
  Slot median(Axis axis = Axis::State, bool skipnull = true) const;
  Slot median(Axis axis, bool skipnull, const Policy::Kinds& kinds) const;
  Slot prod(Axis axis = Axis::State, bool skipnull = true) const;
  Slot prod(Axis axis, bool skipnull, const Policy::Kinds& kinds) const;
  Slot csmin(Axis axis = Axis::State, bool skipnull = true) const;
  Slot csmin(Axis axis, bool skipnull, const Policy::Kinds& kinds) const;
  Slot csmax(Axis axis = Axis::State, bool skipnull = true) const;
  Slot csmax(Axis axis, bool skipnull, const Policy::Kinds& kinds) const;
  Slot skew(Axis axis = Axis::State, std::int64_t min_count = 3) const;
  Slot skew(Axis axis, std::int64_t min_count, const Policy::Kinds& kinds) const;
  Slot kurtosis(Axis axis = Axis::State, std::int64_t min_count = 4) const;
  Slot kurtosis(Axis axis, std::int64_t min_count, const Policy::Kinds& kinds) const;
  Slot se(Axis axis = Axis::State, pluss::table::ErrorTarget target = pluss::table::ErrorTarget::Mean, const pluss::table::StatisticOptions& options = {}) const;
  Slot se(Axis axis, pluss::table::ErrorTarget target, const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds) const;
  Slot any(bool skipnull = true) const;
  Slot any(Axis axis, bool skipnull = true) const;
  Slot all(bool skipnull = true) const;
  Slot all(Axis axis, bool skipnull = true) const;
  // END generated: reduce
  // Per-field shapes: a Registry with a field per input field.
  //   percentiles  one state per point            describe  one state per statistic (numeric fields)
  //   mode         each field keeps its modes     corr, covar  a square table over the numeric fields,
  //                                               its states labelled by field name
  Registry percentiles(pluss::msharp::RangeView::Double points = {0.25, 0.5, 0.75}, std::int64_t min_count = 1) const;
  Registry percentiles(pluss::msharp::RangeView::Double points, std::int64_t min_count, const Policy::Kinds& kinds) const;
  Registry mode(bool drop_nulls = true) const;
  Registry mode(bool drop_nulls, const Policy::Kinds& kinds) const;
  Registry describe() const;
  Registry describe(const Policy::Kinds& kinds) const;
  Registry corr(pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson) const;
  Registry corr(pluss::table::ShelfCorrMethod method, const Policy::Kinds& kinds) const;
  Registry covar(const pluss::table::StatisticOptions& options = {}) const;
  Registry covar(const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds) const;

  // Registry-level delegation over slots.
  Registry head(std::int64_t n = 5) const;
  Registry tail(std::int64_t n = 5) const;
  Registry slice(std::int64_t start, std::int64_t stop) const;
  Registry take(std::span<const std::int64_t> indices) const;
  // Row selection (DataFrame's case_study, for ragged fields and mixed kinds): by position, by label, by label range, by
  // flags, by whether fields reach a state, or by the kind of a field's cell. slice, take, filter and where offer parts of
  // what it offers.
  RegistrySearchAccessor search() const;
  // A new registry holding its own copies of every field.
  Registry copy() const;
  Registry take(const std::vector<std::int64_t>& indices) const;
  Registry sample(std::int64_t n, std::optional<std::uint64_t> random_state = std::nullopt) const;
  // Row-coherent selection and order (R5): a state position across all fields is a row; states match by label when
  // every field is labelled, by position from the head otherwise (Catalog's rule). A field keeps only the states it
  // has, so a ragged registry stays ragged. Fields the operation reads (arrange, top, bottom, drop_duplicates,
  // duplicated, shownull) may be of mixed kinds under a kinds policy (passed, else carried, else Strict).
  using QueryFn = std::function<Slot(const Registry&)>;
  Registry filter(const Slot& condition) const;
  Registry filter(const pluss::Series& condition) const;
  Registry where(const Slot& condition) const { return filter(condition); }
  Registry where(const pluss::Series& condition) const { return filter(condition); }
  Registry query(const QueryFn& fn) const;
  Registry arrange(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) const;
  Registry arrange(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs,
                   const Policy::Kinds& kinds) const;
  Registry arrange(pluss::msharp::RangeView::Of<std::string_view> fields, bool ascending = true,
                   bool nulls_last = true) const;
  Registry arrange(pluss::msharp::RangeView::Of<std::string_view> fields, bool ascending, bool nulls_last,
                   const Policy::Kinds& kinds) const;
  Registry top(std::string_view field, std::int64_t n) const;
  Registry top(std::string_view field, std::int64_t n, const Policy::Kinds& kinds) const;
  Registry bottom(std::string_view field, std::int64_t n) const;
  Registry bottom(std::string_view field, std::int64_t n, const Policy::Kinds& kinds) const;
  Registry drop_duplicates(bool keep_first = true, bool keep_last = false) const;
  Registry drop_duplicates(bool keep_first, bool keep_last, const Policy::Kinds& kinds) const;
  Registry drop_duplicates(pluss::msharp::RangeView::Of<std::string_view> fields, bool keep_first = true,
                           bool keep_last = false) const;
  Registry drop_duplicates(pluss::msharp::RangeView::Of<std::string_view> fields, bool keep_first, bool keep_last,
                           const Policy::Kinds& kinds) const;
  // One flag per row (a Slot of booleans): true where the row repeats an earlier (or later) row; an absent state
  // and a null state are different.
  Slot duplicated(bool keep_first = true, bool keep_last = false) const;
  Slot duplicated(bool keep_first, bool keep_last, const Policy::Kinds& kinds) const;
  Slot repeated() const;
  Slot repeated(const Policy::Kinds& kinds) const;
  // Null the chosen fields' states (every field when none are named) in the rows where `flags` is true.
  Registry mask(const Slot& flags, pluss::msharp::RangeView::Of<std::string_view> fields = {}) const;
  // Write a value into the rows where `flags` is true (never into an absent state). Needs fields of one kind each.
  Registry put(const Slot& flags, const Slot& value) const;
  Registry put(const Slot& flags, double value) const;
  Registry& put_(std::string_view field, const Slot& flags, const Slot& value);
  Registry& put_(std::string_view field, const Slot& flags, double value);
  Registry shuffle(std::optional<std::uint64_t> random_state = std::nullopt) const;
  Registry reshuffle(Axis axis = Axis::State, std::optional<std::uint64_t> random_state = std::nullopt) const;
  Registry view(std::int64_t start, std::int64_t stop) const;
  Registry zoom(std::int64_t state_start, std::int64_t state_stop, std::int64_t field_start,
                std::int64_t field_stop) const;
  Registry observe(std::int64_t row) const;
  std::pair<Registry, Registry> split(double frac) const;
  std::pair<Registry, Registry> split(double frac, Axis axis, bool shuffle = false) const;
  std::pair<Registry, Registry> split(double frac, std::uint64_t random_state, Axis axis = Axis::State,
                                      bool shuffle = true) const;
  std::pair<Registry, Registry> split(double frac, const pluss::table::DataFrame::SplitOptions& options) const;
  // The states with a null in any field (`all`: in every field); with Axis::Field the fields that have one. The state
  // axis needs fields of one kind each.
  Registry shownull(Axis axis = Axis::State, bool all = false) const;

  Registry drop(std::span<const std::string_view> keys) const;
  Registry drop(std::initializer_list<std::string_view> keys) const;
  Registry drop(const std::vector<std::string>& keys) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Registry drop(const NameRange& keys) const {
    return pluss::detail::with_name_span(keys, [&](auto names) { return drop(names); });
  }
  Registry drop(std::string_view key) const;
  Registry rename(std::initializer_list<std::pair<std::string_view, std::string_view>> mapping) const;
  Registry rename(const std::unordered_map<std::string, std::string>& mapping) const;
  Registry rename(std::string_view from, std::string_view to) const;
  Registry& rename_(std::string_view from, std::string_view to);
  Registry map(const std::function<Slot(const Slot&)>& fn) const;
  Registry& map_(const std::function<Slot(const Slot&)>& fn);
  std::unordered_map<std::string, std::unordered_map<std::string, std::int64_t>> profiles() const;

  // Operations between two registries (Catalog's rules, for fields): fields match by name, a field on one side only
  // is kept unchanged (left fields in order, then right-only fields); each pair lines its states up by the ragged
  // policy (the one passed, else the left registry's carried one, else by label when both fields are labelled and by
  // position from the head otherwise; a state only one side has stays absent, never padded); a pair with a field
  // of mixed kinds needs a kinds policy (the overload that takes one, or one carried with kinds(policy)).
  // BEGIN generated: binary (tools/gen_registry_binary.py)
  Registry add(const Registry& other) const;
  Registry add(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry add(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry sub(const Registry& other) const;
  Registry sub(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry sub(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry mul(const Registry& other) const;
  Registry mul(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry mul(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry div(const Registry& other) const;
  Registry div(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry div(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry truediv(const Registry& other) const;
  Registry truediv(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry truediv(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry floordiv(const Registry& other) const;
  Registry floordiv(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry floordiv(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry mod(const Registry& other) const;
  Registry mod(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry mod(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry pow(const Registry& other) const;
  Registry pow(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry pow(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry le(const Registry& other) const;
  Registry le(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry le(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry ge(const Registry& other) const;
  Registry ge(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry ge(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry lt(const Registry& other, bool strict = true) const;
  Registry lt(const Registry& other, const pluss::mic::Policy::Ragged& policy, bool strict = true) const;
  Registry lt(const Registry& other, const pluss::mic::Policy::Ragged& policy, bool strict, const Policy::Kinds& kinds) const;
  Registry gt(const Registry& other, bool strict = true) const;
  Registry gt(const Registry& other, const pluss::mic::Policy::Ragged& policy, bool strict = true) const;
  Registry gt(const Registry& other, const pluss::mic::Policy::Ragged& policy, bool strict, const Policy::Kinds& kinds) const;
  Registry eq(const Registry& other) const;
  Registry eq(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry ne(const Registry& other) const;
  Registry ne(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry land(const Registry& other) const;
  Registry land(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry land(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry land(const Registry& other, const Policy::Kinds& kinds) const;
  Registry rand(const Registry& other) const;
  Registry rand(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry rand(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry rand(const Registry& other, const Policy::Kinds& kinds) const;
  Registry lor(const Registry& other) const;
  Registry lor(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry lor(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry lor(const Registry& other, const Policy::Kinds& kinds) const;
  Registry ror(const Registry& other) const;
  Registry ror(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry ror(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry ror(const Registry& other, const Policy::Kinds& kinds) const;
  Registry lxor(const Registry& other) const;
  Registry lxor(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry lxor(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry lxor(const Registry& other, const Policy::Kinds& kinds) const;
  Registry rxor(const Registry& other) const;
  Registry rxor(const Registry& other, const pluss::mic::Policy::Ragged& policy) const;
  Registry rxor(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;
  Registry rxor(const Registry& other, const Policy::Kinds& kinds) const;
  Registry compare(const Registry& other) const { return ne(other); }
  Registry compare(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return ne(other, policy); }
  // END generated: binary
  // Same fields in the same order, and each field equal state for state (kind, cells, state labels).
  bool equals(const Registry& other) const;

  // Per-field operations: each field keeps its states and labels, and nothing is aligned or padded. A one-kind
  // field runs as its Stream does (numeric operations pass Note, Timeline and Duration fields through unchanged,
  // as Catalog does); a field whose cells differ in kind raises, naming it, unless a kinds policy says which cells
  // to work on: the overload that takes one, or one carried with kinds(policy). Operations that move or compare
  // whole cells (shift, ffill, bfill, eq, ne) need no policy. interp and replace take the fields they apply to
  // (all when empty).
  // BEGIN generated: fieldwise (tools/gen_registry_fieldwise.py)
  Registry add(double other) const;
  Registry add(double other, const Policy::Kinds& kinds) const;
  Registry radd(double other) const;
  Registry radd(double other, const Policy::Kinds& kinds) const;
  Registry sub(double other) const;
  Registry sub(double other, const Policy::Kinds& kinds) const;
  Registry rsub(double other) const;
  Registry rsub(double other, const Policy::Kinds& kinds) const;
  Registry mul(double other) const;
  Registry mul(double other, const Policy::Kinds& kinds) const;
  Registry rmul(double other) const;
  Registry rmul(double other, const Policy::Kinds& kinds) const;
  Registry div(double other) const;
  Registry div(double other, const Policy::Kinds& kinds) const;
  Registry rdiv(double other) const;
  Registry rdiv(double other, const Policy::Kinds& kinds) const;
  Registry truediv(double other) const;
  Registry truediv(double other, const Policy::Kinds& kinds) const;
  Registry rtruediv(double other) const;
  Registry rtruediv(double other, const Policy::Kinds& kinds) const;
  Registry floordiv(double other) const;
  Registry floordiv(double other, const Policy::Kinds& kinds) const;
  Registry rfloordiv(double other) const;
  Registry rfloordiv(double other, const Policy::Kinds& kinds) const;
  Registry mod(double other) const;
  Registry mod(double other, const Policy::Kinds& kinds) const;
  Registry rmod(double other) const;
  Registry rmod(double other, const Policy::Kinds& kinds) const;
  Registry pow(double other) const;
  Registry pow(double other, const Policy::Kinds& kinds) const;
  Registry rpow(double other) const;
  Registry rpow(double other, const Policy::Kinds& kinds) const;
  Registry round(std::int64_t decimals = 0) const;
  Registry round(std::int64_t decimals, const Policy::Kinds& kinds) const;
  Registry abs() const;
  Registry abs(const Policy::Kinds& kinds) const;
  Registry log() const;
  Registry log(const Policy::Kinds& kinds) const;
  Registry exp() const;
  Registry exp(const Policy::Kinds& kinds) const;
  Registry clip(double min_value, double max_value) const;
  Registry clip(double min_value, double max_value, const Policy::Kinds& kinds) const;
  Registry cumsum(bool skip_nulls = true) const;
  Registry cumsum(bool skip_nulls, const Policy::Kinds& kinds) const;
  Registry cumprod(bool skip_nulls = true) const;
  Registry cumprod(bool skip_nulls, const Policy::Kinds& kinds) const;
  Registry cummin(bool skip_nulls = true) const;
  Registry cummin(bool skip_nulls, const Policy::Kinds& kinds) const;
  Registry cummax(bool skip_nulls = true) const;
  Registry cummax(bool skip_nulls, const Policy::Kinds& kinds) const;
  Registry scan(pluss::table::ScanStatistic statistic, bool skip_nulls = true) const;
  Registry scan(pluss::table::ScanStatistic statistic, bool skip_nulls, const Policy::Kinds& kinds) const;
  Registry rank(pluss::table::RankTieRule ties = pluss::table::RankTieRule::Average, pluss::table::RankNullRule nulls = pluss::table::RankNullRule::Keep, bool ascending = true, bool percentage = false) const;
  Registry rank(pluss::table::RankTieRule ties, pluss::table::RankNullRule nulls, bool ascending, bool percentage, const Policy::Kinds& kinds) const;
  Registry eq(double other) const;
  Registry eq(std::string_view other) const;
  // DataFrame::has: a Bool state per cell, true where the cell is `value` (or is one of `values`, which needs fields
  // of one kind each); an absent state stays absent. Field presence is contains(key).
  Registry has(double value) const;
  Registry has(std::string_view value) const;
  Registry has(const char* value) const { return has(std::string_view{value != nullptr ? value : ""}); }
  Registry has(const Slot& values) const;
  Registry ne(double other) const;
  Registry ne(std::string_view other) const;
  Registry ge(double other) const;
  Registry ge(double other, const Policy::Kinds& kinds) const;
  Registry ge(std::string_view other) const;
  Registry ge(std::string_view other, const Policy::Kinds& kinds) const;
  Registry le(double other) const;
  Registry le(double other, const Policy::Kinds& kinds) const;
  Registry le(std::string_view other) const;
  Registry le(std::string_view other, const Policy::Kinds& kinds) const;
  Registry lt(double other, bool strict = true) const;
  Registry lt(double other, bool strict, const Policy::Kinds& kinds) const;
  Registry lt(std::string_view other, bool strict = true) const;
  Registry lt(std::string_view other, bool strict, const Policy::Kinds& kinds) const;
  Registry gt(double other, bool strict = true) const;
  Registry gt(double other, bool strict, const Policy::Kinds& kinds) const;
  Registry gt(std::string_view other, bool strict = true) const;
  Registry gt(std::string_view other, bool strict, const Policy::Kinds& kinds) const;
  Registry shift(std::int64_t periods = 1) const;
  Registry ffill() const;
  Registry bfill() const;
  Registry interp(pluss::msharp::RangeView::Of<std::string_view> fields = {}, std::int64_t limit = -1) const;
  Registry interp(pluss::msharp::RangeView::Of<std::string_view> fields, std::int64_t limit, const Policy::Kinds& kinds) const;
  Registry replace(double from, double to, pluss::msharp::RangeView::Of<std::string_view> fields = {}) const;
  Registry replace(double from, double to, pluss::msharp::RangeView::Of<std::string_view> fields, const Policy::Kinds& kinds) const;
  Registry replace(double from, pluss::null_t to, pluss::msharp::RangeView::Of<std::string_view> fields = {}) const;
  Registry replace(double from, pluss::null_t to, pluss::msharp::RangeView::Of<std::string_view> fields, const Policy::Kinds& kinds) const;
  Registry replace(pluss::null_t from, double to, pluss::msharp::RangeView::Of<std::string_view> fields = {}) const;
  Registry replace(pluss::null_t from, double to, pluss::msharp::RangeView::Of<std::string_view> fields, const Policy::Kinds& kinds) const;
  // END generated: fieldwise

  Registry isnull() const;
  Registry notnull() const;
  Registry invalid() const;
  // NaN and infinity are values, not missing cells (see table/NonFinite.h): isnull / dropnull / fillnull never touch them and
  // these never touch a null.
  Registry isnan() const;
  Registry notnan() const;
  Registry isinf() const;
  Registry isposinf() const;
  Registry isneginf() const;
  Registry notinf() const;
  // The drop family is DataFrame's, by state: the states with a flagged cell (null, NaN, infinity...) in any of the
  // fields (every field when none are named), or with `all` in every one of them, leave all fields together; a field
  // that has no state at a row is absent there, never flagged. DropOptions adds the threshold and the field axis
  // (Axis::Feature drops fields). A field of mixed kinds is read cell by cell, whatever the kinds policy. Each
  // field's own compaction is a per-field map: registry.map([](const Slot& s) { return s.dropnull(); }).
  Registry dropnan(pluss::msharp::RangeView::Of<std::string_view> fields = {}, bool all = false) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Registry dropnan(const NameRange& fields, bool all = false) const {
    return pluss::detail::with_name_span(fields, [&](auto names) { return dropnan(pluss::msharp::RangeView::Of<std::string_view>(names), all); });
  }
  Registry dropinvalid(pluss::msharp::RangeView::Of<std::string_view> fields = {}, bool all = false) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Registry dropinvalid(const NameRange& fields, bool all = false) const {
    return pluss::detail::with_name_span(fields, [&](auto names) { return dropinvalid(pluss::msharp::RangeView::Of<std::string_view>(names), all); });
  }
  Registry dropinf(pluss::msharp::RangeView::Of<std::string_view> fields = {}, bool all = false) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Registry dropinf(const NameRange& fields, bool all = false) const {
    return pluss::detail::with_name_span(fields, [&](auto names) { return dropinf(pluss::msharp::RangeView::Of<std::string_view>(names), all); });
  }
  Registry dropposinf(pluss::msharp::RangeView::Of<std::string_view> fields = {}, bool all = false) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Registry dropposinf(const NameRange& fields, bool all = false) const {
    return pluss::detail::with_name_span(fields, [&](auto names) { return dropposinf(pluss::msharp::RangeView::Of<std::string_view>(names), all); });
  }
  Registry dropneginf(pluss::msharp::RangeView::Of<std::string_view> fields = {}, bool all = false) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Registry dropneginf(const NameRange& fields, bool all = false) const {
    return pluss::detail::with_name_span(fields, [&](auto names) { return dropneginf(pluss::msharp::RangeView::Of<std::string_view>(names), all); });
  }
  Registry fillnan(const pluss::mic::FillValue& value) const;
  Registry fillinvalid(const pluss::mic::FillValue& value) const;
  Registry fillinf(const pluss::mic::FillValue& value) const;
  Registry fillposinf(const pluss::mic::FillValue& value) const;
  Registry fillneginf(const pluss::mic::FillValue& value) const;
  Registry& fillnull_(double value) { return *this = fillnull(value); }
  Registry& fillnull_(const pluss::mic::FillValue& value) { return *this = fillnull(value); }
  Registry& fillnull_(std::string_view value) { return *this = fillnull(value); }
  Registry& fillnull_(const char* value) { return *this = fillnull(value); }
  Registry fillnull(double value) const;
  Registry fillnull(const pluss::mic::FillValue& value) const { return value.dispatch([&](const auto& v) { return fillnull(v); }); }
  Registry fillnull(std::string_view value) const;
  Registry fillnull(const char* value) const {
    return fillnull(std::string_view{value != nullptr ? value : ""});
  }
  Registry fillnull(const pluss::Timeline& value) const;
  Registry fillnull(const pluss::Duration& value) const;
  Registry dropnull(pluss::msharp::RangeView::Of<std::string_view> fields = {}, bool all = false) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Registry dropnull(const NameRange& fields, bool all = false) const {
    return pluss::detail::with_name_span(fields, [&](auto names) { return dropnull(pluss::msharp::RangeView::Of<std::string_view>(names), all); });
  }
  Registry dropnull(const pluss::table::DataFrame::DropOptions& options) const;
  Registry distinct(pluss::kindle::DistinctOptions options = {}) const;
  Registry freq(pluss::kindle::FreqOptions options = {}) const;
  Registry ndistinct(pluss::kindle::DistinctOptions options = {}) const;

  // DataFrame's assignment proxy: `registry.set("x") = slot` stores the slot under "x" in place (an existing field is
  // replaced, a new one appended). Fields keep their own lengths, so nothing is aligned; the copying form is assign,
  // and assign is the copying call form.
  class LetSlot {
  public:
    LetSlot(Registry& owner, std::string field);
    LetSlot& operator=(const Slot& value);
    LetSlot& operator=(const Registry& single_field);  // a registry with exactly one field
  private:
    Registry* owner_{nullptr};
    std::string field_{};
  };
  class LetSlots {
  public:
    LetSlots(Registry& owner, std::vector<std::string> fields);
    LetSlots& operator=(const Registry& other);  // one field of `other` per name, in order
    LetSlots& operator=(std::initializer_list<Slot> values);
    LetSlots& operator=(const std::vector<Slot>& values);
  private:
    Registry* owner_{nullptr};
    std::vector<std::string> fields_{};
  };
  LetSlot set(std::string_view key);
  LetSlots set(pluss::msharp::RangeView::Of<std::string_view> keys);
  LetSlots set(std::initializer_list<std::string_view> keys) { return set(pluss::msharp::RangeView::Of<std::string_view>(keys)); }
  // The copying forms (Catalog::assign): fields stored under new or existing names, the receiver untouched.
  Registry assign(std::string_view key, const Slot& value) const;
  Registry assign(std::string_view key, const std::function<Slot(const Registry&)>& expr) const;
  Registry assign(pluss::msharp::RangeView::Of<std::pair<std::string, Slot>> assignments) const;

  // R10, time series: DataFrame's ts() accessor, run on Catalog's (see ops/registry/RegistryTs.inc). Each numeric field is
  // its own series; a ragged registry is handled field by field on its own states, nothing padded.
  RegistryTimeSeriesAccessor ts() const;
  RegistryTimeSeriesAccessor ts(const RegistryTsOptions& options) const;

  // R9, sorting: DataFrame's sort builder, run on Catalog's (see ops/registry/RegistrySort.inc). A sort field may be of
  // mixed kinds: it is read under the kinds policy (passed here, or carried with kinds(policy)).
  RegistrySortBuilder sort(bool ascending = true, bool nulls_last = true) const;
  RegistrySortBuilder sort(const pluss::mic::Policy::Ragged& policy, bool ascending = true,
                           bool nulls_last = true) const;
  RegistrySortBuilder sort(const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds, bool ascending = true,
                           bool nulls_last = true) const;

  // R8, grouping: DataFrame's group().by(...) with its grouped methods, on Catalog's grouping (see
  // ops/registry/RegistryGroup.inc). A group key may be of mixed kinds: the kind is part of the key, so the number 1
  // and the text "1" are two groups, and the key comes back with its cells as they were. A mixed value field is read
  // under the kinds policy (carried with kinds(policy), or passed to group).
  RegistryGroupBuilder group() const;
  RegistryGroupBuilder group(const pluss::table::DataFrame::GroupOptions& options) const;
  RegistryGroupBuilder group(const pluss::table::DataFrame::GroupOptions& options,
                             const pluss::mic::Policy::Ragged& policy) const;
  RegistryGroupBuilder group(const pluss::table::DataFrame::GroupOptions& options,
                             const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const;

  // R7, SQL: Catalog's, so a ragged registry is queried without padding (see ops/registry/RegistrySql.inc). Results are
  // Registries; sql().prepare(statement) is the prepared form (DataFrame and Catalog have no prep_sql). A field of mixed
  // kinds is a table of its own (entry, kind, number, text, time, duration).
  RegistrySqlAccessor sql() const;
  RegistrySqlAccessor sql(RegistrySqlOptions options) const;

  // DataFrame's astype, transform, select and corr_with. astype converts every field (or the named ones) to a dtype;
  // transform is map (a function of each field); select is DataFrame's conditional choice among registries with the same
  // fields; corr_with gives one correlation per field both registries have, in this registry's order (a Slot: names
  // stay with fields()).
  Registry astype(pluss::codem::ScalarType dtype) const;
  Registry astype(std::initializer_list<std::pair<std::string_view, pluss::codem::ScalarType>> field_dtypes) const;
  Registry astype(pluss::msharp::RangeView::Of<std::pair<std::string_view, pluss::codem::ScalarType>> field_dtypes) const;
  Registry transform(const std::function<Slot(const Slot&)>& fn) const;
  // DataFrame's bucketize (every numeric field into bins; the named field or fields only, which must be numeric) and encode
  // (one field into its indicator fields or its codes). A field of mixed kinds is binned on its numbers under the kinds
  // policy (passed, else carried); with none, the all-fields form leaves it as it is and naming it raises. encode of a
  // mixed field raises, naming it.
  Registry bucketize(pluss::msharp::RangeView::Double bins, pluss::msharp::RangeView::Int labels = {}, bool right = true,
                     bool include_lowest = true, const std::optional<Policy::Kinds>& kinds = std::nullopt) const;
  Registry bucketize(std::string_view field, pluss::msharp::RangeView::Double bins,
                     pluss::msharp::RangeView::Int labels = {}, bool right = true, bool include_lowest = true,
                     const std::optional<Policy::Kinds>& kinds = std::nullopt) const;
  Registry bucketize(pluss::msharp::RangeView::Of<std::string_view> fields, pluss::msharp::RangeView::Double bins,
                     pluss::msharp::RangeView::Int labels = {}, bool right = true, bool include_lowest = true,
                     const std::optional<Policy::Kinds>& kinds = std::nullopt) const;
  Registry encode(std::string_view field, pluss::table::EncodeMode mode = pluss::table::EncodeMode::OneHot,
                  const pluss::table::EncodeOptions& options = {}) const;
  // Catalog's own extras, on a registry. isabsent reports which states each field does not have (any kinds); fillabsent pads
  // the numeric fields on request (a field of another kind is left as it is); reduce runs several reductions across the
  // fields in one pass; the text helpers read one Note field and give new fields (grep keeps whole states, any kinds).
  Registry isabsent() const;
  Registry isabsent(const pluss::kindle::TabelizePolicy& policy) const;
  Registry fillabsent(const pluss::mic::FillValue& value) const;
  Registry fillabsent(const pluss::mic::FillValue& value, const pluss::kindle::TabelizePolicy& policy) const;
  Registry reduce(std::initializer_list<std::string_view> ops) const;
  Registry reduce(std::initializer_list<std::string_view> ops, const pluss::kindle::CatalogReduceOptions& options) const;
  Registry reduce(const std::vector<std::string>& ops) const;
  Registry reduce(const std::vector<std::string>& ops, const pluss::kindle::CatalogReduceOptions& options) const;
  Registry stats(std::string_view field, std::string_view stat_type) const;
  Registry clean(std::string_view field) const;
  Registry keywords(std::string_view field, int top_n = 10) const;
  Registry similarity(std::string_view field1, std::string_view field2, std::string_view method = "cosine") const;
  Registry grep(std::string_view field, std::string_view pattern) const;
  Registry featurize(std::string_view field) const;
  Registry tfidf(std::string_view field) const;
  // Identity and content: the handle's identity (equal for copies that share storage), and a hash of the contents (field
  // names, each cell with its kind, the labels), equal for registries with equal contents however they were built. The
  // joins share Catalog's cache of hashed right-hand sides: its counts since start, and a way to drop it.
  const void* identity() const noexcept;
  std::uint64_t fingerprint() const;
  // Cache token: the field names plus every field's stamp (as Catalog's). Equal for copies that share storage while nothing
  // was edited; not for a registry rebuilt from equal values (see fingerprint for that).
  std::uint64_t stamp() const;
  static std::pair<std::int64_t, std::int64_t> cache_stats();
  static void clear_cache();
  // Loading and saving beyond load_csv and friends: JSON text, a CSV with a label field, and one file per field (fields of
  // one kind each, as Catalog's; a mixed field has no stream file).
  static Registry from_json(std::string_view json_text);
  static Registry load_labeled(std::string_view filepath, std::string_view label_field,
                               const pluss::loader::ReadCsvOptions& options = {});
  void save_streams(std::string_view directory, std::string_view store_kind = "parquet") const;
  static Registry load_streams(std::string_view directory);

  // DataFrame's join and combine: the other registry's fields beside this one's, each keeping its own states (a field both
  // have gets `collision_suffix` on the other's copy, then _2, _3...). With CombineOp::Update, combine is update.
  Registry join(const Registry& other, std::string collision_suffix = "_right") const;
  Registry combine(const Registry& other, std::string collision_suffix = "_right") const;
  Registry combine(const Registry& other, const pluss::table::DataFrame::CombineSpec& spec) const;
  // Catalog's relational joins, for fields of one kind each: match on the key fields alone, then rebuild every field
  // through the matched pairs, so ragged fields stay ragged. merge is the one-key form (how = inner | left | right |
  // outer); join_detailed also says what the join did to the states of both sides; match_keys and audit_keys are the
  // matching half and the key audit (Catalog's types, positions as Catalog's streams).
  Registry join(const Registry& other, const pluss::kindle::CatalogJoinSpec& spec,
                const pluss::kindle::CatalogJoinOptions& options = {}) const;
  struct JoinResult;
  JoinResult join_detailed(const Registry& other, const pluss::kindle::CatalogJoinSpec& spec,
                           const pluss::kindle::CatalogJoinOptions& options = {}) const;
  Registry merge(const Registry& other, std::string_view on, std::string_view how = "inner") const;
  pluss::kindle::CatalogMatch match_keys(const Registry& other, const std::vector<std::string>& left_keys,
                                         const std::vector<std::string>& right_keys, pluss::relational::JoinHow how,
                                         std::optional<pluss::relational::RelationshipCardinality> validate = std::nullopt,
                                         const pluss::mic::Policy::Ragged& ragged =
                                             pluss::mic::Policy::Ragged::defaults(pluss::mic::Policy::Operation::Relational)) const;
  pluss::kindle::CatalogKeyAudit audit_keys(const Registry& other, const std::vector<std::string>& left_keys,
                                            const std::vector<std::string>& right_keys,
                                            const pluss::mic::Policy::Ragged& ragged =
                                                pluss::mic::Policy::Ragged::defaults(pluss::mic::Policy::Operation::Relational)) const;
  // DataFrame's match: both registries on the same states and fields (Catalog's rules; a state or field only the other has
  // is absent, not null). Fields of one kind each.
  struct FrameMatch;
  FrameMatch match(const Registry& other, const pluss::table::FrameMatchOptions& options = {}) const;
  // DataFrame's unstack: a named level of the state labels becomes fields. Fields of one kind each, sharing their states.
  Registry unstack(const pluss::table::DataFrame::UnstackOptions& options) const;
  Registry unstack(std::string_view label) const {
    pluss::table::DataFrame::UnstackOptions options;
    options.label = std::string(label);
    return unstack(options);
  }
  static Registry select(pluss::msharp::RangeView::Of<pluss::table::Shelf> conditions,
                         pluss::msharp::RangeView::Of<Registry> choices, const Registry& default_value);
  static Registry select(std::initializer_list<pluss::table::Shelf> conditions, std::initializer_list<Registry> choices,
                         const Registry& default_value) {
    return select(pluss::msharp::RangeView::Of<pluss::table::Shelf>(conditions),
                  pluss::msharp::RangeView::Of<Registry>(choices), default_value);
  }
  Slot corr_with(const Registry& other, pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson,
                 std::int64_t min_count = 1) const;
  Slot corr_with(const Registry& other, pluss::table::ShelfCorrMethod method, std::int64_t min_count,
                 const Policy::Kinds& kinds) const;
  // DataFrame's several-registries form: a registry with one field per other registry (`frame_0`, `frame_1`, ...), each the
  // correlations of corr_with(that registry), labelled by the field names they are for.
  Registry corr_with(pluss::msharp::RangeView::Of<Registry> others,
                     pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson,
                     std::int64_t min_count = 1) const;

  // R6, structure and reshape: DataFrame's operations, by what they do. Field edits (insert, place, reorder) move
  // fields and never read cells, so any kind goes. The others run on Catalog's own row engine: a registry whose fields
  // are one kind each is handed over whole and the result brought back, an absent state staying absent; a field of
  // mixed kinds raises there, naming itself (transpose is native and takes any kinds, since a new field may hold cells
  // of several kinds). A callback receives and returns Registries.
  Registry insert(std::int64_t index, std::string field, const Slot& value) const;
  Registry place(std::string field, const Slot& value, std::string_view anchor, bool after = false) const;
  Registry place(std::string_view field, std::string_view anchor, bool after = false) const;
  Registry reorder(pluss::msharp::RangeView::Of<std::string_view> fields) const;
  Registry align(const Slot& new_labels) const;
  Registry align(const Slot& new_labels, const pluss::mic::FillValue& fill) const;
  Registry extend(const Registry& other, pluss::table::FrameMatchRule fields = pluss::table::FrameMatchRule::Unite,
                  bool fresh_labels = false, bool reject_repeated_labels = false) const;
  Registry unify(std::string_view left_on, const Registry& right, std::string_view right_on = "",
                 std::string_view how = "common", std::string right_suffix = "_right",
                 std::string_view validate = "many_to_many") const;
  Registry unify(pluss::msharp::RangeView::Of<std::string_view> left_on, const Registry& right,
                 pluss::msharp::RangeView::Of<std::string_view> right_on = {}, std::string_view how = "common",
                 std::string right_suffix = "_right", std::string_view validate = "many_to_many") const;
  Registry update(const Registry& other, bool overwrite = true) const;
  Registry conform(const Registry& other) const;
  Registry matmul(const Registry& other) const;
  Registry transpose() const;
  Registry stack(std::string field_name = "feature", std::string value_name = "value") const;
  Registry lengthen(pluss::msharp::RangeView::Of<std::string_view> id_fields = {},
                    pluss::msharp::RangeView::Of<std::string_view> value_fields = {},
                    std::string field_name = "feature", std::string value_name = "value",
                    bool fresh_labels = true) const;
  Registry pivot(std::string_view label_field, std::string_view field_field, std::string_view value_field,
                 bool dropnull_fields = true) const;
  Registry pivot_table(std::string_view label_field, std::string_view field_field, std::string_view value_field,
                       pluss::table::DataFrame::GroupOp op = pluss::table::DataFrame::GroupOp::Mean,
                       bool dropnull_fields = true) const;
  Registry contingency(std::string_view row_field, std::string_view column_field) const;
  Registry contingency(pluss::msharp::RangeView::Of<std::string_view> row_fields,
                       pluss::msharp::RangeView::Of<std::string_view> column_fields) const;
  Registry tally(std::int64_t top_n = 0, bool dropnull = true) const;
  Registry tally(pluss::msharp::RangeView::Of<std::string_view> fields, std::int64_t top_n = 0,
                 bool dropnull = true) const;
  Registry aggregate(pluss::msharp::RangeView::Of<pluss::table::DataFrame::SummarySpec> specs) const;
  Registry factor(std::string_view field, bool ordered = false, bool sort_levels = false) const;
  Registry flow(const std::function<Registry(const Registry&)>& fn) const;
  Slot fold(const std::function<Slot(const Registry&)>& fn,
            pluss::table::ResultShape shape = pluss::table::ResultShape::Reduce) const;
  Axel unsqueeze() const;
  Axel unsqueeze(const Slot& depth_labels) const;

  // Explicit bridge with kindle model.
  // Conversion may throw when slot heterogeneity is not stream-compatible.
  pluss::kindle::Catalog kindelize() const;
  // The underlying payloads of the fields, by kind, each field its own (see Catalog::payloads): nothing packed, padded
  // or copied, so fields may differ in length. A field of mixed kinds needs a kinds policy; it then gives its chosen
  // cells as one payload of that kind, its other cells missing.
  pluss::kindle::PayloadValues payloads() const;
  pluss::kindle::PayloadValues payloads(const Policy::Kinds& kinds) const;
  pluss::table::DataFrame tabelize() const;
  pluss::table::DataFrame tabelize(const pluss::kindle::TabelizePolicy& policy) const;

  void save_csv(std::string_view filepath) const;
  void save_csv(std::string_view filepath, const pluss::loader::Config& config) const;
  void save_txt(std::string_view filepath) const;
  void save_txt(std::string_view filepath, const pluss::loader::Config& config) const;
  void save_excel(std::string_view filepath) const;
  void save_excel(std::string_view filepath, const pluss::loader::Config& config) const;
  void save_json(std::string_view filepath) const;
  void save_json(std::string_view filepath, const pluss::loader::Config& config) const;
  void save_parquet(std::string_view filepath) const;
  void save_parquet(std::string_view filepath, const pluss::loader::Config& config) const;
  void save_as(std::string_view target_type,
               std::string_view filepath,
               const pluss::loader::Config& config = {}) const;

  std::string to_string() const;
  std::string to_json() const;
  void show(std::ostream& os) const;
  // Opens the registry in the PlussView window (the ragged grid a catalog opens), or hands it to the notebook as a grid.
  void show() const;

  const_iterator begin() const;
  const_iterator end() const;

private:
  friend struct detail::RegistryAccess;
  explicit Registry(pluss::msharp::intrusive_ptr<detail::RegistryImpl> impl);
  std::int64_t nslots() const;
  const std::vector<std::string>& keys() const;
  const std::vector<std::string>& field_names() const;
  bool streamable() const;
  void ensure_streamable(std::string_view where = "Registry") const;
  bool has_slot(std::string_view key) const;
  Slot slot(std::string_view key) const;
  std::optional<Slot> get_slot(std::string_view key) const;
  std::vector<Slot> slots() const;
  Registry project(std::span<const std::string_view> fields) const;
  Registry project(const std::vector<std::string>& fields) const;
  Registry transform_fields(std::span<const std::string_view> fields,
                            const std::function<Slot(const Slot&)>& fn) const;
  // The in-place store behind set(name) = ... and assign (DataFrame has no set_).
  Registry& set_(std::string_view key, const Slot& value);
  Registry& set_(std::initializer_list<std::pair<std::string_view, Slot>> items);
  Registry& set_(std::initializer_list<std::pair<std::string, Slot>> items);
  Registry set_slot(std::string_view key, const Slot& value) const;
  Registry& set_slot_(std::string_view key, const Slot& value);
  Registry set_slots(std::initializer_list<std::pair<std::string_view, Slot>> items) const;
  Registry& set_slots_(std::initializer_list<std::pair<std::string_view, Slot>> items);
  Registry set_slots(std::initializer_list<std::pair<std::string, Slot>> items) const;
  Registry& set_slots_(std::initializer_list<std::pair<std::string, Slot>> items);
  const detail::RegistryImpl& impl_ref_() const;
  detail::RegistryImpl& mut_impl_();

  pluss::msharp::intrusive_ptr<detail::RegistryImpl> impl_{nullptr};
};

class RegistrySqlPrepared {
public:
  RegistrySqlPrepared(std::shared_ptr<pluss::kindle::CatalogSqlPrepared> prepared, Registry from,
                      std::shared_ptr<const void> keep_alive = {});

  Registry execute() const;
  Registry execute(std::unordered_map<std::string, pluss::table::DataFrame::SqlOptions::SqlParam> params) const;
  Registry execute(std::unordered_map<std::string, pluss::table::DataFrame::SqlOptions::SqlParam> params,
                   std::unordered_map<std::string, std::string> identifier_params) const;

private:
  std::shared_ptr<pluss::kindle::CatalogSqlPrepared> prepared_;
  Registry from_;
  std::shared_ptr<const void> keep_alive_;
};

class RegistrySqlAccessor {
public:
  RegistrySqlAccessor(Registry base, RegistrySqlOptions options = {});

  Registry execute(std::string_view statement) const;
  RegistrySqlPrepared prepare(std::string_view statement) const;

private:
  Registry base_;
  RegistrySqlOptions options_{};
};

// A Registry grouped by one or more fields, with DataFrame's grouped methods (Catalog's, for fields).
class RegistryGrouped {
public:
  RegistryGrouped(Registry base, std::vector<std::string> fields, pluss::table::DataFrame::GroupOptions options = {},
                  std::optional<pluss::mic::Policy::Ragged> policy = std::nullopt,
                  std::optional<Policy::Kinds> kinds = std::nullopt);

  Registry agg(pluss::msharp::RangeView::Of<pluss::table::DataFrame::GroupSpec> specs) const;
  Registry agg(std::initializer_list<pluss::table::DataFrame::GroupSpec> specs) const;
  Registry transform(pluss::msharp::RangeView::Of<pluss::table::DataFrame::GroupSpec> specs) const;
  Registry transform(std::initializer_list<pluss::table::DataFrame::GroupSpec> specs) const;
  Registry filter(const pluss::Series& keep) const;
  Registry filter(const Slot& keep) const;

#define PLUSS_REGISTRY_GROUPED_TERMINAL(name)                                        \
  Registry name() const;                                                             \
  Registry name(std::string_view field) const;                                       \
  Registry name(std::initializer_list<std::string_view> fields) const;               \
  Registry name(pluss::msharp::RangeView::Of<std::string_view> fields) const;
  PLUSS_REGISTRY_GROUPED_TERMINAL(count)
  PLUSS_REGISTRY_GROUPED_TERMINAL(ndistinct)
  PLUSS_REGISTRY_GROUPED_TERMINAL(sum)
  PLUSS_REGISTRY_GROUPED_TERMINAL(mean)
  PLUSS_REGISTRY_GROUPED_TERMINAL(median)
  PLUSS_REGISTRY_GROUPED_TERMINAL(min)
  PLUSS_REGISTRY_GROUPED_TERMINAL(max)
  PLUSS_REGISTRY_GROUPED_TERMINAL(std)
  PLUSS_REGISTRY_GROUPED_TERMINAL(var)
  PLUSS_REGISTRY_GROUPED_TERMINAL(mode)
#undef PLUSS_REGISTRY_GROUPED_TERMINAL

  // The states, reordered group by group.
  Registry yield() const;
  // Every most frequent value of `field` in each group, one entry per tie.
  Registry mode_ties(std::string_view field, std::string_view output = "") const;
  // One Registry per group, keyed by the group's value (several group fields: their values joined by "|").
  std::unordered_map<std::string, Registry> split() const;

private:
  Registry run_(const std::vector<std::string>& named_fields,
                const std::function<pluss::kindle::Catalog(const pluss::kindle::CatalogGrouped&)>& fn) const;

  Registry base_{};
  std::vector<std::string> fields_{};
  pluss::table::DataFrame::GroupOptions options_{};
  std::optional<pluss::mic::Policy::Ragged> policy_{};
  std::optional<Policy::Kinds> kinds_{};
};

class RegistryGroupBuilder {
public:
  explicit RegistryGroupBuilder(Registry base, pluss::table::DataFrame::GroupOptions options = {},
                                std::optional<pluss::mic::Policy::Ragged> policy = std::nullopt,
                                std::optional<Policy::Kinds> kinds = std::nullopt);

  RegistryGrouped by(std::string_view field) const;
  RegistryGrouped by(std::initializer_list<std::string_view> fields) const;
  RegistryGrouped by(pluss::msharp::RangeView::Of<std::string_view> fields) const;

private:
  Registry base_{};
  pluss::table::DataFrame::GroupOptions options_{};
  std::optional<pluss::mic::Policy::Ragged> policy_{};
  std::optional<Policy::Kinds> kinds_{};
};

// DataFrame's sort builder for a Registry: sort().by(...).desc().then(...).yield(). The steps are recorded and run on
// Catalog's builder against the values of the fields they name.
class RegistrySortBuilder {
public:
  explicit RegistrySortBuilder(Registry base, bool ascending = true, bool nulls_last = true,
                               std::optional<pluss::mic::Policy::Ragged> policy = std::nullopt,
                               std::optional<Policy::Kinds> kinds = std::nullopt);

  RegistrySortBuilder by(std::string_view field) const;
  RegistrySortBuilder by(std::initializer_list<std::string_view> fields) const;
  RegistrySortBuilder by(pluss::msharp::RangeView::Of<std::string_view> fields) const;
  RegistrySortBuilder by(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) const;
  RegistrySortBuilder then(std::string_view field) const;
  RegistrySortBuilder then(std::initializer_list<std::string_view> fields) const;
  RegistrySortBuilder then(pluss::msharp::RangeView::Of<std::string_view> fields) const;
  RegistrySortBuilder then(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) const;
  RegistrySortBuilder within(std::string_view field) const;
  RegistrySortBuilder within(std::initializer_list<std::string_view> fields) const;
  RegistrySortBuilder within(pluss::msharp::RangeView::Of<std::string_view> fields) const;
  RegistrySortBuilder asc() const;
  RegistrySortBuilder desc() const;
  RegistrySortBuilder nulls_first() const;
  RegistrySortBuilder nulls_last() const;

  // The states in sorted order, as state positions.
  Slot order() const;
  Registry yield() const;
  Registry head(std::int64_t n) const;
  Registry tail(std::int64_t n) const;

private:
  struct Step {
    enum class Kind : std::uint8_t { By, Then, Within, Asc, Desc, NullsFirst, NullsLast };
    Kind kind{Kind::By};
    std::vector<std::string> names{};
    std::vector<pluss::table::DataFrame::ArrangeSpec> specs{};
    bool with_specs{false};
  };
  RegistrySortBuilder with_(Step step) const;
  std::vector<std::string> named_() const;
  pluss::kindle::CatalogSortBuilder start_(const pluss::kindle::Catalog& catalog) const;
  pluss::kindle::CatalogSortBuilder replay_(pluss::kindle::CatalogSortBuilder builder, const detail::RowView& view) const;

  Registry base_{};
  bool ascending_{true};
  bool nulls_last_{true};
  std::optional<pluss::mic::Policy::Ragged> policy_{};
  std::optional<Policy::Kinds> kinds_{};
  std::vector<Step> steps_{};
};

// DataFrame's time-series methods for a Registry. Each value field (the numeric fields, or the selected ones) is its
// own series, as Catalog's: a rectangular registry is handed to DataFrame whole, a ragged one field by field on that
// field's own states, so nothing is padded. Results hold the time-series fields only. A field of mixed kinds is read
// under the kinds policy (RegistryTsOptions::kinds, or carried with kinds(policy)); with none it takes no part.
class RegistryTimeSeriesAccessor {
public:
  RegistryTimeSeriesAccessor(Registry base, std::vector<std::string> fields, RegistryTsOptions options = {});

  // BEGIN generated: ts (tools/gen_registry_ts.py)
  Registry returns(std::int64_t periods = 1) const;
  Registry log_returns(std::int64_t periods = 1) const;
  Registry diff(std::int64_t periods = 1) const;
  Registry lag(std::int64_t periods = 1) const;
  Registry lead(std::int64_t periods = 1) const;
  Registry rolling(std::int64_t window, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, const pluss::table::WindowOptions& options = {}) const;
  Registry rolling(std::string_view duration, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, const pluss::table::StatisticOptions& options = {}, pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Registry rolling(pluss::msharp::RangeView::Of<pluss::table::DataFrame::WindowSpec> specs, bool keep_input = true) const;
  Registry grouped(std::int64_t window, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, const pluss::table::WindowOptions& options = {}) const;
  Registry grouped(std::string_view group_key, std::int64_t window, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, const pluss::table::WindowOptions& options = {}) const;
  Registry grouped(const Slot& groups, std::int64_t window, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, const pluss::table::WindowOptions& options = {}) const;
  RegistryTsWindowAccessor window(std::string_view duration, pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Registry window(pluss::msharp::RangeView::Of<pluss::table::DataFrame::WindowSpec> specs, bool keep_input = true) const;
  Registry weigh(pluss::msharp::RangeView::Double weights, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, std::int64_t min_count = 1) const;
  Registry bounded(const pluss::table::WindowBoundsFn& bounds, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, const pluss::table::WindowOptions& options = {}) const;
  Registry expanding(pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, const pluss::table::StatisticOptions& options = {}) const;
  Registry ewm(double alpha, pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean, bool adjusted = true, bool bias_corrected = true, std::int64_t min_count = 1, bool ignore_nulls = false) const;
  Registry timed(std::int64_t duration_nanos, pluss::table::TimeWindowStatistic statistic = pluss::table::TimeWindowStatistic::Mean, const pluss::table::StatisticOptions& options = {}, pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Registry timed(const Slot& axis, std::int64_t duration_nanos, pluss::table::TimeWindowStatistic statistic = pluss::table::TimeWindowStatistic::Mean, const pluss::table::StatisticOptions& options = {}, pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Registry zscore_rolling(std::int64_t window, std::int64_t min_periods = 1, double epsilon = 1e-12) const;
  Registry fill_gaps(pluss::subsp::stats::ts::GapFillMode mode = pluss::subsp::stats::ts::GapFillMode::Forward, std::optional<double> constant = std::nullopt) const;
  Registry sort(bool ascending = true, bool nulls_last = true) const;
  RegistryTsResampler resample(std::string_view time_key, std::string_view freq, std::int64_t step = 1) const;
  RegistryTsResampler resample(std::string_view time_key, const pluss::Timeline::ResampleOptions& options) const;
  RegistryTsResampler resample(std::string_view freq, std::int64_t step = 1) const;
  RegistryTsResampler resample(const pluss::Timeline::ResampleOptions& options) const;
  Registry resample(std::string_view time_key, std::string_view freq, pluss::subsp::stats::ts::ResampleOp op, std::int64_t step = 1) const;
  Registry resample(std::string_view time_key, const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::ResampleOp op) const;
  Registry resample(std::string_view freq, pluss::subsp::stats::ts::ResampleOp op, std::int64_t step = 1) const;
  Registry resample(const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::ResampleOp op) const;
  Registry asfreq(std::string_view time_key, std::string_view freq, std::int64_t step = 1, pluss::subsp::stats::ts::GapFillMode fill_mode = pluss::subsp::stats::ts::GapFillMode::Forward, std::optional<double> constant = std::nullopt, pluss::subsp::stats::ts::ResampleOp op = pluss::subsp::stats::ts::ResampleOp::Last) const;
  Registry asfreq(std::string_view time_key, const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::GapFillMode fill_mode = pluss::subsp::stats::ts::GapFillMode::Forward, std::optional<double> constant = std::nullopt, pluss::subsp::stats::ts::ResampleOp op = pluss::subsp::stats::ts::ResampleOp::Last) const;
  Registry asfreq(std::string_view freq, std::int64_t step = 1, pluss::subsp::stats::ts::GapFillMode fill_mode = pluss::subsp::stats::ts::GapFillMode::Forward, std::optional<double> constant = std::nullopt, pluss::subsp::stats::ts::ResampleOp op = pluss::subsp::stats::ts::ResampleOp::Last) const;
  Registry asfreq(const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::GapFillMode fill_mode = pluss::subsp::stats::ts::GapFillMode::Forward, std::optional<double> constant = std::nullopt, pluss::subsp::stats::ts::ResampleOp op = pluss::subsp::stats::ts::ResampleOp::Last) const;
  Registry insert_gaps(std::string_view time_key, std::string_view freq, std::int64_t step = 1) const;
  Registry insert_gaps(std::string_view freq, std::int64_t step = 1) const;
  Registry align_to(std::string_view time_key, const Slot& target_axis, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry align_to(std::string_view time_key, const Slot& target_axis, pluss::table::TsAlignMode mode, pluss::table::TsReindexFill fill, std::optional<double> constant = std::nullopt) const;
  Registry align_to(const Slot& target_axis, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry align_to(const Slot& target_axis, pluss::table::TsAlignMode mode, pluss::table::TsReindexFill fill, std::optional<double> constant = std::nullopt) const;
  Registry add(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry sub(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry mul(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry div(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry eq(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry ne(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry lt(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry le(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry gt(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry ge(const Registry& other, pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Registry calendar() const;
  Registry calendar(std::string_view time_key) const;
  Registry lag_block(pluss::msharp::RangeView::Int lags) const;
  Registry rolling_block(pluss::msharp::RangeView::Int windows, const pluss::table::TsRollingBlockOptions& options = {}) const;
  // END generated: ts

private:
  friend class RegistryTsWindowAccessor;
  friend class RegistryTsResampler;
  Registry run_(const std::function<pluss::kindle::Catalog(const pluss::kindle::CatalogTimeSeriesAccessor&)>& fn) const;
  pluss::kindle::Catalog catalog_() const;
  pluss::kindle::Stream slot_(const Slot& slot) const;
  pluss::kindle::Catalog registry_(const Registry& registry) const;

  Registry base_{};
  std::vector<std::string> fields_{};
  RegistryTsOptions options_{};
};

class RegistryTsWindowAccessor {
public:
  RegistryTsWindowAccessor(RegistryTimeSeriesAccessor ts, std::string duration, pluss::table::WindowClosure closure);
  Registry sum(std::string_view value_field = {}) const;
  Registry mean(std::string_view value_field = {}) const;
  Registry min(std::string_view value_field = {}) const;
  Registry max(std::string_view value_field = {}) const;
  Registry count(std::string_view value_field = {}) const;

private:
  RegistryTimeSeriesAccessor ts_;
  std::string duration_{};
  pluss::table::WindowClosure closure_{pluss::table::WindowClosure::Right};
};

class RegistryTsResampler {
public:
  using Make = std::function<pluss::kindle::CatalogTsResampler(const pluss::kindle::CatalogTimeSeriesAccessor&)>;
  RegistryTsResampler(RegistryTimeSeriesAccessor ts, Make make);
  Registry mean() const;
  Registry sum() const;
  Registry min() const;
  Registry max() const;
  Registry first() const;
  Registry last() const;
  Registry count() const;
  Registry asfreq(std::optional<double> fill_value = std::nullopt) const;
  Registry ffill() const;
  Registry bfill() const;
  Registry nearest() const;

private:
  RegistryTimeSeriesAccessor ts_;
  Make make_;
};

// Row selection on a Registry, as DataFrame's case_study() does on a frame, for fields that need not have the same states
// and may hold cells of several kinds. A row is a state position across the fields (by label when every field is
// labelled, by position from the head otherwise); each field keeps only the states it has in the rows chosen, and an
// absent state is never turned into a null. It only reads labels, positions and which cells exist, so any kinds go.
// slice, take, filter and where on Registry offer parts of what this offers (and this accessor calls them).
class RegistrySearchAccessor {
public:
  explicit RegistrySearchAccessor(Registry base);

  // By position.
  Registry at(std::int64_t row) const;
  Registry slice(std::int64_t start, std::int64_t stop) const;
  Registry take(std::span<const std::int64_t> rows) const;
  Registry take(std::initializer_list<std::int64_t> rows) const;
  Registry take(pluss::msharp::RangeView::Int rows) const;

  // By label: the rows whose label is `value` or one of `values`.
  Registry labels(std::string_view value) const;
  Registry labels(const char* value) const { return labels(std::string_view(value)); }
  Registry labels(std::int64_t value) const;
  template <std::integral Integer>
    requires(!std::same_as<std::remove_cv_t<Integer>, bool> && !std::same_as<std::remove_cv_t<Integer>, std::int64_t>)
  Registry labels(Integer value) const {
    return labels(static_cast<std::int64_t>(value));
  }
  Registry labels(double value) const;
  Registry labels(std::initializer_list<std::string_view> values) const;
  Registry labels(pluss::msharp::RangeView::Of<std::string_view> values) const;
  Registry labels(std::initializer_list<std::int64_t> values) const;
  Registry labels(pluss::msharp::RangeView::Of<std::int64_t> values) const;
  Registry labels(const Slot& values) const;

  // By label range: the rows from label `start` to label `stop`, both included.
  Registry span(std::string_view start, std::string_view stop) const;
  Registry span(const char* start, const char* stop) const { return span(std::string_view(start), std::string_view(stop)); }
  Registry span(std::int64_t start, std::int64_t stop) const;
  template <std::integral Start, std::integral Stop>
    requires(!std::same_as<std::remove_cv_t<Start>, bool> && !std::same_as<std::remove_cv_t<Stop>, bool> &&
             (!std::same_as<std::remove_cv_t<Start>, std::int64_t> || !std::same_as<std::remove_cv_t<Stop>, std::int64_t>))
  Registry span(Start start, Stop stop) const {
    return span(static_cast<std::int64_t>(start), static_cast<std::int64_t>(stop));
  }
  Registry span(double start, double stop) const;
  Registry span(const Slot& start, const Slot& stop) const;

  // By flags: the rows where `flags` is true (one flag per row).
  Registry where(const pluss::Series& flags) const;
  Registry where(const Slot& flags) const;

  // DataFrame's composite selection.
  Registry pick(const pluss::table::DataFrame::CasePick& pick) const;

  // What ragged fields add: the rows every named field reaches (`all`), or any of them; the rows none of them reaches
  // (`all`), or at least one of them does not.
  Registry present(pluss::msharp::RangeView::Of<std::string_view> fields, bool all = true) const;
  Registry present(std::initializer_list<std::string_view> fields, bool all = true) const;
  Registry absent(pluss::msharp::RangeView::Of<std::string_view> fields, bool all = true) const;
  Registry absent(std::initializer_list<std::string_view> fields, bool all = true) const;

  // What mixed kinds add: the rows where `field` has a cell of this kind (a null cell has none).
  Registry kind(std::string_view field, SlotKind kind) const;

private:
  Registry base_{};
};

struct Registry::JoinResult {
  Registry registry{};
  pluss::kindle::CatalogJoinReport report{};
};

struct Registry::FrameMatch {
  Registry left{};
  Registry right{};
};

class RegistryFieldAxisAccessor {
public:
  explicit RegistryFieldAxisAccessor(Registry base);

  Registry like(std::string_view needle, bool case_sensitive = false) const;
  Registry match(std::string_view pattern) const;
  Registry prefix(std::string_view token) const;
  Registry suffix(std::string_view token) const;
  Registry kind(SlotKind kind) const;
  Registry series() const;
  Registry note() const;
  Registry timeline() const;
  Registry duration() const;
  Registry mixed() const;
  Registry nulls() const;
  Registry empty() const;

private:
  Registry base_{};
};

// The state labels. Queries return a Slot; edits that keep states in place relabel each field's own states, edits
// that move states (sort, align) move each field's own cells, and a shorter field stays short (rows as Catalog's).
class RegistryLabelAccessor {
public:
  explicit RegistryLabelAccessor(Registry base);

  Slot values() const;
  bool has() const;
  bool monotonic(bool ascending = true, bool strict = false, bool nulls_last = true) const;

  Registry set(const Slot& labels) const;
  Registry set(const pluss::Note& labels) const;
  Registry set(std::string_view field, bool drop_field = true) const;
  Registry set(pluss::msharp::RangeView::Of<std::string_view> fields, bool drop_fields = true,
               std::string_view separator = "\x1F") const;
  Registry set(std::initializer_list<std::string_view> fields, bool drop_fields = true,
               std::string_view separator = "\x1F") const {
    return set(pluss::msharp::RangeView::Of<std::string_view>(fields), drop_fields, separator);
  }
  Registry set(const pluss::table::DataFrame::SetLabelOptions& options) const;
  Registry reset(std::string state_field = {}) const;
  Registry reset(const pluss::table::DataFrame::ResetLabelOptions& options) const;
  Registry sort(bool ascending = true, bool nulls_last = true) const;
  Registry sort(const pluss::table::DataFrame::SortLabelOptions& options) const;

  // Named levels (DataFrame's): one text label may join several levels' values; these read and edit them.
  std::int64_t depth() const;
  std::vector<std::string> names() const;
  Slot part(std::string_view name) const;
  Slot part(std::int64_t position) const;
  Registry levels() const;
  Registry swap(std::string_view left, std::string_view right) const;
  Registry order(pluss::msharp::RangeView::Of<std::string_view> names) const;
  Registry order(std::initializer_list<std::string_view> names) const;
  Registry rename(pluss::msharp::RangeView::Of<pluss::table::DataFrame::LabelRename> renames) const;
  Registry rename(std::initializer_list<pluss::table::DataFrame::LabelRename> renames) const;
  Registry names(pluss::msharp::RangeView::Of<std::string_view> names) const;
  Registry names(std::initializer_list<std::string_view> names) const;
  Registry drop(pluss::msharp::RangeView::Of<std::string_view> names) const;
  Registry drop(std::initializer_list<std::string_view> names) const;
  Registry drop(const pluss::table::DataFrame::LabelDropOptions& options) const;
  Registry map(const std::function<pluss::table::ShelfValue(const pluss::table::ShelfValue&)>& fn) const;
  Slot duplicated(pluss::msharp::RangeView::Of<std::string_view> names, bool keep_first = true,
                  bool keep_last = false) const;
  Slot duplicated(std::initializer_list<std::string_view> names, bool keep_first = true,
                  bool keep_last = false) const;
  Slot repeated(pluss::msharp::RangeView::Of<std::string_view> names) const;
  Slot repeated(std::initializer_list<std::string_view> names) const;
  Registry align(const Slot& new_labels) const;
  // A label the registry does not have becomes a state holding `fill` in every field (any kind of value).
  Registry align(const Slot& new_labels, const pluss::mic::FillValue& fill) const;

  Slot codes() const;
  Slot unite(const Slot& other) const;
  Slot intersect(const Slot& other) const;
  Slot diff(const Slot& other) const;
  Slot symdiff(const Slot& other) const;
  Slot find(const Slot& targets) const;
  Slot pos(double value) const;
  Slot pos(std::string_view value) const;
  Slot pos(const char* value) const { return pos(std::string_view{value != nullptr ? value : ""}); }
  Slot slice(std::string_view start, std::string_view stop) const;
  Slot slice(std::int64_t start, std::int64_t stop) const;
  Slot take(pluss::msharp::RangeView::Int indices) const;
  Slot duplicated(bool keep_first = true, bool keep_last = false) const;
  Slot repeated() const;
  Slot distinct(bool dropnull = true) const;
  Slot freq(std::int64_t top_n = 0, bool dropnull = true) const;
  Slot has(double value) const;
  Slot has(std::string_view value) const;
  Slot has(const char* value) const { return has(std::string_view{value != nullptr ? value : ""}); }
  Slot has(const Slot& values) const;
  Slot fillnull(const pluss::mic::FillValue& value) const;
  Slot isnull() const;
  Slot notnull() const;

private:
  Registry base_{};
};

class RegistryCastAccessor {
public:
  explicit RegistryCastAccessor(Registry base,
                                std::vector<std::string> keys,
                                pluss::table::ShelfCastOptions options = {});

  Registry series() const;
  Registry note() const;
  Registry timeline() const;
  Registry duration() const;

private:
  Registry base_{};
  std::vector<std::string> keys_{};
  pluss::table::ShelfCastOptions options_{};
};

class RegistryNoteAccessor {
public:
  explicit RegistryNoteAccessor(Registry base, std::vector<std::string> keys);

  Registry strip() const;
  Registry strip(std::string_view chars) const;
  Registry lstrip() const;
  Registry lstrip(std::string_view chars) const;
  Registry rstrip() const;
  Registry rstrip(std::string_view chars) const;
  Registry lower() const;
  Registry upper() const;
  Registry casefold() const;
  Registry titlecase() const;
  Registry length() const;
  Registry starts(std::string_view prefix) const;
  Registry ends(std::string_view suffix) const;
  Registry has(std::string_view needle,
               const pluss::table::TextOptions& options = {}) const;
  Registry count(std::string_view pattern) const;
  Registry count(std::string_view pattern,
                 const pluss::table::TextOptions& options) const;
  Registry matches(std::string_view pattern, bool full = false) const;
  Registry fullmatch(std::string_view pattern) const;
  Registry pad(std::int64_t width,
               pluss::table::TextAlign align = pluss::table::TextAlign::Left,
               char fill = ' ') const;
  Registry chars(std::int64_t start,
                 std::optional<std::int64_t> stop = std::nullopt,
                 std::int64_t step = 1) const;
  Registry normalize(pluss::table::UnicodeForm form = pluss::table::UnicodeForm::NFC) const;
  Registry encode(std::string_view encoding = "base64") const;
  // The text expansions take one field (select it with fields({...}).nt()), as DataFrame's do, and give the new fields:
  // the field's text one-kind, so a field of mixed kinds raises, naming it.
  Registry findall(std::string_view pattern) const;
  Registry findall(std::string_view pattern, const pluss::table::TextOptions& options) const;
  Registry split(std::string_view delimiter, std::int64_t limit = -1, std::string prefix = "part") const;
  Registry split(std::string_view pattern, const pluss::table::TextOptions& options) const;
  Registry partition(std::string_view separator, std::string prefix = "part") const;
  Registry indicate(std::string_view delimiter = "|", std::string prefix = "") const;
  Registry extract(std::string_view pattern, pluss::msharp::RangeView::Of<std::string_view> names = {}) const;
  Registry replace(std::string_view from, std::string_view to) const;
  Registry replace(std::string_view from,
                   std::string_view to,
                   const pluss::table::TextOptions& options) const;

private:
  Registry base_{};
  std::vector<std::string> keys_{};
};

class RegistryTimelineAccessor {
public:
  explicit RegistryTimelineAccessor(Registry base, std::vector<std::string> keys);

  Registry isnat() const;
  Registry valid() const;
  Registry year() const;
  Registry month() const;
  Registry day() const;
  Registry hour() const;
  Registry minute() const;
  Registry second() const;
  Registry weekday() const;
  Registry yearday() const;
  Registry quarter() const;
  Registry week() const;
  Registry weekend() const;
  Registry month_start() const;
  Registry month_end() const;
  Registry leap() const;
  Registry weekday_name() const;
  Registry month_name() const;
  Registry fmt(std::string_view pattern) const;
  Registry iso() const;
  Registry epoch(pluss::table::TimeUnit unit = pluss::table::TimeUnit::Nanos) const;
  // The time from each selected timeline field to `other` (a slot, a timeline, or the matching fields of another registry).
  Registry span(const Slot& other, const pluss::table::TimelineSpanOptions& options = {}) const;
  Registry span(const Slot& other, pluss::table::TimeUnit unit) const;
  Registry span(const pluss::Timeline& other, const pluss::table::TimelineSpanOptions& options = {}) const;
  Registry span(const pluss::Timeline& other, pluss::table::TimeUnit unit) const;
  Registry span(const Registry& other, const pluss::table::TimelineSpanOptions& options = {}) const;
  Registry span(const Registry& other, pluss::table::TimeUnit unit) const;
  Registry floor(std::string_view unit) const;
  Registry ceil(std::string_view unit) const;
  Registry round(std::string_view unit) const;
  Registry date() const;
  Registry time() const;
  Registry shift(std::int64_t periods, std::string_view freq) const;
  Registry period(std::string_view freq) const;
  Registry tz(std::string_view name) const;
  Registry localize(const pluss::table::TimelineLocalizeOptions& options = {}) const;
  Registry utc() const;

private:
  Registry base_{};
  std::vector<std::string> keys_{};
};

std::ostream& operator<<(std::ostream& os, const Registry& registry);

template <pluss::detail::StringViewNameRange NameRange>
Registry Registry::fields(const NameRange& keys) const {
  return pluss::detail::with_name_span(keys, [&](auto names) { return fields(names); });
}

} // namespace pluss::scribble
