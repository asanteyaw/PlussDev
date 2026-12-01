#pragma once

#include "common/FillValue.h"

#include <concepts>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "MSharp/IntrusivePtr.h"
#include "MSharp/RangeView.h"
#include "kindle/Ragged.h"
#include "table/Shelf.h"
#include "table/plot/DataFramePlot.h"

namespace pluss::pl {
class Studio;
}

namespace pluss::table {
class DataFrame;
struct DataFramePlotOptions;
struct LinePlotOptions;
struct ScatterPlotOptions;
struct BarPlotOptions;
struct HistPlotOptions;
struct DensityPlotOptions;
struct AutoPlotOptions;
}

namespace pluss::scribble {
class Slot;
}

namespace pluss::kindle {

class Stream;
class StreamValue;
class Catalog;
class StreamGroupBuilder;
class StreamGrouped;

namespace detail {
class StreamImpl;
bool has_mask(const Stream& stream);
const std::optional<pluss::Series>& validity_mask(const Stream& stream);
Stream with_mask(const Stream& stream, const pluss::Series& mask);
Stream& with_mask_(Stream& stream, const pluss::Series& mask);
Stream clear_mask(const Stream& stream);
Stream& clear_mask_(Stream& stream);
}

// The reduction applied to each group of records by Stream::reduce_groups.
enum class GroupReduce : std::uint8_t {
  Count = 0,      // non-null values
  Ndistinct = 1,  // distinct non-null values
  Sum = 2,
  Mean = 3,
  Median = 4,     // even counts average the two middle values
  Min = 5,
  Max = 6,
  Std = 7,
  Var = 8,
};

enum class StreamKind : std::uint8_t {
  Series = 0,
  Note = 1,
  Timeline = 2,
  Duration = 4,
};

struct DistinctOptions {
  bool dropnull{true};
};

struct FreqOptions {
  std::int64_t top{0};
  bool dropnull{true};
};

class StreamCastAccessor;
class StreamNoteAccessor;
class StreamTimelineAccessor;
class StreamTimeSeriesAccessor;
class StreamLabelAccessor;
class StreamPlotAccessor;

class Stream {
public:
  Stream();
  Stream(const pluss::Series& data,
         std::optional<pluss::Series> validity_mask = std::nullopt,
         std::optional<pluss::table::Shelf> cases = std::nullopt);
  Stream(const pluss::Note& data,
         std::optional<pluss::Series> validity_mask = std::nullopt,
         std::optional<pluss::table::Shelf> cases = std::nullopt);
  Stream(const pluss::Timeline& data,
         std::optional<pluss::Series> validity_mask = std::nullopt,
         std::optional<pluss::table::Shelf> cases = std::nullopt);
  Stream(const pluss::Duration& data,
         std::optional<pluss::Series> validity_mask = std::nullopt,
         std::optional<pluss::table::Shelf> cases = std::nullopt);
  Stream(const Stream& other);
  Stream(Stream&& other) noexcept;
  Stream& operator=(const Stream& other);
  Stream& operator=(Stream&& other) noexcept;
  ~Stream();

  static Stream from_shelf(const pluss::table::Shelf& shelf,
                            std::optional<pluss::table::Shelf> cases = std::nullopt);

  // Hash of the values themselves: kind, dtype, length, every present value, which entries are present and the labels. Equal for
  // two streams with equal contents however they were built; metadata is not part of the content. Costs one pass over the data.
  std::uint64_t fingerprint() const;

  // Cache token: identifies this stored data as of now, not what it contains. Changes whenever the contents can have changed (a
  // different handle, since edits clone, or an in-place edit of the shared storage), so a copy of the stream has the same stamp while a
  // stream rebuilt from equal values has its own. O(1). Only meaningful while a copy of the stream is kept alive, because it folds in the
  // handle's address. Used by caches that must notice edits without reading the data.
  std::uint64_t stamp() const;

  bool defined() const noexcept;
  bool unique() const noexcept;
  std::int64_t size() const;
  std::int64_t ncases() const;
  std::int64_t nrecords() const;
  bool empty() const;
  std::pair<std::int64_t, std::int64_t> shape() const;
  StreamKind kind() const;
  std::string ptype() const;
  std::string dtype() const;
  bool named() const;
  std::string name() const;
  Stream name(std::string value) const;
  Stream unname() const;
  StreamValue value() const;

