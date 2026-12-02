// Time series (F10). Each value key is its own series. A rectangular Catalog
// (the value keys and any axis, group, anchor or time key have the same rows)
// is handed to DataFrame's accessor whole, so its results are DataFrame's. A
// ragged one is processed key by key: the key's own entries, paired with the
// keys the method reads on the rows they share, as a small DataFrame on that
// key's labels. Nothing is padded and no entry is invented.

namespace {

using TsFrame = pluss::table::DataFrame;

bool numeric_key(const Stream& stream) {
  if (stream.kind() != StreamKind::Series) return false;
  const auto dt = stream.as_series().dtype();
  return dt.scalar != pluss::codem::ScalarType::Bool && (dt.is_integral() || dt.is_floating());
}

// A Catalog of the given keys as one rectangular frame when their rows
// coincide; nullopt otherwise.
std::optional<RowFrame> rectangular_frame(const Catalog& base, const std::vector<std::string>& keys) {
  const auto sub = base.keys(std::vector<std::string_view>(keys.begin(), keys.end()));
  auto rf = catalog_row_frame(sub);
  if (!rf.rectangular) return std::nullopt;
  return rf;
}

// The rows a value key shares with the keys it is paired with, as a frame
// labelled by the value key's labels (positions when it has none).
TsFrame paired_frame(const Catalog& base, const std::string& value, const std::vector<std::string>& extra) {
  if (extra.empty()) {
    const auto stream = base.keys(value);
    const auto shelf = pluss::table::detail::clear_labels(stream.to_shelf());
    if (stream.has_label()) return TsFrame({{value, shelf}}, pluss::table::detail::clear_labels(*stream.label()));
    return TsFrame({{value, shelf}});
  }
  std::vector<std::string> keys{value};
  keys.insert(keys.end(), extra.begin(), extra.end());
  const auto sub = base.keys(std::vector<std::string_view>(keys.begin(), keys.end()));
  const auto rf = catalog_row_frame(sub);
  std::vector<bool> keep(static_cast<std::size_t>(rf.frame.ncases()), true);
  for (const auto& flags : rf.absent)
    for (std::size_t r = 0; r < flags.size(); ++r)
      if (flags[r]) keep[r] = false;
  return frame_rows(rf.frame, keep);
}

pluss::table::TsOptions frame_ts_options(const TsFrame& frame, const CatalogTsOptions& options) {
  pluss::table::TsOptions out;
  if (!options.axis.empty()) out.axis = frame.features(options.axis);
  if (!options.group.empty()) out.group = pluss::table::TsGroup(frame.features(options.group));
  if (!options.anchor.empty()) out.anchor = frame.features(options.anchor);
  return out;
}

Catalog ts_result(const TsFrame& out, bool keep_labels) {
  if (keep_labels) return out.kindelize();
  KindelizePolicy policy;
  policy.attach_labels = false;
  return out.kindelize(policy);
}

} // namespace

CatalogTimeSeriesAccessor::CatalogTimeSeriesAccessor(Catalog base, std::vector<std::string> keys, CatalogTsOptions options)
    : base_(std::move(base)), keys_(std::move(keys)), options_(std::move(options)) {
  PLUSS_CHECK(base_.defined(), "Catalog::ts: undefined handle");
}

std::vector<std::string> CatalogTimeSeriesAccessor::option_keys_() const {
  std::vector<std::string> out;
  for (const auto* key : {&options_.axis, &options_.group, &options_.anchor}) {
    if (key->empty()) continue;
    PLUSS_CHECK(base_.contains(*key), "Catalog::ts: unknown key '" + *key + "' in the options", *key, base_.keys());
    if (std::find(out.begin(), out.end(), *key) == out.end()) out.push_back(*key);
  }
  return out;
}

// The numeric keys of the selection, less the keys the method reads as an
// axis, groups, anchors or time.
std::vector<std::string> CatalogTimeSeriesAccessor::value_keys_(const std::vector<std::string>& extra) const {
  std::vector<std::string> out;
  for (const auto& key : keys_) {
    if (std::find(extra.begin(), extra.end(), key) != extra.end()) continue;
    if (numeric_key(base_.keys(key))) out.push_back(key);
  }
  PLUSS_CHECK(!out.empty(), "Catalog::ts: no numeric key to treat as a time series; select value keys with keys({...}).ts()");
  return out;
}

