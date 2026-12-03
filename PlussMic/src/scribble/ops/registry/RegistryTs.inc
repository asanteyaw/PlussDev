// Time series on Registry (R10): DataFrame's ts() accessor on Catalog's. The registry becomes a Catalog of its fields
// (one kind each; a mixed field read under the kinds policy, or left out), Catalog's own accessor runs, and the result,
// which holds the time-series fields only, comes back as a Registry. The accessor's methods are generated from
// Catalog's declarations (tools/gen_registry_ts.py); the rest is here.

RegistryTimeSeriesAccessor Registry::ts() const { return RegistryTimeSeriesAccessor(*this, {}); }

RegistryTimeSeriesAccessor Registry::ts(const RegistryTsOptions& options) const {
  return RegistryTimeSeriesAccessor(*this, {}, options);
}

RegistryTimeSeriesAccessor::RegistryTimeSeriesAccessor(Registry base, std::vector<std::string> fields,
                                                       RegistryTsOptions options)
    : base_(std::move(base)), fields_(std::move(fields)), options_(std::move(options)) {
  PLUSS_CHECK(base_.defined(), "Registry::ts: undefined handle");
}

pluss::kindle::Catalog RegistryTimeSeriesAccessor::catalog_() const {
  return sql_catalog(base_, options_.kinds, nullptr, "Registry::ts");
}

pluss::kindle::Stream RegistryTimeSeriesAccessor::slot_(const Slot& slot) const {
  PLUSS_CHECK(slot.defined(), "Registry::ts: the slot is undefined");
  return detail::RegistryAccess::stream(slot, options_.kinds ? *options_.kinds : Policy::Kinds{}, "Registry::ts");
}

pluss::kindle::Catalog RegistryTimeSeriesAccessor::registry_(const Registry& registry) const {
  return sql_catalog(registry, options_.kinds, nullptr, "Registry::ts");
}

Registry RegistryTimeSeriesAccessor::run_(
    const std::function<pluss::kindle::Catalog(const pluss::kindle::CatalogTimeSeriesAccessor&)>& fn) const {
  const pluss::kindle::CatalogTsOptions catalog_options{options_.axis, options_.group, options_.anchor};
  const auto catalog = catalog_();
  const pluss::kindle::CatalogTimeSeriesAccessor accessor(catalog, fields_.empty() ? catalog.keys() : fields_,
                                                          catalog_options);
  return detail::RegistryAccess::registry(fn(accessor), base_);
}

// BEGIN generated: ts (tools/gen_registry_ts.py)
Registry RegistryTimeSeriesAccessor::returns(std::int64_t periods) const {
  return run_([&](const auto& t) { return t.returns(periods); });
}

Registry RegistryTimeSeriesAccessor::log_returns(std::int64_t periods) const {
  return run_([&](const auto& t) { return t.log_returns(periods); });
}

Registry RegistryTimeSeriesAccessor::diff(std::int64_t periods) const {
  return run_([&](const auto& t) { return t.diff(periods); });
}

Registry RegistryTimeSeriesAccessor::lag(std::int64_t periods) const {
  return run_([&](const auto& t) { return t.lag(periods); });
}

Registry RegistryTimeSeriesAccessor::lead(std::int64_t periods) const {
  return run_([&](const auto& t) { return t.lead(periods); });
}

Registry RegistryTimeSeriesAccessor::rolling(std::int64_t window, pluss::table::WindowStatistic statistic, const pluss::table::WindowOptions& options) const {
  return run_([&](const auto& t) { return t.rolling(window, statistic, options); });
}

Registry RegistryTimeSeriesAccessor::rolling(std::string_view duration, pluss::table::WindowStatistic statistic, const pluss::table::StatisticOptions& options, pluss::table::WindowClosure closure) const {
  return run_([&](const auto& t) { return t.rolling(duration, statistic, options, closure); });
}

Registry RegistryTimeSeriesAccessor::rolling(pluss::msharp::RangeView::Of<pluss::table::DataFrame::WindowSpec> specs, bool keep_input) const {
  return run_([&](const auto& t) { return t.rolling(specs, keep_input); });
}

