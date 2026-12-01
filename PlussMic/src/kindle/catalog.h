#pragma once

#include "common/FillValue.h"

#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iosfwd>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "common/StringViewNameRange.h"
#include "kindle/Join.h"
#include "kindle/Ragged.h"
#include "MSharp/IntrusivePtr.h"
#include "MSharp/RangeView.h"
#include "loader/Config.h"
#include "loader/CsvLoader.h"
#include "loader/ExcelLoader.h"
#include "kindle/Stream.h"

namespace pluss::table {
class DataFrame;
}
namespace pluss::scribble {
class Registry;
}

namespace pluss::kindle {

struct NamedStream {
  std::string_view key{};
  Stream value{};
};

struct KeyToken {
  std::string_view key{};

  NamedStream operator=(const Stream& value) const { return NamedStream{key, value}; }
  NamedStream operator=(Stream&& value) const { return NamedStream{key, std::move(value)}; }
};

namespace literals {
constexpr KeyToken operator""_k(const char* s, std::size_t n) noexcept {
  return KeyToken{std::string_view{s, n}};
}
} // namespace literals

namespace detail {
class CatalogImpl;
}

class CatalogKeyAccessor;
class CatalogKeyAxisAccessor;
class CatalogLabelAccessor;
class CatalogCastAccessor;
class CatalogNoteAccessor;
class CatalogTimelineAccessor;
class CatalogTimeSeriesAccessor;
class CatalogPlotAccessor;
class CatalogPlot3DAccessor;
class CatalogGroupBuilder;
class Archive;

enum class Align : std::uint8_t {
  Strict = 0,
  Inner = 1,
  Outer = 2,
  Left = 3,
  Right = 4,
};

enum class AlignBy : std::uint8_t {
  Pos = 0,
  Label = 1,
};

enum class FillPolicy : std::uint8_t {
  Null = 0,
  Scalar = 1,
  ForwardFill = 2,
  BackwardFill = 3,
};

enum class DTypePolicy : std::uint8_t {
  Strict = 0,
  BestEffort = 1,
};

enum class CollisionPolicy : std::uint8_t {
  Error = 0,
  Suffix = 1,
  Overwrite = 2,
};

enum class Axis : std::uint8_t {
  Entry = 0,
  Key = 1,
};

enum class PairAlign : std::uint8_t {
  PairwiseInner = 0,
  GlobalInner = 1,
};

enum class PairAlignBy : std::uint8_t {
  Auto = 0,
  Label = 1,
  Pos = 2,
};

// Reductions across keys (Axis::Key) on ragged streams. Defaults, which
// run without padding: position i is reduced over the streams that have a
// value there (a finished stream contributes nothing), the result is as long
// as the longest stream, streams line up from their start, and in-range nulls
// are skipped. Each choice has an explicit switch:
//   what a finished stream means  ended      Skip (default) | Null: result is null wherever
//                                            any stream has finished
//   how many streams must report  min_streams  1 (default): null where fewer contribute
//   where streams line up         anchor     Head (default) | Tail: align the last values
//   in-range nulls                skipnull   true (default) | false: a null nulls its position
//   result length / lengths       align      Outer (default) | Inner: trim to the shortest |
//                                            Strict: error on unequal lengths
//   pad instead of jag            fill_scalar / align_by = Label: fall back to padding
// ended, anchor and min_streams apply only to the default Outer/Pos/no-fill
// path and are rejected (not silently ignored) elsewhere.
enum class RaggedEnd : std::uint8_t {
  Skip = 0,
  Null = 1,
};

enum class RaggedAnchor : std::uint8_t {
  Head = 0,
  Tail = 1,
};

struct CatalogReduceOptions {
  Axis axis{Axis::Entry};
  Align align{Align::Outer};
  AlignBy align_by{AlignBy::Pos};
  bool skipnull{true};
  std::optional<double> fill_scalar{std::nullopt};
  bool unbiased{true};
  RaggedEnd ended{RaggedEnd::Skip};
  RaggedAnchor anchor{RaggedAnchor::Head};
  std::int64_t min_streams{1};
};

struct KindelizePolicy {
  bool attach_labels{true};
  bool materialize_label{false};
  std::string label_key{"_label"};
};

// Tabelize feeds rectangular consumers (DataFrame, SQL, wide export), so by
// default it pads: every record of the longest stream is kept and missing
// ones become nulls. (It used to inner-join by label, which dropped ragged
// records silently; ask for Align::Inner explicitly if that is what you want.)
struct TabelizePolicy {
  Align align{Align::Outer};
  AlignBy align_by{AlignBy::Label};
  FillPolicy fill{FillPolicy::Null};
  std::optional<double> fill_scalar{std::nullopt};
  DTypePolicy dtype{DTypePolicy::BestEffort};
  CollisionPolicy collision{CollisionPolicy::Error};
  std::optional<std::string> anchor{std::nullopt};
  bool include_label_feature{false};
  std::string label_feature{"label"};
};

struct CatalogPairAlignOptions {
  PairAlign align{PairAlign::PairwiseInner};
  PairAlignBy align_by{PairAlignBy::Auto};
};

// Which keys a Catalog plot draws when they are not each named: all_keys (every numeric key),
// include_keys (exactly these, in this order) or exclude_keys (every numeric key except these). The
// three are alternatives. With no keys named and none of the three set, the plot draws every numeric
// key, exactly as if all_keys were set. This is the Catalog's own vocabulary for the selection a
// DataFrame calls features.
struct KeySelection {
  bool all_keys{false};
  std::vector<std::string> include_keys{};
  std::vector<std::string> exclude_keys{};

  [[nodiscard]] bool any() const noexcept {
    return all_keys || !include_keys.empty() || !exclude_keys.empty();
  }
};

struct CatalogLinePlotOptions {
  double alpha{pluss::table::LinePlotOptions{}.alpha};
  double line_width{pluss::table::LinePlotOptions{}.line_width};
  std::optional<pluss::pl::LimitMethod> y_limit_method{pluss::table::LinePlotOptions{}.y_limit_method};
  pluss::table::XYAlignOptions align{};
  KeySelection keys{};
};

struct CatalogStepPlotOptions {
  double alpha{pluss::table::StepPlotOptions{}.alpha};
  double line_width{pluss::table::StepPlotOptions{}.line_width};
  pluss::table::XYAlignOptions align{};
  KeySelection keys{};
};

struct CatalogAreaPlotOptions {
  double alpha{pluss::table::AreaPlotOptions{}.alpha};
  double line_width{pluss::table::AreaPlotOptions{}.line_width};
  pluss::table::XYAlignOptions align{};
  KeySelection keys{};
};

struct CatalogBarPlotOptions {
  bool ci_enabled{false};
  double ci_level{0.95};
  bool horizontal{false};
  pluss::table::XYAlignOptions align{};
  KeySelection keys{};
};

struct CatalogHistPlotOptions {
  std::int64_t bins{pluss::table::HistPlotOptions{}.bins};
  double alpha{pluss::table::HistPlotOptions{}.alpha};
  double line_width{pluss::table::HistPlotOptions{}.line_width};
  KeySelection keys{};
};

struct CatalogDensityPlotOptions {
  std::int64_t points{pluss::table::DensityPlotOptions{}.points};
  double alpha{pluss::table::DensityPlotOptions{}.alpha};
  double line_width{pluss::table::DensityPlotOptions{}.line_width};
  KeySelection keys{};
};

struct CatalogAutoPlotOptions {
  KeySelection keys{};
};

struct CatalogScatterPlotOptions {
  CatalogPairAlignOptions align{};
  pluss::table::ScatterPlotOptions scatter{};
};

struct CatalogScatterMatrixPlotOptions {
  CatalogPairAlignOptions align{};
  pluss::table::ScatterMatrixPlotOptions matrix{};
  KeySelection keys{};
};

struct CatalogCorrHeatmapPlotOptions {
  CatalogPairAlignOptions align{};
  pluss::table::CorrHeatmapPlotOptions heatmap{};
  KeySelection keys{};
  pluss::table::DataFrame::CorrMethod method{pluss::table::DataFrame::CorrMethod::Pearson};
};

// CatalogPlot3DAccessor's scatter/line/hist reconcile all of their requested
// keys together as one group (not a matrix of independent pairs), so unlike
// CatalogPairAlignOptions there is no PairwiseInner/GlobalInner axis to
// expose here -- align_by is the only knob that applies.
struct CatalogScatter3DPlotOptions {
  pluss::table::XYAlignMode align{pluss::table::XYAlignMode::Inner};
  pluss::table::XYAlignBy align_by{pluss::table::XYAlignBy::Auto};
  double pad_scalar{0.0};
  pluss::table::Scatter3DPlotOptions scatter{};
};

struct CatalogLine3DPlotOptions {
  pluss::table::XYAlignMode align{pluss::table::XYAlignMode::Inner};
  pluss::table::XYAlignBy align_by{pluss::table::XYAlignBy::Auto};
  double pad_scalar{0.0};
  pluss::table::Line3DPlotOptions line{};
};

struct CatalogHist3DPlotOptions {
  pluss::table::XYAlignMode align{pluss::table::XYAlignMode::Inner};
  pluss::table::XYAlignBy align_by{pluss::table::XYAlignBy::Auto};
  double pad_scalar{0.0};
  pluss::table::Hist3DPlotOptions hist{};
};

class Catalog {
public:
  using const_iterator = std::vector<std::string>::const_iterator;
  using QueryFn = std::function<pluss::Series(const Catalog&)>;

