namespace {

std::vector<std::string> normalize_archive_keys(std::span<const std::string_view> keys) {
  std::vector<std::string> out;
  out.reserve(keys.size());
  std::unordered_set<std::string> seen;
  for (const auto key_sv : keys) {
    std::string key(key_sv);
    PLUSS_CHECK(!key.empty(), "Archive::keys: key cannot be empty");
    PLUSS_CHECK(seen.insert(key).second, "Archive::keys: duplicate key '" + key + "'");
    out.push_back(std::move(key));
  }
  return out;
}

} // namespace

ArchiveLabelAccessor Archive::label() const {
  return ArchiveLabelAccessor(*this);
}

Archive Archive::keys(std::span<const std::string_view> keys) const {
  const auto selected = normalize_archive_keys(keys);
  return map_catalogs([&](const Catalog& catalog) { return catalog.keys(selected); });
}

Archive Archive::keys(std::initializer_list<std::string_view> keys) const {
  return this->keys(std::span<const std::string_view>(keys.begin(), keys.size()));
}

ArchiveKeyAxisAccessor Archive::keyaxis() const {
  return ArchiveKeyAxisAccessor(*this);
}

ArchiveLabelAccessor::ArchiveLabelAccessor(Archive archive) : archive_(std::move(archive)) {}

bool ArchiveLabelAccessor::has() const {
  PLUSS_CHECK(archive_.defined(), "Archive::label: undefined handle");
  return archive_.impl_ref_().depth_labels_.has_value();
}

Stream ArchiveLabelAccessor::values() const {
  PLUSS_CHECK(archive_.defined(), "Archive::label: undefined handle");
  if (archive_.impl_ref_().depth_labels_.has_value()) return *archive_.impl_ref_().depth_labels_;
  std::vector<std::int64_t> positions(static_cast<std::size_t>(archive_.depth()));
  std::iota(positions.begin(), positions.end(), 0);
  return Stream(pluss::make_series(std::move(positions), {archive_.depth()}));
}

Archive ArchiveLabelAccessor::set(const Stream& labels) const {
  PLUSS_CHECK(archive_.defined(), "Archive::label: undefined handle");
  return Archive(archive_.impl_ref_().catalogs_, labels);
}

Archive ArchiveLabelAccessor::range() const {
  std::vector<std::int64_t> positions(static_cast<std::size_t>(archive_.depth()));
  std::iota(positions.begin(), positions.end(), 0);
  return set(Stream(pluss::make_series(std::move(positions), {archive_.depth()})));
}

Archive ArchiveLabelAccessor::reset() const {
  PLUSS_CHECK(archive_.defined(), "Archive::label: undefined handle");
  return Archive(archive_.impl_ref_().catalogs_, std::nullopt);
}

Archive ArchiveLabelAccessor::sort(bool ascending, bool nulls_last) const {
  PLUSS_CHECK(archive_.defined(), "Archive::label: undefined handle");
  std::vector<std::int64_t> idx(static_cast<std::size_t>(archive_.depth()));
  std::iota(idx.begin(), idx.end(), 0);

  if (archive_.impl_ref_().depth_labels_.has_value()) {
    const auto labels = archive_.impl_ref_().depth_labels_->to_shelf();
    std::stable_sort(idx.begin(), idx.end(), [&](std::int64_t a, std::int64_t b) {
      const auto cmp = pluss::table::detail::compare_rows(labels, a, b, nulls_last);
      return ascending ? (cmp < 0) : (cmp > 0);
    });
  } else if (!ascending) {
    std::reverse(idx.begin(), idx.end());
  }

  std::vector<Catalog> out;
  out.reserve(idx.size());
  for (const auto i : idx) out.push_back(archive_.impl_ref_().catalogs_[static_cast<std::size_t>(i)]);

  std::optional<Stream> out_labels = std::nullopt;
  if (archive_.impl_ref_().depth_labels_.has_value()) {
    out_labels = archive_.impl_ref_().depth_labels_->take(idx);
  }
  return Archive(std::move(out), std::move(out_labels));
}

Archive ArchiveLabelAccessor::align(const Stream& labels) const {
  PLUSS_CHECK(archive_.defined(), "Archive::label: undefined handle");
  PLUSS_CHECK(archive_.impl_ref_().depth_labels_.has_value(),
              "Archive::label().align: current archive has no depth labels");
  PLUSS_CHECK(labels.defined(), "Archive::label().align: labels are undefined");

  std::unordered_map<std::string, std::int64_t> pos;
  pos.reserve(static_cast<std::size_t>(archive_.depth()));
  for (std::int64_t i = 0; i < archive_.depth(); ++i) {
    const auto key = label_string_at(*archive_.impl_ref_().depth_labels_, i);
    // Match Atlas::align_depth: duplicate source labels resolve to their
    // first occurrence. Retaining emplace's existing value also avoids an
    // extra lookup during the depth alignment plan.
    pos.emplace(key, i);
  }

  std::vector<Catalog> out;
  out.reserve(static_cast<std::size_t>(labels.size()));
  for (std::int64_t i = 0; i < labels.size(); ++i) {
    const auto key = label_string_at(labels, i);
    const auto it = pos.find(key);
    PLUSS_CHECK(it != pos.end(), "Archive::label().align: label not found '" + key + "'", key, pluss::exception::map_keys(pos));
    out.push_back(archive_.impl_ref_().catalogs_[static_cast<std::size_t>(it->second)]);
  }
  return Archive(std::move(out), labels);
}