Registry RegistryTimeSeriesAccessor::grouped(std::int64_t window, pluss::table::WindowStatistic statistic, const pluss::table::WindowOptions& options) const {
  return run_([&](const auto& t) { return t.grouped(window, statistic, options); });
}

Registry RegistryTimeSeriesAccessor::grouped(std::string_view group_key, std::int64_t window, pluss::table::WindowStatistic statistic, const pluss::table::WindowOptions& options) const {
  return run_([&](const auto& t) { return t.grouped(group_key, window, statistic, options); });
}

Registry RegistryTimeSeriesAccessor::grouped(const Slot& groups, std::int64_t window, pluss::table::WindowStatistic statistic, const pluss::table::WindowOptions& options) const {
  return run_([&](const auto& t) { return t.grouped(slot_(groups), window, statistic, options); });
}

RegistryTsWindowAccessor RegistryTimeSeriesAccessor::window(std::string_view duration, pluss::table::WindowClosure closure) const {
  return RegistryTsWindowAccessor(*this, std::string(duration), closure);
}

Registry RegistryTimeSeriesAccessor::window(pluss::msharp::RangeView::Of<pluss::table::DataFrame::WindowSpec> specs, bool keep_input) const {
  return run_([&](const auto& t) { return t.window(specs, keep_input); });
}

Registry RegistryTimeSeriesAccessor::weigh(pluss::msharp::RangeView::Double weights, pluss::table::WindowStatistic statistic, std::int64_t min_count) const {
  return run_([&](const auto& t) { return t.weigh(weights, statistic, min_count); });
}

Registry RegistryTimeSeriesAccessor::bounded(const pluss::table::WindowBoundsFn& bounds, pluss::table::WindowStatistic statistic, const pluss::table::WindowOptions& options) const {
  return run_([&](const auto& t) { return t.bounded(bounds, statistic, options); });
}

Registry RegistryTimeSeriesAccessor::expanding(pluss::table::WindowStatistic statistic, const pluss::table::StatisticOptions& options) const {
  return run_([&](const auto& t) { return t.expanding(statistic, options); });
}

Registry RegistryTimeSeriesAccessor::ewm(double alpha, pluss::table::WindowStatistic statistic, bool adjusted, bool bias_corrected, std::int64_t min_count, bool ignore_nulls) const {
  return run_([&](const auto& t) { return t.ewm(alpha, statistic, adjusted, bias_corrected, min_count, ignore_nulls); });
}

Registry RegistryTimeSeriesAccessor::timed(std::int64_t duration_nanos, pluss::table::TimeWindowStatistic statistic, const pluss::table::StatisticOptions& options, pluss::table::WindowClosure closure) const {
  return run_([&](const auto& t) { return t.timed(duration_nanos, statistic, options, closure); });
}

Registry RegistryTimeSeriesAccessor::timed(const Slot& axis, std::int64_t duration_nanos, pluss::table::TimeWindowStatistic statistic, const pluss::table::StatisticOptions& options, pluss::table::WindowClosure closure) const {
  return run_([&](const auto& t) { return t.timed(slot_(axis), duration_nanos, statistic, options, closure); });
}

Registry RegistryTimeSeriesAccessor::zscore_rolling(std::int64_t window, std::int64_t min_periods, double epsilon) const {
  return run_([&](const auto& t) { return t.zscore_rolling(window, min_periods, epsilon); });
}

Registry RegistryTimeSeriesAccessor::fill_gaps(pluss::subsp::stats::ts::GapFillMode mode, std::optional<double> constant) const {
  return run_([&](const auto& t) { return t.fill_gaps(mode, constant); });
}

Registry RegistryTimeSeriesAccessor::sort(bool ascending, bool nulls_last) const {
  return run_([&](const auto& t) { return t.sort(ascending, nulls_last); });
}

RegistryTsResampler RegistryTimeSeriesAccessor::resample(std::string_view time_key, std::string_view freq, std::int64_t step) const {
  return RegistryTsResampler(*this, [=, this](const pluss::kindle::CatalogTimeSeriesAccessor& t) { return t.resample(time_key, freq, step); });
}

