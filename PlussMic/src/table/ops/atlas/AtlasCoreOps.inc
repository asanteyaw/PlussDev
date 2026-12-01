Atlas::Atlas(std::vector<DataFrame> frames, std::optional<Shelf> axis0_labels)
    : impl_(pluss::msharp::make_intrusive<detail::AtlasImpl>(std::move(frames), std::move(axis0_labels))) {}

Atlas::Atlas() = default;

Atlas::Atlas(pluss::msharp::intrusive_ptr<detail::AtlasImpl> impl) : impl_(std::move(impl)) {}

Atlas::Atlas(const Atlas& other) = default;
Atlas::Atlas(Atlas&& other) noexcept = default;
Atlas& Atlas::operator=(const Atlas& other) = default;
Atlas& Atlas::operator=(Atlas&& other) noexcept = default;
Atlas::~Atlas() = default;

bool Atlas::defined() const noexcept { return static_cast<bool>(impl_); }
bool Atlas::unique() const noexcept { return impl_.unique(); }
bool Atlas::empty() const {
  if (!defined()) {
    return true;
  }
  return depth() == 0;
}

const detail::AtlasImpl& Atlas::impl_ref_() const {
  PLUSS_CHECK(defined(), "Atlas: undefined handle");
  return *impl_;
}

std::int64_t Atlas::depth() const { return static_cast<std::int64_t>(impl_ref_().frames_.size()); }
std::int64_t Atlas::ncases() const { return impl_ref_().nrows_; }
std::int64_t Atlas::nfeatures() const { return impl_ref_().ncols_; }

const std::vector<std::string>& Atlas::column_names() const { return impl_ref_().names_; }
const std::optional<Shelf>& Atlas::axis0_labels() const { return impl_ref_().axis0_labels_; }
const std::vector<DataFrame>& Atlas::frames() const { return impl_ref_().frames_; }

DataFrame Atlas::frame(std::int64_t index) const {
  const auto& src = impl_ref_();
  const auto idx = normalize_index(index, static_cast<std::int64_t>(src.frames_.size()));
  return src.frames_[static_cast<std::size_t>(idx)];
}

DataFrame Atlas::dloc(std::int64_t index) const {
  return frame(index);
}

Atlas Atlas::features(std::string_view feature) const {
  const auto single = std::array<std::string_view, 1>{feature};
  return features(pluss::msharp::RangeView::Of<std::string_view>(
      std::span<const std::string_view>(single.data(), single.size())));
}

Atlas Atlas::features(std::initializer_list<std::string_view> features) const {
  return this->features(pluss::msharp::RangeView::Of<std::string_view>(features));
}

Atlas Atlas::features(pluss::msharp::RangeView::Of<std::string_view> features) const {
  PLUSS_CHECK(features.size() > 0, "Atlas::features: expected at least one feature");
  std::vector<DataFrame> frames;
  frames.reserve(static_cast<std::size_t>(depth()));
  for (const auto& frame : impl_ref_().frames_) {
    frames.push_back(frame.features(features));
  }
  return Atlas(std::move(frames), axis0_labels());
}

AtlasLabelAccessor Atlas::label() const {
  return AtlasLabelAccessor(*this);
}

AtlasLabelAccessor::AtlasLabelAccessor(Atlas atlas)
    : atlas_(std::move(atlas)) {
  PLUSS_CHECK(atlas_.defined(), "Atlas::label: atlas is undefined");
}

Shelf AtlasLabelAccessor::values() const {
  const auto& src = atlas_.impl_ref_();
  if (src.axis0_labels_.has_value()) {
    return *src.axis0_labels_;
  }
  return default_depth_labels_(atlas_.depth());
}

bool AtlasLabelAccessor::has() const {
  return atlas_.impl_ref_().axis0_labels_.has_value();
}

Atlas AtlasLabelAccessor::set(const Shelf& labels) const {
  return atlas_.relabel_depth(labels);
}

Atlas AtlasLabelAccessor::range() const {
  return set(default_depth_labels_(atlas_.depth()));
}

Atlas AtlasLabelAccessor::reset() const {
  return Atlas(atlas_.impl_ref_().reframe(atlas_.impl_ref_().frames_, std::nullopt));
}

Atlas AtlasLabelAccessor::sort(bool ascending, bool nulls_last) const {
  return atlas_.sort_depth(ascending, nulls_last);
}

Atlas AtlasLabelAccessor::align(const Shelf& labels) const {
  return atlas_.align_depth(labels);
}