  // Stream-native missing/predicate helpers (delegates to Shelf).
  Stream isnull() const;
  Stream notnull() const;
  Stream invalid() const;
  // NaN and infinity are values, not missing cells (see table/NonFinite.h): isnull / dropnull / fillnull never touch them and
  // these never touch a null.
  Stream isnan() const;
  Stream notnan() const;
  Stream isinf() const;
  Stream isposinf() const;
  Stream isneginf() const;
  Stream notinf() const;
  Stream isfinite() const;
  std::int64_t nnull() const;
  std::int64_t nnan() const;
  std::int64_t nposinf() const;
  std::int64_t nneginf() const;
  Stream dropnan() const;
  Stream dropinf() const;
  Stream dropposinf() const;
  Stream dropneginf() const;
  Stream dropinvalid() const;
  Stream fillinvalid(const pluss::mic::FillValue& value) const;
  Stream fillnan(const pluss::mic::FillValue& value) const;
  Stream fillinf(const pluss::mic::FillValue& value) const;
  Stream fillposinf(const pluss::mic::FillValue& value) const;
  Stream fillneginf(const pluss::mic::FillValue& value) const;

  // Stream-native transforms (delegates to Shelf where applicable).
  Stream fillnull(double value) const;
  Stream fillnull(const pluss::mic::FillValue& value) const { return value.dispatch([&](const auto& v) { return fillnull(v); }); }
  Stream fillnull(std::string_view value) const;
  Stream fillnull(const char* value) const {
    return fillnull(std::string_view{value != nullptr ? value : ""});
  }
  Stream fillnull(const pluss::Timeline& value) const;
  Stream fillnull(const pluss::Duration& value) const;
  Stream& fillnull_(double value);
  Stream& fillnull_(const pluss::mic::FillValue& value) { return value.dispatch([&](const auto& v) -> Stream& { return fillnull_(v); }); }
  Stream& fillnull_(std::string_view value);
  Stream& fillnull_(const pluss::Timeline& value);
  Stream& fillnull_(const pluss::Duration& value);
  Stream abs() const;
  Stream clip(double min_value, double max_value) const;
  Stream log() const;
  Stream exp() const;
  Stream add(double other) const;
  Stream add(const Stream& other) const;
  Stream radd(double other) const;
  Stream radd(const Stream& other) const;
  Stream sub(double other) const;
  Stream sub(const Stream& other) const;
  Stream rsub(double other) const;
  Stream rsub(const Stream& other) const;
  Stream mul(double other) const;
  Stream mul(const Stream& other) const;
  Stream rmul(double other) const;
  Stream rmul(const Stream& other) const;
  Stream div(double other) const;
  Stream div(const Stream& other) const;
  Stream rdiv(double other) const;
  Stream rdiv(const Stream& other) const;
  Stream truediv(double other) const;
  Stream truediv(const Stream& other) const;
  Stream rtruediv(double other) const;
  Stream rtruediv(const Stream& other) const;
  Stream floordiv(double other) const;
  Stream floordiv(const Stream& other) const;
  Stream rfloordiv(double other) const;
  Stream rfloordiv(const Stream& other) const;
  Stream mod(double other) const;
  Stream mod(const Stream& other) const;
  Stream rmod(double other) const;
  Stream rmod(const Stream& other) const;
  Stream pow(double other) const;
  Stream pow(const Stream& other) const;
  Stream rpow(double other) const;
  Stream rpow(const Stream& other) const;
  Stream round(std::int64_t decimals = 0) const;
  Stream compare(double other, pluss::table::ShelfBinaryCompareOp op) const;
  Stream compare(std::string_view other, pluss::table::ShelfBinaryCompareOp op) const;
  Stream compare(const Stream& other, pluss::table::ShelfBinaryCompareOp op) const;
  Stream eq(double other) const;
  Stream eq(std::string_view other) const;
  Stream eq(const Stream& other) const;
  Stream ne(double other) const;
  Stream ne(std::string_view other) const;
  Stream ne(const Stream& other) const;
  Stream lt(double other) const;
  Stream lt(std::string_view other) const;
  Stream lt(const Stream& other) const;
  Stream le(double other) const;
  Stream le(std::string_view other) const;
  Stream le(const Stream& other) const;
  Stream gt(double other) const;
  Stream gt(std::string_view other) const;
  Stream gt(const Stream& other) const;
  Stream ge(double other) const;
  Stream ge(std::string_view other) const;
  Stream ge(const Stream& other) const;
  Stream land(const Stream& other) const;
  Stream rand(const Stream& other) const;
  Stream lor(const Stream& other) const;
  Stream ror(const Stream& other) const;
  Stream lxor(const Stream& other) const;
  Stream rxor(const Stream& other) const;
  Stream between(double lo, double hi, bool inclusive = false) const;
  Stream between(double lo, double hi, bool include_left, bool include_right) const;
  Stream between(std::string_view lo, std::string_view hi, bool inclusive = true) const;
  Stream between(std::string_view lo, std::string_view hi, bool include_left, bool include_right) const;
  Stream between(const Stream& lo, const Stream& hi, bool inclusive = true) const;
  Stream between(const Stream& lo, const Stream& hi, bool include_left, bool include_right) const;
  Stream bucketize(pluss::msharp::RangeView::Double bins,
                   pluss::msharp::RangeView::Int labels = {},
                   bool right = true,
                   bool include_lowest = true) const;
  Stream window(std::int64_t width, pluss::table::ShelfWindowOp op,
                std::int64_t min_periods = 1) const;
  Stream weigh(pluss::msharp::RangeView::Double weights,
               pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
               std::int64_t min_count = 1) const;
  Stream bounded(const pluss::table::WindowBoundsFn& bounds,
                 pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
                 const pluss::table::WindowOptions& options = {}) const;
  Stream cumsum(bool skip_nulls = true) const;
  Stream cumprod(bool skip_nulls = true) const;
  Stream cummin(bool skip_nulls = true) const;
  Stream cummax(bool skip_nulls = true) const;
  Stream scan(pluss::table::ScanStatistic statistic, bool skip_nulls = true) const;