Catalog CatalogTimeSeriesAccessor::apply_(const FrameOp& op, std::vector<std::string> extra, std::string_view time_key) const {
  for (const auto& key : option_keys_())
    if (std::find(extra.begin(), extra.end(), key) == extra.end()) extra.push_back(key);
  for (const auto& key : extra) PLUSS_CHECK(base_.contains(key), "Catalog::ts: unknown key '" + key + "'", key, base_.keys());
  const auto values = value_keys_(extra);
  std::vector<std::string> involved = values;
  involved.insert(involved.end(), extra.begin(), extra.end());
  if (const auto rf = rectangular_frame(base_, involved)) {
    const pluss::table::DataFrameTsAccessor acc(rf->frame, values, frame_ts_options(rf->frame, options_));
    const auto out = op(acc, values);
    return ts_result(out, rf->labelled || out.ncases() != rf->frame.ncases());
  }
  std::vector<std::pair<std::string, Stream>> keyed;
  for (const auto& value : values) {
    const auto frame = paired_frame(base_, value, extra);
    const std::vector<std::string> one{value};
    const pluss::table::DataFrameTsAccessor acc(frame, one, frame_ts_options(frame, options_));
    const auto out = op(acc, one);
    const bool same_rows = out.ncases() == frame.ncases();
    const bool labelled = base_.keys(value).has_label();
    std::optional<pluss::table::Shelf> labels;
    if (!time_key.empty() && out.get(std::string(time_key)).has_value()) {
      labels = pluss::table::detail::clear_labels(out.features(std::string(time_key)));
    } else if (!(same_rows && extra.empty() && !labelled)) {
      labels = pluss::table::detail::clear_labels(out.labels().values());
    }
    for (const auto& name : out.features()) {
      if (std::find(extra.begin(), extra.end(), name) != extra.end()) continue;
      PLUSS_CHECK(std::none_of(keyed.begin(), keyed.end(), [&](const auto& kv) { return kv.first == name; }),
                  "Catalog::ts: two keys give the output '" + name + "'");
      auto stream = Stream::from_shelf(pluss::table::detail::clear_labels(out.features(name)));
      keyed.emplace_back(name, labels ? stream.with_label(*labels) : stream);
    }
  }
  return Catalog(std::move(keyed));
}

Catalog CatalogTimeSeriesAccessor::binary_(const Catalog& other, const BinaryOp& op) const {
  PLUSS_CHECK(other.defined(), "Catalog::ts: undefined other Catalog");
  const auto values = value_keys_({});
  for (const auto& key : values) PLUSS_CHECK(other.contains(key), "Catalog::ts: the other Catalog has no key '" + key + "'");
  const auto left = rectangular_frame(base_, values);
  const auto right = rectangular_frame(other, values);
  if (left && right) {
    const pluss::table::DataFrameTsAccessor acc(left->frame, values);
    return ts_result(op(acc, right->frame), true);
  }
  std::vector<std::pair<std::string, Stream>> keyed;
  for (const auto& key : values) {
    const auto lhs = paired_frame(base_, key, {});
    const auto rhs = paired_frame(other, key, {});
    const auto out = op(pluss::table::DataFrameTsAccessor(lhs, {key}), rhs);
    keyed.emplace_back(key, Stream::from_shelf(pluss::table::detail::clear_labels(out.features(key)))
                                .with_label(pluss::table::detail::clear_labels(out.labels().values())));
  }
  return Catalog(std::move(keyed));
}

#define PLUSS_TS_OP(body) [=](const pluss::table::DataFrameTsAccessor& acc, const std::vector<std::string>&) { return body; }

#define PLUSS_TS_PERIODS(method) \
  Catalog CatalogTimeSeriesAccessor::method(std::int64_t periods) const { return apply_(PLUSS_TS_OP(acc.method(periods))); }