  Catalog();
  // Opaque handle identity: equal for copies of the same handle, which share
  // contents until one of them is edited (edits clone). Valid as a cache key
  // only while a copy of the handle is kept alive.
  const void* identity() const noexcept;
  // Hash of the contents: key names and every stream's fingerprint(). Equal for catalogs with equal contents however they were built.
  // Costs one pass over the data.
  std::uint64_t fingerprint() const;
  // Cache token: key names plus every stream's stamp(). Equal for copies that share storage and while nothing was edited, but NOT for
  // a table rebuilt separately with the same values; O(1); valid only while a copy of the catalog is kept alive.
  std::uint64_t stamp() const;
  explicit Catalog(std::vector<std::pair<std::string, Stream>> streams);
  Catalog(std::initializer_list<std::pair<std::string, Stream>> streams);
  Catalog(std::initializer_list<NamedStream> streams);
  Catalog(const Catalog& other);
  Catalog(Catalog&& other) noexcept;
  Catalog& operator=(const Catalog& other);
  Catalog& operator=(Catalog&& other) noexcept;
  ~Catalog();

  static Catalog load(std::string_view source_type,
                      std::string_view filepath);
  static Catalog load(std::string_view source_type,
                      std::string_view filepath,
                      const pluss::loader::Config& config);
  static Catalog load_csv(std::string_view filepath);
  static Catalog load_csv(std::string_view filepath, const pluss::loader::ReadCsvOptions& options);
  static Catalog load_txt(std::string_view filepath);
  static Catalog load_txt(std::string_view filepath, const pluss::loader::Config& config);
  static Catalog load_excel(std::string_view filepath);
  static Catalog load_excel(std::string_view filepath, const pluss::loader::ReadExcelOptions& options);
  static Catalog load_parquet(std::string_view filepath);
  static Catalog load_parquet(std::string_view filepath, const pluss::loader::Config& config);
  static Catalog load_json(std::string_view filepath);
  static Catalog load_json(std::string_view filepath, const pluss::loader::Config& config);
  static Catalog load_labeled(std::string_view filepath,
                              std::string_view label_field,
                              const pluss::loader::ReadCsvOptions& options = {});
  static Catalog from_json(std::string_view json_text);

  bool defined() const noexcept;
  bool unique() const noexcept;

  std::int64_t nkeys() const;
  std::int64_t nentries() const;
  std::int64_t minentries() const;
  std::int64_t maxentries() const;
  std::int64_t size() const;
  std::pair<std::int64_t, std::int64_t> shape() const;
  // DataFrame's size words for a Catalog: height is the longest key's entry
  // count (as shape()), width the number of keys, length the number of
  // entries the keys hold (no padding).
  std::int64_t height() const;
  std::int64_t width() const;
  std::int64_t length() const;
  bool empty() const;

  const std::vector<std::string>& keys() const;
  Stream keys(std::string_view key) const;
  Catalog keys(std::span<const std::string_view> field_names) const;
  Catalog keys(std::initializer_list<std::string_view> field_names) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Catalog keys(const NameRange& field_names) const;
  CatalogKeyAxisAccessor keyaxis() const;
  // The entry labels: the labels of the rows (an entry position across all
  // keys), as DataFrame::labels() gives the case labels.
  CatalogLabelAccessor labels() const;
  CatalogGroupBuilder group() const;
  bool has(std::string_view key) const;
  std::optional<Stream> get(std::string_view key) const;