  bool has_label() const;
  const std::optional<pluss::table::Shelf>& label() const;
  Stream with_label(const pluss::table::Shelf& label) const;
  Stream& with_label_(const pluss::table::Shelf& label);
  Stream clear_label() const;
  Stream& clear_label_();

  // Free-form metadata attached to the stream (extensible control surface).
  bool has_meta(std::string_view key) const;
  std::optional<std::string> meta(std::string_view key) const;
  const std::unordered_map<std::string, std::string>& meta() const;
  Stream with_meta(std::string key, std::string value) const;
  Stream& with_meta_(std::string key, std::string value);
  Stream with_meta(std::initializer_list<std::pair<std::string_view, std::string_view>> items) const;
  Stream& with_meta_(std::initializer_list<std::pair<std::string_view, std::string_view>> items);
  Stream drop_meta(std::string_view key) const;
  Stream& drop_meta_(std::string_view key);

  pluss::table::Shelf to_shelf() const;
  pluss::table::Shelf to_shelf(std::int64_t start, std::int64_t stop) const;
  pluss::table::Shelf tabelize() const;
  Stream kindelize() const;
  pluss::scribble::Slot scribbelize() const;

  // 1D row-space operations.
  Stream head(std::int64_t n = 5) const;
  Stream tail(std::int64_t n = 5) const;
  Stream view(std::int64_t start, std::int64_t stop) const;
  Stream top(std::int64_t n) const;
  Stream bottom(std::int64_t n) const;
  Stream slice(std::int64_t start, std::int64_t stop) const;
  Stream take(std::span<const std::int64_t> indices) const;
  Stream sample(std::int64_t n) const;
  Stream sample(std::int64_t n, std::uint64_t random_state, bool replace = false) const;
  template <std::floating_point Float>
  Stream sample(Float frac) const { return sample_fraction_(static_cast<double>(frac), std::nullopt, false); }
  template <std::floating_point Float>
  Stream sample(Float frac, std::uint64_t random_state, bool replace = false) const {
    return sample_fraction_(static_cast<double>(frac), random_state, replace);
  }
  Stream shuffle(std::optional<std::uint64_t> random_state = std::nullopt) const;
  Stream append(const Stream& other) const;
  Stream shift(std::int64_t periods = 1) const;
  Stream arrange(bool ascending = true, bool nulls_last = true) const;
  Stream sort(bool ascending = true, bool nulls_last = true) const;
  Stream interp(std::int64_t limit = -1) const;
  // Value replacement, as Shelf::replace: cells equal to `from` become `to`
  // (null on either side replaces or produces a null cell). Labels are kept.
  Stream replace(double from, double to) const;
  Stream replace(double from, pluss::null_t to) const;
  Stream replace(pluss::null_t from, double to) const;
  Stream replace(const pluss::Series& from, const pluss::Series& to) const;
  Stream replace(const pluss::Series& from, pluss::null_t to) const;
  Stream replace(pluss::null_t from, const pluss::Series& to) const;
  Stream replace(const pluss::Note& from, const pluss::Note& to) const;
  Stream replace(const pluss::Note& from, pluss::null_t to) const;
  Stream replace(pluss::null_t from, const pluss::Note& to) const;
  Stream replace(const pluss::Timeline& from, const pluss::Timeline& to) const;
  Stream replace(const pluss::Timeline& from, pluss::null_t to) const;
  Stream replace(pluss::null_t from, const pluss::Timeline& to) const;
  Stream replace(const pluss::Duration& from, const pluss::Duration& to) const;
  Stream replace(const pluss::Duration& from, pluss::null_t to) const;
  Stream replace(pluss::null_t from, const pluss::Duration& to) const;
  // Rebuild the stream through one source record per output row. Record r of
  // `source` is stream position r + shift (shift lets a tail-aligned catalog
  // address its streams); the three ways a row can have no value are kept apart:
  //   source[p] == -1                  no partner: an explicit null
  //   position beyond the stream's end absent: trailing absence is trimmed when
  //                                    trim_trailing, interior absence is a null
  //   position before its start        absent (a null if it is not trailing)
  // A record that exists keeps its own nullness. Never throws on a missing record.
  Stream gather(const std::vector<std::int64_t>& source, std::int64_t shift = 0, bool trim_trailing = true) const;