PLUSS_TS_PERIODS(returns)
PLUSS_TS_PERIODS(log_returns)
PLUSS_TS_PERIODS(diff)
PLUSS_TS_PERIODS(lag)
PLUSS_TS_PERIODS(lead)
#undef PLUSS_TS_PERIODS

Catalog CatalogTimeSeriesAccessor::rolling(std::int64_t window, pluss::table::WindowStatistic statistic,
                                           const pluss::table::WindowOptions& options) const {
  return apply_(PLUSS_TS_OP(acc.rolling(window, statistic, options)));
}

Catalog CatalogTimeSeriesAccessor::rolling(std::string_view duration, pluss::table::WindowStatistic statistic,
                                           const pluss::table::StatisticOptions& options,
                                           pluss::table::WindowClosure closure) const {
  const std::string d(duration);
  return apply_(PLUSS_TS_OP(acc.rolling(d, statistic, options, closure)));
}

namespace {

std::vector<pluss::table::DataFrame::WindowSpec> specs_for(
    const std::vector<pluss::table::DataFrame::WindowSpec>& specs, const std::vector<std::string>& values) {
  std::vector<pluss::table::DataFrame::WindowSpec> out;
  for (const auto& spec : specs)
    if (std::find(values.begin(), values.end(), spec.feature) != values.end()) out.push_back(spec);
  return out;
}

} // namespace

// Window specs name their keys. A rectangular Catalog runs every spec in one
// DataFrame call; a ragged one runs each key's specs on its own entries, and
// with keep_input the keys without specs are kept as they are (as DataFrame
// keeps every input feature).
namespace {

Catalog windowed(const Catalog& base, const std::vector<std::string>& values,
                 const std::vector<pluss::table::DataFrame::WindowSpec>& all, bool keep_input,
                 const std::function<Catalog(const std::vector<std::string>& keys)>& run) {
  for (const auto& spec : all) PLUSS_CHECK(base.contains(spec.feature), "Catalog::ts(): unknown key '" + spec.feature + "'", spec.feature, base.keys());
  if (rectangular_frame(base, values)) return run(values);
  std::vector<std::string> with_specs;
  for (const auto& key : values)
    if (!specs_for(all, {key}).empty()) with_specs.push_back(key);
  auto out = run(with_specs);
  if (keep_input)
    for (const auto& key : values)
      if (std::find(with_specs.begin(), with_specs.end(), key) == with_specs.end()) out = out.assign(key, base.keys(key));
  return out;
}

} // namespace

Catalog CatalogTimeSeriesAccessor::rolling(pluss::msharp::RangeView::Of<pluss::table::DataFrame::WindowSpec> specs,
                                           bool keep_input) const {
  const std::vector<pluss::table::DataFrame::WindowSpec> all(specs.begin(), specs.end());
  return windowed(base_, value_keys_(option_keys_()), all, keep_input, [&](const std::vector<std::string>& keys) {
    return CatalogTimeSeriesAccessor(base_, keys, options_)
        .apply_([=](const pluss::table::DataFrameTsAccessor& acc, const std::vector<std::string>& values) {
          const auto mine = specs_for(all, values);
          return acc.rolling(pluss::msharp::RangeView::Of<pluss::table::DataFrame::WindowSpec>(mine), keep_input);
        });
  });
}

Catalog CatalogTimeSeriesAccessor::window(pluss::msharp::RangeView::Of<pluss::table::DataFrame::WindowSpec> specs,
                                          bool keep_input) const {
  const std::vector<pluss::table::DataFrame::WindowSpec> all(specs.begin(), specs.end());
  return windowed(base_, value_keys_(option_keys_()), all, keep_input, [&](const std::vector<std::string>& keys) {
    return CatalogTimeSeriesAccessor(base_, keys, options_)
        .apply_([=](const pluss::table::DataFrameTsAccessor& acc, const std::vector<std::string>& values) {
          const auto mine = specs_for(all, values);
          return acc.window(pluss::msharp::RangeView::Of<pluss::table::DataFrame::WindowSpec>(mine), keep_input);
        });
  });
}