Shelf AtlasLabelAccessor::label_index_() const {
  const auto labels = values();
  return labels.label().set(labels);
}

Shelf AtlasLabelAccessor::unite(const Shelf& other) const {
  return label_index_().label().unite(other);
}

Shelf AtlasLabelAccessor::intersect(const Shelf& other) const {
  return label_index_().label().intersect(other);
}

Shelf AtlasLabelAccessor::diff(const Shelf& other) const {
  return label_index_().label().diff(other);
}

Shelf AtlasLabelAccessor::symdiff(const Shelf& other) const {
  return label_index_().label().symdiff(other);
}

Shelf AtlasLabelAccessor::find(const Shelf& targets) const {
  return label_index_().label().find(targets);
}

Shelf AtlasLabelAccessor::pos(double value) const {
  return label_index_().label().pos(value);
}

Shelf AtlasLabelAccessor::pos(std::string_view value) const {
  return label_index_().label().pos(value);
}

Shelf AtlasLabelAccessor::slice(std::string_view start, std::string_view stop) const {
  return label_index_().label().slice(start, stop);
}

DataFrame Atlas::squeeze() const {
  const auto d = depth();
  PLUSS_CHECK(d == 1, "Atlas::squeeze requires depth == 1");
  return frame(0);
}

AtlasTsAccessor Atlas::ts() const {
  return AtlasTsAccessor(*this, {});
}

AtlasTimelineAccessor Atlas::tl() const {
  return AtlasTimelineAccessor(*this, {});
}

AtlasTimelineAccessor::AtlasTimelineAccessor(Atlas atlas, std::vector<std::string> features)
    : atlas_(std::move(atlas)),
      features_(std::move(features)) {
  PLUSS_CHECK(atlas_.defined(), "Atlas::tl: atlas is undefined");
}

AtlasTsAccessor::AtlasTsAccessor(Atlas atlas, std::vector<std::string> features)
    : atlas_(std::move(atlas)),
      features_(std::move(features)) {
  PLUSS_CHECK(atlas_.defined(), "Atlas::ts: atlas is undefined");
}

AtlasTsResampler::AtlasTsResampler(Atlas atlas,
                                   std::vector<std::string> features,
                                   std::string freq,
                                   std::int64_t step)
    : atlas_(std::move(atlas)),
      features_(std::move(features)),
      freq_(std::move(freq)),
      step_(step) {
  PLUSS_CHECK(atlas_.defined(), "Atlas::ts().resample: atlas is undefined");
  PLUSS_CHECK(!freq_.empty(), "Atlas::ts().resample: freq cannot be empty");
  PLUSS_CHECK(step_ > 0, "Atlas::ts().resample: step must be positive");
}

Atlas AtlasTimelineAccessor::map_(
    const std::function<DataFrame(const DataFrame&)>& fn,
    std::string_view op) const {
  PLUSS_CHECK(static_cast<bool>(fn), std::string(op) + ": callback is empty");
  return atlas_.map_frames(fn);
}

namespace {

std::vector<std::string_view> atlas_tl_feature_views_(const std::vector<std::string>& features) {
  std::vector<std::string_view> views;
  views.reserve(features.size());
  for (const auto& feature : features) {
    views.push_back(feature);
  }
  return views;
}

std::vector<std::string_view> atlas_ts_feature_views_(const std::vector<std::string>& features) {
  std::vector<std::string_view> views;
  views.reserve(features.size());
  for (const auto& feature : features) {
    views.push_back(feature);
  }
  return views;
}

DataFrameTimelineAccessor atlas_frame_tl_(const DataFrame& frame, const std::vector<std::string>& features) {
  const auto views = atlas_tl_feature_views_(features);
  if (views.empty()) {
    return frame.tl();
  }
  return frame.features(pluss::msharp::RangeView::Of<std::string_view>(views)).tl();
}

DataFrameTsAccessor atlas_frame_ts_(const DataFrame& frame, const std::vector<std::string>& features) {
  const auto views = atlas_ts_feature_views_(features);
  if (views.empty()) {
    return frame.ts();
  }
  return frame.features(pluss::msharp::RangeView::Of<std::string_view>(views)).ts();
}

} // namespace

Atlas AtlasTsAccessor::map_(
    const std::function<DataFrame(const DataFrame&)>& fn,
    std::string_view op) const {
  PLUSS_CHECK(static_cast<bool>(fn), std::string(op) + ": callback is empty");
  return atlas_.map_frames(fn);
}