  // Reduce groups of records. Group g covers source[offsets[g] .. offsets[g+1]);
  // each entry is a record index of this stream (its position is entry + shift),
  // and entries outside the stream, null values and NaN are skipped. The result
  // has one entry per group. A group with no usable value gives 0 for Count and
  // Ndistinct and a null for every other reduction; Var/Std are null when the
  // group has no more than `ddof` values (ddof = 1 when unbiased). Count and
  // Ndistinct work on any kind of stream, the others need a numeric Series.
  // Groups are processed in parallel; offsets must be non-decreasing, start at 0
  // and end at source.size().
  Stream reduce_groups(const std::vector<std::int64_t>& source,
                       std::int64_t shift,
                       const std::vector<std::int64_t>& offsets,
                       GroupReduce op,
                       bool unbiased = true) const;
  Stream filter(const pluss::Series& bool_mask) const;
  Stream filter(const pluss::table::Shelf& bool_mask) const;
  Stream dropnull() const;
  Stream ffill(std::int64_t limit = -1) const;
  Stream bfill(std::int64_t limit = -1) const;
  Stream distinct(DistinctOptions options = {}) const;
  Stream freq(FreqOptions options = {}) const;
  StreamValue ndistinct(DistinctOptions options = {}) const;
  Stream map(const std::function<Stream(const Stream&)>& fn) const;
  Stream map(const std::function<StreamValue(const StreamValue&)>& fn) const;
  Stream flow(const std::function<Stream(const Stream&)>& fn) const;
  Stream fold(const std::function<Stream(const Stream&)>& fn,
              pluss::table::ResultShape shape = pluss::table::ResultShape::Reduce) const;
  Stream transform(const std::function<Stream(const Stream&)>& fn,
                   pluss::table::ResultShape shape = pluss::table::ResultShape::Preserve) const;
  StreamGroupBuilder group(const pluss::table::ShelfGroupOptions& options = {}) const;
  Stream put(const pluss::table::Shelf& bool_mask, const Stream& value) const;
  Stream put(const pluss::table::Shelf& bool_mask, double value) const;
  Stream put(const pluss::table::Shelf& bool_mask, std::string_view value) const;
  Stream put(const pluss::table::Shelf& bool_mask, pluss::null_t value) const;
  Stream describe(bool render = false) const;
  Catalog extract(std::string_view pattern,
      pluss::msharp::RangeView::Of<std::string_view> names = {}) const;
  Catalog catify(std::string_view name = {}) const;
  std::string info_string() const;
  void info() const;
  void info(std::ostream& os) const;

  static Stream select(pluss::msharp::RangeView::Of<pluss::table::Shelf> conditions,
                       pluss::msharp::RangeView::Of<Stream> choices,
                       const Stream& default_value);
  static Stream select(std::initializer_list<pluss::table::Shelf> conditions,
                       std::initializer_list<Stream> choices,
                       const Stream& default_value) {
    return select(
        pluss::msharp::RangeView::Of<pluss::table::Shelf>(conditions),
        pluss::msharp::RangeView::Of<Stream>(choices),
        default_value);
  }

  // Type conversion.
  StreamCastAccessor cast() const;
  StreamCastAccessor cast(const pluss::table::ShelfCastOptions& options) const;
  Stream cast(pluss::table::ShelfCastTarget target,
              std::optional<pluss::codem::ScalarType> series_dtype = std::nullopt) const;
  Stream cast(pluss::table::ShelfCastTarget target,
              const pluss::table::ShelfCastOptions& options) const;
  Stream astype(pluss::codem::ScalarType dtype) const;

  StreamNoteAccessor nt() const;
  StreamTimelineAccessor tl() const;
  StreamTimeSeriesAccessor ts() const;
  StreamLabelAccessor lbl() const;
  StreamPlotAccessor plot() const;
  StreamPlotAccessor plot(const pluss::table::DataFramePlotOptions& options) const;