pluss::table::Shelf ArchiveLabelAccessor::label_index_() const {
  const auto labels = values().to_shelf();
  return labels.label().set(labels);
}

Stream ArchiveLabelAccessor::unite(const Stream& other) const {
  return Stream::from_shelf(label_index_().label().unite(other.to_shelf()));
}

Stream ArchiveLabelAccessor::intersect(const Stream& other) const {
  return Stream::from_shelf(label_index_().label().intersect(other.to_shelf()));
}

Stream ArchiveLabelAccessor::diff(const Stream& other) const {
  return Stream::from_shelf(label_index_().label().diff(other.to_shelf()));
}

Stream ArchiveLabelAccessor::symdiff(const Stream& other) const {
  return Stream::from_shelf(label_index_().label().symdiff(other.to_shelf()));
}

Stream ArchiveLabelAccessor::find(const Stream& targets) const {
  return Stream::from_shelf(label_index_().label().find(targets.to_shelf()));
}

Stream ArchiveLabelAccessor::pos(double value) const {
  return Stream::from_shelf(label_index_().label().pos(value));
}

Stream ArchiveLabelAccessor::pos(std::string_view value) const {
  return Stream::from_shelf(label_index_().label().pos(value));
}

Stream ArchiveLabelAccessor::slice(std::string_view start, std::string_view stop) const {
  return Stream::from_shelf(label_index_().label().slice(start, stop));
}

ArchiveKeyAxisAccessor::ArchiveKeyAxisAccessor(Archive archive) : archive_(std::move(archive)) {}

Archive ArchiveKeyAxisAccessor::like(std::string_view needle, bool case_sensitive) const {
  return archive_.map_catalogs([&](const Catalog& catalog) { return catalog.keyaxis().like(needle, case_sensitive); });
}

Archive ArchiveKeyAxisAccessor::match(std::string_view pattern) const {
  return archive_.map_catalogs([&](const Catalog& catalog) { return catalog.keyaxis().match(pattern); });
}

Archive ArchiveKeyAxisAccessor::series() const {
  return archive_.map_catalogs([](const Catalog& catalog) { return catalog.keyaxis().series(); });
}

Archive ArchiveKeyAxisAccessor::note() const {
  return archive_.map_catalogs([](const Catalog& catalog) { return catalog.keyaxis().note(); });
}

Archive ArchiveKeyAxisAccessor::timeline() const {
  return archive_.map_catalogs([](const Catalog& catalog) { return catalog.keyaxis().timeline(); });
}

Archive ArchiveKeyAxisAccessor::duration() const {
  return archive_.map_catalogs([](const Catalog& catalog) { return catalog.keyaxis().duration(); });
}

Archive ArchiveKeyAxisAccessor::prefix(std::string_view prefix) const {
  return archive_.map_catalogs([&](const Catalog& catalog) { return catalog.keyaxis().prefix(prefix); });
}

Archive ArchiveKeyAxisAccessor::suffix(std::string_view suffix) const {
  return archive_.map_catalogs([&](const Catalog& catalog) { return catalog.keyaxis().suffix(suffix); });
}

ArchiveKeyAccessor::ArchiveKeyAccessor(Archive archive, std::vector<std::string> keys)
    : archive_(std::move(archive)), keys_(std::move(keys)) {
  PLUSS_CHECK(archive_.defined(), "Archive::keys: undefined handle");
  if (archive_.empty()) return;
  PLUSS_CHECK(!keys_.empty(), "Archive::keys: at least one key is required");
  for (const auto& key : keys_) {
    PLUSS_CHECK(archive_.has(key), "Archive::keys: unknown key '" + key + "'");
  }
}

ArchiveCastAccessor ArchiveKeyAccessor::cast() const {
  return ArchiveCastAccessor(archive_, keys_, {});
}

ArchiveCastAccessor ArchiveKeyAccessor::cast(const pluss::table::ShelfCastOptions& options) const {
  return ArchiveCastAccessor(archive_, keys_, options);
}

Archive ArchiveKeyAccessor::fillnull(double value) const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).fillnull(value); });
}

Archive ArchiveKeyAccessor::fillnull(std::string_view value) const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).fillnull(value); });
}

Archive ArchiveKeyAccessor::fillnull(const pluss::Timeline& value) const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).fillnull(value); });
}

Archive ArchiveKeyAccessor::fillnull(const pluss::Duration& value) const {
  return map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keys_).fillnull(value);
  });
}