#define PLUSS_ATLAS_TS_PERIOD(method_name)                                      \
  Atlas AtlasTsAccessor::method_name(std::int64_t periods) const {              \
    return map_([this, periods](const DataFrame& frame) {                       \
      return atlas_frame_ts_(frame, features_).method_name(periods);            \
    }, "Atlas::ts()." #method_name);                                            \
  }

PLUSS_ATLAS_TS_PERIOD(returns)
PLUSS_ATLAS_TS_PERIOD(log_returns)
PLUSS_ATLAS_TS_PERIOD(diff)
PLUSS_ATLAS_TS_PERIOD(lag)
PLUSS_ATLAS_TS_PERIOD(lead)

#undef PLUSS_ATLAS_TS_PERIOD

Atlas AtlasTsAccessor::rolling(
    std::int64_t window,
    WindowStatistic statistic,
    const WindowOptions& options) const {
  return map_([this, window, statistic, options](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).rolling(window, statistic, options);
  }, "Atlas::ts().rolling");
}

Atlas AtlasTsAccessor::rolling(
    std::string_view duration,
    WindowStatistic statistic,
    const StatisticOptions& options,
    WindowClosure closure) const {
  const auto owned_duration = std::string(duration);
  return map_([this, owned_duration, statistic, options, closure](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).rolling(owned_duration, statistic, options, closure);
  }, "Atlas::ts().rolling");
}

Atlas AtlasTsAccessor::expanding(
    WindowStatistic statistic,
    const StatisticOptions& options) const {
  return map_([this, statistic, options](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).expanding(statistic, options);
  }, "Atlas::ts().expanding");
}

Atlas AtlasTsAccessor::ewm(
    double alpha,
    WindowStatistic statistic,
    bool adjusted,
    bool bias_corrected,
    std::int64_t min_count,
    bool ignore_nulls) const {
  return map_([this, alpha, statistic, adjusted, bias_corrected, min_count, ignore_nulls](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_)
        .ewm(alpha, statistic, adjusted, bias_corrected, min_count, ignore_nulls);
  }, "Atlas::ts().ewm");
}

Atlas AtlasTsAccessor::fill_gaps(
    pluss::subsp::stats::ts::GapFillMode mode,
    std::optional<double> constant) const {
  return map_([this, mode, constant](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).fill_gaps(mode, constant);
  }, "Atlas::ts().fill_gaps");
}

Atlas AtlasTsAccessor::sort(bool ascending, bool nulls_last) const {
  return map_([this, ascending, nulls_last](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).sort(ascending, nulls_last);
  }, "Atlas::ts().sort");
}

AtlasTsResampler AtlasTsAccessor::resample(std::string_view freq, std::int64_t step) const {
  return AtlasTsResampler(atlas_, features_, std::string(freq), step);
}

Atlas AtlasTsAccessor::asfreq(std::string_view freq,
                              std::int64_t step,
                              pluss::subsp::stats::ts::GapFillMode fill_mode,
                              std::optional<double> constant,
                              pluss::subsp::stats::ts::ResampleOp op) const {
  return map_([this, freq, step, fill_mode, constant, op](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).asfreq(freq, step, fill_mode, constant, op);
  }, "Atlas::ts().asfreq");
}

Atlas AtlasTsResampler::aggregate_(pluss::subsp::stats::ts::ResampleOp op) const {
  return atlas_.map_frames([this, op](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).resample(freq_, op, step_);
  });
}

Atlas AtlasTsResampler::mean() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Mean); }
Atlas AtlasTsResampler::sum() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Sum); }
Atlas AtlasTsResampler::min() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Min); }
Atlas AtlasTsResampler::max() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Max); }
Atlas AtlasTsResampler::first() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::First); }
Atlas AtlasTsResampler::last() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Last); }
Atlas AtlasTsResampler::count() const { return aggregate_(pluss::subsp::stats::ts::ResampleOp::Count); }

Atlas AtlasTsResampler::asfreq(std::optional<double> fill_value) const {
  return atlas_.map_frames([this, fill_value](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).resample(freq_, step_).asfreq(fill_value);
  });
}

Atlas AtlasTsResampler::ffill() const {
  return atlas_.map_frames([this](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).resample(freq_, step_).ffill();
  });
}

Atlas AtlasTsResampler::bfill() const {
  return atlas_.map_frames([this](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).resample(freq_, step_).bfill();
  });
}