  // Reductions return StreamValue (backed by a scalar Stream payload).
  StreamValue sum() const;
  StreamValue prod() const;
  StreamValue count(bool count_true = true) const;
  StreamValue any(bool skipnull = true) const;
  StreamValue all(bool skipnull = true) const;
  StreamValue mean() const;
  StreamValue median() const;
  Stream percentiles(pluss::msharp::RangeView::Double points = {0.25, 0.5, 0.75},
                     std::int64_t min_count = 1) const;
  Stream mode(bool drop_nulls = true) const;
  Stream rank(pluss::table::RankTieRule ties = pluss::table::RankTieRule::Average,
              pluss::table::RankNullRule nulls = pluss::table::RankNullRule::Keep,
              bool ascending = true,
              bool percentage = false) const;
  Stream duplicated(bool keep_first = true, bool keep_last = false) const;
  Stream repeated() const;
  StreamValue min() const;
  StreamValue max() const;
  StreamValue csmin() const;
  StreamValue csmax() const;
  StreamValue var(bool unbiased = true) const;
  StreamValue var(const pluss::table::StatisticOptions& options) const;
  StreamValue std(bool unbiased = true) const;
  StreamValue std(const pluss::table::StatisticOptions& options) const;
  StreamValue se(pluss::table::ErrorTarget target = pluss::table::ErrorTarget::Mean,
            const pluss::table::StatisticOptions& options = {}) const;
  StreamValue skew(std::int64_t min_count = 3) const;
  StreamValue kurtosis(std::int64_t min_count = 4) const;
  double corr(const Stream& other,
              pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson) const;
  StreamValue corr_with(const Stream& other,
                   pluss::table::ShelfCorrMethod method = pluss::table::ShelfCorrMethod::Pearson,
                   std::int64_t min_count = 1) const;
  StreamValue covar(const Stream& other, const pluss::table::StatisticOptions& options = {}) const;
  StreamValue matmul(const Stream& other) const;

  const pluss::Series& as_series() const;
  const pluss::Note& as_note() const;
  const pluss::Timeline& as_timeline() const;
  const pluss::Duration& as_duration() const;

  std::string to_string() const;
  std::string to_json() const;

private:
  friend bool detail::has_mask(const Stream& stream);
  friend const std::optional<pluss::Series>& detail::validity_mask(const Stream& stream);
  friend Stream detail::with_mask(const Stream& stream, const pluss::Series& mask);
  friend Stream& detail::with_mask_(Stream& stream, const pluss::Series& mask);
  friend Stream detail::clear_mask(const Stream& stream);
  friend Stream& detail::clear_mask_(Stream& stream);

  explicit Stream(pluss::msharp::intrusive_ptr<detail::StreamImpl> impl);
  bool has_mask() const;
  const std::optional<pluss::Series>& validity_mask() const;
  Stream with_mask(const pluss::Series& mask) const;
  Stream& with_mask_(const pluss::Series& mask);
  Stream clear_mask() const;
  Stream& clear_mask_();
  Stream sample_fraction_(double frac, std::optional<std::uint64_t> random_state, bool replace) const;
  detail::StreamImpl& mut_impl_();
  const detail::StreamImpl& impl_ref_() const;

  pluss::msharp::intrusive_ptr<detail::StreamImpl> impl_{nullptr};
};

class StreamGroupBuilder {
public:
  explicit StreamGroupBuilder(Stream value, pluss::table::ShelfGroupOptions options = {});
  StreamGrouped by(const Stream& key) const;
  StreamGrouped by(const pluss::table::Shelf& key) const;
private:
  Stream value_{};
  pluss::table::ShelfGroupOptions options_{};
};

class StreamGrouped {
public:
  explicit StreamGrouped(pluss::table::ShelfGrouped grouped);
  Catalog agg(pluss::msharp::RangeView::Of<pluss::table::ShelfGroupSpec> specs) const;
  Catalog agg(std::initializer_list<pluss::table::ShelfGroupSpec> specs) const;
  Stream transform(pluss::table::GroupOp op) const;
  Stream filter(const pluss::Series& keep) const;
  Stream filter(const pluss::table::Shelf& keep) const;
  Catalog count() const;
  Catalog ndistinct() const;
  Catalog sum() const;
  Catalog mean() const;
  Catalog median() const;
  Catalog min() const;
  Catalog max() const;
  Catalog std() const;
  Catalog var() const;
  Catalog mode() const;
private:
  pluss::table::ShelfGrouped grouped_;
};

// A typed view of a Stream. Scalar extraction requires exactly one present value.
class StreamValue {
public:
  StreamValue() = default;
  explicit StreamValue(Stream stream);