Catalog CatalogTimeSeriesAccessor::grouped(std::int64_t window, pluss::table::WindowStatistic statistic,
                                           const pluss::table::WindowOptions& options) const {
  PLUSS_CHECK(!options_.group.empty(), "Catalog::ts().grouped: options.group (a key) is required, as ts({.group = \"key\"})");
  return apply_(PLUSS_TS_OP(acc.grouped(window, statistic, options)));
}

Catalog CatalogTimeSeriesAccessor::grouped(std::string_view group_key, std::int64_t window,
                                           pluss::table::WindowStatistic statistic,
                                           const pluss::table::WindowOptions& options) const {
  const std::string g(group_key);
  return apply_(PLUSS_TS_OP(acc.grouped(g, window, statistic, options)), {g});
}

// Groups given as a stream line up with each key as a key of the Catalog would.
Catalog CatalogTimeSeriesAccessor::grouped(const Stream& groups, std::int64_t window,
                                           pluss::table::WindowStatistic statistic,
                                           const pluss::table::WindowOptions& options) const {
  static const std::string kGroups = "\x1f" "groups";
  CatalogTimeSeriesAccessor with(base_.assign(kGroups, groups), keys_, options_);
  return with.grouped(kGroups, window, statistic, options);
}

CatalogTsWindowAccessor CatalogTimeSeriesAccessor::window(std::string_view duration,
                                                          pluss::table::WindowClosure closure) const {
  return CatalogTsWindowAccessor(*this, std::string(duration), closure);
}

Catalog CatalogTimeSeriesAccessor::weigh(pluss::msharp::RangeView::Double weights, pluss::table::WindowStatistic statistic,
                                         std::int64_t min_count) const {
  const std::vector<double> w(weights.begin(), weights.end());
  return apply_(PLUSS_TS_OP(acc.weigh(pluss::msharp::RangeView::Double(w), statistic, min_count)));
}

Catalog CatalogTimeSeriesAccessor::bounded(const pluss::table::WindowBoundsFn& bounds, pluss::table::WindowStatistic statistic,
                                           const pluss::table::WindowOptions& options) const {
  return apply_(PLUSS_TS_OP(acc.bounded(bounds, statistic, options)));
}

Catalog CatalogTimeSeriesAccessor::expanding(pluss::table::WindowStatistic statistic,
                                             const pluss::table::StatisticOptions& options) const {
  return apply_(PLUSS_TS_OP(acc.expanding(statistic, options)));
}

Catalog CatalogTimeSeriesAccessor::ewm(double alpha, pluss::table::WindowStatistic statistic, bool adjusted,
                                       bool bias_corrected, std::int64_t min_count, bool ignore_nulls) const {
  return apply_(PLUSS_TS_OP(acc.ewm(alpha, statistic, adjusted, bias_corrected, min_count, ignore_nulls)));
}

Catalog CatalogTimeSeriesAccessor::timed(std::int64_t duration_nanos, pluss::table::TimeWindowStatistic statistic,
                                         const pluss::table::StatisticOptions& options,
                                         pluss::table::WindowClosure closure) const {
  return apply_(PLUSS_TS_OP(acc.timed(duration_nanos, statistic, options, closure)));
}

// An axis given as a stream lines up with each key as a key of the Catalog would.
Catalog CatalogTimeSeriesAccessor::timed(const Stream& axis, std::int64_t duration_nanos,
                                         pluss::table::TimeWindowStatistic statistic,
                                         const pluss::table::StatisticOptions& options,
                                         pluss::table::WindowClosure closure) const {
  static const std::string kAxis = "\x1f" "axis";
  auto with_options = options_;
  with_options.axis = kAxis;
  CatalogTimeSeriesAccessor with(base_.assign(kAxis, axis), keys_, with_options);
  return with.timed(duration_nanos, statistic, options, closure);
}

Catalog CatalogTimeSeriesAccessor::zscore_rolling(std::int64_t window, std::int64_t min_periods, double epsilon) const {
  return apply_(PLUSS_TS_OP(acc.zscore_rolling(window, min_periods, epsilon)));
}

Catalog CatalogTimeSeriesAccessor::fill_gaps(pluss::subsp::stats::ts::GapFillMode mode, std::optional<double> constant) const {
  return apply_(PLUSS_TS_OP(acc.fill_gaps(mode, constant)));
}