  // Vectorized stream delegation.
  Catalog head(std::int64_t n = 5) const;
  Catalog tail(std::int64_t n = 5) const;
  Catalog slice(std::int64_t start, std::int64_t stop) const;
  Catalog eloc(std::int64_t entry) const;
  Catalog eloc(std::int64_t start, std::int64_t stop) const;
  Catalog take(std::span<const std::int64_t> indices) const;
  Catalog sample(std::int64_t n, std::optional<std::uint64_t> random_state = std::nullopt) const;
  Catalog filter(const pluss::Series& condition) const;
  Catalog where(const pluss::Series& condition) const;
  Catalog query(const QueryFn& fn) const;
  static Catalog select(pluss::msharp::RangeView::Of<pluss::table::Shelf> conditions,
                        pluss::msharp::RangeView::Of<Catalog> choices,
                        const Catalog& default_value);
  static Catalog select(std::initializer_list<pluss::table::Shelf> conditions,
                        std::initializer_list<Catalog> choices,
                        const Catalog& default_value) {
    return select(
        pluss::msharp::RangeView::Of<pluss::table::Shelf>(conditions),
        pluss::msharp::RangeView::Of<Catalog>(choices),
        default_value);
  }
  Catalog drop(std::string_view field_name) const;
  Catalog drop(std::span<const std::string_view> field_names) const;
  Catalog drop(const std::vector<std::string>& field_names) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Catalog drop(const NameRange& field_names) const {
    return pluss::detail::with_name_span(field_names, [&](auto names) { return drop(names); });
  }
  Catalog rename(std::initializer_list<std::pair<std::string_view, std::string_view>> mapping) const;
  Catalog rename(std::string_view from, std::string_view to) const;
  Catalog& rename_(std::string_view from, std::string_view to);
  Catalog rename(const std::unordered_map<std::string, std::string>& mapping) const;
  Catalog sort(std::string_view by_field, bool ascending = true) const;
  Catalog sort(std::span<const std::string_view> fields,
               const std::vector<bool>& ascending = {}) const;
  Catalog sort(std::initializer_list<std::string_view> fields,
               const std::vector<bool>& ascending = {}) const;
  Catalog sort(const std::vector<std::string>& fields,
               const std::vector<bool>& ascending = {}) const;
  template <pluss::detail::StringViewNameRange NameRange>
  Catalog sort(const NameRange& fields,
               const std::vector<bool>& ascending = {}) const {
    return pluss::detail::with_name_span(fields, [&](auto names) { return sort(names, ascending); });
  }
  Catalog fillnull(double value) const;
  Catalog fillnull(const pluss::mic::FillValue& value) const { return value.dispatch([&](const auto& v) { return fillnull(v); }); }
  Catalog fillnull(std::string_view value) const;
  Catalog fillnull(const char* value) const {
    return fillnull(std::string_view{value != nullptr ? value : ""});
  }
  Catalog fillnull(const pluss::Timeline& value) const;
  Catalog fillnull(const pluss::Duration& value) const;
  Catalog abs() const;
  Catalog clip(double min_value, double max_value) const;
  Catalog log() const;
  Catalog exp() const;
  Catalog round(std::int64_t decimals = 0) const;
  Catalog add(double other) const;
  Catalog radd(double other) const;
  Catalog sub(double other) const;
  Catalog rsub(double other) const;
  Catalog mul(double other) const;
  Catalog rmul(double other) const;
  Catalog div(double other) const;
  Catalog rdiv(double other) const;
  Catalog pow(double other) const;
  Catalog rpow(double other) const;
  Catalog truediv(double other) const;
  Catalog rtruediv(double other) const;
  Catalog floordiv(double other) const;
  Catalog rfloordiv(double other) const;
  Catalog mod(double other) const;
  Catalog rmod(double other) const;
  Catalog eq(double other) const;
  Catalog eq(std::string_view other) const;
  Catalog ne(double other) const;
  Catalog ne(std::string_view other) const;
  Catalog lt(double other, bool strict = true) const;
  Catalog lt(std::string_view other, bool strict = true) const;
  Catalog gt(double other, bool strict = true) const;
  Catalog gt(std::string_view other, bool strict = true) const;
  Catalog ge(double other) const;
  Catalog ge(std::string_view other) const;
  Catalog ge(const char* other) const { return ge(std::string_view{other != nullptr ? other : ""}); }
  Catalog le(double other) const;
  Catalog le(std::string_view other) const;
  Catalog le(const char* other) const { return le(std::string_view{other != nullptr ? other : ""}); }
  // As DataFrame::compare(double): true where a cell differs from `other`.
  Catalog compare(double other) const;
  // Catalog with Catalog: keys match by name (a key on one side only is kept
  // unchanged); entries match by label when both streams are labelled, by
  // position from the head otherwise. By default a result key holds the
  // entries both sides have (an entry on one side only stays absent, not
  // null); a RaggedPolicy materializes the outer domain (absent = Null or
  // Fill), narrows or requires it (domain = Shortest / Exact), or lines the
  // streams up from their ends (alignment = Tail).
  Catalog add(const Catalog& other) const;
  Catalog add(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog sub(const Catalog& other) const;
  Catalog sub(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog mul(const Catalog& other) const;
  Catalog mul(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog div(const Catalog& other) const;
  Catalog div(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog truediv(const Catalog& other) const;
  Catalog truediv(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog floordiv(const Catalog& other) const;
  Catalog floordiv(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog mod(const Catalog& other) const;
  Catalog mod(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog pow(const Catalog& other) const;
  Catalog pow(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog eq(const Catalog& other) const;
  Catalog eq(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog ne(const Catalog& other) const;
  Catalog ne(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog le(const Catalog& other) const;
  Catalog le(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog ge(const Catalog& other) const;
  Catalog ge(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog compare(const Catalog& other) const;
  Catalog compare(const Catalog& other, const RaggedPolicy& policy) const;
  Catalog lt(const Catalog& other, bool strict = true) const;
  Catalog lt(const Catalog& other, const RaggedPolicy& policy, bool strict = true) const;
  Catalog gt(const Catalog& other, bool strict = true) const;
  Catalog gt(const Catalog& other, const RaggedPolicy& policy, bool strict = true) const;
  Catalog land(const Catalog& other) const;
  Catalog rand(const Catalog& other) const;
  Catalog lor(const Catalog& other) const;
  Catalog ror(const Catalog& other) const;
  Catalog lxor(const Catalog& other) const;
  Catalog rxor(const Catalog& other) const;
  // Row-coherent operations (an entry position across all keys is a row;
  // entries match by label when every key is labelled, by position from the
  // head otherwise). A rectangular catalog behaves exactly as DataFrame; on a
  // ragged one each key keeps only the entries it has, labelled by row so the
  // keys still line up.
  Catalog arrange(pluss::msharp::RangeView::Of<std::string_view> keys, bool ascending = true,
                  bool nulls_last = true) const;
  Catalog top(std::string_view key, std::int64_t n) const;
  Catalog bottom(std::string_view key, std::int64_t n) const;
  Catalog drop_duplicates(bool keep_first = true, bool keep_last = false) const;
  Catalog drop_duplicates(pluss::msharp::RangeView::Of<std::string_view> keys, bool keep_first = true,
                          bool keep_last = false) const;
  // One entry per row: true where the row repeats an earlier (or later) row;
  // an absent entry and a null entry are different.
  Stream duplicated(bool keep_first = true, bool keep_last = false) const;
  Stream repeated() const;
  // Null the chosen keys' entries in the rows where bool_mask is true.
  Catalog mask(const Stream& bool_mask, pluss::msharp::RangeView::Of<std::string_view> keys = {}) const;
  // Write `value` into the rows where bool_mask is true (never into an
  // absent entry).
  Catalog put(const Stream& bool_mask, const Stream& value) const;
  Catalog put(const Stream& bool_mask, double value) const;
  Catalog& put_(std::string_view key, const Stream& bool_mask, const Stream& value);
  Catalog& put_(std::string_view key, const Stream& bool_mask, double value);
  Catalog shuffle(std::optional<std::uint64_t> random_state = std::nullopt) const;
  Catalog reshuffle(Axis axis = Axis::Entry, std::optional<std::uint64_t> random_state = std::nullopt) const;
  Catalog view(std::int64_t start, std::int64_t stop) const;
  Catalog zoom(std::int64_t entry_start, std::int64_t entry_stop, std::int64_t key_start,
               std::int64_t key_stop) const;
  Catalog observe(std::int64_t row) const;
  std::pair<Catalog, Catalog> split(double frac) const;
  std::pair<Catalog, Catalog> split(double frac, Axis axis, bool shuffle = false) const;
  Catalog shownull(Axis axis = Axis::Entry, bool all = false) const;
  Catalog copy() const;

  // F6: structure and reshape, with DataFrame's names. Key edits (assign,
  // insert, place, reorder) work on keys and never touch entries. Row
  // reshapes run on the row frame (D2): an absent entry is never read as
  // data, and a result cell that came from no observed entry is absent.
  Catalog assign(std::string_view key, const Stream& value) const;
  Catalog assign(std::string_view key, const std::function<Stream(const Catalog&)>& expr) const;
  Catalog assign(pluss::msharp::RangeView::Of<std::pair<std::string, Stream>> assignments) const;
  Catalog insert(std::int64_t key_index, std::string key, const Stream& value) const;
  Catalog place(std::string key, const Stream& value, std::string_view anchor_key, bool after = false) const;
  Catalog place(std::string_view key, std::string_view anchor_key, bool after = false) const;
  Catalog reorder(pluss::msharp::RangeView::Of<std::string_view> keys) const;
  Catalog align(const Stream& new_labels) const;
  Catalog align(const Stream& new_labels, std::optional<double> fill) const;
  Catalog extend(const Catalog& other,
                 pluss::table::FrameMatchRule keys = pluss::table::FrameMatchRule::Unite,
                 bool fresh_labels = false,
                 bool reject_repeated_labels = false) const;
  Catalog unify(std::string_view left_on,
                const Catalog& right,
                std::string_view right_on = "",
                std::string_view how = "common",
                std::string right_suffix = "_right",
                std::string_view validate = "many_to_many") const;
  Catalog unify(pluss::msharp::RangeView::Of<std::string_view> left_on,
                const Catalog& right,
                pluss::msharp::RangeView::Of<std::string_view> right_on = {},
                std::string_view how = "common",
                std::string right_suffix = "_right",
                std::string_view validate = "many_to_many") const;
  Catalog stack(std::string key_name = "feature", std::string value_name = "value") const;
  Catalog lengthen(pluss::msharp::RangeView::Of<std::string_view> id_keys = {},
                   pluss::msharp::RangeView::Of<std::string_view> value_keys = {},
                   std::string key_name = "feature",
                   std::string value_name = "value",
                   bool fresh_labels = true) const;
  Catalog transpose() const;
  Catalog pivot(std::string_view label_key, std::string_view key_key, std::string_view value_key,
                bool dropnull_keys = true) const;
  Catalog pivot_table(std::string_view label_key, std::string_view key_key, std::string_view value_key,
                      pluss::table::DataFrame::GroupOp op = pluss::table::DataFrame::GroupOp::Mean,
                      bool dropnull_keys = true) const;
  Catalog contingency(std::string_view row_key, std::string_view column_key) const;
  Catalog contingency(pluss::msharp::RangeView::Of<std::string_view> row_keys,
                      pluss::msharp::RangeView::Of<std::string_view> column_keys) const;
  Catalog tally(std::int64_t top_n = 0, bool dropnull = true) const;
  Catalog tally(pluss::msharp::RangeView::Of<std::string_view> keys, std::int64_t top_n = 0,
                bool dropnull = true) const;
  Catalog aggregate(pluss::msharp::RangeView::Of<pluss::table::DataFrame::SummarySpec> specs) const;
  Catalog factor(std::string_view key, bool ordered = false, bool sort_levels = false) const;
  Catalog flow(const std::function<Catalog(const Catalog&)>& fn) const;
  Stream fold(const std::function<Stream(const Catalog&)>& fn,
              pluss::table::ResultShape shape = pluss::table::ResultShape::Reduce) const;
  Archive unsqueeze() const;
  Archive unsqueeze(const Stream& depth_labels) const;
  // Matrix product; both catalogs must be rectangular.
  Catalog matmul(const Catalog& other) const;
  // Replace (overwrite) or fill nulls of (no overwrite) this catalog's entries
  // from the other catalog's matching keys and entries; this catalog's keys and
  // entries are kept.
  Catalog update(const Catalog& other, bool overwrite = true) const;
  // Same keys in the same order and equal streams (values, nulls, labels).
  bool equals(const Catalog& other) const;
  bool equals(const Catalog& other, double atol, double rtol) const;
  // This catalog's keys in the other's key order, each aligned to the other
  // key's labels when both are labelled.
  Catalog conform(const Catalog& other) const;
  Catalog cumsum(bool skip_nulls = true) const;
  Catalog cumprod(bool skip_nulls = true) const;
  Catalog cummin(bool skip_nulls = true) const;
  Catalog cummax(bool skip_nulls = true) const;
  Catalog dropnull() const;
  Catalog ffill() const;
  Catalog bfill() const;
  // Value replacement in the chosen keys (all keys when none are named); keys
  // whose kind does not match the values pass through unchanged.
  Catalog replace(double from, double to, pluss::msharp::RangeView::Of<std::string_view> keys = {}) const;
  Catalog replace(double from, pluss::null_t to, pluss::msharp::RangeView::Of<std::string_view> keys = {}) const;
  Catalog replace(pluss::null_t from, double to, pluss::msharp::RangeView::Of<std::string_view> keys = {}) const;
  // Linear interpolation of null cells in numeric keys (all numeric keys when
  // none are named); limit -1 means no limit.
  Catalog interp(pluss::msharp::RangeView::Of<std::string_view> keys = {}, std::int64_t limit = -1) const;
  // Move every entry `periods` places within its own key; vacated entries
  // are null and each key keeps its length.
  Catalog shift(std::int64_t periods = 1) const;
  // Per-key rank of numeric keys; other keys pass through.
  Catalog rank(pluss::table::RankTieRule ties = pluss::table::RankTieRule::Average,
               pluss::table::RankNullRule nulls = pluss::table::RankNullRule::Keep,
               bool ascending = true,
               bool percentage = false) const;
  // Running statistic down each numeric key.
  Catalog scan(pluss::table::ScanStatistic statistic, bool skip_nulls = true) const;
  Catalog& fillnull_(double value);
  Catalog& fillnull_(const pluss::mic::FillValue& value) { return value.dispatch([&](const auto& v) -> Catalog& { return fillnull_(v); }); }
  Catalog& fillnull_(std::string_view value);
  Catalog& fillnull_(const char* value) { return fillnull_(std::string_view{value != nullptr ? value : ""}); }
  Catalog& fillnull_(const pluss::Timeline& value);
  Catalog& fillnull_(const pluss::Duration& value);
  Catalog isnull() const;
  // With a policy, the state predicates answer over the outer entry domain
  // (labels when every key has labels, positions otherwise); each result key
  // is a dense Bool Stream over that domain. isnull: an existing null cell;
  // isabsent: the key has no entry there; notnull: an existing cell with a
  // value. The three are disjoint and cover every position.
  Catalog isnull(const TabelizePolicy& policy) const;
  Catalog isabsent(const TabelizePolicy& policy = {}) const;
  Catalog notnull(const TabelizePolicy& policy) const;
  // Extend numeric keys to that domain and replace only absent cells.
  // Existing nulls remain null; nonnumeric keys are unchanged.
  Catalog fillabsent(const pluss::mic::FillValue& value, const TabelizePolicy& policy = {}) const;
  // One row per stream counting NULL / NaN / +inf / -inf / finite cells (see DataFrame::count_kinds); streams may differ in length.
  Catalog count_kinds() const;
  Catalog notnull() const;
  Catalog invalid() const;
  // NaN and infinity are values, not missing cells (see table/NonFinite.h): isnull / dropnull / fillnull never touch them and
  // these never touch a null.
  Catalog isnan() const;
  Catalog notnan() const;
  Catalog isinf() const;
  Catalog isposinf() const;
  Catalog isneginf() const;
  Catalog notinf() const;
  Catalog dropnan() const;
  Catalog dropinf() const;
  Catalog dropposinf() const;
  Catalog dropneginf() const;
  Catalog dropinvalid() const;
  Catalog fillinvalid(const pluss::mic::FillValue& value) const;
  Catalog fillnan(const pluss::mic::FillValue& value) const;
  Catalog fillinf(const pluss::mic::FillValue& value) const;
  Catalog fillposinf(const pluss::mic::FillValue& value) const;
  Catalog fillneginf(const pluss::mic::FillValue& value) const;
  CatalogCastAccessor cast() const;
  CatalogCastAccessor cast(const pluss::table::ShelfCastOptions& options) const;
  Catalog cast(pluss::table::ShelfCastTarget target,
               const pluss::table::ShelfCastOptions& options = {}) const;
  CatalogNoteAccessor nt() const;
  CatalogTimelineAccessor tl() const;
  CatalogTimeSeriesAccessor ts() const;
  CatalogPlotAccessor plot() const;
  CatalogPlotAccessor plot(const KeySelection& keys) const;
  CatalogPlotAccessor plot(const pluss::table::DataFramePlotOptions& options) const;
  CatalogPlotAccessor plot(const KeySelection& keys, const pluss::table::DataFramePlotOptions& options) const;
  CatalogPlot3DAccessor plot3d() const;
  CatalogPlot3DAccessor plot3d(const pluss::table::DataFramePlotOptions& options) const;
  Catalog astype(pluss::codem::ScalarType dtype) const;
  Catalog distinct(DistinctOptions options = {}) const;
  Catalog freq(FreqOptions options = {}) const;
  Catalog ndistinct(DistinctOptions options = {}) const;
  // Several cross-key reductions in one pass over the data (columns loaded
  // once, one sweep). ops: "sum", "mean", "min", "max", "var", "std", "count"
  // ("count" = contributing streams per index). The result has one stream per op,
  // named after it, in the order given. Always across keys (options.axis is ignored); the policy knobs
  // in `options` apply to every op, exactly as for the single reductions.
  Catalog reduce(std::initializer_list<std::string_view> ops, const CatalogReduceOptions& options = {}) const;
  Catalog reduce(const std::vector<std::string>& ops, const CatalogReduceOptions& options = {}) const;
  // A new stream `lhs op rhs` (see ragged_binary) added under out_key (default
  // "<lhs><op><rhs>"); ragged operands follow the policy, nothing is dropped by default.
  Catalog combine(std::string_view lhs, std::string_view rhs, std::string_view op, std::string_view out_key = {},
                  const RaggedPolicy& policy = RaggedPolicy::defaults(OpClass::Elementwise)) const;
  Stream sum() const;
  Stream sum(Axis axis) const;
  Stream sum(const CatalogReduceOptions& options) const;
  Stream mean() const;
  Stream mean(Axis axis) const;
  Stream mean(const CatalogReduceOptions& options) const;
  Stream min() const;
  Stream min(Axis axis) const;
  Stream min(const CatalogReduceOptions& options) const;
  Stream max() const;
  Stream max(Axis axis) const;
  Stream max(const CatalogReduceOptions& options) const;
  Stream var() const;
  Stream var(Axis axis) const;
  Stream var(const CatalogReduceOptions& options) const;
  Stream std() const;
  Stream std(Axis axis) const;
  Stream std(const CatalogReduceOptions& options) const;
  // More reductions with DataFrame's signatures. Axis::Entry (the default)
  // reduces down each key and returns one entry per key, labelled by key;
  // Axis::Key reduces across keys at each entry position (positions from the
  // head, an absent entry contributes nothing) and returns one entry per
  // position. skipnull = false makes a result null wherever an existing null
  // took part; an absent entry is never treated as a null.
  Stream count(Axis axis = Axis::Entry) const;
  Stream median(Axis axis = Axis::Entry, bool skipnull = true) const;
  Stream prod(Axis axis = Axis::Entry, bool skipnull = true) const;
  Stream any(bool skipnull = true) const;
  Stream any(Axis axis, bool skipnull = true) const;
  Stream all(bool skipnull = true) const;
  Stream all(Axis axis, bool skipnull = true) const;
  Stream csmin(Axis axis = Axis::Entry, bool skipnull = true) const;
  Stream csmax(Axis axis = Axis::Entry, bool skipnull = true) const;
  Stream skew(Axis axis = Axis::Entry, std::int64_t min_count = 3) const;
  Stream kurtosis(Axis axis = Axis::Entry, std::int64_t min_count = 4) const;
  Stream se(Axis axis = Axis::Entry,
            pluss::table::ErrorTarget target = pluss::table::ErrorTarget::Mean,
            const pluss::table::StatisticOptions& options = {}) const;
  // Per-key shapes (2D in, 2D out): one key per input key.
  //   percentiles  one entry per point
  //   mode         each key keeps its own number of modes (ragged)
  //   describe     one entry per statistic, numeric keys
  //   corr, covar  one entry per numeric key: a square table of pairwise-complete
  //                statistics (entries matched by label when every key is
  //                labelled, by position otherwise)
  Catalog percentiles(pluss::msharp::RangeView::Double points = {0.25, 0.5, 0.75},
                      std::int64_t min_count = 1) const;
  Catalog mode(bool drop_nulls = true) const;
  Catalog describe() const;
  Catalog corr(pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson) const;
  Catalog covar(const pluss::table::StatisticOptions& options = {}) const;
  // One entry per key present in both catalogs (by name, in this catalog's
  // order): the correlation of the two streams.
  Stream corr_with(const Catalog& other,
                   pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson,
                   std::int64_t min_count = 1) const;
  // merge keeps every record the policy keeps; how = inner | left | right | outer.
  Catalog merge(const Catalog& other, std::string_view on, std::string_view how = "inner") const;
  // Relational join of two catalogs: match on the key streams alone, then rebuild
  // every stream through the matched pairs, so ragged catalogs stay ragged.
  Catalog join(const Catalog& other, const CatalogJoinSpec& spec, const CatalogJoinOptions& options = {}) const;
  CatalogJoinResult join_detailed(const Catalog& other, const CatalogJoinSpec& spec,
                                  const CatalogJoinOptions& options = {}) const;
  // Just the matching half of a join: which records of this catalog pair with
  // which records of `other` on the given keys (record r of a side is stream
  // position r + layout.shift_of(stream)). Pull and traversal compose these.
  CatalogMatch match_keys(const Catalog& other, const std::vector<std::string>& left_keys,
                          const std::vector<std::string>& right_keys, relational::JoinHow how,
                          std::optional<relational::RelationshipCardinality> validate = std::nullopt,
                          const RaggedPolicy& ragged = RaggedPolicy::defaults(OpClass::Relational)) const;
  // Joins reuse the hashed right-hand side of a recent join on the same data and
  // keys (non-text keys, large sides). (hits, misses) since start; clear_cache drops it.
  static std::pair<std::int64_t, std::int64_t> cache_stats();
  static void clear_cache();
  CatalogKeyAudit audit_keys(const Catalog& other, const std::vector<std::string>& left_keys,
                             const std::vector<std::string>& right_keys,
                             const RaggedPolicy& ragged = RaggedPolicy::defaults(OpClass::Relational)) const;
  Catalog map(const std::function<Stream(const Stream&)>& fn) const;
  Catalog& map_(const std::function<Stream(const Stream&)>& fn);
  Catalog transform(const std::function<Stream(const Stream&)>& fn) const;
  Catalog clean(std::string_view field) const;
  Catalog keywords(std::string_view field, int top_n = 10) const;
  Catalog similarity(std::string_view field1,
                     std::string_view field2,
                     std::string_view method = "cosine") const;
  Catalog grep(std::string_view field, std::string_view pattern) const;
  Catalog featurize(std::string_view field) const;
  Catalog stats(std::string_view field, std::string_view stat_type) const;
  Catalog tfidf(std::string_view field) const;

  Catalog set(std::string_view key, const Stream& value) const;
  Catalog& set_(std::string_view key, const Stream& value);
  Catalog set(std::initializer_list<std::pair<std::string_view, Stream>> items) const;
  Catalog& set_(std::initializer_list<std::pair<std::string_view, Stream>> items);
  Catalog set(std::initializer_list<NamedStream> items) const;
  Catalog& set_(std::initializer_list<NamedStream> items);
  Catalog drop(std::initializer_list<std::string_view> keys) const;

  pluss::table::DataFrame tabelize(const TabelizePolicy& policy = {}) const;
  // The same, decided by a RaggedPolicy (Rectangular defaults): enforces
  // domain = Exact and loss = Error before padding.
  pluss::table::DataFrame tabelize(const RaggedPolicy& policy) const;
  pluss::scribble::Registry scribbelize() const;

  void display() const;
  void info() const;
  std::string info_string() const;
  // One entry per key, labelled by the key: the payload type ("Series") or the
  // payload type and element type ("Series<float64>").
  Stream ptypes() const;
  Stream dtypes() const;
  // Display title, kept by copies; empty when unset.
  std::string title() const;
  Catalog title(std::string title) const;
  Catalog& title_(std::string title);
  // Kindle bridge: a Catalog is already kindle (identity).
  Catalog kindelize() const;
  void save_csv(std::string_view filename) const;
  void save_csv(std::string_view filename, const pluss::loader::Config& config) const;
  void save_txt(std::string_view filename) const;
  void save_txt(std::string_view filename, const pluss::loader::Config& config) const;
  void save_excel(std::string_view filename) const;
  void save_excel(std::string_view filename, const pluss::loader::Config& config) const;
  void save_json(std::string_view filename) const;
  void save_json(std::string_view filename, const pluss::loader::Config& config) const;
  // Ragged-native persistence: one file per stream (with its label as a second
  // column) plus a streams.csv manifest. store_kind: "parquet" (default), "csv", "json".
  // Lengths, nulls, kinds and labels round-trip exactly; nothing is padded.
  void save_streams(std::string_view directory, std::string_view store_kind = "parquet") const;
  static Catalog load_streams(std::string_view directory);
  void save_parquet(std::string_view filename) const;
  void save_parquet(std::string_view filename, const pluss::loader::Config& config) const;
  void save_as(std::string_view target_type,
               std::string_view filename,
               const pluss::loader::Config& config = {}) const;
  std::string to_string() const;
  std::string to_json() const;
  void show(std::ostream& os) const;
  // Opens the catalog in the viewer as one card per key; prints to the terminal when no window is available.
  void show() const;
  const_iterator begin() const;
  const_iterator end() const;

private:
  explicit Catalog(pluss::msharp::intrusive_ptr<detail::CatalogImpl> impl);
  // Retired from the public surface -- Catalog::keys(std::string_view) is
  // the public single-key lookup now; this stays as its implementation.
  Stream at(std::string_view key) const;
  std::int64_t nstreams() const;
  std::vector<Stream> streams() const;
  Catalog set_stream(std::string_view key, const Stream& value) const;
  Catalog& set_stream_(std::string_view key, const Stream& value);
  const detail::CatalogImpl& impl_ref_() const;
  detail::CatalogImpl& mut_impl_();

  pluss::msharp::intrusive_ptr<detail::CatalogImpl> impl_{nullptr};
};

struct CatalogMatch {
  relational::MatchResult pairs{};
  RaggedLayout left{};
  RaggedLayout right{};
};

struct CatalogJoinResult {
  Catalog catalog{};
  CatalogJoinReport report{};
};

// Entry labels of a Catalog: the row labels shared by its keys (the outer
// union when every key is labelled, positions otherwise). Mirrors
// DataFrameLabelAccessor: queries return a Stream, label edits a Catalog.
// Entry labels have no named levels; keys() manages the keys. Edits that keep
// rows in place (set, reset) relabel each key's entries where they are; edits
// that move or select rows (sort, align) follow the rows, and a key keeps only
// the entries it has.
class CatalogLabelAccessor {
public:
  explicit CatalogLabelAccessor(const Catalog& catalog);

  Stream values() const;
  bool has() const;
  bool monotonic(bool ascending = true, bool strict = false, bool nulls_last = true) const;

  Catalog set(const Stream& labels) const;
  Catalog set(const pluss::Note& labels) const;
  Catalog set(std::string_view key, bool drop_key = true) const;
  Catalog set(pluss::msharp::RangeView::Of<std::string_view> keys, bool drop_keys = true,
              std::string_view separator = "\x1F") const;
  Catalog reset(std::string entry_key = {}) const;
  Catalog sort(bool ascending = true, bool nulls_last = true) const;
  Catalog align(const Stream& new_labels) const;
  Catalog align(const Stream& new_labels, std::optional<double> fill) const;

  Stream codes() const;
  Stream unite(const Stream& other) const;
  Stream intersect(const Stream& other) const;
  Stream diff(const Stream& other) const;
  Stream symdiff(const Stream& other) const;
  Stream find(const Stream& targets) const;
  Stream pos(double value) const;
  Stream pos(std::string_view value) const;
  Stream pos(const char* value) const { return pos(std::string_view{value != nullptr ? value : ""}); }
  Stream slice(std::string_view start, std::string_view stop) const;
  Stream slice(std::int64_t start, std::int64_t stop) const;
  Stream take(pluss::msharp::RangeView::Int indices) const;
  Stream duplicated(bool keep_first = true, bool keep_last = false) const;
  Stream repeated() const;
  Stream distinct(bool dropnull = true) const;
  Stream freq(std::int64_t top_n = 0, bool dropnull = true) const;
  Stream has(double value) const;
  Stream has(std::string_view value) const;
  Stream has(const char* value) const { return has(std::string_view{value != nullptr ? value : ""}); }
  Stream has(const Stream& values) const;
  Stream fillnull(const pluss::mic::FillValue& value) const;
  Stream isnull() const;
  Stream notnull() const;

private:
  Catalog base_{};
};

class CatalogKeyAccessor {
public:
  CatalogKeyAccessor(Catalog base, std::vector<std::string> keys);

  CatalogCastAccessor cast() const;
  CatalogCastAccessor cast(const pluss::table::ShelfCastOptions& options) const;
  CatalogNoteAccessor nt() const;
  CatalogTimelineAccessor tl() const;
  CatalogTimeSeriesAccessor ts() const;

  Catalog fillnull(double value) const;
  Catalog fillnull(const pluss::mic::FillValue& value) const { return value.dispatch([&](const auto& v) { return fillnull(v); }); }
  Catalog fillnull(std::string_view value) const;
  Catalog fillnull(const char* value) const {
    return fillnull(std::string_view{value != nullptr ? value : ""});
  }
  Catalog fillnull(const pluss::Timeline& value) const;
  Catalog fillnull(const pluss::Duration& value) const;
  Catalog dropnull() const;
  Catalog ffill() const;
  Catalog bfill() const;
  Catalog isnull() const;
  Catalog notnull() const;
  Catalog invalid() const;
  Catalog distinct(DistinctOptions options = {}) const;
  Catalog freq(FreqOptions options = {}) const;
  Catalog ndistinct(DistinctOptions options = {}) const;
  Catalog astype(pluss::codem::ScalarType dtype) const;
  Catalog map(const std::function<Stream(const Stream&)>& fn) const;

private:
  template <class Fn>
  Catalog map_selected_(Fn&& fn) const;

  Catalog base_{};
  std::vector<std::string> keys_{};

  friend class CatalogCastAccessor;
  friend class CatalogKeyAxisAccessor;
  friend class CatalogNoteAccessor;
  friend class CatalogTimelineAccessor;
  friend class CatalogTimeSeriesAccessor;
};

class CatalogKeyAxisAccessor {
public:
  explicit CatalogKeyAxisAccessor(Catalog base);

  Catalog like(std::string_view needle, bool case_sensitive = true) const;
  Catalog match(std::string_view pattern) const;
  Catalog series() const;
  Catalog note() const;
  Catalog timeline() const;
  Catalog duration() const;
  Catalog prefix(std::string_view prefix) const;
  Catalog suffix(std::string_view suffix) const;

private:
  Catalog base_{};
};

class CatalogCastAccessor {
public:
  CatalogCastAccessor(Catalog base,
                      std::vector<std::string> keys,
                      pluss::table::ShelfCastOptions options = {});

  Catalog series() const;
  Catalog note() const;
  Catalog timeline() const;
  Catalog duration() const;

private:
  CatalogKeyAccessor keysel_;
  pluss::table::ShelfCastOptions options_{};
};

class CatalogNoteAccessor {
public:
  CatalogNoteAccessor(Catalog base, std::vector<std::string> keys);

  Catalog strip() const;
  Catalog strip(std::string_view chars) const;
  Catalog lstrip() const;
  Catalog lstrip(std::string_view chars) const;
  Catalog rstrip() const;
  Catalog rstrip(std::string_view chars) const;
  Catalog lower() const;
  Catalog upper() const;
  Catalog casefold() const;
  Catalog titlecase() const;
  Catalog length() const;
  Catalog starts(std::string_view prefix) const;
  Catalog ends(std::string_view suffix) const;
  Catalog has(std::string_view needle,
              const pluss::table::TextOptions& options = {}) const;
  Catalog count(std::string_view pattern) const;
  Catalog count(std::string_view pattern,
                const pluss::table::TextOptions& options) const;
  Catalog matches(std::string_view pattern, bool full = false) const;
  Catalog fullmatch(std::string_view pattern) const;
  std::unordered_map<std::string, pluss::table::DataFrame> findall(std::string_view pattern) const;
  std::unordered_map<std::string, pluss::table::DataFrame> findall(
      std::string_view pattern,
      const pluss::table::TextOptions& options) const;
  std::unordered_map<std::string, pluss::table::DataFrame> split(
      std::string_view delimiter,
      std::int64_t limit = -1,
      std::string prefix = "part") const;
  std::unordered_map<std::string, pluss::table::DataFrame> split(
      std::string_view pattern,
      const pluss::table::TextOptions& options) const;
  std::unordered_map<std::string, pluss::table::DataFrame> partition(
      std::string_view separator,
      std::string prefix = "part") const;
  Catalog pad(std::int64_t width,
              pluss::table::TextAlign align = pluss::table::TextAlign::Left,
              char fill = ' ') const;
  Catalog chars(std::int64_t start,
                std::optional<std::int64_t> stop = std::nullopt,
                std::int64_t step = 1) const;
  Catalog normalize(pluss::table::UnicodeForm form = pluss::table::UnicodeForm::NFC) const;
  Catalog encode(std::string_view encoding = "base64") const;
  std::unordered_map<std::string, pluss::table::DataFrame> indicate(
      std::string_view delimiter = "|",
      std::string prefix = "") const;
  Catalog replace(std::string_view from, std::string_view to) const;
  Catalog replace(std::string_view from,
                  std::string_view to,
                  const pluss::table::TextOptions& options) const;

private:
  CatalogKeyAccessor keysel_;
};

class CatalogTimelineAccessor {
public:
  CatalogTimelineAccessor(Catalog base, std::vector<std::string> keys);

  Catalog isnat() const;
  Catalog valid() const;
  Catalog year() const;
  Catalog month() const;
  Catalog day() const;
  Catalog hour() const;
  Catalog minute() const;
  Catalog second() const;
  Catalog weekday() const;
  Catalog yearday() const;
  Catalog quarter() const;
  Catalog week() const;
  Catalog weekend() const;
  Catalog month_start() const;
  Catalog month_end() const;
  Catalog leap() const;
  Catalog weekday_name() const;
  Catalog month_name() const;
  Catalog fmt(std::string_view pattern) const;
  Catalog iso() const;
  Catalog epoch(pluss::table::TimeUnit unit = pluss::table::TimeUnit::Nanos) const;
  Catalog floor(std::string_view unit) const;
  Catalog ceil(std::string_view unit) const;
  Catalog round(std::string_view unit) const;
  Catalog date() const;
  Catalog time() const;
  Catalog shift(std::int64_t periods, std::string_view freq) const;
  Catalog period(std::string_view freq) const;
  Catalog tz(std::string_view name) const;
  Catalog localize(const pluss::table::TimelineLocalizeOptions& options = {}) const;
  Catalog utc() const;

private:
  CatalogKeyAccessor keysel_;
};

class CatalogTimeSeriesAccessor {
public:
  CatalogTimeSeriesAccessor(Catalog base, std::vector<std::string> keys);

  Catalog returns(std::int64_t periods = 1) const;
  Catalog log_returns(std::int64_t periods = 1) const;
  Catalog diff(std::int64_t periods = 1) const;
  Catalog lag(std::int64_t periods = 1) const;
  Catalog lead(std::int64_t periods = 1) const;
  Catalog rolling(std::int64_t window,
                  pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
                  const pluss::table::WindowOptions& options = {}) const;

private:
  CatalogKeyAccessor keysel_;
};

class CatalogPlotAccessor {
public:
  explicit CatalogPlotAccessor(Catalog base, KeySelection keys = {}, pluss::table::DataFramePlotOptions options = {});

  // x first, then y: line(x_key, y_key) or line(x_key, {y1, y2}); a single key is y against the record labels.
  // With no keys, options.keys (all_keys, include_keys or exclude_keys) picks the y keys; with
  // neither, every numeric key is drawn.
  pluss::pl::Studio line() const { return line_y(pluss::msharp::RangeView::Of<std::string_view>{}, std::nullopt, CatalogLinePlotOptions{}); }
  pluss::pl::Studio line(const CatalogLinePlotOptions& options) const { return line_y(pluss::msharp::RangeView::Of<std::string_view>{}, std::nullopt, options); }
  pluss::pl::Studio line(std::string_view x_key, const CatalogLinePlotOptions& options) const { return line_y(pluss::msharp::RangeView::Of<std::string_view>{}, x_key, options); }
  pluss::pl::Studio line(pluss::msharp::RangeView::Of<std::string_view> y_keys, const CatalogLinePlotOptions& options) const { return line_y(y_keys, std::nullopt, options); }
  pluss::pl::Studio line(std::initializer_list<std::string_view> y_keys, const CatalogLinePlotOptions& options) const { return line_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), std::nullopt, options); }
  pluss::pl::Studio line(std::string_view y_key) const { return line_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), std::nullopt, CatalogLinePlotOptions{}); }
  pluss::pl::Studio line(pluss::msharp::RangeView::Of<std::string_view> y_keys) const { return line_y(y_keys, std::nullopt, CatalogLinePlotOptions{}); }
  pluss::pl::Studio line(std::initializer_list<std::string_view> y_keys) const { return line_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), std::nullopt, CatalogLinePlotOptions{}); }
  pluss::pl::Studio line(std::string_view x_key, std::string_view y_key) const { return line_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), x_key, CatalogLinePlotOptions{}); }
  pluss::pl::Studio line(std::string_view x_key, pluss::msharp::RangeView::Of<std::string_view> y_keys) const { return line_y(y_keys, x_key, CatalogLinePlotOptions{}); }
  pluss::pl::Studio line(std::string_view x_key, std::initializer_list<std::string_view> y_keys) const { return line_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), x_key, CatalogLinePlotOptions{}); }
  pluss::pl::Studio line(std::string_view x_key, std::string_view y_key, const CatalogLinePlotOptions& options) const { return line_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), x_key, options); }
  pluss::pl::Studio line(std::string_view x_key, pluss::msharp::RangeView::Of<std::string_view> y_keys, const CatalogLinePlotOptions& options) const { return line_y(y_keys, x_key, options); }
  pluss::pl::Studio line(std::string_view x_key, std::initializer_list<std::string_view> y_keys, const CatalogLinePlotOptions& options) const { return line_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), x_key, options); }

  // x first, then y: step(x_key, y_key) or step(x_key, {y1, y2}); a single key is y against the record labels.
  // With no keys, options.keys (all_keys, include_keys or exclude_keys) picks the y keys; with
  // neither, every numeric key is drawn.
  pluss::pl::Studio step() const { return step_y(pluss::msharp::RangeView::Of<std::string_view>{}, std::nullopt, CatalogStepPlotOptions{}); }
  pluss::pl::Studio step(const CatalogStepPlotOptions& options) const { return step_y(pluss::msharp::RangeView::Of<std::string_view>{}, std::nullopt, options); }
  pluss::pl::Studio step(std::string_view x_key, const CatalogStepPlotOptions& options) const { return step_y(pluss::msharp::RangeView::Of<std::string_view>{}, x_key, options); }
  pluss::pl::Studio step(pluss::msharp::RangeView::Of<std::string_view> y_keys, const CatalogStepPlotOptions& options) const { return step_y(y_keys, std::nullopt, options); }
  pluss::pl::Studio step(std::initializer_list<std::string_view> y_keys, const CatalogStepPlotOptions& options) const { return step_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), std::nullopt, options); }
  pluss::pl::Studio step(std::string_view y_key) const { return step_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), std::nullopt, CatalogStepPlotOptions{}); }
  pluss::pl::Studio step(pluss::msharp::RangeView::Of<std::string_view> y_keys) const { return step_y(y_keys, std::nullopt, CatalogStepPlotOptions{}); }
  pluss::pl::Studio step(std::initializer_list<std::string_view> y_keys) const { return step_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), std::nullopt, CatalogStepPlotOptions{}); }
  pluss::pl::Studio step(std::string_view x_key, std::string_view y_key) const { return step_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), x_key, CatalogStepPlotOptions{}); }
  pluss::pl::Studio step(std::string_view x_key, pluss::msharp::RangeView::Of<std::string_view> y_keys) const { return step_y(y_keys, x_key, CatalogStepPlotOptions{}); }
  pluss::pl::Studio step(std::string_view x_key, std::initializer_list<std::string_view> y_keys) const { return step_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), x_key, CatalogStepPlotOptions{}); }
  pluss::pl::Studio step(std::string_view x_key, std::string_view y_key, const CatalogStepPlotOptions& options) const { return step_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), x_key, options); }
  pluss::pl::Studio step(std::string_view x_key, pluss::msharp::RangeView::Of<std::string_view> y_keys, const CatalogStepPlotOptions& options) const { return step_y(y_keys, x_key, options); }
  pluss::pl::Studio step(std::string_view x_key, std::initializer_list<std::string_view> y_keys, const CatalogStepPlotOptions& options) const { return step_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), x_key, options); }

  // x first, then y: area(x_key, y_key) or area(x_key, {y1, y2}); a single key is y against the record labels.
  // With no keys, options.keys (all_keys, include_keys or exclude_keys) picks the y keys; with
  // neither, every numeric key is drawn.
  pluss::pl::Studio area() const { return area_y(pluss::msharp::RangeView::Of<std::string_view>{}, std::nullopt, CatalogAreaPlotOptions{}); }
  pluss::pl::Studio area(const CatalogAreaPlotOptions& options) const { return area_y(pluss::msharp::RangeView::Of<std::string_view>{}, std::nullopt, options); }
  pluss::pl::Studio area(std::string_view x_key, const CatalogAreaPlotOptions& options) const { return area_y(pluss::msharp::RangeView::Of<std::string_view>{}, x_key, options); }
  pluss::pl::Studio area(pluss::msharp::RangeView::Of<std::string_view> y_keys, const CatalogAreaPlotOptions& options) const { return area_y(y_keys, std::nullopt, options); }
  pluss::pl::Studio area(std::initializer_list<std::string_view> y_keys, const CatalogAreaPlotOptions& options) const { return area_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), std::nullopt, options); }
  pluss::pl::Studio area(std::string_view y_key) const { return area_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), std::nullopt, CatalogAreaPlotOptions{}); }
  pluss::pl::Studio area(pluss::msharp::RangeView::Of<std::string_view> y_keys) const { return area_y(y_keys, std::nullopt, CatalogAreaPlotOptions{}); }
  pluss::pl::Studio area(std::initializer_list<std::string_view> y_keys) const { return area_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), std::nullopt, CatalogAreaPlotOptions{}); }
  pluss::pl::Studio area(std::string_view x_key, std::string_view y_key) const { return area_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), x_key, CatalogAreaPlotOptions{}); }
  pluss::pl::Studio area(std::string_view x_key, pluss::msharp::RangeView::Of<std::string_view> y_keys) const { return area_y(y_keys, x_key, CatalogAreaPlotOptions{}); }
  pluss::pl::Studio area(std::string_view x_key, std::initializer_list<std::string_view> y_keys) const { return area_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), x_key, CatalogAreaPlotOptions{}); }
  pluss::pl::Studio area(std::string_view x_key, std::string_view y_key, const CatalogAreaPlotOptions& options) const { return area_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), x_key, options); }
  pluss::pl::Studio area(std::string_view x_key, pluss::msharp::RangeView::Of<std::string_view> y_keys, const CatalogAreaPlotOptions& options) const { return area_y(y_keys, x_key, options); }
  pluss::pl::Studio area(std::string_view x_key, std::initializer_list<std::string_view> y_keys, const CatalogAreaPlotOptions& options) const { return area_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), x_key, options); }

  pluss::pl::Studio scatter(std::string_view x_key,
                            std::string_view y_key,
                            std::optional<std::string_view> hue_key = std::nullopt) const;
  pluss::pl::Studio scatter(std::string_view x_key,
                            std::string_view y_key,
                            std::optional<std::string_view> hue_key,
                            const pluss::table::ScatterPlotOptions& options) const;
  pluss::pl::Studio scatter(std::string_view x_key,
                            std::string_view y_key,
                            std::optional<std::string_view> hue_key,
                            const CatalogScatterPlotOptions& options) const;

  // x first, then y: bar(x_key, y_key) or bar(x_key, {y1, y2}); a single key is y against the record labels.
  // With no keys, options.keys (all_keys, include_keys or exclude_keys) picks the y keys; with
  // neither, every numeric key is drawn.
  pluss::pl::Studio bar() const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>{}, std::nullopt, CatalogBarPlotOptions{}); }
  pluss::pl::Studio bar(const CatalogBarPlotOptions& options) const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>{}, std::nullopt, options); }
  pluss::pl::Studio bar(std::string_view x_key, const CatalogBarPlotOptions& options) const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>{}, x_key, options); }
  pluss::pl::Studio bar(pluss::msharp::RangeView::Of<std::string_view> y_keys, const CatalogBarPlotOptions& options) const { return bar_y(y_keys, std::nullopt, options); }
  pluss::pl::Studio bar(std::initializer_list<std::string_view> y_keys, const CatalogBarPlotOptions& options) const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), std::nullopt, options); }
  pluss::pl::Studio bar(std::string_view y_key) const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), std::nullopt, CatalogBarPlotOptions{}); }
  pluss::pl::Studio bar(pluss::msharp::RangeView::Of<std::string_view> y_keys) const { return bar_y(y_keys, std::nullopt, CatalogBarPlotOptions{}); }
  pluss::pl::Studio bar(std::initializer_list<std::string_view> y_keys) const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), std::nullopt, CatalogBarPlotOptions{}); }
  pluss::pl::Studio bar(std::string_view x_key, std::string_view y_key) const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), x_key, CatalogBarPlotOptions{}); }
  pluss::pl::Studio bar(std::string_view x_key, pluss::msharp::RangeView::Of<std::string_view> y_keys) const { return bar_y(y_keys, x_key, CatalogBarPlotOptions{}); }
  pluss::pl::Studio bar(std::string_view x_key, std::initializer_list<std::string_view> y_keys) const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), x_key, CatalogBarPlotOptions{}); }
  pluss::pl::Studio bar(std::string_view x_key, std::string_view y_key, const CatalogBarPlotOptions& options) const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>({y_key}), x_key, options); }
  pluss::pl::Studio bar(std::string_view x_key, pluss::msharp::RangeView::Of<std::string_view> y_keys, const CatalogBarPlotOptions& options) const { return bar_y(y_keys, x_key, options); }
  pluss::pl::Studio bar(std::string_view x_key, std::initializer_list<std::string_view> y_keys, const CatalogBarPlotOptions& options) const { return bar_y(pluss::msharp::RangeView::Of<std::string_view>(y_keys), x_key, options); }

  pluss::pl::Studio hist(std::string_view key, std::int64_t bins = 20) const;
  pluss::pl::Studio hist(pluss::msharp::RangeView::Of<std::string_view> keys = {},
                         std::int64_t bins = 20) const;
  pluss::pl::Studio hist(std::initializer_list<std::string_view> keys,
                         std::int64_t bins = 20) const {
    return hist(pluss::msharp::RangeView::Of<std::string_view>(keys), bins);
  }
  pluss::pl::Studio hist(std::string_view key, const CatalogHistPlotOptions& options) const;
  pluss::pl::Studio hist(pluss::msharp::RangeView::Of<std::string_view> keys,
                         const CatalogHistPlotOptions& options) const;
  pluss::pl::Studio hist(std::initializer_list<std::string_view> keys,
                         const CatalogHistPlotOptions& options) const {
    return hist(pluss::msharp::RangeView::Of<std::string_view>(keys), options);
  }

  pluss::pl::Studio density(std::string_view key, std::int64_t points = 128) const;
  pluss::pl::Studio density(pluss::msharp::RangeView::Of<std::string_view> keys = {},
                            std::int64_t points = 128) const;
  pluss::pl::Studio density(std::initializer_list<std::string_view> keys,
                            std::int64_t points = 128) const {
    return density(pluss::msharp::RangeView::Of<std::string_view>(keys), points);
  }
  pluss::pl::Studio density(std::string_view key, const CatalogDensityPlotOptions& options) const;
  pluss::pl::Studio density(pluss::msharp::RangeView::Of<std::string_view> keys,
                            const CatalogDensityPlotOptions& options) const;
  pluss::pl::Studio density(std::initializer_list<std::string_view> keys,
                            const CatalogDensityPlotOptions& options) const {
    return density(pluss::msharp::RangeView::Of<std::string_view>(keys), options);
  }

  pluss::pl::Studio corr_heatmap(pluss::msharp::RangeView::Of<std::string_view> keys = {}) const;
  pluss::pl::Studio corr_heatmap(std::initializer_list<std::string_view> keys) const {
    return corr_heatmap(pluss::msharp::RangeView::Of<std::string_view>(keys));
  }
  pluss::pl::Studio corr_heatmap(pluss::msharp::RangeView::Of<std::string_view> keys,
                                 const CatalogCorrHeatmapPlotOptions& options) const;
  pluss::pl::Studio corr_heatmap(std::initializer_list<std::string_view> keys,
                                 const CatalogCorrHeatmapPlotOptions& options) const {
    return corr_heatmap(pluss::msharp::RangeView::Of<std::string_view>(keys), options);
  }

  pluss::pl::Studio scatter_matrix(pluss::msharp::RangeView::Of<std::string_view> keys = {}) const;
  pluss::pl::Studio scatter_matrix(std::initializer_list<std::string_view> keys) const {
    return scatter_matrix(pluss::msharp::RangeView::Of<std::string_view>(keys));
  }
  pluss::pl::Studio scatter_matrix(pluss::msharp::RangeView::Of<std::string_view> keys,
                                   pluss::table::ScatterMatrixTriangle triangle) const;
  pluss::pl::Studio scatter_matrix(std::initializer_list<std::string_view> keys,
                                   pluss::table::ScatterMatrixTriangle triangle) const {
    return scatter_matrix(pluss::msharp::RangeView::Of<std::string_view>(keys), triangle);
  }
  pluss::pl::Studio scatter_matrix(pluss::msharp::RangeView::Of<std::string_view> keys,
                                   const CatalogScatterMatrixPlotOptions& options) const;
  pluss::pl::Studio scatter_matrix(std::initializer_list<std::string_view> keys,
                                   const CatalogScatterMatrixPlotOptions& options) const {
    return scatter_matrix(pluss::msharp::RangeView::Of<std::string_view>(keys), options);
  }

  pluss::pl::Studio auto_plot() const;
  pluss::pl::Studio auto_plot(const CatalogAutoPlotOptions& options) const;