  bool defined() const noexcept;
  StreamKind kind() const;
  const Stream& stream() const noexcept;
  pluss::table::ShelfValue::Payload payload() const;
  pluss::Series as_series() const;
  pluss::Note as_note() const;
  pluss::Timeline as_timeline() const;
  pluss::Duration as_duration() const;
  pluss::table::ShelfValue::HostAny host() const;
  double to_dbl() const;
  std::int64_t to_int() const;
  std::string to_str() const;

private:
  Stream stream_{};
};

class StreamCastAccessor {
public:
  explicit StreamCastAccessor(Stream base, pluss::table::ShelfCastOptions options = {});

  Stream series() const;
  Stream note() const;
  Stream timeline() const;
  Stream duration() const;

private:
  Stream base_{};
  pluss::table::ShelfCastOptions options_{};
};

class StreamNoteAccessor {
public:
  explicit StreamNoteAccessor(Stream base);

  Stream strip() const;
  Stream strip(std::string_view chars) const;
  Stream lstrip() const;
  Stream lstrip(std::string_view chars) const;
  Stream rstrip() const;
  Stream rstrip(std::string_view chars) const;
  Stream lower() const;
  Stream upper() const;
  Stream casefold() const;
  Stream titlecase() const;
  Stream length() const;
  Stream starts(std::string_view prefix) const;
  Stream ends(std::string_view suffix) const;
  Stream has(std::string_view needle,
             const pluss::table::TextOptions& options = {}) const;
  Stream count(std::string_view pattern) const;
  Stream count(std::string_view pattern,
               const pluss::table::TextOptions& options) const;
  Stream matches(std::string_view pattern, bool full = false) const;
  Stream fullmatch(std::string_view pattern) const;
  Catalog findall(std::string_view pattern) const;
  Catalog findall(std::string_view pattern,
                                  const pluss::table::TextOptions& options) const;
  Catalog split(std::string_view delimiter,
                                std::int64_t limit = -1,
                                std::string prefix = "part") const;
  Catalog split(std::string_view pattern,
                                const pluss::table::TextOptions& options) const;
  Catalog partition(std::string_view separator,
                                    std::string prefix = "part") const;
  Stream pad(std::int64_t width,
             pluss::table::TextAlign align = pluss::table::TextAlign::Left,
             char fill = ' ') const;
  Stream chars(std::int64_t start,
               std::optional<std::int64_t> stop = std::nullopt,
               std::int64_t step = 1) const;
  Stream normalize(pluss::table::UnicodeForm form = pluss::table::UnicodeForm::NFC) const;
  Stream encode(std::string_view encoding = "base64") const;
  Catalog indicate(std::string_view delimiter = "|",
                                   std::string prefix = "") const;
  Stream replace(std::string_view from, std::string_view to) const;
  Stream replace(std::string_view from,
                 std::string_view to,
                 const pluss::table::TextOptions& options) const;

private:
  Stream base_{};
};

class StreamTimelineAccessor {
public:
  explicit StreamTimelineAccessor(Stream base);

  Stream isnat() const;
  Stream valid() const;
  Stream year() const;
  Stream month() const;
  Stream day() const;
  Stream hour() const;
  Stream minute() const;
  Stream second() const;
  Stream weekday() const;
  Stream yearday() const;
  Stream quarter() const;
  Stream week() const;
  Stream weekend() const;
  Stream month_start() const;
  Stream month_end() const;
  Stream leap() const;
  Stream weekday_name() const;
  Stream month_name() const;
  Stream fmt(std::string_view pattern) const;
  Stream iso() const;
  Stream epoch(pluss::table::TimeUnit unit = pluss::table::TimeUnit::Nanos) const;
  Stream floor(std::string_view unit) const;
  Stream ceil(std::string_view unit) const;
  Stream round(std::string_view unit) const;
  Stream date() const;
  Stream time() const;
  Stream shift(std::int64_t periods, std::string_view freq) const;
  Stream period(std::string_view freq) const;
  Stream tz(std::string_view name) const;
  Stream localize(const pluss::table::TimelineLocalizeOptions& options = {}) const;
  Stream utc() const;

private:
  Stream base_{};
};

class StreamTimeSeriesAccessor {
public:
  explicit StreamTimeSeriesAccessor(Stream base);