Catalog CatalogTimeSeriesAccessor::sort(bool ascending, bool nulls_last) const {
  return apply_(PLUSS_TS_OP(acc.sort(ascending, nulls_last)));
}

CatalogTsResampler CatalogTimeSeriesAccessor::resample(std::string_view time_key, std::string_view freq,
                                                       std::int64_t step) const {
  const std::string t(time_key), f(freq);
  return CatalogTsResampler(*this, [=](const pluss::table::DataFrameTsAccessor& acc) { return acc.resample(t, f, step); }, t);
}

CatalogTsResampler CatalogTimeSeriesAccessor::resample(std::string_view time_key,
                                                       const pluss::Timeline::ResampleOptions& options) const {
  const std::string t(time_key);
  return CatalogTsResampler(*this, [=](const pluss::table::DataFrameTsAccessor& acc) { return acc.resample(t, options); }, t);
}

CatalogTsResampler CatalogTimeSeriesAccessor::resample(std::string_view freq, std::int64_t step) const {
  const std::string f(freq);
  return CatalogTsResampler(*this, [=](const pluss::table::DataFrameTsAccessor& acc) { return acc.resample(f, step); }, {});
}

CatalogTsResampler CatalogTimeSeriesAccessor::resample(const pluss::Timeline::ResampleOptions& options) const {
  return CatalogTsResampler(*this, [=](const pluss::table::DataFrameTsAccessor& acc) { return acc.resample(options); }, {});
}

Catalog CatalogTimeSeriesAccessor::resample(std::string_view time_key, std::string_view freq,
                                            pluss::subsp::stats::ts::ResampleOp op, std::int64_t step) const {
  const std::string t(time_key), f(freq);
  return apply_(PLUSS_TS_OP(acc.resample(t, f, op, step)), {t}, t);
}

Catalog CatalogTimeSeriesAccessor::resample(std::string_view time_key, const pluss::Timeline::ResampleOptions& options,
                                            pluss::subsp::stats::ts::ResampleOp op) const {
  const std::string t(time_key);
  return apply_(PLUSS_TS_OP(acc.resample(t, options, op)), {t}, t);
}

Catalog CatalogTimeSeriesAccessor::resample(std::string_view freq, pluss::subsp::stats::ts::ResampleOp op,
                                            std::int64_t step) const {
  const std::string f(freq);
  return apply_(PLUSS_TS_OP(acc.resample(f, op, step)));
}

Catalog CatalogTimeSeriesAccessor::resample(const pluss::Timeline::ResampleOptions& options,
                                            pluss::subsp::stats::ts::ResampleOp op) const {
  return apply_(PLUSS_TS_OP(acc.resample(options, op)));
}

Catalog CatalogTimeSeriesAccessor::asfreq(std::string_view time_key, std::string_view freq, std::int64_t step,
                                          pluss::subsp::stats::ts::GapFillMode fill_mode, std::optional<double> constant,
                                          pluss::subsp::stats::ts::ResampleOp op) const {
  const std::string t(time_key), f(freq);
  return apply_(PLUSS_TS_OP(acc.asfreq(t, f, step, fill_mode, constant, op)), {t}, t);
}

Catalog CatalogTimeSeriesAccessor::asfreq(std::string_view time_key, const pluss::Timeline::ResampleOptions& options,
                                          pluss::subsp::stats::ts::GapFillMode fill_mode, std::optional<double> constant,
                                          pluss::subsp::stats::ts::ResampleOp op) const {
  const std::string t(time_key);
  return apply_(PLUSS_TS_OP(acc.asfreq(t, options, fill_mode, constant, op)), {t}, t);
}

Catalog CatalogTimeSeriesAccessor::asfreq(std::string_view freq, std::int64_t step,
                                          pluss::subsp::stats::ts::GapFillMode fill_mode, std::optional<double> constant,
                                          pluss::subsp::stats::ts::ResampleOp op) const {
  const std::string f(freq);
  return apply_(PLUSS_TS_OP(acc.asfreq(f, step, fill_mode, constant, op)));
}