Archive ArchiveKeyAccessor::dropnull() const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).dropnull(); });
}

Archive ArchiveKeyAccessor::ffill() const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).ffill(); });
}

Archive ArchiveKeyAccessor::bfill() const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).bfill(); });
}

Archive ArchiveKeyAccessor::isnull() const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).isnull(); });
}

Archive ArchiveKeyAccessor::notnull() const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).notnull(); });
}

Archive ArchiveKeyAccessor::invalid() const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).invalid(); });
}

Archive ArchiveKeyAccessor::astype(pluss::codem::ScalarType dtype) const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).astype(dtype); });
}

Archive ArchiveKeyAccessor::distinct(DistinctOptions options) const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).distinct(options); });
}

Archive ArchiveKeyAccessor::freq(FreqOptions options) const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).freq(options); });
}

Archive ArchiveKeyAccessor::ndistinct(DistinctOptions options) const {
  return map_selected_([&](const Catalog& catalog) { return catalog.keys(keys_).ndistinct(options); });
}

ArchiveCastAccessor::ArchiveCastAccessor(Archive archive,
                                         std::vector<std::string> keys,
                                         pluss::table::ShelfCastOptions options)
    : keysel_(std::move(archive), std::move(keys)), options_(std::move(options)) {}

Archive ArchiveCastAccessor::series() const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).cast(options_).series(); });
}

Archive ArchiveCastAccessor::note() const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).cast(options_).note(); });
}

Archive ArchiveCastAccessor::timeline() const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).cast(options_).timeline(); });
}

Archive ArchiveCastAccessor::duration() const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).cast(options_).duration();
  });
}

ArchiveTimelineAccessor::ArchiveTimelineAccessor(Archive archive, std::vector<std::string> keys)
    : keysel_(std::move(archive), std::move(keys)) {}

#define PLUSS_ARCHIVE_TL_UNARY(method) \
  Archive ArchiveTimelineAccessor::method() const { \
    return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().method(); }); \
  }

PLUSS_ARCHIVE_TL_UNARY(isnat)
PLUSS_ARCHIVE_TL_UNARY(valid)
PLUSS_ARCHIVE_TL_UNARY(year)
PLUSS_ARCHIVE_TL_UNARY(month)
PLUSS_ARCHIVE_TL_UNARY(day)
PLUSS_ARCHIVE_TL_UNARY(hour)
PLUSS_ARCHIVE_TL_UNARY(minute)
PLUSS_ARCHIVE_TL_UNARY(second)
PLUSS_ARCHIVE_TL_UNARY(weekday)
PLUSS_ARCHIVE_TL_UNARY(yearday)
PLUSS_ARCHIVE_TL_UNARY(quarter)
PLUSS_ARCHIVE_TL_UNARY(week)
PLUSS_ARCHIVE_TL_UNARY(weekend)
PLUSS_ARCHIVE_TL_UNARY(month_start)
PLUSS_ARCHIVE_TL_UNARY(month_end)
PLUSS_ARCHIVE_TL_UNARY(leap)
PLUSS_ARCHIVE_TL_UNARY(weekday_name)
PLUSS_ARCHIVE_TL_UNARY(month_name)
PLUSS_ARCHIVE_TL_UNARY(iso)
PLUSS_ARCHIVE_TL_UNARY(date)
PLUSS_ARCHIVE_TL_UNARY(time)
PLUSS_ARCHIVE_TL_UNARY(utc)

#undef PLUSS_ARCHIVE_TL_UNARY

Archive ArchiveTimelineAccessor::fmt(std::string_view pattern) const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().fmt(pattern); });
}

Archive ArchiveTimelineAccessor::epoch(pluss::table::TimeUnit unit) const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().epoch(unit); });
}

Archive ArchiveTimelineAccessor::floor(std::string_view unit) const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().floor(unit); });
}

Archive ArchiveTimelineAccessor::ceil(std::string_view unit) const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().ceil(unit); });
}

Archive ArchiveTimelineAccessor::round(std::string_view unit) const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().round(unit); });
}

Archive ArchiveTimelineAccessor::shift(std::int64_t periods, std::string_view freq) const {
  return keysel_.map_selected_(
      [&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().shift(periods, freq); });
}

Archive ArchiveTimelineAccessor::period(std::string_view freq) const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().period(freq); });
}

Archive ArchiveTimelineAccessor::tz(std::string_view name) const {
  return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().tz(name); });
}

Archive ArchiveTimelineAccessor::localize(const pluss::table::TimelineLocalizeOptions& options) const {
  return keysel_.map_selected_(
      [&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).tl().localize(options); });
}

Archive ArchiveTimelineAccessor::span(const Stream& other,
                                      const pluss::table::TimelineSpanOptions& options) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).tl().span(other, options);
  });
}

Archive ArchiveTimelineAccessor::span(const Stream& other, pluss::table::TimeUnit unit) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).tl().span(other, unit);
  });
}