  Stream returns(std::int64_t periods = 1) const;
  Stream log_returns(std::int64_t periods = 1) const;
  Stream diff(std::int64_t periods = 1) const;
  Stream lag(std::int64_t periods = 1) const;
  Stream lead(std::int64_t periods = 1) const;
  Stream rolling(std::int64_t window,
                 pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
                 const pluss::table::WindowOptions& options = {}) const;
  Stream rolling(const Stream& axis,
                 std::string_view duration,
                 pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
                 const pluss::table::StatisticOptions& options = {},
                 pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Stream rolling(const Stream& axis,
                 const Stream& groups,
                 std::string_view duration,
                 pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
                 const pluss::table::StatisticOptions& options = {},
                 pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Stream timed(const Stream& axis,
               std::int64_t duration_nanos,
               pluss::table::TimeWindowStatistic statistic = pluss::table::TimeWindowStatistic::Mean,
               const pluss::table::StatisticOptions& options = {},
               pluss::table::WindowClosure closure = pluss::table::WindowClosure::Right) const;
  Stream grouped(const Stream& groups,
                 std::int64_t window,
                 pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
                 const pluss::table::WindowOptions& options = {}) const;
  Stream expanding(pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
                   const pluss::table::StatisticOptions& options = {}) const;
  Stream ewm(double alpha,
             pluss::table::WindowStatistic statistic = pluss::table::WindowStatistic::Mean,
             bool adjusted = true,
             bool bias_corrected = true,
             std::int64_t min_count = 1,
             bool ignore_nulls = false) const;
  Stream zscore_rolling(std::int64_t window,
                        std::int64_t min_periods = 1,
                        double epsilon = 1e-12) const;
  Stream fill_gaps(pluss::subsp::stats::ts::GapFillMode mode =
                       pluss::subsp::stats::ts::GapFillMode::Forward,
                   std::optional<double> constant = std::nullopt) const;
  Stream align_to(const Stream& source_axis,
                  const Stream& target_axis,
                  pluss::table::TsAlignMode mode = pluss::table::TsAlignMode::Exact) const;
  Stream align_to(const Stream& source_axis,
                  const Stream& target_axis,
                  pluss::table::TsAlignMode mode,
                  pluss::subsp::stats::ts::GapFillMode fill_mode,
                  std::optional<double> constant = std::nullopt) const;
  Catalog lag_block(pluss::msharp::RangeView::Int lags) const;
  Catalog rolling_block(pluss::msharp::RangeView::Int windows,
                                        const pluss::table::TsRollingBlockOptions& options = {}) const;
  Catalog calendar(const Stream& axis) const;
  Stream sort(const Stream& axis,
              bool ascending = true,
              bool nulls_last = true) const;

private:
  Stream base_{};
};

class StreamLabelAccessor {
public:
  explicit StreamLabelAccessor(Stream base);

  Stream values() const;
  bool has() const;
  Stream set(const Stream& labels) const;
  Stream set(const pluss::table::Shelf& labels) const;
  Stream range() const;
  Stream reset() const;
  Stream align(const Stream& target_labels,
               const pluss::table::AlignOptions& options = {}) const;
  Stream align(const pluss::table::Shelf& target_labels,
               const pluss::table::AlignOptions& options = {}) const;

private:
  Stream base_{};
};

class StreamPlotAccessor {
public:
  explicit StreamPlotAccessor(Stream base, pluss::table::DataFramePlotOptions options = {});

  pluss::pl::Studio line() const;
  pluss::pl::Studio line(const Stream& x) const;
  pluss::pl::Studio line(const pluss::table::LinePlotOptions& options) const;
  pluss::pl::Studio line(const Stream& x, const pluss::table::LinePlotOptions& options) const;

  pluss::pl::Studio hist(std::int64_t bins = 20) const;
  pluss::pl::Studio hist(const pluss::table::HistPlotOptions& options) const;

  pluss::pl::Studio bar() const;
  pluss::pl::Studio bar(const Stream& x) const;
  pluss::pl::Studio bar(const pluss::table::BarPlotOptions& options) const;
  pluss::pl::Studio bar(const Stream& x, const pluss::table::BarPlotOptions& options) const;

  pluss::pl::Studio scatter(const Stream& x) const;
  pluss::pl::Studio scatter(const Stream& x, const pluss::table::ScatterPlotOptions& options) const;
  pluss::pl::Studio scatter(const Stream& x, const Stream& hue) const;
  pluss::pl::Studio scatter(const Stream& x,
                            const Stream& hue,
                            const pluss::table::ScatterPlotOptions& options) const;

  pluss::pl::Studio density(std::int64_t points = 128) const;
  pluss::pl::Studio density(const pluss::table::DensityPlotOptions& options) const;
  pluss::pl::Studio auto_plot() const;
  pluss::pl::Studio auto_plot(const pluss::table::AutoPlotOptions& options) const;
  pluss::pl::Studio step() const;
  pluss::pl::Studio step(const Stream& x) const;
  pluss::pl::Studio step(const pluss::table::StepPlotOptions& options) const;
  pluss::pl::Studio step(const Stream& x, const pluss::table::StepPlotOptions& options) const;
  pluss::pl::Studio area() const;
  pluss::pl::Studio area(const Stream& x) const;
  pluss::pl::Studio area(const pluss::table::AreaPlotOptions& options) const;
  pluss::pl::Studio area(const Stream& x, const pluss::table::AreaPlotOptions& options) const;
  pluss::pl::Studio box(const pluss::table::BoxPlotOptions& options = {}) const;
  pluss::pl::Studio violin(const pluss::table::ViolinPlotOptions& options = {}) const;
  pluss::pl::Studio violin(const Stream& group) const;
  pluss::pl::Studio violin(const Stream& group, const pluss::table::ViolinPlotOptions& options) const;
  pluss::pl::Studio pie() const;
  pluss::pl::Studio pie(const pluss::table::PiePlotOptions& options) const;
  pluss::pl::Studio pie(const Stream& labels) const;
  pluss::pl::Studio pie(const Stream& labels, const pluss::table::PiePlotOptions& options) const;
  pluss::pl::Studio lag(const pluss::table::LagPlotOptions& options = {}) const;
  pluss::pl::Studio act(const pluss::table::ActPlotOptions& options = {}) const;
  pluss::pl::Studio bootstrap(const pluss::table::BootstrapPlotOptions& options = {}) const;
  pluss::pl::Studio brief(const pluss::table::BriefPlotOptions& options = {}) const;

private:
  Stream base_{};
  pluss::table::DataFramePlotOptions options_{};
};

namespace detail {
inline bool has_mask(const Stream& stream) {
  return stream.has_mask();
}

inline const std::optional<pluss::Series>& validity_mask(const Stream& stream) {
  return stream.validity_mask();
}

inline Stream with_mask(const Stream& stream, const pluss::Series& mask) {
  return stream.with_mask(mask);
}

inline Stream& with_mask_(Stream& stream, const pluss::Series& mask) {
  return stream.with_mask_(mask);
}

inline Stream clear_mask(const Stream& stream) {
  return stream.clear_mask();
}

inline Stream& clear_mask_(Stream& stream) {
  return stream.clear_mask_();
}
} // namespace detail

std::ostream& operator<<(std::ostream& os, const Stream& stream);

Stream operator+(const Stream& lhs, double rhs);
Stream operator+(double lhs, const Stream& rhs);
Stream operator+(const Stream& lhs, const Stream& rhs);
Stream operator-(const Stream& lhs, double rhs);
Stream operator-(double lhs, const Stream& rhs);
Stream operator-(const Stream& lhs, const Stream& rhs);
Stream operator*(const Stream& lhs, double rhs);
Stream operator*(double lhs, const Stream& rhs);
Stream operator*(const Stream& lhs, const Stream& rhs);
Stream operator/(const Stream& lhs, double rhs);
Stream operator/(double lhs, const Stream& rhs);
Stream operator/(const Stream& lhs, const Stream& rhs);
Stream operator%(const Stream& lhs, double rhs);
Stream operator%(double lhs, const Stream& rhs);
Stream operator%(const Stream& lhs, const Stream& rhs);
Stream operator==(const Stream& lhs, double rhs);
Stream operator==(double lhs, const Stream& rhs);
Stream operator==(const Stream& lhs, const Stream& rhs);
Stream operator!=(const Stream& lhs, double rhs);
Stream operator!=(double lhs, const Stream& rhs);
Stream operator!=(const Stream& lhs, const Stream& rhs);
Stream operator<(const Stream& lhs, double rhs);
Stream operator<(double lhs, const Stream& rhs);
Stream operator<(const Stream& lhs, const Stream& rhs);
Stream operator<=(const Stream& lhs, double rhs);
Stream operator<=(double lhs, const Stream& rhs);
Stream operator<=(const Stream& lhs, const Stream& rhs);
Stream operator>(const Stream& lhs, double rhs);
Stream operator>(double lhs, const Stream& rhs);
Stream operator>(const Stream& lhs, const Stream& rhs);
Stream operator>=(const Stream& lhs, double rhs);
Stream operator>=(double lhs, const Stream& rhs);
Stream operator>=(const Stream& lhs, const Stream& rhs);

// Elementwise `lhs op rhs` between streams that may differ in length, decided by
// a RaggedPolicy (default: OpClass::Elementwise = longest domain, head aligned,
// an operand absent at a position gives no result there (absent Skip): padding
// is opt-in (absent Null pads with nulls, Fill with a value). op is one of
// + - * / % == != < <= > >= (or add sub mul div mod eq ne lt le gt ge). Knobs:
// domain Shortest/Exact, alignment Tail, absent Fill (uses policy.fill; numeric
// streams, float result) / ForwardFill / BackwardFill / Error, loss Error.
Stream ragged_binary(const Stream& lhs, const Stream& rhs, std::string_view op,
                     const RaggedPolicy& policy = RaggedPolicy::defaults(OpClass::Elementwise));

} // namespace pluss::kindle