Catalog CatalogTimeSeriesAccessor::asfreq(const pluss::Timeline::ResampleOptions& options,
                                          pluss::subsp::stats::ts::GapFillMode fill_mode, std::optional<double> constant,
                                          pluss::subsp::stats::ts::ResampleOp op) const {
  return apply_(PLUSS_TS_OP(acc.asfreq(options, fill_mode, constant, op)));
}

Catalog CatalogTimeSeriesAccessor::insert_gaps(std::string_view time_key, std::string_view freq, std::int64_t step) const {
  const std::string t(time_key), f(freq);
  return apply_(PLUSS_TS_OP(acc.insert_gaps(t, f, step)), {t}, t);
}

Catalog CatalogTimeSeriesAccessor::insert_gaps(std::string_view freq, std::int64_t step) const {
  const std::string f(freq);
  return apply_(PLUSS_TS_OP(acc.insert_gaps(f, step)));
}

Catalog CatalogTimeSeriesAccessor::align_to(std::string_view time_key, const Stream& target_axis,
                                            pluss::table::TsAlignMode mode) const {
  const std::string t(time_key);
  const auto target = pluss::table::detail::clear_labels(target_axis.to_shelf());
  return apply_(PLUSS_TS_OP(acc.align_to(t, target, mode)), {t}, t);
}

Catalog CatalogTimeSeriesAccessor::align_to(std::string_view time_key, const Stream& target_axis,
                                            pluss::table::TsAlignMode mode, pluss::table::TsReindexFill fill,
                                            std::optional<double> constant) const {
  const std::string t(time_key);
  const auto target = pluss::table::detail::clear_labels(target_axis.to_shelf());
  return apply_(PLUSS_TS_OP(acc.align_to(t, target, mode, fill, constant)), {t}, t);
}

Catalog CatalogTimeSeriesAccessor::align_to(const Stream& target_axis, pluss::table::TsAlignMode mode) const {
  const auto target = pluss::table::detail::clear_labels(target_axis.to_shelf());
  return apply_(PLUSS_TS_OP(acc.align_to(target, mode)));
}

Catalog CatalogTimeSeriesAccessor::align_to(const Stream& target_axis, pluss::table::TsAlignMode mode,
                                            pluss::table::TsReindexFill fill, std::optional<double> constant) const {
  const auto target = pluss::table::detail::clear_labels(target_axis.to_shelf());
  return apply_(PLUSS_TS_OP(acc.align_to(target, mode, fill, constant)));
}

#define PLUSS_TS_BINARY(name)                                                                              \
  Catalog CatalogTimeSeriesAccessor::name(const Catalog& other, pluss::table::TsAlignMode mode) const {   \
    return binary_(other, [=](const pluss::table::DataFrameTsAccessor& acc, const pluss::table::DataFrame& rhs) { \
      return acc.name(rhs, mode);                                                                          \
    });                                                                                                    \
  }
PLUSS_TS_BINARY(add)
PLUSS_TS_BINARY(sub)
PLUSS_TS_BINARY(mul)
PLUSS_TS_BINARY(div)
PLUSS_TS_BINARY(eq)
PLUSS_TS_BINARY(ne)
PLUSS_TS_BINARY(lt)
PLUSS_TS_BINARY(le)
PLUSS_TS_BINARY(gt)
PLUSS_TS_BINARY(ge)
#undef PLUSS_TS_BINARY

// The calendar of the rows (an entry position across the keys, by label when
// every key is labelled): one entry per row whichever keys have it.
Catalog CatalogTimeSeriesAccessor::calendar() const {
  const auto values = value_keys_({});
  const auto sub = base_.keys(std::vector<std::string_view>(values.begin(), values.end()));
  const auto rf = catalog_row_frame(sub);
  return ts_result(pluss::table::DataFrameTsAccessor(rf.frame, values).calendar(), true);
}

// The calendar of a time key's own entries.
Catalog CatalogTimeSeriesAccessor::calendar(std::string_view time_key) const {
  const std::string t(time_key);
  PLUSS_CHECK(base_.contains(t), "Catalog::ts().calendar: unknown key '" + t + "'", t, base_.keys());
  const auto frame = paired_frame(base_, t, {});
  return ts_result(pluss::table::DataFrameTsAccessor(frame, {t}).calendar(t), base_.keys(t).has_label());
}