Archive ArchiveTimelineAccessor::span(const pluss::Timeline& other,
                                      const pluss::table::TimelineSpanOptions& options) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).tl().span(other, options);
  });
}

Archive ArchiveTimelineAccessor::span(const pluss::Timeline& other, pluss::table::TimeUnit unit) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).tl().span(other, unit);
  });
}


ArchiveTimeSeriesAccessor::ArchiveTimeSeriesAccessor(Archive archive, std::vector<std::string> keys)
    : keysel_(std::move(archive), std::move(keys)) {}

#define PLUSS_ARCHIVE_TS_PERIODS(method) \
  Archive ArchiveTimeSeriesAccessor::method(std::int64_t periods) const { \
    return keysel_.map_selected_([&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).ts().method(periods); }); \
  }

PLUSS_ARCHIVE_TS_PERIODS(returns)
PLUSS_ARCHIVE_TS_PERIODS(log_returns)
PLUSS_ARCHIVE_TS_PERIODS(diff)
PLUSS_ARCHIVE_TS_PERIODS(lag)
PLUSS_ARCHIVE_TS_PERIODS(lead)

#undef PLUSS_ARCHIVE_TS_PERIODS

Archive ArchiveTimeSeriesAccessor::rolling(std::int64_t window,
                                           pluss::table::WindowStatistic statistic,
                                           const pluss::table::WindowOptions& options) const {
  return keysel_.map_selected_(
      [&](const Catalog& catalog) { return catalog.keys(keysel_.keys_).ts().rolling(window, statistic, options); });
}

Archive ArchiveTimeSeriesAccessor::rolling(std::string_view duration,
                                           pluss::table::WindowStatistic statistic,
                                           const pluss::table::StatisticOptions& options,
                                           pluss::table::WindowClosure closure) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).ts().rolling(duration, statistic, options, closure);
  });
}

Archive ArchiveTimeSeriesAccessor::expanding(pluss::table::WindowStatistic statistic,
                                             const pluss::table::StatisticOptions& options) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).ts().expanding(statistic, options);
  });
}

Archive ArchiveTimeSeriesAccessor::ewm(double alpha,
                                       pluss::table::WindowStatistic statistic,
                                       bool adjusted, bool bias_corrected,
                                       std::int64_t min_count, bool ignore_nulls) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).ts().ewm(
        alpha, statistic, adjusted, bias_corrected, min_count, ignore_nulls);
  });
}

Archive ArchiveTimeSeriesAccessor::fill_gaps(pluss::subsp::stats::ts::GapFillMode mode,
                                             std::optional<double> constant) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).ts().fill_gaps(mode, constant);
  });
}

Archive ArchiveTimeSeriesAccessor::sort(bool ascending, bool nulls_last) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).ts().sort(ascending, nulls_last);
  });
}

ArchiveTsResampler ArchiveTimeSeriesAccessor::resample(std::string_view freq, std::int64_t step) const {
  return ArchiveTsResampler(keysel_.archive_, keysel_.keys_, std::string(freq), step);
}

Archive ArchiveTimeSeriesAccessor::asfreq(
    std::string_view freq, std::int64_t step,
    pluss::subsp::stats::ts::GapFillMode fill_mode,
    std::optional<double> constant, pluss::subsp::stats::ts::ResampleOp op) const {
  return keysel_.map_selected_([&](const Catalog& catalog) {
    return catalog.keys(keysel_.keys_).ts().asfreq(freq, step, fill_mode, constant, op);
  });
}

ArchiveTsResampler::ArchiveTsResampler(Archive archive, std::vector<std::string> keys,
                                       std::string freq, std::int64_t step)
    : archive_(std::move(archive)), keys_(std::move(keys)),
      freq_(std::move(freq)), step_(step) {
  PLUSS_CHECK(archive_.defined(), "Archive::ts().resample: archive is undefined");
  PLUSS_CHECK(!freq_.empty(), "Archive::ts().resample: freq cannot be empty");
  PLUSS_CHECK(step_ > 0, "Archive::ts().resample: step must be positive");
}

Archive ArchiveTsResampler::aggregate_(pluss::subsp::stats::ts::ResampleOp op) const {
  return archive_.map_catalogs([&](const Catalog& catalog) {
    return catalog.keys(keys_).ts().resample(freq_, op, step_);
  });
}

Archive ArchiveTsResampler::mean() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Mean); }
Archive ArchiveTsResampler::sum() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Sum); }
Archive ArchiveTsResampler::min() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Min); }
Archive ArchiveTsResampler::max() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Max); }
Archive ArchiveTsResampler::first() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::First); }
Archive ArchiveTsResampler::last() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Last); }
Archive ArchiveTsResampler::count() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Count); }

Archive ArchiveTsResampler::asfreq(std::optional<double> fill_value) const {
  return archive_.map_catalogs([&](const Catalog& catalog) {
    return catalog.keys(keys_).ts().resample(freq_, step_).asfreq(fill_value);
  });
}