private:
  pluss::pl::Studio line_y(pluss::msharp::RangeView::Of<std::string_view> y_keys, std::optional<std::string_view> x_key,
          const CatalogLinePlotOptions& options) const;
  pluss::pl::Studio step_y(pluss::msharp::RangeView::Of<std::string_view> y_keys, std::optional<std::string_view> x_key,
          const CatalogStepPlotOptions& options) const;
  pluss::pl::Studio area_y(pluss::msharp::RangeView::Of<std::string_view> y_keys, std::optional<std::string_view> x_key,
          const CatalogAreaPlotOptions& options) const;
  pluss::pl::Studio bar_y(pluss::msharp::RangeView::Of<std::string_view> y_keys, std::optional<std::string_view> x_key,
         const CatalogBarPlotOptions& options) const;
  Catalog base_{};
  KeySelection keys_{};
  pluss::table::DataFramePlotOptions options_{};
};

// Chart-level 3D plots (scatter/line/hist/surface/wireframe) drawn from a
// single Catalog's own key columns -- the kindle-layer counterpart to
// DataFramePlot3DAccessor. Compare to Archive::plot(), which visualizes a
// *stack* of catalogs rather than one catalog's own columns.
class CatalogPlot3DAccessor {
public:
  explicit CatalogPlot3DAccessor(Catalog base, pluss::table::DataFramePlotOptions options = {});