Catalog CatalogTimeSeriesAccessor::lag_block(pluss::msharp::RangeView::Int lags) const {
  const std::vector<std::int64_t> l(lags.begin(), lags.end());
  return apply_(PLUSS_TS_OP(acc.lag_block(pluss::msharp::RangeView::Int(l))));
}

Catalog CatalogTimeSeriesAccessor::rolling_block(pluss::msharp::RangeView::Int windows,
                                                 const pluss::table::TsRollingBlockOptions& options) const {
  const std::vector<std::int64_t> w(windows.begin(), windows.end());
  return apply_(PLUSS_TS_OP(acc.rolling_block(pluss::msharp::RangeView::Int(w), options)));
}

#undef PLUSS_TS_OP

CatalogTsWindowAccessor::CatalogTsWindowAccessor(CatalogTimeSeriesAccessor ts, std::string duration,
                                                 pluss::table::WindowClosure closure)
    : ts_(std::move(ts)), duration_(std::move(duration)), closure_(closure) {}

Catalog CatalogTsWindowAccessor::run_(std::string_view value_key, int op) const {
  const auto selected = value_key.empty()
                            ? ts_
                            : CatalogTimeSeriesAccessor(ts_.base_, {std::string(value_key)}, ts_.options_);
  const std::string duration = duration_;
  const auto closure = closure_;
  const std::string key(value_key);
  return selected.apply_([=](const pluss::table::DataFrameTsAccessor& acc, const std::vector<std::string>&) {
    const auto w = acc.window(duration, closure);
    switch (op) {
      case 0: return w.sum(key);
      case 1: return w.mean(key);
      case 2: return w.min(key);
      case 3: return w.max(key);
      default: return w.count(key);
    }
  });
}

Catalog CatalogTsWindowAccessor::sum(std::string_view value_key) const { return run_(value_key, 0); }
Catalog CatalogTsWindowAccessor::mean(std::string_view value_key) const { return run_(value_key, 1); }
Catalog CatalogTsWindowAccessor::min(std::string_view value_key) const { return run_(value_key, 2); }
Catalog CatalogTsWindowAccessor::max(std::string_view value_key) const { return run_(value_key, 3); }
Catalog CatalogTsWindowAccessor::count(std::string_view value_key) const { return run_(value_key, 4); }

CatalogTsResampler::CatalogTsResampler(CatalogTimeSeriesAccessor ts, Make make, std::string time_key)
    : ts_(std::move(ts)), make_(std::move(make)), time_key_(std::move(time_key)) {}

Catalog CatalogTsResampler::run_(const std::function<pluss::table::DataFrame(const pluss::table::DataFrameTsResampler&)>& terminal) const {
  const auto make = make_;
  std::vector<std::string> extra;
  if (!time_key_.empty()) extra.push_back(time_key_);
  return ts_.apply_([=](const pluss::table::DataFrameTsAccessor& acc, const std::vector<std::string>&) {
    return terminal(make(acc));
  }, extra, time_key_);
}

Catalog CatalogTsResampler::mean() const { return run_([](const auto& r) { return r.mean(); }); }
Catalog CatalogTsResampler::sum() const { return run_([](const auto& r) { return r.sum(); }); }
Catalog CatalogTsResampler::min() const { return run_([](const auto& r) { return r.min(); }); }
Catalog CatalogTsResampler::max() const { return run_([](const auto& r) { return r.max(); }); }
Catalog CatalogTsResampler::first() const { return run_([](const auto& r) { return r.first(); }); }
Catalog CatalogTsResampler::last() const { return run_([](const auto& r) { return r.last(); }); }
Catalog CatalogTsResampler::count() const { return run_([](const auto& r) { return r.count(); }); }
Catalog CatalogTsResampler::asfreq(std::optional<double> fill_value) const {
  return run_([=](const auto& r) { return r.asfreq(fill_value); });
}
Catalog CatalogTsResampler::ffill() const { return run_([](const auto& r) { return r.ffill(); }); }
Catalog CatalogTsResampler::bfill() const { return run_([](const auto& r) { return r.bfill(); }); }
Catalog CatalogTsResampler::nearest() const { return run_([](const auto& r) { return r.nearest(); }); }