Atlas AtlasTsResampler::nearest() const {
  return atlas_.map_frames([this](const DataFrame& frame) {
    return atlas_frame_ts_(frame, features_).resample(freq_, step_).nearest();
  });
}

#define PLUSS_ATLAS_TL_NOARG(method_name)                                      \
  Atlas AtlasTimelineAccessor::method_name() const {                           \
    return map_([this](const DataFrame& frame) {                               \
      return atlas_frame_tl_(frame, features_)                                 \
          .method_name();                                                      \
    }, "Atlas::tl()." #method_name);                                           \
  }

PLUSS_ATLAS_TL_NOARG(isnat)
PLUSS_ATLAS_TL_NOARG(valid)
PLUSS_ATLAS_TL_NOARG(year)
PLUSS_ATLAS_TL_NOARG(month)
PLUSS_ATLAS_TL_NOARG(day)
PLUSS_ATLAS_TL_NOARG(hour)
PLUSS_ATLAS_TL_NOARG(minute)
PLUSS_ATLAS_TL_NOARG(second)
PLUSS_ATLAS_TL_NOARG(weekday)
PLUSS_ATLAS_TL_NOARG(yearday)
PLUSS_ATLAS_TL_NOARG(quarter)
PLUSS_ATLAS_TL_NOARG(week)
PLUSS_ATLAS_TL_NOARG(weekend)
PLUSS_ATLAS_TL_NOARG(month_start)
PLUSS_ATLAS_TL_NOARG(month_end)
PLUSS_ATLAS_TL_NOARG(leap)
PLUSS_ATLAS_TL_NOARG(weekday_name)
PLUSS_ATLAS_TL_NOARG(month_name)
PLUSS_ATLAS_TL_NOARG(iso)
PLUSS_ATLAS_TL_NOARG(date)
PLUSS_ATLAS_TL_NOARG(time)
PLUSS_ATLAS_TL_NOARG(utc)

#undef PLUSS_ATLAS_TL_NOARG

Atlas AtlasTimelineAccessor::fmt(std::string_view pattern) const {
  return map_([this, pattern](const DataFrame& frame) {
    return atlas_frame_tl_(frame, features_).fmt(pattern);
  }, "Atlas::tl().fmt");
}

Atlas AtlasTimelineAccessor::epoch(TimeUnit unit) const {
  return map_([this, unit](const DataFrame& frame) {
    return atlas_frame_tl_(frame, features_).epoch(unit);
  }, "Atlas::tl().epoch");
}

Atlas AtlasTimelineAccessor::span(
    const Shelf& other,
    const TimelineSpanOptions& options) const {
  return map_([this, other, options](const DataFrame& frame) {
    return atlas_frame_tl_(frame, features_).span(other, options);
  }, "Atlas::tl().span");
}

Atlas AtlasTimelineAccessor::span(const Shelf& other, TimeUnit unit) const {
  TimelineSpanOptions options;
  options.unit = unit;
  return span(other, options);
}

Atlas AtlasTimelineAccessor::span(
    const pluss::Timeline& other,
    const TimelineSpanOptions& options) const {
  return span(Shelf(other), options);
}

Atlas AtlasTimelineAccessor::span(const pluss::Timeline& other, TimeUnit unit) const {
  TimelineSpanOptions options;
  options.unit = unit;
  return span(other, options);
}

Atlas AtlasTimelineAccessor::floor(std::string_view unit) const {
  return map_([this, unit](const DataFrame& frame) {
    return atlas_frame_tl_(frame, features_).floor(unit);
  }, "Atlas::tl().floor");
}

Atlas AtlasTimelineAccessor::ceil(std::string_view unit) const {
  return map_([this, unit](const DataFrame& frame) {
    return atlas_frame_tl_(frame, features_).ceil(unit);
  }, "Atlas::tl().ceil");
}

Atlas AtlasTimelineAccessor::round(std::string_view unit) const {
  return map_([this, unit](const DataFrame& frame) {
    return atlas_frame_tl_(frame, features_).round(unit);
  }, "Atlas::tl().round");
}

Atlas AtlasTimelineAccessor::shift(std::int64_t periods, std::string_view freq) const {
  return map_([this, periods, freq](const DataFrame& frame) {
    return atlas_frame_tl_(frame, features_).shift(periods, freq);
  }, "Atlas::tl().shift");
}

Atlas AtlasTimelineAccessor::tz(std::string_view name) const {
  return map_([this, name](const DataFrame& frame) {
    return atlas_frame_tl_(frame, features_).tz(name);
  }, "Atlas::tl().tz");
}

Atlas AtlasTimelineAccessor::localize(const TimelineLocalizeOptions& options) const {
  return map_([this, options](const DataFrame& frame) {
    return atlas_frame_tl_(frame, features_).localize(options);
  }, "Atlas::tl().localize");
}

DataFrame Atlas::loc(std::string_view label) const {
  const auto& src = impl_ref_();
  PLUSS_CHECK(src.axis0_labels_.has_value(), "Atlas::loc(string): axis0 labels are not set");
  const auto pos = find_note_label(*src.axis0_labels_, label);
  PLUSS_CHECK(pos >= 0, "Atlas::loc(string): label not found");
  return src.frames_[static_cast<std::size_t>(pos)];
}

DataFrame Atlas::loc(std::int64_t label) const {
  const auto& src = impl_ref_();
  PLUSS_CHECK(src.axis0_labels_.has_value(), "Atlas::loc(int64): axis0 labels are not set");
  const auto pos = find_int_label(*src.axis0_labels_, label);
  PLUSS_CHECK(pos >= 0, "Atlas::loc(int64): label not found");
  return src.frames_[static_cast<std::size_t>(pos)];
}

DataFrame Atlas::loc(const pluss::Timeline& label) const {
  const auto& src = impl_ref_();
  PLUSS_CHECK(src.axis0_labels_.has_value(), "Atlas::loc(Timeline): axis0 labels are not set");
  const auto pos = find_timeline_label(*src.axis0_labels_, label);
  PLUSS_CHECK(pos >= 0, "Atlas::loc(Timeline): label not found");
  return src.frames_[static_cast<std::size_t>(pos)];
}

Atlas Atlas::head(std::int64_t n) const {
  const auto clipped = std::clamp<std::int64_t>(n, 0, depth());
  return slice_frames(0, clipped);
}

Atlas Atlas::tail(std::int64_t n) const {
  const auto clipped = std::clamp<std::int64_t>(n, 0, depth());
  return slice_frames(depth() - clipped, depth());
}

Atlas Atlas::slice_frames(std::int64_t start, std::int64_t stop) const {
  const auto& src = impl_ref_();
  const auto [s, e] = normalize_slice(start, stop, static_cast<std::int64_t>(src.frames_.size()));

  std::vector<DataFrame> out_frames;
  out_frames.reserve(static_cast<std::size_t>(e - s));
  for (std::int64_t i = s; i < e; ++i) {
    out_frames.push_back(src.frames_[static_cast<std::size_t>(i)]);
  }

  std::optional<Shelf> out_labels = std::nullopt;
  if (src.axis0_labels_.has_value()) {
    out_labels = src.axis0_labels_->slice(s, e);
  }
  return Atlas(src.reframe(std::move(out_frames), std::move(out_labels)));
}

Atlas Atlas::sort_depth(bool ascending, bool nulls_last) const {
  const auto& src = impl_ref_();
  std::vector<std::int64_t> idx(static_cast<std::size_t>(depth()));
  std::iota(idx.begin(), idx.end(), 0);

  if (src.axis0_labels_.has_value()) {
    const auto labels = *src.axis0_labels_;
    std::stable_sort(idx.begin(), idx.end(), [&](std::int64_t a, std::int64_t b) {
      const auto cmp = labels.compare_rows(a, b, nulls_last);
      return ascending ? (cmp < 0) : (cmp > 0);
    });
  } else if (!ascending) {
    std::reverse(idx.begin(), idx.end());
  }

  std::vector<DataFrame> out_frames;
  out_frames.reserve(idx.size());
  for (const auto i : idx) {
    out_frames.push_back(src.frames_[static_cast<std::size_t>(i)]);
  }

  std::optional<Shelf> out_labels = std::nullopt;
  if (src.axis0_labels_.has_value()) {
    out_labels = src.axis0_labels_->take(idx);
  }
  return Atlas(src.reframe(std::move(out_frames), std::move(out_labels)));
}

Atlas Atlas::relabel_depth(const Shelf& labels) const {
  return Atlas(impl_ref_().reframe(impl_ref_().frames_, labels));
}

Atlas Atlas::align_depth(const Shelf& labels) const {
  const auto& src = impl_ref_();
  PLUSS_CHECK(src.axis0_labels_.has_value(),
              "Atlas::align_depth: current atlas has no depth labels");
  PLUSS_CHECK(labels.defined(), "Atlas::align_depth: new labels are undefined");

  std::unordered_map<std::string, std::int64_t> pos;
  pos.reserve(static_cast<std::size_t>(depth()));
  for (std::int64_t i = 0; i < depth(); ++i) {
    pos.emplace(label_string_at(*src.axis0_labels_, i), i);
  }

  std::vector<DataFrame> out_frames;
  out_frames.reserve(static_cast<std::size_t>(labels.size()));
  std::vector<std::int64_t> take_idx;
  take_idx.reserve(static_cast<std::size_t>(labels.size()));
  for (std::int64_t i = 0; i < labels.size(); ++i) {
    const auto key = label_string_at(labels, i);
    const auto it = pos.find(key);
    PLUSS_CHECK(it != pos.end(), "Atlas::align_depth: label not found '" + key + "'", key, pluss::exception::map_keys(pos));
    out_frames.push_back(src.frames_[static_cast<std::size_t>(it->second)]);
    take_idx.push_back(i);
  }
  auto out_labels = labels.take(take_idx);
  return Atlas(src.reframe(std::move(out_frames), std::move(out_labels)));
}

Atlas Atlas::isnan() const {
  return map_frames([](const DataFrame& frame) { return frame.isnan(); });
}

Atlas Atlas::notnan() const {
  return map_frames([](const DataFrame& frame) { return frame.notnan(); });
}

Atlas Atlas::isinf() const {
  return map_frames([](const DataFrame& frame) { return frame.isinf(); });
}

Atlas Atlas::isposinf() const {
  return map_frames([](const DataFrame& frame) { return frame.isposinf(); });
}

Atlas Atlas::isneginf() const {
  return map_frames([](const DataFrame& frame) { return frame.isneginf(); });
}

Atlas Atlas::notinf() const {
  return map_frames([](const DataFrame& frame) { return frame.notinf(); });
}

// An Atlas is a strict cube: every frame has the same number of rows. A drop therefore works on rows ACROSS the stack: row r is removed
// from every frame when ANY frame has a flagged cell anywhere in row r (flag = the frame's own isnull / isnan / isinf / ... answer), so
// the frames stay the same height and keep lining up row by row.
Atlas atlas_drop_rows_(const Atlas& atlas, const std::function<DataFrame(const DataFrame&)>& flag) {
  std::optional<Shelf> drop;
  for (std::int64_t i = 0; i < atlas.depth(); ++i) {
    const auto flagged = flag(atlas.frame(i));
    if (flagged.nfeatures() == 0) {
      continue;
    }
    const auto row_flag = flagged.any(Axis::Feature, false);
    drop = drop.has_value() ? drop->lor(row_flag) : row_flag;
  }
  if (!drop.has_value()) {
    return atlas;
  }
  const Shelf keep(drop->as_series().logical_not());
  return atlas.map_frames([&keep](const DataFrame& frame) { return frame.filter(keep); });
}

Atlas Atlas::dropnan() const {
  return atlas_drop_rows_(*this, [](const DataFrame& frame) { return frame.isnan(); });
}

Atlas Atlas::dropinvalid() const {
  return atlas_drop_rows_(*this, [](const DataFrame& frame) { return frame.invalid(); });
}

Atlas Atlas::dropinf() const {
  return atlas_drop_rows_(*this, [](const DataFrame& frame) { return frame.isinf(); });
}

Atlas Atlas::dropposinf() const {
  return atlas_drop_rows_(*this, [](const DataFrame& frame) { return frame.isposinf(); });
}

Atlas Atlas::dropneginf() const {
  return atlas_drop_rows_(*this, [](const DataFrame& frame) { return frame.isneginf(); });
}

Atlas Atlas::fillnan(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Atlas::fillnan");
  return map_frames([value](const DataFrame& frame) { return frame.fillnan(value); });
}

Atlas Atlas::fillinvalid(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Atlas::fillinvalid");
  return map_frames([value](const DataFrame& frame) { return frame.fillinvalid(value); });
}

Atlas Atlas::fillinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Atlas::fillinf");
  return map_frames([value](const DataFrame& frame) { return frame.fillinf(value); });
}