RegistryTsResampler RegistryTimeSeriesAccessor::resample(std::string_view time_key, const pluss::Timeline::ResampleOptions& options) const {
  return RegistryTsResampler(*this, [=, this](const pluss::kindle::CatalogTimeSeriesAccessor& t) { return t.resample(time_key, options); });
}

RegistryTsResampler RegistryTimeSeriesAccessor::resample(std::string_view freq, std::int64_t step) const {
  return RegistryTsResampler(*this, [=, this](const pluss::kindle::CatalogTimeSeriesAccessor& t) { return t.resample(freq, step); });
}

RegistryTsResampler RegistryTimeSeriesAccessor::resample(const pluss::Timeline::ResampleOptions& options) const {
  return RegistryTsResampler(*this, [=, this](const pluss::kindle::CatalogTimeSeriesAccessor& t) { return t.resample(options); });
}

Registry RegistryTimeSeriesAccessor::resample(std::string_view time_key, std::string_view freq, pluss::subsp::stats::ts::ResampleOp op, std::int64_t step) const {
  return run_([&](const auto& t) { return t.resample(time_key, freq, op, step); });
}

Registry RegistryTimeSeriesAccessor::resample(std::string_view time_key, const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::ResampleOp op) const {
  return run_([&](const auto& t) { return t.resample(time_key, options, op); });
}

Registry RegistryTimeSeriesAccessor::resample(std::string_view freq, pluss::subsp::stats::ts::ResampleOp op, std::int64_t step) const {
  return run_([&](const auto& t) { return t.resample(freq, op, step); });
}

Registry RegistryTimeSeriesAccessor::resample(const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::ResampleOp op) const {
  return run_([&](const auto& t) { return t.resample(options, op); });
}

Registry RegistryTimeSeriesAccessor::asfreq(std::string_view time_key, std::string_view freq, std::int64_t step, pluss::subsp::stats::ts::GapFillMode fill_mode, std::optional<double> constant, pluss::subsp::stats::ts::ResampleOp op) const {
  return run_([&](const auto& t) { return t.asfreq(time_key, freq, step, fill_mode, constant, op); });
}

Registry RegistryTimeSeriesAccessor::asfreq(std::string_view time_key, const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::GapFillMode fill_mode, std::optional<double> constant, pluss::subsp::stats::ts::ResampleOp op) const {
  return run_([&](const auto& t) { return t.asfreq(time_key, options, fill_mode, constant, op); });
}

Registry RegistryTimeSeriesAccessor::asfreq(std::string_view freq, std::int64_t step, pluss::subsp::stats::ts::GapFillMode fill_mode, std::optional<double> constant, pluss::subsp::stats::ts::ResampleOp op) const {
  return run_([&](const auto& t) { return t.asfreq(freq, step, fill_mode, constant, op); });
}

Registry RegistryTimeSeriesAccessor::asfreq(const pluss::Timeline::ResampleOptions& options, pluss::subsp::stats::ts::GapFillMode fill_mode, std::optional<double> constant, pluss::subsp::stats::ts::ResampleOp op) const {
  return run_([&](const auto& t) { return t.asfreq(options, fill_mode, constant, op); });
}

Registry RegistryTimeSeriesAccessor::insert_gaps(std::string_view time_key, std::string_view freq, std::int64_t step) const {
  return run_([&](const auto& t) { return t.insert_gaps(time_key, freq, step); });
}

Registry RegistryTimeSeriesAccessor::insert_gaps(std::string_view freq, std::int64_t step) const {
  return run_([&](const auto& t) { return t.insert_gaps(freq, step); });
}

Registry RegistryTimeSeriesAccessor::align_to(std::string_view time_key, const Slot& target_axis, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.align_to(time_key, slot_(target_axis), mode); });
}

Registry RegistryTimeSeriesAccessor::align_to(std::string_view time_key, const Slot& target_axis, pluss::table::TsAlignMode mode, pluss::table::TsReindexFill fill, std::optional<double> constant) const {
  return run_([&](const auto& t) { return t.align_to(time_key, slot_(target_axis), mode, fill, constant); });
}