// F11: text extraction and time spans.

Catalog CatalogNoteAccessor::extract(std::string_view pattern, pluss::msharp::RangeView::Of<std::string_view> names) const {
  PLUSS_CHECK(keysel_.keys_.size() == 1, "Catalog::nt().extract requires one key; select it with keys({\"name\"}).nt()");
  const auto stream = keysel_.base_.keys(keysel_.keys_.front());
  PLUSS_CHECK(stream.kind() == StreamKind::Note, "Catalog::nt().extract: the key must hold text");
  return stream.extract(pattern, names);
}

namespace {

// Each selected Timeline key as a one-key frame on its own labels, spanned to
// `other` by DataFrame; `other_for` gives the other side for a key.
Catalog timeline_span(const Catalog& base, const std::vector<std::string>& keys,
                      const std::function<pluss::table::DataFrame(const pluss::table::DataFrame& frame,
                                                                  const std::string& key)>& span) {
  std::vector<std::pair<std::string, Stream>> keyed;
  for (const auto& key : keys) {
    const auto stream = base.keys(key);
    if (stream.kind() != StreamKind::Timeline) continue;
    const auto frame = paired_frame(base, key, {});
    const auto out = span(frame, key);
    auto result = Stream::from_shelf(pluss::table::detail::clear_labels(out.features(key)));
    if (stream.has_label()) result = result.with_label(*stream.label());
    keyed.emplace_back(key, std::move(result));
  }
  PLUSS_CHECK(!keyed.empty(), "Catalog::tl().span: no selected key holds times");
  return Catalog(std::move(keyed));
}

pluss::table::Shelf plain_shelf(const Stream& stream) { return pluss::table::detail::clear_labels(stream.to_shelf()); }

} // namespace

Catalog CatalogTimelineAccessor::span(const Stream& other, const pluss::table::TimelineSpanOptions& options) const {
  const auto o = plain_shelf(other);
  return timeline_span(keysel_.base_, keysel_.keys_, [&](const pluss::table::DataFrame& f, const std::string&) {
    return f.tl().span(o, options);
  });
}

Catalog CatalogTimelineAccessor::span(const Stream& other, pluss::table::TimeUnit unit) const {
  const auto o = plain_shelf(other);
  return timeline_span(keysel_.base_, keysel_.keys_, [&](const pluss::table::DataFrame& f, const std::string&) {
    return f.tl().span(o, unit);
  });
}

Catalog CatalogTimelineAccessor::span(const pluss::Timeline& other, const pluss::table::TimelineSpanOptions& options) const {
  return timeline_span(keysel_.base_, keysel_.keys_, [&](const pluss::table::DataFrame& f, const std::string&) {
    return f.tl().span(other, options);
  });
}

Catalog CatalogTimelineAccessor::span(const pluss::Timeline& other, pluss::table::TimeUnit unit) const {
  return timeline_span(keysel_.base_, keysel_.keys_, [&](const pluss::table::DataFrame& f, const std::string&) {
    return f.tl().span(other, unit);
  });
}

// Key by key against the same-named key of `other`, each on its own entries.
Catalog CatalogTimelineAccessor::span(const Catalog& other, const pluss::table::TimelineSpanOptions& options) const {
  return timeline_span(keysel_.base_, keysel_.keys_, [&](const pluss::table::DataFrame& f, const std::string& key) {
    PLUSS_CHECK(other.contains(key), "Catalog::tl().span: the other Catalog has no key '" + key + "'");
    return f.tl().span(plain_shelf(other.keys(key)), options);
  });
}

Catalog CatalogTimelineAccessor::span(const Catalog& other, pluss::table::TimeUnit unit) const {
  return timeline_span(keysel_.base_, keysel_.keys_, [&](const pluss::table::DataFrame& f, const std::string& key) {
    PLUSS_CHECK(other.contains(key), "Catalog::tl().span: the other Catalog has no key '" + key + "'");
    return f.tl().span(plain_shelf(other.keys(key)), unit);
  });
}