  pluss::pl::Studio scatter(std::string_view x_key,
                            std::string_view y_key,
                            std::string_view z_key,
                            std::optional<std::string_view> size_key = std::nullopt,
                            std::optional<std::string_view> color_key = std::nullopt,
                            const pluss::table::Scatter3DPlotOptions& options = {}) const;
  pluss::pl::Studio scatter(std::string_view x_key,
                            std::string_view y_key,
                            std::string_view z_key,
                            std::optional<std::string_view> size_key,
                            std::optional<std::string_view> color_key,
                            const CatalogScatter3DPlotOptions& options) const;
  pluss::pl::Studio line(std::string_view x_key,
                         std::string_view y_key,
                         std::string_view z_key,
                         const pluss::table::Line3DPlotOptions& options = {}) const;
  pluss::pl::Studio line(std::string_view x_key,
                         std::string_view y_key,
                         std::string_view z_key,
                         const CatalogLine3DPlotOptions& options) const;
  pluss::pl::Studio hist(std::string_view x_key,
                         std::string_view y_key,
                         const pluss::table::Hist3DPlotOptions& options = {}) const;
  pluss::pl::Studio hist(std::string_view x_key,
                         std::string_view y_key,
                         const CatalogHist3DPlotOptions& options) const;
  pluss::pl::Studio surface(std::string_view x_key,
                            std::string_view y_key,
                            std::string_view z_key,
                            pluss::table::DataFrame::GroupOp op = pluss::table::DataFrame::GroupOp::Mean,
                            const pluss::table::Surface3DPlotOptions& options = {}) const;
  pluss::pl::Studio wireframe(std::string_view x_key,
                              std::string_view y_key,
                              std::string_view z_key,
                              pluss::table::DataFrame::GroupOp op = pluss::table::DataFrame::GroupOp::Mean,
                              const pluss::table::Wireframe3DPlotOptions& options = {}) const;

private:
  void apply_figure_options(pluss::pl::Studio& figure) const;

  Catalog base_{};
  pluss::table::DataFramePlotOptions options_{};
};

class CatalogGroupBuilder {
public:
  explicit CatalogGroupBuilder(Catalog base);

  std::unordered_map<std::string, Catalog> by(std::string_view key) const;

private:
  Catalog base_{};
};

template <class Fn>
Catalog CatalogKeyAccessor::map_selected_(Fn&& fn) const {
  Catalog out = base_;
  for (const auto& key : keys_) {
    out.set_(key, std::forward<Fn>(fn)(base_.keys(key)));
  }
  return out;
}

template <pluss::detail::StringViewNameRange NameRange>
Catalog Catalog::keys(const NameRange& field_names) const {
  return pluss::detail::with_name_span(field_names, [&](auto names) { return keys(names); });
}

std::ostream& operator<<(std::ostream& os, const Catalog& catalog);

} // namespace pluss::kindle