Atlas Atlas::fillposinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Atlas::fillposinf");
  return map_frames([value](const DataFrame& frame) { return frame.fillposinf(value); });
}

Atlas Atlas::fillneginf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Atlas::fillneginf");
  return map_frames([value](const DataFrame& frame) { return frame.fillneginf(value); });
}

Atlas Atlas::isnull() const {
  return map_frames([](const DataFrame& frame) { return frame.isnull(); });
}

Atlas Atlas::notnull() const {
  return map_frames([](const DataFrame& frame) { return frame.notnull(); });
}

Atlas Atlas::invalid() const {
  return map_frames([](const DataFrame& frame) { return frame.invalid(); });
}

Atlas Atlas::dropnull() const {
  return atlas_drop_rows_(*this, [](const DataFrame& frame) { return frame.isnull(); });
}

Atlas Atlas::fillnull(double value) const {
  return map_frames([&value](const DataFrame& frame) { return frame.fillnull(value); });
}

Atlas Atlas::fillnull(std::string_view value) const {
  return map_frames([&value](const DataFrame& frame) { return frame.fillnull(value); });
}

Atlas Atlas::fillnull(const pluss::Timeline& value) const {
  return map_frames([&value](const DataFrame& frame) { return frame.fillnull(value); });
}

Atlas Atlas::fillnull(const pluss::Duration& value) const {
  return map_frames([&value](const DataFrame& frame) { return frame.fillnull(value); });
}