Archive ArchiveTsResampler::ffill() const {
  return archive_.map_catalogs([&](const Catalog& catalog) {
    return catalog.keys(keys_).ts().resample(freq_, step_).ffill();
  });
}

Archive ArchiveTsResampler::bfill() const {
  return archive_.map_catalogs([&](const Catalog& catalog) {
    return catalog.keys(keys_).ts().resample(freq_, step_).bfill();
  });
}

Archive ArchiveTsResampler::nearest() const {
  return archive_.map_catalogs([&](const Catalog& catalog) {
    return catalog.keys(keys_).ts().resample(freq_, step_).nearest();
  });
}

ArchivePlotAccessor Archive::plot() const {
  return ArchivePlotAccessor(*this);
}

ArchivePlotAccessor Archive::plot(const KeySelection& keys) const {
  ArchivePlotOptions options;
  options.keys = keys;
  return ArchivePlotAccessor(*this, std::move(options));
}

ArchivePlotAccessor Archive::plot(const ArchivePlotOptions& options) const {
  return ArchivePlotAccessor(*this, options);
}

ArchivePlotAccessor::ArchivePlotAccessor(Archive archive, ArchivePlotOptions options)
    : archive_(std::move(archive)), options_(std::move(options)) {
  pluss::table::detail::reject_feature_selection_for_keys(options_.figure.selection(), "Archive::plot", "Archive");
}