Registry RegistryTimeSeriesAccessor::align_to(const Slot& target_axis, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.align_to(slot_(target_axis), mode); });
}

Registry RegistryTimeSeriesAccessor::align_to(const Slot& target_axis, pluss::table::TsAlignMode mode, pluss::table::TsReindexFill fill, std::optional<double> constant) const {
  return run_([&](const auto& t) { return t.align_to(slot_(target_axis), mode, fill, constant); });
}

Registry RegistryTimeSeriesAccessor::add(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.add(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::sub(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.sub(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::mul(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.mul(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::div(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.div(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::eq(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.eq(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::ne(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.ne(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::lt(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.lt(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::le(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.le(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::gt(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.gt(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::ge(const Registry& other, pluss::table::TsAlignMode mode) const {
  return run_([&](const auto& t) { return t.ge(registry_(other), mode); });
}

Registry RegistryTimeSeriesAccessor::calendar() const {
  return run_([&](const auto& t) { return t.calendar(); });
}

Registry RegistryTimeSeriesAccessor::calendar(std::string_view time_key) const {
  return run_([&](const auto& t) { return t.calendar(time_key); });
}

Registry RegistryTimeSeriesAccessor::lag_block(pluss::msharp::RangeView::Int lags) const {
  return run_([&](const auto& t) { return t.lag_block(lags); });
}

Registry RegistryTimeSeriesAccessor::rolling_block(pluss::msharp::RangeView::Int windows, const pluss::table::TsRollingBlockOptions& options) const {
  return run_([&](const auto& t) { return t.rolling_block(windows, options); });
}
// END generated: ts

RegistryTsWindowAccessor::RegistryTsWindowAccessor(RegistryTimeSeriesAccessor ts, std::string duration,
                                                   pluss::table::WindowClosure closure)
    : ts_(std::move(ts)), duration_(std::move(duration)), closure_(closure) {}

#define PLUSS_REGISTRY_TS_WINDOW(method)                                                                         \
  Registry RegistryTsWindowAccessor::method(std::string_view value_field) const {                                \
    return ts_.run_([&](const pluss::kindle::CatalogTimeSeriesAccessor& t) {                                     \
      return t.window(duration_, closure_).method(value_field);                                                  \
    });                                                                                                          \
  }
PLUSS_REGISTRY_TS_WINDOW(sum)
PLUSS_REGISTRY_TS_WINDOW(mean)
PLUSS_REGISTRY_TS_WINDOW(min)
PLUSS_REGISTRY_TS_WINDOW(max)
PLUSS_REGISTRY_TS_WINDOW(count)
#undef PLUSS_REGISTRY_TS_WINDOW

RegistryTsResampler::RegistryTsResampler(RegistryTimeSeriesAccessor ts, Make make)
    : ts_(std::move(ts)), make_(std::move(make)) {}

#define PLUSS_REGISTRY_TS_RESAMPLE(method, args)                                                                 \
  Registry RegistryTsResampler::method() const {                                                                 \
    return ts_.run_([&](const pluss::kindle::CatalogTimeSeriesAccessor& t) { return make_(t).method(args); });   \
  }
PLUSS_REGISTRY_TS_RESAMPLE(mean, )
PLUSS_REGISTRY_TS_RESAMPLE(sum, )
PLUSS_REGISTRY_TS_RESAMPLE(min, )
PLUSS_REGISTRY_TS_RESAMPLE(max, )
PLUSS_REGISTRY_TS_RESAMPLE(first, )
PLUSS_REGISTRY_TS_RESAMPLE(last, )
PLUSS_REGISTRY_TS_RESAMPLE(count, )
PLUSS_REGISTRY_TS_RESAMPLE(ffill, )
PLUSS_REGISTRY_TS_RESAMPLE(bfill, )
PLUSS_REGISTRY_TS_RESAMPLE(nearest, )
#undef PLUSS_REGISTRY_TS_RESAMPLE

Registry RegistryTsResampler::asfreq(std::optional<double> fill_value) const {
  return ts_.run_([&](const pluss::kindle::CatalogTimeSeriesAccessor& t) { return make_(t).asfreq(fill_value); });
}