Atlas Atlas::map_frames(const std::function<DataFrame(const DataFrame&)>& fn) const {
  PLUSS_CHECK(static_cast<bool>(fn), "Atlas::map_frames: mapper function is empty");
  const auto& src = impl_ref_();

  std::vector<DataFrame> out_frames;
  out_frames.reserve(src.frames_.size());
  for (const auto& f : src.frames_) {
    out_frames.push_back(fn(f));
  }
  return Atlas(std::move(out_frames), src.axis0_labels_);
}

Atlas Atlas::map(
    const std::function<ShelfValue(const ShelfValue&)>& fn) const {
  PLUSS_CHECK(static_cast<bool>(fn),
              "Atlas::map: callback is empty");
  return map_frames(
      [&fn](const DataFrame& frame) {
        return frame.map(fn);
      });
}

Atlas Atlas::flow(
    const std::function<Atlas(const Atlas&)>& fn) const {
  PLUSS_CHECK(static_cast<bool>(fn), "Atlas::flow: callback is empty");
  auto result = fn(*this);
  PLUSS_CHECK(result.defined(),
              "Atlas::flow: callback returned an undefined Atlas");
  return result;
}

DataFrame Atlas::aggregate_depth(
    const std::function<DataFrame(const std::vector<DataFrame>&)>& fn) const {
  PLUSS_CHECK(static_cast<bool>(fn), "Atlas::aggregate_depth: reducer function is empty");
  const auto& src = impl_ref_();
  return fn(src.frames_);
}