namespace {

// The words an Archive plot uses in its errors: keys and catalogs, never features and frames.
pluss::table::AtlasPlotWords archive_plot_words() {
  pluss::table::AtlasPlotWords words;
  words.where = "Archive::plot()";
  words.selection = pluss::table::detail::key_selection_words;
  words.selection.container = "archive";
  words.container = "archive";
  words.slice = "catalog";
  words.slices = "catalogs";
  words.rows = "records";
  return words;
}

pluss::table::FeatureSelection archive_as_selection(const KeySelection& keys) {
  return pluss::table::FeatureSelection{keys.all_keys, keys.include_keys, keys.exclude_keys};
}

// An Archive carries a key only when every one of its catalogs does.
std::vector<std::string> archive_available_keys(const Archive& archive) {
  std::vector<std::string> out;
  for (const auto& key : archive.catalog(0).keys()) {
    if (archive.has(key)) out.push_back(key);
  }
  return out;
}

std::vector<std::string> archive_any_keys(const Archive& archive) {
  std::vector<std::string> out;
  std::unordered_set<std::string> seen;
  for (const auto& catalog : archive.catalogs()) {
    for (const auto& key : catalog.keys()) {
      if (seen.insert(key).second) out.push_back(key);
    }
  }
  return out;
}

// Keys named to a plot must exist in the archive: say which one is not there, the closest key and the
// keys it does have.
void archive_require_keys(const Archive& archive, std::span<const std::string_view> keys, std::string_view method) {
  const std::string where = std::string("Archive::plot().") + std::string(method);
  PLUSS_CHECK(!archive.empty(), where + ": the archive has no catalogs to draw");
  std::vector<std::string> available;
  for (const auto key : keys) {
    if (archive.has(key)) continue;
    if (available.empty()) available = archive_available_keys(archive);
    PLUSS_FAIL(where + ": unknown key '" + std::string(key) + "'." +
               pluss::pl::flash::detail::closest_name_hint(std::string(key), available) + " Available keys = " +
               pluss::pl::flash::detail::column_name_list(available) + ". Fix the spelling or remove '" +
               std::string(key) + "'.");
  }
}

void archive_require_keys(const Archive& archive, std::initializer_list<std::string_view> keys, std::string_view method) {
  archive_require_keys(archive, std::span<const std::string_view>(keys.begin(), keys.size()), method);
}

pluss::table::AtlasDepthComparePlotOptions archive_to_atlas(const ArchiveDepthComparePlotOptions& o) {
  pluss::table::AtlasDepthComparePlotOptions out;
  out.statistic = o.statistic;
  out.show_grid = o.show_grid;
  out.line_width = o.line_width;
  out.max_features = o.max_keys;
  out.features = archive_as_selection(o.keys);
  return out;
}

pluss::table::AtlasDepthFacetPlotOptions archive_to_atlas(const ArchiveDepthFacetPlotOptions& o) {
  pluss::table::AtlasDepthFacetPlotOptions out;
  out.statistic = o.statistic;
  out.show_grid = o.show_grid;
  out.rows = o.rows;
  out.cols = o.cols;
  out.grid_gap_x = o.grid_gap_x;
  out.grid_gap_y = o.grid_gap_y;
  out.max_features = o.max_keys;
  out.features = archive_as_selection(o.keys);
  return out;
}

pluss::pl::flash::TriplotOptions archive_to_flash(const ArchiveTriplotPlotOptions& o) {
  pluss::pl::flash::TriplotOptions out;
  out.kind = o.kind;
  out.labels = o.labels;
  out.max_features = o.max_keys;
  out.max_panels = o.max_panels;
  out.rows = o.rows;
  out.cols = o.cols;
  out.max_points = o.max_points;
  out.ridge_levels = o.ridge_levels;
  out.show_grid = o.show_grid;
  out.auto_size = o.auto_size;
  out.min_width = o.min_width;
  out.min_height = o.min_height;
  out.cell_width = o.cell_width;
  out.cell_height = o.cell_height;
  out.outer_pad_x = o.outer_pad_x;
  out.outer_pad_y = o.outer_pad_y;
  out.grid_gap_x = o.grid_gap_x;
  out.grid_gap_y = o.grid_gap_y;
  return out;
}

pluss::table::AtlasPlotOptions archive_to_atlas(const ArchivePlotOptions& o) {
  pluss::table::AtlasPlotOptions out;
  out.figure = o.figure;
  out.figure.all_features = o.keys.all_keys;
  out.figure.include_features = o.keys.include_keys;
  out.figure.exclude_features = o.keys.exclude_keys;
  out.frames = o.frames;
  out.depth_axis = o.depth_axis;
  out.depth_alignment = o.depth_alignment;
  out.surface = o.surface;
  out.wireframe = o.wireframe;
  out.cloud3 = o.cloud3;
  out.depth = o.depth;
  out.depth_compare = archive_to_atlas(o.depth_compare);
  out.depth_facet = archive_to_atlas(o.depth_facet);
  out.depth_rolling = o.depth_rolling;
  out.triplot = archive_to_flash(o.triplot);
  return out;
}

// Archive is the ragged-capable depth stack. Atlas is the strict cube. Plotting
// should therefore not force Archive through Atlas construction just to reuse
// the shared plot kernels, because strict Atlas validation rejects exactly the
// unequal-depth row counts Archive exists to carry.
//
// Instead, build the raw tabelized frames per catalog here and hand them
// directly to AtlasPlotAccessor, which already owns the actual rendering logic
// and now supports ragged frame lengths for surface/wireframe/cloud3/depth*
// style operations. The accessor is given the Archive's own words, so every
// message it raises speaks of keys and catalogs.
std::vector<pluss::table::DataFrame> archive_tabelized_frames(
    const Archive& archive, const TabelizePolicy& alignment) {
  const auto& catalogs = archive.catalogs();
  std::vector<pluss::table::DataFrame> frames(catalogs.size());
  std::transform(
      catalogs.begin(),
      catalogs.end(),
      frames.begin(),
      [&](const Catalog& catalog) { return catalog.tabelize(alignment); });
  return frames;
}

std::optional<pluss::table::Shelf> archive_depth_labels_as_shelf(const Archive& archive) {
  if (!archive.label().has()) return std::nullopt;
  return archive.label().values().to_shelf();
}

pluss::table::AtlasPlotAccessor archive_plot_accessor(const Archive& archive, const ArchivePlotOptions& options) {
  auto frames = archive_tabelized_frames(archive, options.catalog_alignment);
  return pluss::table::AtlasPlotAccessor(std::move(frames), archive_depth_labels_as_shelf(archive),
                                         archive_to_atlas(options), archive_plot_words());
}

// A missing whole key is different from an absent entry within a Catalog.
// The explicit Gap policy preserves the depth slice and supplies a numeric
// nonfinite column only to the temporary plotting frames; the Archive is not
// changed. Every plot kernel then sees the same depth axis and an empty mark
// where that key did not exist.
pluss::table::AtlasPlotAccessor archive_plot_accessor_with_gaps(
    const Archive& archive, std::span<const std::string_view> requested,
    const ArchivePlotOptions& options, std::string_view method) {
  const std::string where = std::string("Archive::plot().") + std::string(method);
  PLUSS_CHECK(!archive.empty(), where + ": the archive has no catalogs to draw");
  std::vector<std::string> available;
  for (const auto key : requested) {
    const bool present = std::any_of(archive.catalogs().begin(), archive.catalogs().end(),
                                     [&](const auto& catalog) { return catalog.get(key).has_value(); });
    if (present) continue;
    if (available.empty()) available = archive_any_keys(archive);
    PLUSS_FAIL(where + ": unknown key '" + std::string(key) + "'." +
               pluss::pl::flash::detail::closest_name_hint(std::string(key), available) + " Available keys = " +
               pluss::pl::flash::detail::column_name_list(available) + ".");
  }
  std::vector<pluss::table::DataFrame> frames;
  frames.reserve(archive.catalogs().size());
  for (const auto& catalog : archive.catalogs()) {
    if (requested.empty()) {
      frames.push_back(catalog.tabelize(options.catalog_alignment));
      continue;
    }
    std::vector<std::string_view> present;
    present.reserve(requested.size());
    for (const auto key : requested) {
      if (catalog.get(key).has_value()) present.push_back(key);
    }
    // If none of the named keys exist here, the Catalog's own entry domain
    // determines the length and labels of the empty plot slice.
    frames.push_back(present.empty() ? catalog.tabelize(options.catalog_alignment)
                                     : catalog.keys(present).tabelize(options.catalog_alignment));
  }
  std::vector<std::string> wanted;
  if (!requested.empty()) {
    wanted.reserve(requested.size());
    for (const auto key : requested) wanted.emplace_back(key);
  } else {
    std::unordered_set<std::string> seen;
    for (const auto& frame : frames) {
      for (const auto& key : frame.feataxis().series().features()) {
        if (seen.insert(key).second) wanted.push_back(key);
      }
    }
  }

  for (const auto& key : wanted) {
    const bool present = std::any_of(frames.begin(), frames.end(),
                                     [&](const auto& frame) { return frame.get(key).has_value(); });
    if (!present) {
      if (available.empty()) available = archive_any_keys(archive);
      PLUSS_FAIL(where + ": unknown key '" + key + "'." +
                 pluss::pl::flash::detail::closest_name_hint(key, available) + " Available keys = " +
                 pluss::pl::flash::detail::column_name_list(available) + ".");
    }
    for (auto& frame : frames) {
      if (frame.get(key).has_value()) continue;
      const auto count = static_cast<std::size_t>(frame.ncases());
      const auto nan = std::numeric_limits<double>::quiet_NaN();
      frame = frame.assign(key, pluss::table::Shelf(pluss::make_series(std::vector<double>(count, nan))));
    }
  }
  return pluss::table::AtlasPlotAccessor(std::move(frames), archive_depth_labels_as_shelf(archive),
                                         archive_to_atlas(options), archive_plot_words());
}

pluss::table::AtlasPlotAccessor archive_plot_accessor_scoped(const Archive& archive,
                                                             std::span<const std::string_view> keys,
                                                             const ArchivePlotOptions& options,
                                                             std::string_view method) {
  if (options.depth_alignment.missing_key == pluss::mic::Policy::PlotMissingKey::Gap)
    return archive_plot_accessor_with_gaps(archive, keys, options, method);
  archive_require_keys(archive, keys, method);
  return archive_plot_accessor(archive.keys(keys), options);
}

pluss::table::AtlasPlotAccessor archive_plot_accessor_scoped(const Archive& archive,
                                                             std::initializer_list<std::string_view> keys,
                                                             const ArchivePlotOptions& options,
                                                             std::string_view method) {
  return archive_plot_accessor_scoped(archive, std::span<const std::string_view>(keys.begin(), keys.size()), options, method);
}

// Named keys scope the archive to just those keys; with none named the selection resolves over every key.
pluss::table::AtlasPlotAccessor archive_plot_accessor_for(const Archive& archive,
                                                          pluss::msharp::RangeView::Of<std::string_view> keys,
                                                          const ArchivePlotOptions& options,
                                                          std::string_view method) {
  if (keys.size() == 0) {
    PLUSS_CHECK(!archive.empty(), std::string("Archive::plot().") + std::string(method) + ": the archive has no catalogs to draw");
    if (options.depth_alignment.missing_key == pluss::mic::Policy::PlotMissingKey::Gap)
      return archive_plot_accessor_with_gaps(archive, {}, options, method);
    return archive_plot_accessor(archive, options);
  }
  return archive_plot_accessor_scoped(archive, std::span<const std::string_view>(keys.data(), keys.size()), options, method);
}

} // namespace

CatalogPlotAccessor ArchivePlotAccessor::frames(std::int64_t frame_index) const {
  return archive_.catalog(frame_index).plot(options_.keys, options_.figure);
}

pluss::pl::Studio ArchivePlotAccessor::frames(pluss::msharp::RangeView::Int frame_indices,
                                              std::string_view y_key) const {
  return archive_plot_accessor_scoped(archive_, {y_key}, options_, "frames").frames(frame_indices, y_key);
}

pluss::pl::Studio ArchivePlotAccessor::frames(pluss::msharp::RangeView::Int frame_indices,
                                              std::string_view y_key,
                                              const pluss::table::AtlasFramesPlotOptions& options) const {
  return archive_plot_accessor_scoped(archive_, {y_key}, options_, "frames").frames(frame_indices, y_key, options);
}

pluss::pl::Studio ArchivePlotAccessor::frames(pluss::msharp::RangeView::Int frame_indices,
                                              std::string_view x_key,
                                              std::string_view y_key) const {
  return archive_plot_accessor_scoped(archive_, {y_key, x_key}, options_, "frames").frames(frame_indices, x_key, y_key);
}

pluss::pl::Studio ArchivePlotAccessor::frames(pluss::msharp::RangeView::Int frame_indices,
                                              std::string_view x_key,
                                              std::string_view y_key,
                                              const pluss::table::AtlasFramesPlotOptions& options) const {
  return archive_plot_accessor_scoped(archive_, {y_key, x_key}, options_, "frames")
      .frames(frame_indices, x_key, y_key, options);
}

pluss::pl::Studio ArchivePlotAccessor::surface(std::string_view key) const {
  return archive_plot_accessor_scoped(archive_, {key}, options_, "surface").surface(key);
}