namespace {
DataFrame reduce_numeric_depth_(const Atlas& atlas, bool skipnull, bool mean) {
  PLUSS_CHECK(atlas.depth() > 0, "Atlas depth reduction requires at least one frame");
  const auto rows = atlas.ncases();
  std::vector<std::pair<std::string, Shelf>> columns;
  columns.reserve(static_cast<std::size_t>(atlas.nfeatures()));
  for (const auto& name : atlas.column_names()) {
    std::vector<double> values(static_cast<std::size_t>(rows), 0.0);
    // A strict, all-valid Float64 cube needs no per-cell validity or support
    // bookkeeping. Keep that common case as a tight contiguous reduction.
    std::vector<const double*> dense_columns;
    dense_columns.reserve(static_cast<std::size_t>(atlas.depth()));
    bool dense_float64 = true;
    for (const auto& frame : atlas.frames()) {
      const auto column = frame.features(name);
      if (column.kind() != ShelfKind::Series || detail::has_mask(column)) {
        dense_float64 = false;
        break;
      }
      const auto& series = column.as_series();
      if (series.platform() != pluss::codem::Platform::CPU ||
          series.scalar_type() != pluss::codem::ScalarType::Float64 ||
          !series.is_contiguous()) {
        dense_float64 = false;
        break;
      }
      dense_columns.push_back(reinterpret_cast<const double*>(series.raw_data()));
    }
    if (dense_float64) {
      const auto accumulate_rows = [&](std::int64_t begin, std::int64_t end) {
        for (const auto* data : dense_columns) {
          for (std::int64_t row = begin; row < end; ++row) values[static_cast<std::size_t>(row)] += data[row];
        }
      };
      if (atlas.depth() * rows >= (1 << 18)) {
        pluss::msharp::parallel_for(0, rows, 1024, accumulate_rows);
      } else {
        accumulate_rows(0, rows);
      }
      if (mean) {
        const auto inverse_depth = 1.0 / static_cast<double>(atlas.depth());
        for (auto& value : values) value *= inverse_depth;
      }
      columns.emplace_back(name, Shelf(pluss::make_series(std::move(values), {rows})));
      continue;
    }
    std::vector<std::int64_t> counts(static_cast<std::size_t>(rows), 0);
    std::vector<bool> blocked(static_cast<std::size_t>(rows), false);
    for (const auto& frame : atlas.frames()) {
      const auto column = frame.features(name);
      PLUSS_CHECK(column.kind() == ShelfKind::Series,
                  "Atlas depth reduction requires numeric Series columns");
      auto series = column.as_series();
      const auto dtype = pluss::codem::dtype_of(series.scalar_type());
      PLUSS_CHECK(dtype.is_floating() || dtype.is_integral(),
                  "Atlas depth reduction requires real numeric columns");
      if (series.platform() != pluss::codem::Platform::CPU ||
          series.scalar_type() != pluss::codem::ScalarType::Float64) {
        series = series.to(pluss::codem::Platform::CPU, pluss::codem::ScalarType::Float64);
      }
      if (!series.is_contiguous()) series = series.contiguous();
      const auto* data = reinterpret_cast<const double*>(series.raw_data());
      const bool has_nulls = detail::has_mask(column);
      for (std::int64_t row = 0; row < rows; ++row) {
        const auto index = static_cast<std::size_t>(row);
        if (has_nulls && !detail::valid_at(column, row)) {
          if (!skipnull) blocked[index] = true;
          continue;
        }
        values[index] += data[row];
        ++counts[index];
      }
    }
    bool all_valid = true;
    for (std::int64_t row = 0; row < rows; ++row) {
      const auto index = static_cast<std::size_t>(row);
      if (counts[index] == 0 || blocked[index]) {
        all_valid = false;
      } else if (mean) {
        values[index] /= static_cast<double>(counts[index]);
      }
    }
    auto result = pluss::make_series(std::move(values), {rows});
    if (all_valid) {
      columns.emplace_back(name, Shelf(result));
    } else {
      auto validity = pluss::series::zeros({rows}, pluss::codem::ScalarType::Bool);
      auto* mask = reinterpret_cast<bool*>(validity.raw_data());
      for (std::int64_t row = 0; row < rows; ++row) {
        const auto index = static_cast<std::size_t>(row);
        mask[row] = counts[index] != 0 && !blocked[index];
      }
      columns.emplace_back(name, Shelf(result, validity));
    }
  }
  return DataFrame(std::move(columns), atlas.frames().front().labels().values());
}
} // namespace