pluss::pl::Studio ArchivePlotAccessor::surface(std::string_view key,
                                               const pluss::table::Surface3DPlotOptions& options) const {
  return archive_plot_accessor_scoped(archive_, {key}, options_, "surface").surface(key, options);
}

pluss::pl::Studio ArchivePlotAccessor::wireframe(std::string_view key) const {
  return archive_plot_accessor_scoped(archive_, {key}, options_, "wireframe").wireframe(key);
}

pluss::pl::Studio ArchivePlotAccessor::wireframe(std::string_view key,
                                                 const pluss::table::Wireframe3DPlotOptions& options) const {
  return archive_plot_accessor_scoped(archive_, {key}, options_, "wireframe").wireframe(key, options);
}

pluss::pl::Studio ArchivePlotAccessor::cloud3(std::string_view x_key,
                                              std::string_view y_key,
                                              std::string_view z_key) const {
  return archive_plot_accessor_scoped(archive_, {x_key, y_key, z_key}, options_, "cloud3").cloud3(x_key, y_key, z_key);
}

pluss::pl::Studio ArchivePlotAccessor::cloud3(std::string_view x_key,
                                              std::string_view y_key,
                                              std::string_view z_key,
                                              const pluss::table::Scatter3DPlotOptions& options) const {
  return archive_plot_accessor_scoped(archive_, {x_key, y_key, z_key}, options_, "cloud3")
      .cloud3(x_key, y_key, z_key, options);
}

pluss::pl::Studio ArchivePlotAccessor::depth(std::string_view key) const {
  return archive_plot_accessor_scoped(archive_, {key}, options_, "depth").depth(key);
}

pluss::pl::Studio ArchivePlotAccessor::depth(std::string_view key,
                                             const pluss::table::AtlasDepthPlotOptions& options) const {
  return archive_plot_accessor_scoped(archive_, {key}, options_, "depth").depth(key, options);
}

pluss::pl::Studio ArchivePlotAccessor::depth_compare(pluss::msharp::RangeView::Of<std::string_view> keys) const {
  return depth_compare(keys, options_.depth_compare);
}

pluss::pl::Studio ArchivePlotAccessor::depth_compare(pluss::msharp::RangeView::Of<std::string_view> keys,
                                                     const ArchiveDepthComparePlotOptions& options) const {
  return archive_plot_accessor_for(archive_, keys, options_, "depth_compare")
      .depth_compare(keys, archive_to_atlas(options));
}

pluss::pl::Studio ArchivePlotAccessor::depth_compare(const ArchiveDepthComparePlotOptions& options) const {
  return depth_compare(pluss::msharp::RangeView::Of<std::string_view>{}, options);
}

pluss::pl::Studio ArchivePlotAccessor::depth_facet(pluss::msharp::RangeView::Of<std::string_view> keys) const {
  return depth_facet(keys, options_.depth_facet);
}

pluss::pl::Studio ArchivePlotAccessor::depth_facet(pluss::msharp::RangeView::Of<std::string_view> keys,
                                                   const ArchiveDepthFacetPlotOptions& options) const {
  return archive_plot_accessor_for(archive_, keys, options_, "depth_facet")
      .depth_facet(keys, archive_to_atlas(options));
}

pluss::pl::Studio ArchivePlotAccessor::depth_facet(const ArchiveDepthFacetPlotOptions& options) const {
  return depth_facet(pluss::msharp::RangeView::Of<std::string_view>{}, options);
}

pluss::pl::Studio ArchivePlotAccessor::depth_rolling(std::string_view key) const {
  return archive_plot_accessor_scoped(archive_, {key}, options_, "depth_rolling").depth_rolling(key);
}

pluss::pl::Studio ArchivePlotAccessor::depth_rolling(
    std::string_view key,
    const pluss::table::AtlasDepthRollingPlotOptions& options) const {
  return archive_plot_accessor_scoped(archive_, {key}, options_, "depth_rolling").depth_rolling(key, options);
}

pluss::pl::Studio ArchivePlotAccessor::triplot() const {
  return triplot(pluss::msharp::RangeView::Of<std::string_view>{}, options_.triplot);
}

pluss::pl::Studio ArchivePlotAccessor::triplot(const ArchiveTriplotPlotOptions& options) const {
  return triplot(pluss::msharp::RangeView::Of<std::string_view>{}, options);
}

pluss::pl::Studio ArchivePlotAccessor::triplot(pluss::msharp::RangeView::Of<std::string_view> keys) const {
  return triplot(keys, options_.triplot);
}

pluss::pl::Studio ArchivePlotAccessor::triplot(pluss::msharp::RangeView::Of<std::string_view> keys,
                                               const ArchiveTriplotPlotOptions& options) const {
  const auto accessor = archive_plot_accessor_for(archive_, keys, options_, "triplot");
  if (keys.size() == 0) return accessor.triplot(archive_as_selection(options.keys), archive_to_flash(options));
  return accessor.triplot(keys, archive_to_flash(options));
}