DataFrame Atlas::sum_depth(bool skipnull) const {
  return reduce_numeric_depth_(*this, skipnull, false);
}

DataFrame Atlas::mean_depth(bool skipnull) const {
  return reduce_numeric_depth_(*this, skipnull, true);
}

pluss::kindle::Archive Atlas::kindelize() const {
  return kindelize(pluss::kindle::KindelizePolicy{});
}

pluss::kindle::Archive Atlas::kindelize(const pluss::kindle::KindelizePolicy& policy) const {
  PLUSS_CHECK(defined(), "Atlas::kindelize requires a defined Atlas");
  std::vector<pluss::kindle::Catalog> catalogs;
  catalogs.reserve(static_cast<std::size_t>(depth()));
  for (std::int64_t i = 0; i < depth(); ++i) {
    catalogs.push_back(frame(i).kindelize(policy));
  }

  std::optional<pluss::kindle::Stream> depth_labels = std::nullopt;
  if (axis0_labels().has_value()) {
    depth_labels = pluss::kindle::Stream::from_shelf(*axis0_labels());
  }
  return pluss::kindle::Archive(std::move(catalogs), std::move(depth_labels));
}

pluss::scribble::Axel Atlas::scribbelize() const {
  return scribbelize(pluss::kindle::KindelizePolicy{});
}

pluss::scribble::Axel Atlas::scribbelize(const pluss::kindle::KindelizePolicy& policy) const {
  PLUSS_CHECK(defined(), "Atlas::scribbelize requires a defined Atlas");
  std::vector<pluss::scribble::Registry> registries;
  registries.reserve(static_cast<std::size_t>(depth()));
  for (const auto& current : impl_ref_().frames_) {
    registries.push_back(current.scribbelize(policy));
  }
  std::optional<pluss::scribble::Slot> labels;
  if (axis0_labels().has_value()) labels = axis0_labels()->scribbelize();
  return pluss::scribble::Axel(std::move(registries), std::move(labels));
}
