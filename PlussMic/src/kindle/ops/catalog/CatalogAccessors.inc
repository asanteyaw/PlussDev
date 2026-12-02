namespace {

using Studio = pluss::pl::Studio;
using Pane = pluss::pl::Pane;
using Trace = pluss::pl::Trace;
using Rgba = pluss::pl::Rgba;
namespace flash = pluss::pl::flash;

constexpr std::string_view kDefaultCatalogPlotName = "catalog";

Studio make_catalog_studio() {
  auto fig = pluss::pl::studio(std::string(kDefaultCatalogPlotName));
  fig.theme(pluss::pl::themes::paper());
  return fig;
}

Rgba catalog_color_for_index(std::size_t index) {
  static const std::array<Rgba, 10> palette{{
      Rgba::from_u8(15, 118, 110),
      Rgba::from_u8(194, 65, 12),
      Rgba::from_u8(29, 78, 216),
      Rgba::from_u8(185, 28, 28),
      Rgba::from_u8(77, 124, 15),
      Rgba::from_u8(3, 105, 161),
      Rgba::from_u8(180, 83, 9),
      Rgba::from_u8(15, 23, 42),
      Rgba::from_u8(190, 18, 60),
      Rgba::from_u8(87, 83, 78),
  }};
  return palette[index % palette.size()];
}

void catalog_style_trace(Trace& trace,
                         std::size_t index,
                         double alpha = 1.0,
                         double line_width = 1.5) {
  auto color = catalog_color_for_index(index);
  color.alpha = std::clamp(alpha, 0.05, 1.0);
  trace.stroke(color);
  trace.width(static_cast<float>(line_width));
  if (color.alpha < 0.999) {
    trace.transparent(true);
  }
}

std::optional<double> catalog_resolved_x_tick_rotation(const pluss::table::DataFramePlotOptions& options) {
  if (options.x_tick_rotation_deg.has_value()) {
    return options.x_tick_rotation_deg;
  }
  if (options.labeled_tick_rotation_deg.has_value()) {
    return options.labeled_tick_rotation_deg;
  }
  return std::nullopt;
}

void catalog_setup_pane(Pane& pane,
                        bool show_legend,
                        const pluss::table::DataFramePlotOptions& options) {
  pane.grid(pluss::pl::GridStyle::Major);
  pane.legend(show_legend ? pluss::pl::KeyPlace::Auto : pluss::pl::KeyPlace::None);
  if (options.x_label_rotation_deg.has_value()) {
    pane.x_label_rotation(*options.x_label_rotation_deg);
  }
  if (options.y_label_rotation_deg.has_value()) {
    pane.y_label_rotation(*options.y_label_rotation_deg);
  }
  if (options.x_tick_format.has_value()) {
    pane.x_tick_format(*options.x_tick_format);
  }
  if (options.y_tick_format.has_value()) {
    pane.y_tick_format(*options.y_tick_format);
  }
  if (options.x_tick_label_gap_points.has_value()) {
    pane.x_tick_label_gap(*options.x_tick_label_gap_points);
  }
  if (options.y_tick_label_gap_points.has_value()) {
    pane.y_tick_label_gap(*options.y_tick_label_gap_points);
  }
  if (options.x_label_gap_points.has_value()) {
    pane.x_label_gap(*options.x_label_gap_points);
  }
  if (options.y_label_gap_points.has_value()) {
    pane.y_label_gap(*options.y_label_gap_points);
  }
}

void catalog_apply_figure_options(Studio& figure, const pluss::table::DataFramePlotOptions& options) {
  const double width = options.width.value_or(figure.extent().width);
  const double height = options.height.value_or(figure.extent().height);
  figure.size(width, height);
  if (options.use_tight_layout) {
    figure.tight_layout(true, options.tight_layout_padding);
  }
}

std::vector<double> catalog_positional_plot_x(std::int64_t nrows) {
  std::vector<double> out(static_cast<std::size_t>(nrows), 0.0);
  std::iota(out.begin(), out.end(), 0.0);
  return out;
}

pluss::Series catalog_shelf_to_plot_numeric_series(const pluss::table::Shelf& t) {
  pluss::table::Shelf numeric_shelf = t;
  switch (t.kind()) {
    case pluss::table::ShelfKind::Series: {
      break;
    }
    case pluss::table::ShelfKind::Timeline: {
      numeric_shelf = pluss::table::Shelf(t.as_timeline().epoch_nanos(), pluss::table::detail::validity_mask(t));
      break;
    }
    case pluss::table::ShelfKind::Note: {
      numeric_shelf = t.cast({.series_dtype = pluss::codem::ScalarType::Float64}).series();
      break;
    }
    default:
      PLUSS_FAIL("Catalog::plot: unsupported shelf kind for numeric plotting");
  }

  auto values = numeric_shelf.as_series().to(pluss::codem::ScalarType::Float64);
  if (pluss::table::detail::has_mask(numeric_shelf)) {
    const auto nan_fill = pluss::series::full(
        {values.numel()},
        std::numeric_limits<double>::quiet_NaN(),
        pluss::codem::ScalarType::Float64);
    values = pluss::series::where(pluss::table::detail::validity_mask(numeric_shelf)->logical_not(), nan_fill, values);
  }
  return values.reshape({values.numel()});
}

std::vector<double> catalog_stream_to_plot_numeric_values(const Stream& stream) {
  return catalog_shelf_to_plot_numeric_series(stream.to_shelf()).host<double>();
}

bool catalog_series_all_zero_i64(const pluss::Series& s) {
  return !s.to(pluss::codem::ScalarType::Int64).ne(0).any().item<bool>();
}

bool catalog_series_all_equal_i64(const pluss::Series& s, std::int64_t target) {
  return !s.to(pluss::codem::ScalarType::Int64).ne(target).any().item<bool>();
}

enum class CatalogTemporalLabelKind : std::uint8_t {
  Date,
  Time,
  DateTime,
};

CatalogTemporalLabelKind catalog_infer_temporal_label_kind(const pluss::Timeline& timeline) {
  const auto has_subsecond = !catalog_series_all_zero_i64(timeline.nanosecond());
  const auto has_clock_time = has_subsecond || !catalog_series_all_zero_i64(timeline.second())
                              || !catalog_series_all_zero_i64(timeline.minute())
                              || !catalog_series_all_zero_i64(timeline.hour());
  if (!has_clock_time) {
    return CatalogTemporalLabelKind::Date;
  }

  const auto epoch_day_anchor = catalog_series_all_equal_i64(timeline.year(), 1970)
                                && catalog_series_all_equal_i64(timeline.month(), 1)
                                && catalog_series_all_equal_i64(timeline.day(), 1);
  if (epoch_day_anchor) {
    return CatalogTemporalLabelKind::Time;
  }
  return CatalogTemporalLabelKind::DateTime;
}

std::vector<std::string> catalog_temporal_shelf_to_plot_labels(
    const pluss::table::Shelf& t,
    pluss::table::DateTimeLabelView datetime_label_view) {
  const auto timeline = t.as_timeline();
  const auto has_subsecond = !catalog_series_all_zero_i64(timeline.nanosecond());
  const auto rendered = [&]() -> pluss::Note {
    switch (catalog_infer_temporal_label_kind(timeline)) {
      case CatalogTemporalLabelKind::Date:
        return timeline.strftime("%Y-%m-%d");
      case CatalogTemporalLabelKind::Time:
        return has_subsecond ? timeline.strftime("%H:%M:%S.%f") : timeline.strftime("%H:%M:%S");
      case CatalogTemporalLabelKind::DateTime:
        switch (datetime_label_view) {
          case pluss::table::DateTimeLabelView::Date:
            return timeline.strftime("%Y-%m-%d");
          case pluss::table::DateTimeLabelView::Time:
            return has_subsecond ? timeline.strftime("%H:%M:%S.%f") : timeline.strftime("%H:%M:%S");
          case pluss::table::DateTimeLabelView::Full:
          default:
            return has_subsecond ? timeline.strftime("%Y-%m-%d %H:%M:%S.%f") : timeline.strftime("%Y-%m-%d %H:%M:%S");
        }
    }
    return timeline.strftime("%Y-%m-%d %H:%M:%S");
  }();

  std::vector<std::string> out;
  out.reserve(static_cast<std::size_t>(rendered.numel()));
  rendered.for_each_flat([&](std::string_view s) { out.emplace_back(s); });
  return out;
}

std::vector<std::string> catalog_shelf_to_plot_labels(const pluss::table::Shelf& t,
                                                       const pluss::table::DataFramePlotOptions& options) {
  if (t.kind() == pluss::table::ShelfKind::Timeline) {
    return catalog_temporal_shelf_to_plot_labels(t, options.datetime_label_view);
  }
  const auto note_like = (t.kind() == pluss::table::ShelfKind::Note) ? t : t.cast().note();
  std::vector<std::string> out;
  const auto& note = note_like.as_note();
  out.reserve(static_cast<std::size_t>(note.numel()));
  note.for_each_flat([&](std::string_view s) { out.emplace_back(s); });
  return out;
}

template <class Range>
std::vector<std::string_view> catalog_label_views(const Range& labels) {
  std::vector<std::string_view> out;
  if constexpr (requires { labels.size(); }) {
    out.reserve(static_cast<std::size_t>(labels.size()));
  }
  for (const auto& label : labels) {
    out.emplace_back(std::string_view(label));
  }
  return out;
}

struct CatalogResolvedAxis {
  std::vector<double> values{};
  std::vector<std::string> labels{};
  std::string label{"record"};
  bool uses_labels{false};
};

bool catalog_shelf_prefers_labeled_axis(const pluss::table::Shelf& t) {
  return t.kind() == pluss::table::ShelfKind::Note
         || t.kind() == pluss::table::ShelfKind::Timeline;
}

CatalogResolvedAxis catalog_resolve_axis_from_shelf(const pluss::table::Shelf& axis_shelf,
                                                     std::string_view axis_name,
                                                     std::string_view where,
                                                     const pluss::table::DataFramePlotOptions& options) {
  CatalogResolvedAxis axis;
  axis.label = std::string(axis_name);
  if (catalog_shelf_prefers_labeled_axis(axis_shelf)) {
    axis.values = catalog_positional_plot_x(axis_shelf.size());
    axis.labels = catalog_shelf_to_plot_labels(axis_shelf, options);
    PLUSS_CHECK(static_cast<std::int64_t>(axis.labels.size()) == axis_shelf.size(),
                std::string(where) + ": axis '" + std::string(axis_name) + "' length mismatch");
    axis.uses_labels = true;
    return axis;
  }

  axis.values = catalog_stream_to_plot_numeric_values(Stream::from_shelf(axis_shelf));
  PLUSS_CHECK(static_cast<std::int64_t>(axis.values.size()) == axis_shelf.size(),
              std::string(where) + ": axis '" + std::string(axis_name) + "' length mismatch");
  return axis;
}

CatalogResolvedAxis catalog_resolve_self_axis(const Stream& stream,
                                              const pluss::table::DataFramePlotOptions& options) {
  if (!stream.has_label()) {
    return CatalogResolvedAxis{
        .values = catalog_positional_plot_x(stream.size()),
        .labels = {},
        .label = "record",
        .uses_labels = false,
    };
  }
  return catalog_resolve_axis_from_shelf(*stream.label(), "record", "Catalog::plot", options);
}

void catalog_apply_axis(Pane& pane,
                        const CatalogResolvedAxis& axis,
                        const pluss::table::DataFramePlotOptions& options,
                        bool default_if_crowded = false) {
  pane.x_label(axis.label);
  if (!axis.uses_labels || axis.labels.empty()) {
    return;
  }
  const auto ticks = pluss::pl::flash::distinct_labeled_ticks(axis.values, axis.labels, options.max_labeled_ticks);
  const auto tick_label_views = catalog_label_views(ticks.labels);
  pane.x_ticks(pluss::make_series(ticks.positions), pluss::msharp::RangeView::Of<std::string_view>(tick_label_views));
  if (const auto rot = catalog_resolved_x_tick_rotation(options); rot.has_value()) {
    pane.x_tick_rotation(*rot);
  } else if (default_if_crowded || ticks.thinned) {
    pane.x_tick_rotation(45.0);
  }
}

std::optional<std::string_view> catalog_resolve_x_key(
    std::optional<std::string_view> x_key,
    const pluss::table::DataFramePlotOptions& options) {
  if (x_key.has_value()) {
    return x_key;
  }
  if (options.default_x_feature.has_value()) {
    return std::string_view(*options.default_x_feature);
  }
  return std::nullopt;
}

std::optional<std::string_view> catalog_resolve_hue_key(
    std::optional<std::string_view> hue_key,
    const pluss::table::DataFramePlotOptions& options) {
  if (hue_key.has_value()) {
    return hue_key;
  }
  if (options.default_hue_feature.has_value()) {
    return std::string_view(*options.default_hue_feature);
  }
  return std::nullopt;
}

std::vector<std::string> catalog_plottable_keys(const Catalog& base) {
  std::vector<std::string> out;
  for (const auto& key : base.keys()) {
    const auto kind = base.keys(key).kind();
    if (kind == StreamKind::Series || kind == StreamKind::Timeline) {
      out.push_back(key);
    }
  }
  return out;
}

// The words a Catalog selection error uses: a Catalog has keys, not features.
inline constexpr pluss::table::detail::SelectionWords catalog_selection_words =
    pluss::table::detail::key_selection_words;

// The keys a plot draws: the named keys, or the keys of a key selection, or (with neither)
// every numeric key. The selection is resolved by the one shared selection resolver, worded for keys.
std::vector<std::string> catalog_resolve_plot_keys(const Catalog& base,
                                                   pluss::msharp::RangeView::Of<std::string_view> keys,
                                                   std::string_view where,
                                                   const KeySelection& per_plot = {},
                                                   const KeySelection& accessor = {},
                                                   bool names_required = false,
                                                   std::optional<std::string_view> x_key = std::nullopt) {
  (void)names_required;
  std::vector<std::string> out;
  if (keys.size() == 0) {
    const auto all = base.keys();
    std::optional<std::string> x;
    if (x_key.has_value()) x = std::string(*x_key);
    const auto& chosen = per_plot.any() ? per_plot : accessor;
    const auto picked = pluss::table::detail::resolve_plot_selection(
        chosen.all_keys, chosen.include_keys, chosen.exclude_keys, catalog_selection_words,
        std::vector<std::string>(all.begin(), all.end()), catalog_plottable_keys(base), where, x);
    PLUSS_CHECK(!picked.empty(), std::string(where) + ": no plottable streams found");
    return picked;
  }
  out.reserve(keys.size());
  for (const auto key : keys) {
    PLUSS_CHECK(base.contains(key), std::string(where) + ": unknown key '" + std::string(key) + "'", key, base.keys());
    out.emplace_back(key);
  }
  return out;
}

// A frame-style selection handed to a Catalog is a wording mistake, not a silent no-op.
void catalog_reject_feature_selection(const pluss::table::FeatureSelection& features, std::string_view where) {
  pluss::table::detail::reject_feature_selection_for_keys(features, where, "Catalog");
}

bool catalog_shelf_supports_hue(const pluss::table::Shelf& shelf) {
  return shelf.kind() == pluss::table::ShelfKind::Note
         || shelf.kind() == pluss::table::ShelfKind::Timeline;
}

// The rows a plot pairs keys on: each key's position in every row (-1 where the key has no entry), the row labels
// when rows are matched by label, and each key's pad under absent Fill. Built by catalog_plot_rows on the
// policy-aware row engine (CatalogPlotRows.inc, after CatalogRows.inc).
struct CatalogPlotRows {
  std::vector<std::vector<std::int64_t>> positions{};
  std::vector<std::string> labels{};
  std::vector<double> pads{};
  bool by_label{false};
  bool skip{true};
};

CatalogPlotRows catalog_plot_rows(const Catalog& base, const std::vector<std::string>& keys, RaggedPolicy policy,
                                  const pluss::table::DataFramePlotOptions& plot_options, std::string_view where);
RaggedPolicy catalog_plot_policy(const Catalog& base, const std::vector<std::string>& keys,
                                 const std::optional<RaggedPolicy>& passed, const pluss::table::XYAlignOptions& align);
RaggedPolicy catalog_plot_policy(const Catalog& base, const std::vector<std::string>& keys,
                                 const std::optional<RaggedPolicy>& passed, const CatalogPairAlignOptions& align);
double catalog_plot_value(const CatalogPlotRows& rows, std::size_t k, std::size_t row, const std::vector<double>& values);
bool catalog_plot_row_kept(const CatalogPlotRows& rows, std::size_t row);

struct CatalogAlignedXYSeries {
  CatalogResolvedAxis axis{};
  std::vector<double> y{};
};

// x against y on the plot's rows: a row without an x entry is not drawn; a y without an entry shows its pad, or
// nothing (absent Null), or the row is left out (absent Skip).
CatalogAlignedXYSeries catalog_align_xy_series(const Catalog& base,
                                               std::string_view x_key,
                                               std::string_view y_key,
                                               const pluss::table::XYAlignOptions& align,
                                               const std::optional<RaggedPolicy>& ragged,
                                               const pluss::table::DataFramePlotOptions& plot_options,
                                               std::string_view where) {
  const std::vector<std::string> names{std::string(x_key), std::string(y_key)};
  const auto rows = catalog_plot_rows(base, names, catalog_plot_policy(base, names, ragged, align), plot_options, where);
  const auto full_axis = catalog_resolve_axis_from_shelf(base.keys(x_key).to_shelf(), x_key, where, plot_options);
  const auto y_values = catalog_stream_to_plot_numeric_values(base.keys(y_key));
  CatalogAlignedXYSeries out;
  out.axis.label = full_axis.label;
  out.axis.uses_labels = full_axis.uses_labels;
  const auto n = rows.positions.front().size();
  for (std::size_t r = 0; r < n; ++r) {
    const auto x = rows.positions[0][r];
    if (x < 0 || !catalog_plot_row_kept(rows, r)) continue;
    out.axis.values.push_back(full_axis.values[static_cast<std::size_t>(x)]);
    if (static_cast<std::size_t>(x) < full_axis.labels.size())
      out.axis.labels.push_back(full_axis.labels[static_cast<std::size_t>(x)]);
    out.y.push_back(catalog_plot_value(rows, 1, r, y_values));
  }
  return out;
}

template <class PlotOptions, class DrawFn>
Studio catalog_make_xy_figure_aligned(const Catalog& base,
                                      pluss::msharp::RangeView::Of<std::string_view> y_keys,
                                      std::optional<std::string_view> x_key,
                                      const pluss::table::DataFramePlotOptions& plot_options,
                                      const KeySelection& accessor_keys,
                                      const PlotOptions& style_options,
                                      std::string_view where,
                                      DrawFn&& draw) {
  const auto resolved_x = catalog_resolve_x_key(x_key, plot_options);
  const auto names = catalog_resolve_plot_keys(base, y_keys, where, style_options.keys, accessor_keys, true, resolved_x);
  if (resolved_x.has_value()) {
    PLUSS_CHECK(base.contains(*resolved_x), std::string(where) + ": unknown x key '" + std::string(*resolved_x) + "'");
  }

  auto fig = make_catalog_studio();
  catalog_apply_figure_options(fig, plot_options);
  auto& pane = fig.pane2();
  catalog_setup_pane(pane, names.size() > 1, plot_options);

  std::vector<CatalogAlignedXYSeries> aligned;
  aligned.reserve(names.size());
  if (resolved_x.has_value()) {
    for (const auto& key : names) {
      aligned.push_back(catalog_align_xy_series(
          base, *resolved_x, key, style_options.align, style_options.ragged, plot_options, where));
    }
  }

  if (resolved_x.has_value()) {
    if (names.size() == 1 || style_options.align.mode != pluss::table::XYAlignMode::Inner) {
      catalog_apply_axis(pane, aligned.front().axis, plot_options);
    } else {
      pane.x_label(std::string(*resolved_x));
    }
  } else if (names.size() == 1) {
    catalog_apply_axis(pane, catalog_resolve_self_axis(base.keys(names.front()), plot_options), plot_options);
  } else {
    pane.x_label("record");
  }
  pane.y_label(names.size() == 1 ? names.front() : std::string("value"));

  for (std::size_t i = 0; i < names.size(); ++i) {
    const auto& key = names[i];
    if (resolved_x.has_value()) {
      draw(pane, aligned[i].axis.values, aligned[i].y, key, i, style_options);
      continue;
    }
    const auto stream = base.keys(key);
    const auto axis = catalog_resolve_self_axis(stream, plot_options);
    const auto y_values = catalog_stream_to_plot_numeric_values(stream);
    PLUSS_CHECK(axis.values.size() == y_values.size(),
                std::string(where) + ": x/y length mismatch for key '" + key + "'");
    draw(pane, axis.values, y_values, key, i, style_options);
  }

  return fig;
}

struct CatalogAlignedNumericPair {
  std::vector<double> x{};
  std::vector<double> y{};
  std::vector<std::int64_t> x_indices{};
  std::vector<std::int64_t> y_indices{};
  std::vector<std::string> labels{};
};

CatalogAlignedNumericPair catalog_downsample_pair(CatalogAlignedNumericPair pair, std::int64_t max_points) {
  if (max_points <= 0 || static_cast<std::int64_t>(pair.x.size()) <= max_points) {
    return pair;
  }

  if (max_points == 1) {
    CatalogAlignedNumericPair out;
    out.x.push_back(pair.x.front());
    out.y.push_back(pair.y.front());
    out.x_indices.push_back(pair.x_indices.front());
    out.y_indices.push_back(pair.y_indices.front());
    if (!pair.labels.empty()) {
      out.labels.push_back(pair.labels.front());
    }
    return out;
  }

  std::vector<double> xs;
  std::vector<double> ys;
  std::vector<std::int64_t> x_indices;
  std::vector<std::int64_t> y_indices;
  std::vector<std::string> labels;
  xs.reserve(static_cast<std::size_t>(max_points));
  ys.reserve(static_cast<std::size_t>(max_points));
  x_indices.reserve(static_cast<std::size_t>(max_points));
  y_indices.reserve(static_cast<std::size_t>(max_points));
  if (!pair.labels.empty()) {
    labels.reserve(static_cast<std::size_t>(max_points));
  }
  const auto total = pair.x.size();
  for (std::int64_t i = 0; i < max_points; ++i) {
    const auto idx = static_cast<std::size_t>(
        std::llround(static_cast<double>(i) * static_cast<double>(total - 1) / static_cast<double>(max_points - 1)));
    xs.push_back(pair.x[idx]);
    ys.push_back(pair.y[idx]);
    x_indices.push_back(pair.x_indices[idx]);
    y_indices.push_back(pair.y_indices[idx]);
    if (!pair.labels.empty()) {
      labels.push_back(pair.labels[idx]);
    }
  }
  return CatalogAlignedNumericPair{
      .x = std::move(xs),
      .y = std::move(ys),
      .x_indices = std::move(x_indices),
      .y_indices = std::move(y_indices),
      .labels = std::move(labels),
  };
}

// Keys kx and ky of `rows` as finite (x, y) pairs, with each pair's positions and row label.
CatalogAlignedNumericPair catalog_pair_from_rows(const CatalogPlotRows& rows, std::size_t kx, std::size_t ky,
                                                 const std::vector<double>& x_values,
                                                 const std::vector<double>& y_values) {
  CatalogAlignedNumericPair out;
  const auto n = rows.positions.front().size();
  for (std::size_t r = 0; r < n; ++r) {
    if (!catalog_plot_row_kept(rows, r)) continue;
    const auto xv = catalog_plot_value(rows, kx, r, x_values);
    const auto yv = catalog_plot_value(rows, ky, r, y_values);
    if (!std::isfinite(xv) || !std::isfinite(yv)) continue;
    out.x.push_back(xv);
    out.y.push_back(yv);
    out.x_indices.push_back(rows.positions[kx][r]);
    out.y_indices.push_back(rows.positions[ky][r]);
    if (rows.by_label) out.labels.push_back(rows.labels[r]);
  }
  return out;
}

// The plot's keys as columns of finite rows (3D plots): a row with a non-finite value in any key is not drawn.
std::vector<std::vector<double>> catalog_plot_columns(const Catalog& base, const std::vector<std::string>& keys,
                                                      const RaggedPolicy& policy,
                                                      const pluss::table::DataFramePlotOptions& plot_options,
                                                      std::string_view where) {
  const auto rows = catalog_plot_rows(base, keys, policy, plot_options, where);
  std::vector<std::vector<double>> values;
  values.reserve(keys.size());
  for (const auto& key : keys) values.push_back(catalog_stream_to_plot_numeric_values(base.keys(key)));
  std::vector<std::vector<double>> out(keys.size());
  std::vector<double> row_values(keys.size());
  const auto n = rows.positions.front().size();
  for (std::size_t r = 0; r < n; ++r) {
    if (!catalog_plot_row_kept(rows, r)) continue;
    bool finite = true;
    for (std::size_t k = 0; k < keys.size() && finite; ++k) {
      row_values[k] = catalog_plot_value(rows, k, r, values[k]);
      finite = std::isfinite(row_values[k]);
    }
    if (!finite) continue;
    for (std::size_t k = 0; k < keys.size(); ++k) out[k].push_back(row_values[k]);
  }
  return out;
}

// The policy for a 3D plot's older options (align mode, align_by, pad) or the options' ragged.
template <class Options>
RaggedPolicy catalog_plot3d_policy(const Catalog& base, const std::vector<std::string>& keys, const Options& options) {
  return catalog_plot_policy(base, keys, options.ragged,
                             pluss::table::XYAlignOptions{options.align, options.align_by, options.pad_scalar});
}

// The pairs of a matrix plot (scatter_matrix, corr_heatmap): GlobalInner reads every pair on the rows all keys share;
// otherwise each pair is lined up on its own (pairwise), both by the resolved policy. Values are read once per key.
class CatalogPairs {
public:
  CatalogPairs(const Catalog& base, const std::vector<std::string>& names, const std::optional<RaggedPolicy>& ragged,
               const CatalogPairAlignOptions& align, const pluss::table::DataFramePlotOptions& plot_options,
               std::string_view where)
      : base_(base), names_(names), plot_options_(plot_options), where_(where),
        policy_(catalog_plot_policy(base, names, ragged, align)) {
    values_.reserve(names.size());
    for (const auto& name : names) values_.push_back(catalog_stream_to_plot_numeric_values(base.keys(name)));
    if (!ragged && align.align == PairAlign::GlobalInner) {
      shared_ = catalog_plot_rows(base, names, policy_, plot_options, where);
    }
  }

  CatalogAlignedNumericPair pair(std::size_t x, std::size_t y) const {
    if (shared_) return catalog_pair_from_rows(*shared_, x, y, values_[x], values_[y]);
    const auto rows = catalog_plot_rows(base_, {names_[x], names_[y]}, policy_, plot_options_, where_);
    return catalog_pair_from_rows(rows, 0, 1, values_[x], values_[y]);
  }

private:
  const Catalog& base_;
  const std::vector<std::string>& names_;
  const pluss::table::DataFramePlotOptions& plot_options_;
  std::string_view where_;
  RaggedPolicy policy_;
  std::vector<std::vector<double>> values_{};
  std::optional<CatalogPlotRows> shared_{};
};

pluss::table::ShelfCorrMethod catalog_map_corr_method(pluss::table::DataFrame::CorrMethod method) {
  switch (method) {
    case pluss::table::DataFrame::CorrMethod::Pearson:
      return pluss::table::ShelfCorrMethod::Pearson;
    case pluss::table::DataFrame::CorrMethod::Spearman:
      return pluss::table::ShelfCorrMethod::Spearman;
    case pluss::table::DataFrame::CorrMethod::KendallTau:
      return pluss::table::ShelfCorrMethod::KendallTau;
  }
  PLUSS_FAIL("Catalog::plot().corr_heatmap: unsupported correlation method");
}

pluss::Series catalog_matrix_series_from_rows(const std::vector<std::vector<double>>& rows) {
  const auto nrows = static_cast<std::int64_t>(rows.size());
  const auto ncols = nrows == 0 ? 0 : static_cast<std::int64_t>(rows.front().size());
  std::vector<double> flat;
  flat.reserve(static_cast<std::size_t>(nrows * ncols));
  for (const auto& row : rows) {
    PLUSS_CHECK(static_cast<std::int64_t>(row.size()) == ncols,
                "Catalog::plot matrix: inconsistent row width");
    flat.insert(flat.end(), row.begin(), row.end());
  }
  return pluss::make_series(std::move(flat), {nrows, ncols});
}

} // namespace

// The key's stream, named after the key, as DataFrame::features(name) names its column: it prints its name, and a
// catalog or frame it goes into takes that name.
Stream Catalog::keys(std::string_view key) const {
  return at(key).name(std::string(key));
}

Catalog Catalog::keys(std::span<const std::string_view> field_names) const {
  return project_catalog(*this, normalize_names(field_names), "Catalog::keys");
}

Catalog Catalog::keys(std::initializer_list<std::string_view> field_names) const {
  return keys(std::span<const std::string_view>(field_names.begin(), field_names.size()));
}

CatalogKeyAxisAccessor Catalog::keyaxis() const {
  return CatalogKeyAxisAccessor(*this);
}


CatalogCastAccessor Catalog::cast() const {
  return CatalogCastAccessor(*this, keys(), {});
}

CatalogCastAccessor Catalog::cast(const pluss::table::ShelfCastOptions& options) const {
  return CatalogCastAccessor(*this, keys(), options);
}

CatalogNoteAccessor Catalog::nt() const {
  return CatalogNoteAccessor(*this, keys());
}

CatalogTimelineAccessor Catalog::tl() const {
  return CatalogTimelineAccessor(*this, keys());
}

CatalogTimeSeriesAccessor Catalog::ts() const {
  return CatalogTimeSeriesAccessor(*this, keys());
}

CatalogTimeSeriesAccessor Catalog::ts(const CatalogTsOptions& options) const {
  return CatalogTimeSeriesAccessor(*this, keys(), options);
}

CatalogPlotAccessor Catalog::plot() const {
  return CatalogPlotAccessor(*this);
}

CatalogPlotAccessor Catalog::plot(const KeySelection& keys) const {
  return CatalogPlotAccessor(*this, keys);
}

CatalogPlotAccessor Catalog::plot(const pluss::table::DataFramePlotOptions& options) const {
  catalog_reject_feature_selection(options.selection(), "Catalog::plot");
  return CatalogPlotAccessor(*this, KeySelection{}, options);
}

CatalogPlotAccessor Catalog::plot(const KeySelection& keys, const pluss::table::DataFramePlotOptions& options) const {
  catalog_reject_feature_selection(options.selection(), "Catalog::plot");
  return CatalogPlotAccessor(*this, keys, options);
}

CatalogPlot3DAccessor Catalog::plot3d() const {
  return CatalogPlot3DAccessor(*this);
}

CatalogPlot3DAccessor Catalog::plot3d(const pluss::table::DataFramePlotOptions& options) const {
  return CatalogPlot3DAccessor(*this, options);
}

CatalogPlotAccessor::CatalogPlotAccessor(Catalog base, KeySelection keys, pluss::table::DataFramePlotOptions options)
    : base_(std::move(base)), keys_(std::move(keys)), options_(std::move(options)) {}

pluss::pl::Studio CatalogPlotAccessor::line_y(pluss::msharp::RangeView::Of<std::string_view> y_keys,
                                            std::optional<std::string_view> x_key,
                                            const CatalogLinePlotOptions& options) const {
  return catalog_make_xy_figure_aligned(
      base_, y_keys, x_key, options_, keys_, options, "Catalog::plot().line",
      [](Pane& pane,
         const std::vector<double>& x_values,
         const std::vector<double>& y_values,
         const std::string& name,
         std::size_t index,
         const CatalogLinePlotOptions& line_options) {
        auto& trace = flash::lineplot(pane, x_values, y_values);
        trace.label(name);
        catalog_style_trace(trace, index, line_options.alpha, line_options.line_width);
      });
}

pluss::pl::Studio CatalogPlotAccessor::step_y(pluss::msharp::RangeView::Of<std::string_view> y_keys,
                                            std::optional<std::string_view> x_key,
                                            const CatalogStepPlotOptions& options) const {
  return catalog_make_xy_figure_aligned(
      base_, y_keys, x_key, options_, keys_, options, "Catalog::plot().step",
      [](Pane& pane,
         const std::vector<double>& x_values,
         const std::vector<double>& y_values,
         const std::string& name,
         std::size_t index,
         const CatalogStepPlotOptions& step_options) {
        auto& trace = flash::stepplot(pane, x_values, y_values);
        trace.label(name);
        catalog_style_trace(trace, index, step_options.alpha, step_options.line_width);
      });
}

pluss::pl::Studio CatalogPlotAccessor::area_y(pluss::msharp::RangeView::Of<std::string_view> y_keys,
                                            std::optional<std::string_view> x_key,
                                            const CatalogAreaPlotOptions& options) const {
  return catalog_make_xy_figure_aligned(
      base_, y_keys, x_key, options_, keys_, options, "Catalog::plot().area",
      [](Pane& pane,
         const std::vector<double>& x_values,
         const std::vector<double>& y_values,
         const std::string& name,
         std::size_t index,
         const CatalogAreaPlotOptions& area_options) {
        auto& trace = flash::areaplot(pane, x_values, y_values, 0.0);
        trace.label(name);
        catalog_style_trace(trace, index, area_options.alpha, area_options.line_width);
      });
}

pluss::pl::Studio CatalogPlotAccessor::scatter(std::string_view x_key,
                                               std::string_view y_key,
                                               std::optional<std::string_view> hue_key) const {
  return scatter(x_key, y_key, hue_key, CatalogScatterPlotOptions{});
}

pluss::pl::Studio CatalogPlotAccessor::scatter(std::string_view x_key,
                                               std::string_view y_key,
                                               std::optional<std::string_view> hue_key,
                                               const pluss::table::ScatterPlotOptions& options) const {
  CatalogScatterPlotOptions catalog_options;
  catalog_options.scatter = options;
  return scatter(x_key, y_key, hue_key, catalog_options);
}

pluss::pl::Studio CatalogPlotAccessor::scatter(std::string_view x_key,
                                               std::string_view y_key,
                                               std::optional<std::string_view> hue_key,
                                               const CatalogScatterPlotOptions& options) const {
  constexpr std::string_view where = "Catalog::plot().scatter";
  PLUSS_CHECK(base_.contains(x_key), std::string(where) + ": unknown x key '" + std::string(x_key) + "'");
  PLUSS_CHECK(base_.contains(y_key), std::string(where) + ": unknown y key '" + std::string(y_key) + "'");
  const auto resolved_hue = catalog_resolve_hue_key(hue_key, options_);
  std::vector<std::string> keys{std::string(x_key), std::string(y_key)};
  std::vector<std::string> hue_values;
  if (resolved_hue.has_value()) {
    PLUSS_CHECK(base_.contains(*resolved_hue), std::string(where) + ": unknown hue key '" + std::string(*resolved_hue) + "'");
    const auto hue_shelf = base_.keys(*resolved_hue).to_shelf();
    PLUSS_CHECK(catalog_shelf_supports_hue(hue_shelf),
                std::string(where) + ": hue key '" + std::string(*resolved_hue) + "' must be note-like or time-like");
    hue_values = catalog_shelf_to_plot_labels(hue_shelf, options_);
    keys.emplace_back(*resolved_hue);
  }
  constexpr std::size_t kX = 0, kY = 1, kHue = 2;

  // x, y (and hue) on the plot's rows; a text or time x is drawn on its own labelled axis.
  const auto rows = catalog_plot_rows(base_, keys, catalog_plot_policy(base_, keys, options.ragged, options.align),
                                      options_, where);
  const auto x_shelf = base_.keys(x_key).to_shelf();
  const bool labelled_axis = catalog_shelf_prefers_labeled_axis(x_shelf);
  const auto axis = labelled_axis ? catalog_resolve_axis_from_shelf(x_shelf, x_key, where, options_) : CatalogResolvedAxis{};
  const auto x_values = labelled_axis ? axis.values : catalog_stream_to_plot_numeric_values(base_.keys(x_key));
  const auto y_values = catalog_stream_to_plot_numeric_values(base_.keys(y_key));

  std::vector<std::string> groups;
  std::unordered_map<std::string, std::size_t> group_index;
  std::vector<std::vector<double>> grouped_x, grouped_y;
  const auto n = rows.positions.front().size();
  for (std::size_t r = 0; r < n; ++r) {
    if (!catalog_plot_row_kept(rows, r)) continue;
    const auto xv = catalog_plot_value(rows, kX, r, x_values);
    const auto yv = catalog_plot_value(rows, kY, r, y_values);
    if (!std::isfinite(xv) || !std::isfinite(yv)) continue;
    std::string group = std::string(y_key);
    if (resolved_hue.has_value()) {
      const auto h = rows.positions[kHue][r];
      if (h < 0) continue;  // a point needs its hue
      group = hue_values[static_cast<std::size_t>(h)];
    }
    const auto [it, inserted] = group_index.emplace(group, groups.size());
    if (inserted) {
      groups.push_back(group);
      grouped_x.emplace_back();
      grouped_y.emplace_back();
    }
    grouped_x[it->second].push_back(xv);
    grouped_y[it->second].push_back(yv);
  }

  auto fig = make_catalog_studio();
  catalog_apply_figure_options(fig, options_);
  auto& pane = fig.pane2();
  catalog_setup_pane(pane, resolved_hue.has_value(), options_);
  if (labelled_axis) {
    catalog_apply_axis(pane, axis, options_);
  } else {
    pane.x_label(std::string(x_key));
  }
  pane.y_label(std::string(y_key));
  for (std::size_t g = 0; g < groups.size(); ++g) {
    auto& trace = flash::scatterplot(pane, grouped_x[g], grouped_y[g]);
    trace.label(groups[g]);
    catalog_style_trace(trace, g, options.scatter.alpha, options.scatter.line_width);
  }
  return fig;
}

pluss::pl::Studio CatalogPlotAccessor::bar_y(pluss::msharp::RangeView::Of<std::string_view> y_keys,
                                           std::optional<std::string_view> x_key,
                                           const CatalogBarPlotOptions& options) const {
  return catalog_make_xy_figure_aligned(
      base_, y_keys, x_key, options_, keys_, options, "Catalog::plot().bar",
      [](Pane& pane,
         const std::vector<double>& x_values,
         const std::vector<double>& y_values,
         const std::string& name,
         std::size_t index,
         const CatalogBarPlotOptions& bar_options) {
        flash::BarPlotOptions core_options;
        core_options.horizontal = bar_options.horizontal;
        auto& trace = bar_options.horizontal ? flash::barplot(pane, y_values, x_values, core_options)
                                             : flash::barplot(pane, x_values, y_values, core_options);
        trace.label(name);
        catalog_style_trace(trace, index, 0.88, 1.0);
      });
}

pluss::pl::Studio CatalogPlotAccessor::hist(std::string_view key, std::int64_t bins) const {
  CatalogHistPlotOptions options;
  options.bins = bins;
  return hist(key, options);
}

pluss::pl::Studio CatalogPlotAccessor::hist(pluss::msharp::RangeView::Of<std::string_view> keys,
                                            std::int64_t bins) const {
  CatalogHistPlotOptions options;
  options.bins = bins;
  return hist(keys, options);
}

pluss::pl::Studio CatalogPlotAccessor::hist(std::string_view key,
                                            const CatalogHistPlotOptions& options) const {
  return hist(pluss::msharp::RangeView::Of<std::string_view>({key}), options);
}

pluss::pl::Studio CatalogPlotAccessor::hist(pluss::msharp::RangeView::Of<std::string_view> keys,
                                            const CatalogHistPlotOptions& options) const {
  const auto names = catalog_resolve_plot_keys(base_, keys, "Catalog::plot().hist", options.keys, keys_);
  auto fig = make_catalog_studio();
  catalog_apply_figure_options(fig, options_);
  auto& pane = fig.pane2();
  catalog_setup_pane(pane, names.size() > 1, options_);
  pane.x_label("value").y_label("count");

  const auto bins = static_cast<int>(std::max<std::int64_t>(1, options.bins > 0 ? options.bins : options_.default_bins));
  for (std::size_t i = 0; i < names.size(); ++i) {
    auto values = catalog_shelf_to_plot_numeric_series(base_.keys(names[i]).to_shelf());
    auto& trace = flash::histplot(pane, values, bins);
    trace.label(names[i]);
    catalog_style_trace(trace, i, options.alpha, options.line_width);
  }
  return fig;
}

pluss::pl::Studio CatalogPlotAccessor::density(std::string_view key, std::int64_t points) const {
  CatalogDensityPlotOptions options;
  options.points = points;
  return density(key, options);
}

pluss::pl::Studio CatalogPlotAccessor::density(pluss::msharp::RangeView::Of<std::string_view> keys,
                                               std::int64_t points) const {
  CatalogDensityPlotOptions options;
  options.points = points;
  return density(keys, options);
}

pluss::pl::Studio CatalogPlotAccessor::density(std::string_view key,
                                               const CatalogDensityPlotOptions& options) const {
  return density(pluss::msharp::RangeView::Of<std::string_view>({key}), options);
}

pluss::pl::Studio CatalogPlotAccessor::density(pluss::msharp::RangeView::Of<std::string_view> keys,
                                               const CatalogDensityPlotOptions& options) const {
  const auto names = catalog_resolve_plot_keys(base_, keys, "Catalog::plot().density", options.keys, keys_);
  auto fig = make_catalog_studio();
  catalog_apply_figure_options(fig, options_);
  auto& pane = fig.pane2();
  catalog_setup_pane(pane, names.size() > 1, options_);
  pane.x_label("value").y_label("density");

  const auto points = std::max<std::int64_t>(16, options.points);
  for (std::size_t i = 0; i < names.size(); ++i) {
    auto values = catalog_shelf_to_plot_numeric_series(base_.keys(names[i]).to_shelf());
    auto& trace = flash::kdeplot(pane, values, points);
    trace.label(names[i]);
    catalog_style_trace(trace, i, options.alpha, options.line_width);
  }
  return fig;
}

pluss::pl::Studio CatalogPlotAccessor::corr_heatmap(pluss::msharp::RangeView::Of<std::string_view> keys) const {
  return corr_heatmap(keys, CatalogCorrHeatmapPlotOptions{});
}

pluss::pl::Studio CatalogPlotAccessor::corr_heatmap(pluss::msharp::RangeView::Of<std::string_view> keys,
                                                    const CatalogCorrHeatmapPlotOptions& options) const {
  catalog_reject_feature_selection(options.heatmap.features, "Catalog::plot().corr_heatmap");
  const auto names = catalog_resolve_plot_keys(base_, keys, "Catalog::plot().corr_heatmap", options.keys, keys_);
  PLUSS_CHECK(names.size() >= 2, "Catalog::plot().corr_heatmap: need at least two plottable streams");

  const CatalogPairs pairs(base_, names, options.ragged, options.align, options_, "Catalog::plot().corr_heatmap");
  const auto corr_method = catalog_map_corr_method(options.method);

  std::vector<std::vector<double>> rows;
  rows.reserve(names.size());
  for (std::size_t row = 0; row < names.size(); ++row) {
    std::vector<double> corr_row;
    corr_row.reserve(names.size());
    for (std::size_t col = 0; col < names.size(); ++col) {
      if (row == col) {
        corr_row.push_back(1.0);
        continue;
      }
      auto pair = pairs.pair(col, row);
      if (pair.x.size() < 2) {
        corr_row.push_back(std::numeric_limits<double>::quiet_NaN());
        continue;
      }
      const auto x = pluss::table::Shelf(pluss::make_series(pair.x, {static_cast<std::int64_t>(pair.x.size())}));
      const auto y = pluss::table::Shelf(pluss::make_series(pair.y, {static_cast<std::int64_t>(pair.y.size())}));
      corr_row.push_back(x.corr(y, corr_method));
    }
    rows.push_back(std::move(corr_row));
  }

  auto fig = make_catalog_studio();
  catalog_apply_figure_options(fig, options_);
  auto& pane = fig.pane2();
  catalog_setup_pane(pane, false, options_);

  const auto axis_positions = catalog_positional_plot_x(static_cast<std::int64_t>(names.size()));
  auto z = catalog_matrix_series_from_rows(rows);
  pluss::pl::flash::HeatmapOptions heatmap_options;
  heatmap_options.annotate_levels = options.heatmap.annotate_levels;
  heatmap_options.scale_guide = options.heatmap.scale_guide;
  heatmap_options.borderless = options.heatmap.borderless;
  auto& trace = flash::heatmap(pane, axis_positions, axis_positions, z, heatmap_options);
  trace.label("corr").shade(pluss::pl::ShadeMode::Smooth);

  const auto name_views = catalog_label_views(names);
  const auto name_range = pluss::msharp::RangeView::Of<std::string_view>(name_views);
  pane.x_ticks(axis_positions, name_range).y_ticks(axis_positions, name_range);
  pane.x_label("feature").y_label("feature");
  return fig;
}

pluss::pl::Studio CatalogPlotAccessor::scatter_matrix(pluss::msharp::RangeView::Of<std::string_view> keys) const {
  return scatter_matrix(keys, CatalogScatterMatrixPlotOptions{});
}

pluss::pl::Studio CatalogPlotAccessor::scatter_matrix(pluss::msharp::RangeView::Of<std::string_view> keys,
                                                      pluss::table::ScatterMatrixTriangle triangle) const {
  CatalogScatterMatrixPlotOptions options;
  options.matrix.pair.triangle = triangle;
  return scatter_matrix(keys, options);
}

pluss::pl::Studio CatalogPlotAccessor::scatter_matrix(pluss::msharp::RangeView::Of<std::string_view> keys,
                                                      const CatalogScatterMatrixPlotOptions& options) const {
  catalog_reject_feature_selection(options.matrix.features, "Catalog::plot().scatter_matrix");
  const auto names = catalog_resolve_plot_keys(base_, keys, "Catalog::plot().scatter_matrix", options.keys, keys_);
  PLUSS_CHECK(names.size() >= 2, "Catalog::plot().scatter_matrix: need at least two plottable streams");

  const CatalogPairs pairs(base_, names, options.ragged, options.align, options_, "Catalog::plot().scatter_matrix");
  auto pair_options = options.matrix.pair;
  if (options.matrix.corner && pair_options.triangle == pluss::table::ScatterMatrixTriangle::Full) {
    pair_options.triangle = pluss::table::ScatterMatrixTriangle::Lower;
  }
  if (pair_options.labels.empty()) {
    pair_options.labels = names;
  }

  auto fig = make_catalog_studio();
  fig.mosaic(static_cast<std::int64_t>(names.size()),
             static_cast<std::int64_t>(names.size()),
             pair_options.grid_gap_x,
             pair_options.grid_gap_y);

  if (!options_.width.has_value() && !options_.height.has_value() && pair_options.auto_size) {
    const double width = std::max(pair_options.min_width,
                                  pair_options.outer_pad_x
                                      + static_cast<double>(names.size()) * pair_options.cell_width);
    const double height = std::max(pair_options.min_height,
                                   pair_options.outer_pad_y
                                       + static_cast<double>(names.size()) * pair_options.cell_height);
    fig.size(width, height);
  }
  catalog_apply_figure_options(fig, options_);

  for (std::size_t row = 0; row < names.size(); ++row) {
    for (std::size_t col = 0; col < names.size(); ++col) {
      const bool visible =
          pair_options.triangle == pluss::table::ScatterMatrixTriangle::Full
          || (pair_options.triangle == pluss::table::ScatterMatrixTriangle::Lower && row >= col)
          || (pair_options.triangle == pluss::table::ScatterMatrixTriangle::Upper && row <= col);
      if (!visible) {
        continue;
      }

      auto& pane = fig.pane2();
      pane.place(static_cast<std::int64_t>(row), static_cast<std::int64_t>(col));
      pane.grid(pair_options.show_grid ? pluss::pl::GridStyle::Major : pluss::pl::GridStyle::None);
      pane.legend(pluss::pl::KeyPlace::None);

      if (row == col) {
        const auto values = catalog_shelf_to_plot_numeric_series(base_.keys(names[row]).to_shelf());
        if (values.numel() > 0) {
          if (pair_options.diag_kind == pluss::pl::flash::PairPlotDiagKind::Density) {
            auto& trace = flash::kdeplot(pane, values, pair_options.diag_density_points);
            trace.label(names[row]);
            catalog_style_trace(trace, row, 1.0, pair_options.diag_trace_width);
            pane.y_label("density");
          } else {
            auto& trace = flash::histplot(pane, values, static_cast<int>(std::max<std::int64_t>(1, pair_options.diag_bins)));
            trace.label(names[row]);
            catalog_style_trace(trace, row, 0.95, pair_options.diag_trace_width);
            pane.y_label("count");
          }
        }
        pane.x_label(names[col]);
        continue;
      }

      auto pair = pairs.pair(col, row);
      pair = catalog_downsample_pair(std::move(pair), pair_options.max_points);
      if (!pair.x.empty()) {
        if (pair_options.kind == pluss::pl::flash::PairPlotKind::Reg) {
          pluss::pl::flash::RegPlotOptions reg_options;
          reg_options.show_scatter = true;
          reg_options.show_fit = true;
          reg_options.show_ci = false;
          auto& trace = flash::regplot(pane, pair.x, pair.y, reg_options);
          trace.label(names[row] + "_vs_" + names[col]);
          catalog_style_trace(trace, row + col, 0.92, pair_options.scatter_trace_width);
        } else {
          auto& trace = flash::scatterplot(pane, pair.x, pair.y);
          trace.label(names[row] + "_vs_" + names[col]);
          catalog_style_trace(trace, row + col, 0.92, pair_options.scatter_trace_width);
        }
      }

      pane.x_label(names[col]).y_label(names[row]);
    }
  }

  return fig;
}

pluss::pl::Studio CatalogPlotAccessor::auto_plot() const {
  return auto_plot(CatalogAutoPlotOptions{});
}

pluss::pl::Studio CatalogPlotAccessor::auto_plot(const CatalogAutoPlotOptions& options) const {
  PLUSS_CHECK(base_.defined(), "Catalog::plot().auto_plot: undefined handle");
  PLUSS_CHECK(!base_.empty(), "Catalog::plot().auto_plot: empty catalog");
  const auto numeric_keys = catalog_resolve_plot_keys(base_, {}, "Catalog::plot().auto_plot", options.keys, keys_);
  if (numeric_keys.size() == 1) {
    return base_.keys(numeric_keys.front()).plot(options_).auto_plot();
  }
  CatalogLinePlotOptions line_options;
  line_options.keys.include_keys = numeric_keys;
  return line(line_options);
}

CatalogPlot3DAccessor::CatalogPlot3DAccessor(Catalog base, pluss::table::DataFramePlotOptions options)
    : base_(std::move(base)), options_(std::move(options)) {}

void CatalogPlot3DAccessor::apply_figure_options(pluss::pl::Studio& figure) const {
  const double width = options_.width.value_or(figure.extent().width);
  const double height = options_.height.value_or(figure.extent().height);
  figure.size(width, height);
  if (options_.use_tight_layout) {
    figure.tight_layout(true, options_.tight_layout_padding);
  }
}

pluss::pl::Studio CatalogPlot3DAccessor::scatter(std::string_view x_key,
                                                 std::string_view y_key,
                                                 std::string_view z_key,
                                                 std::optional<std::string_view> size_key,
                                                 std::optional<std::string_view> color_key,
                                                 const pluss::table::Scatter3DPlotOptions& options) const {
  CatalogScatter3DPlotOptions catalog_options;
  catalog_options.align = options.align.mode;
  catalog_options.align_by = options.align.align_by;
  catalog_options.pad_scalar = options.align.pad_scalar;
  catalog_options.scatter = options;
  return scatter(x_key, y_key, z_key, size_key, color_key, catalog_options);
}

pluss::pl::Studio CatalogPlot3DAccessor::scatter(std::string_view x_key,
                                                 std::string_view y_key,
                                                 std::string_view z_key,
                                                 std::optional<std::string_view> size_key,
                                                 std::optional<std::string_view> color_key,
                                                 const CatalogScatter3DPlotOptions& options) const {
  PLUSS_CHECK(base_.contains(x_key), "Catalog::plot3d().scatter: unknown x key '" + std::string(x_key) + "'");
  PLUSS_CHECK(base_.contains(y_key), "Catalog::plot3d().scatter: unknown y key '" + std::string(y_key) + "'");
  PLUSS_CHECK(base_.contains(z_key), "Catalog::plot3d().scatter: unknown z key '" + std::string(z_key) + "'");
  if (size_key.has_value()) {
    PLUSS_CHECK(base_.contains(*size_key), "Catalog::plot3d().scatter: unknown size key '" + std::string(*size_key) + "'");
  }
  if (color_key.has_value()) {
    PLUSS_CHECK(base_.contains(*color_key), "Catalog::plot3d().scatter: unknown color key '" + std::string(*color_key) + "'");
  }

  // Keys may be ragged relative to each other (Catalog enforces per-key type
  // homogeneity, not length homogeneity across keys), so every requested
  // column is reconciled together -- by shared axis labels when all of them
  // carry labels, otherwise positionally. The first requested key anchors
  // the domain for strict/pad modes.
  std::vector<std::string> keys{std::string(x_key), std::string(y_key), std::string(z_key)};
  if (size_key.has_value()) keys.emplace_back(*size_key);
  if (color_key.has_value()) keys.emplace_back(*color_key);
  const auto columns =
      catalog_plot_columns(base_, keys, catalog_plot3d_policy(base_, keys, options), options_, "Catalog::plot3d().scatter");
  const auto& x = columns[0];
  const auto& y = columns[1];
  const auto& z = columns[2];
  const auto n = static_cast<std::int64_t>(x.size());

  auto fig = make_catalog_studio();
  auto& pane = fig.pane3("scatter3d");
  pane.grid(pluss::pl::GridStyle::Major).legend(pluss::pl::KeyPlace::Auto);
  pane.x_label(std::string(x_key)).y_label(std::string(y_key)).z_label(std::string(z_key));
  pluss::table::plot::detail::apply_3d_scene_options(pane, options.scatter.scene);

  pluss::pl::Trace* trace = nullptr;
  if (size_key.has_value()) {
    const auto& s = columns[3];
    if (color_key.has_value()) {
      const auto& c = columns[4];
      trace = &flash::cloud3(pane, x, y, z, s, c).label("scatter3d");
    } else {
      trace = &flash::cloud3(pane, x, y, z, s).label("scatter3d");
    }
  } else if (color_key.has_value()) {
    const auto& c = columns[3];
    std::vector<double> default_size(static_cast<std::size_t>(n), options.scatter.default_marker_size);
    trace = &flash::cloud3(pane, x, y, z, default_size, c).label("scatter3d");
  } else {
    trace = &flash::cloud3(pane, x, y, z).label("scatter3d");
  }
  if (trace != nullptr) {
    pluss::table::plot::detail::apply_3d_trace_options(*trace, options.scatter.trace);
  }

  apply_figure_options(fig);
  return fig;
}

pluss::pl::Studio CatalogPlot3DAccessor::line(std::string_view x_key,
                                              std::string_view y_key,
                                              std::string_view z_key,
                                              const pluss::table::Line3DPlotOptions& options) const {
  CatalogLine3DPlotOptions catalog_options;
  catalog_options.align = options.align.mode;
  catalog_options.align_by = options.align.align_by;
  catalog_options.pad_scalar = options.align.pad_scalar;
  catalog_options.line = options;
  return line(x_key, y_key, z_key, catalog_options);
}

pluss::pl::Studio CatalogPlot3DAccessor::line(std::string_view x_key,
                                              std::string_view y_key,
                                              std::string_view z_key,
                                              const CatalogLine3DPlotOptions& options) const {
  PLUSS_CHECK(base_.contains(x_key), "Catalog::plot3d().line: unknown x key '" + std::string(x_key) + "'");
  PLUSS_CHECK(base_.contains(y_key), "Catalog::plot3d().line: unknown y key '" + std::string(y_key) + "'");
  PLUSS_CHECK(base_.contains(z_key), "Catalog::plot3d().line: unknown z key '" + std::string(z_key) + "'");

  const std::vector<std::string> keys{std::string(x_key), std::string(y_key), std::string(z_key)};
  const auto columns =
      catalog_plot_columns(base_, keys, catalog_plot3d_policy(base_, keys, options), options_, "Catalog::plot3d().line");
  const auto& x = columns[0];
  const auto& y = columns[1];
  const auto& z = columns[2];

  auto fig = make_catalog_studio();
  auto& pane = fig.pane3("line3d");
  pane.grid(pluss::pl::GridStyle::Major).legend(pluss::pl::KeyPlace::Auto);
  pane.x_label(std::string(x_key)).y_label(std::string(y_key)).z_label(std::string(z_key));
  pluss::table::plot::detail::apply_3d_scene_options(pane, options.line.scene);

  auto& trace = flash::path3(pane, x, y, z).label("line3d");
  pluss::table::plot::detail::apply_3d_trace_options(trace, options.line.trace);
  apply_figure_options(fig);
  return fig;
}

pluss::pl::Studio CatalogPlot3DAccessor::hist(std::string_view x_key,
                                              std::string_view y_key,
                                              const pluss::table::Hist3DPlotOptions& options) const {
  CatalogHist3DPlotOptions catalog_options;
  catalog_options.align = options.align.mode;
  catalog_options.align_by = options.align.align_by;
  catalog_options.pad_scalar = options.align.pad_scalar;
  catalog_options.hist = options;
  return hist(x_key, y_key, catalog_options);
}

pluss::pl::Studio CatalogPlot3DAccessor::hist(std::string_view x_key,
                                              std::string_view y_key,
                                              const CatalogHist3DPlotOptions& options) const {
  PLUSS_CHECK(base_.contains(x_key), "Catalog::plot3d().hist: unknown x key '" + std::string(x_key) + "'");
  PLUSS_CHECK(base_.contains(y_key), "Catalog::plot3d().hist: unknown y key '" + std::string(y_key) + "'");

  const std::vector<std::string> keys{std::string(x_key), std::string(y_key)};
  const auto columns =
      catalog_plot_columns(base_, keys, catalog_plot3d_policy(base_, keys, options), options_, "Catalog::plot3d().hist");
  const auto& x = columns[0];
  const auto& y = columns[1];

  auto fig = make_catalog_studio();
  auto& pane = fig.pane3("hist3d");
  pane.grid(pluss::pl::GridStyle::Major).legend(pluss::pl::KeyPlace::Auto);
  pane.x_label(std::string(x_key)).y_label(std::string(y_key)).z_label(options.hist.normalize ? "density" : "count");
  pluss::table::plot::detail::apply_3d_scene_options(pane, options.hist.scene);

  pluss::pl::flash::Hist3DOptions hist_options;
  hist_options.bins_x = options.hist.bins_x;
  hist_options.bins_y = options.hist.bins_y;
  hist_options.normalize = options.hist.normalize;
  hist_options.smooth = options.hist.smooth;
  hist_options.smooth_passes = options.hist.smooth_passes;
  hist_options.as_surface = options.hist.as_surface;
  hist_options.as_wireframe = options.hist.as_wireframe;

  auto& trace = flash::hist3d(pane, x, y, hist_options).label(options.hist.normalize ? "density" : "count");
  pluss::table::plot::detail::apply_3d_trace_options(trace, options.hist.trace);
  apply_figure_options(fig);
  return fig;
}

namespace {
TabelizePolicy complete_triples() {
  TabelizePolicy policy;
  policy.align = Align::Inner;
  return policy;
}
}  // namespace

// surface()/wireframe() need the same case/x/y pivot-grid aggregation that
// DataFramePlot3DAccessor::surface/wireframe already implement (via
// DataFrame::pivot_table + build_pivot_grid_3d) -- delegating through
// tabelize() reuses that vectorized logic exactly rather than duplicating
// it at the kindle layer. Projecting down to just {x_key, y_key, z_key}
// before tabelizing matters: tabelizing the whole catalog would let an
// unrelated ragged key elsewhere change the alignment of the three keys
// actually being plotted. A surface needs complete (x, y, z) triples, so it
// asks for Align::Inner explicitly rather than relying on the default (which
// pads).
pluss::pl::Studio CatalogPlot3DAccessor::surface(std::string_view x_key,
                                                 std::string_view y_key,
                                                 std::string_view z_key,
                                                 pluss::table::DataFrame::GroupOp op,
                                                 const pluss::table::Surface3DPlotOptions& options) const {
  PLUSS_CHECK(base_.contains(x_key), "Catalog::plot3d().surface: unknown x key '" + std::string(x_key) + "'");
  PLUSS_CHECK(base_.contains(y_key), "Catalog::plot3d().surface: unknown y key '" + std::string(y_key) + "'");
  PLUSS_CHECK(base_.contains(z_key), "Catalog::plot3d().surface: unknown z key '" + std::string(z_key) + "'");
  return base_.keys({x_key, y_key, z_key}).tabelize(complete_triples()).plot3d(options_).surface(x_key, y_key, z_key, op, options);
}

pluss::pl::Studio CatalogPlot3DAccessor::wireframe(std::string_view x_key,
                                                   std::string_view y_key,
                                                   std::string_view z_key,
                                                   pluss::table::DataFrame::GroupOp op,
                                                   const pluss::table::Wireframe3DPlotOptions& options) const {
  PLUSS_CHECK(base_.contains(x_key), "Catalog::plot3d().wireframe: unknown x key '" + std::string(x_key) + "'");
  PLUSS_CHECK(base_.contains(y_key), "Catalog::plot3d().wireframe: unknown y key '" + std::string(y_key) + "'");
  PLUSS_CHECK(base_.contains(z_key), "Catalog::plot3d().wireframe: unknown z key '" + std::string(z_key) + "'");
  return base_.keys({x_key, y_key, z_key}).tabelize(complete_triples()).plot3d(options_).wireframe(x_key, y_key, z_key, op, options);
}

CatalogKeyAccessor::CatalogKeyAccessor(Catalog base, std::vector<std::string> keys)
    : base_(std::move(base)), keys_(std::move(keys)) {
  PLUSS_CHECK(base_.defined(), "Catalog::keys: undefined handle");
  if (base_.empty()) return;
  PLUSS_CHECK(!keys_.empty(), "Catalog::keys: at least one key is required");
  for (const auto& key : keys_) {
    PLUSS_CHECK(base_.contains(key), "Catalog::keys: unknown key '" + key + "'", key, base_.keys());
  }
}

CatalogCastAccessor CatalogKeyAccessor::cast() const {
  return CatalogCastAccessor(base_, keys_, {});
}

CatalogCastAccessor CatalogKeyAccessor::cast(const pluss::table::ShelfCastOptions& options) const {
  return CatalogCastAccessor(base_, keys_, options);
}

CatalogNoteAccessor CatalogKeyAccessor::nt() const {
  return CatalogNoteAccessor(base_, keys_);
}

CatalogTimelineAccessor CatalogKeyAccessor::tl() const {
  return CatalogTimelineAccessor(base_, keys_);
}

CatalogTimeSeriesAccessor CatalogKeyAccessor::ts() const {
  return CatalogTimeSeriesAccessor(base_, keys_);
}

CatalogTimeSeriesAccessor CatalogKeyAccessor::ts(const CatalogTsOptions& options) const {
  return CatalogTimeSeriesAccessor(base_, keys_, options);
}

Catalog CatalogKeyAccessor::fillnull(double value) const {
  return map_selected_([&](const Stream& stream) {
    return stream.kind() == StreamKind::Series ? stream.fillnull(value) : stream;
  });
}

Catalog CatalogKeyAccessor::fillnull(std::string_view value) const {
  return map_selected_([&](const Stream& stream) {
    return stream.kind() == StreamKind::Note ? stream.fillnull(value) : stream;
  });
}

Catalog CatalogKeyAccessor::fillnull(const pluss::Timeline& value) const {
  return map_selected_([&](const Stream& stream) {
    return stream.kind() == StreamKind::Timeline
               ? stream.fillnull(value)
               : stream;
  });
}

Catalog CatalogKeyAccessor::fillnull(const pluss::Duration& value) const {
  return map_selected_([&](const Stream& stream) {
    return stream.kind() == StreamKind::Duration ? stream.fillnull(value) : stream;
  });
}

Catalog CatalogKeyAccessor::dropnull() const {
  std::optional<pluss::table::Shelf> keep;
  for (const auto& key : keys_) {
    const auto valid = base_.keys(key).notnull().to_shelf();
    keep = keep.has_value() ? keep->land(valid) : valid;
  }
  if (!keep.has_value()) return base_;

  const auto mask = keep->as_series();
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(base_.nkeys()));
  for (const auto& key : base_.keys()) {
    out.emplace_back(key, base_.keys(key).filter(mask));
  }
  return carry_policy(Catalog(std::move(out)), base_);
}

Catalog CatalogKeyAccessor::ffill() const {
  return map_selected_([](const Stream& stream) { return stream.ffill(); });
}

Catalog CatalogKeyAccessor::bfill() const {
  return map_selected_([](const Stream& stream) { return stream.bfill(); });
}

Catalog CatalogKeyAccessor::isnull() const {
  return map_selected_([](const Stream& stream) { return stream.isnull(); });
}

Catalog CatalogKeyAccessor::notnull() const {
  return map_selected_([](const Stream& stream) { return stream.notnull(); });
}

Catalog CatalogKeyAccessor::invalid() const {
  return map_selected_([](const Stream& stream) { return stream.invalid(); });
}

Catalog CatalogKeyAccessor::distinct(DistinctOptions options) const {
  return map_selected_([&](const Stream& stream) { return stream.distinct(options); });
}

Catalog CatalogKeyAccessor::freq(FreqOptions options) const {
  return map_selected_([&](const Stream& stream) { return stream.freq(options); });
}

Catalog CatalogKeyAccessor::ndistinct(DistinctOptions options) const {
  return map_selected_([&](const Stream& stream) { return stream.ndistinct(options).stream(); });
}

Catalog CatalogKeyAccessor::astype(pluss::codem::ScalarType dtype) const {
  return map_selected_([&](const Stream& stream) { return stream.astype(dtype); });
}

Catalog CatalogKeyAccessor::map(const std::function<Stream(const Stream&)>& fn) const {
  PLUSS_CHECK(static_cast<bool>(fn), "Catalog::keys().map: function is empty");
  return map_selected_([&](const Stream& stream) { return stream.map(fn); });
}

CatalogKeyAxisAccessor::CatalogKeyAxisAccessor(Catalog base) : base_(std::move(base)) {}

Catalog CatalogKeyAxisAccessor::like(std::string_view needle, bool case_sensitive) const {
  PLUSS_CHECK(base_.defined(), "Catalog::keyaxis: undefined handle");
  const auto token = case_sensitive ? std::string(needle) : lowercase_copy(needle);
  std::vector<std::string> selected;
  selected.reserve(static_cast<std::size_t>(base_.nkeys()));
  for (const auto& key : base_.keys()) {
    const auto hay = case_sensitive ? key : lowercase_copy(key);
    if (hay.find(token) != std::string::npos) selected.push_back(key);
  }
  return project_catalog(base_, selected, "Catalog::keyaxis().like");
}

Catalog CatalogKeyAxisAccessor::match(std::string_view pattern) const {
  PLUSS_CHECK(base_.defined(), "Catalog::keyaxis: undefined handle");
  try {
    const std::regex rx{std::string(pattern)};
    std::vector<std::string> selected;
    selected.reserve(static_cast<std::size_t>(base_.nkeys()));
    for (const auto& key : base_.keys()) {
      if (std::regex_search(key, rx)) selected.push_back(key);
    }
    return project_catalog(base_, selected, "Catalog::keyaxis().match");
  } catch (const std::regex_error& e) {
    PLUSS_FAIL("Catalog::keyaxis().match: invalid regex '" + std::string(pattern) + "': " + std::string(e.what()));
  }
}

Catalog CatalogKeyAxisAccessor::series() const {
  PLUSS_CHECK(base_.defined(), "Catalog::keyaxis: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(base_.nkeys()));
  for (const auto& key : base_.keys()) {
    const auto stream = base_.keys(key);
    if (stream.kind() == StreamKind::Series) out.emplace_back(key, std::move(stream));
  }
  return Catalog(std::move(out));
}

Catalog CatalogKeyAxisAccessor::note() const {
  PLUSS_CHECK(base_.defined(), "Catalog::keyaxis: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(base_.nkeys()));
  for (const auto& key : base_.keys()) {
    const auto stream = base_.keys(key);
    if (stream.kind() == StreamKind::Note) out.emplace_back(key, std::move(stream));
  }
  return Catalog(std::move(out));
}

Catalog CatalogKeyAxisAccessor::timeline() const {
  PLUSS_CHECK(base_.defined(), "Catalog::keyaxis: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(base_.nkeys()));
  for (const auto& key : base_.keys()) {
    const auto stream = base_.keys(key);
    if (stream.kind() == StreamKind::Timeline) {
      out.emplace_back(key, std::move(stream));
    }
  }
  return Catalog(std::move(out));
}

Catalog CatalogKeyAxisAccessor::duration() const {
  PLUSS_CHECK(base_.defined(), "Catalog::keyaxis: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(base_.nkeys()));
  for (const auto& key : base_.keys()) {
    const auto stream = base_.keys(key);
    if (stream.kind() == StreamKind::Duration) out.emplace_back(key, std::move(stream));
  }
  return Catalog(std::move(out));
}

Catalog CatalogKeyAxisAccessor::prefix(std::string_view prefix) const {
  PLUSS_CHECK(base_.defined(), "Catalog::keyaxis: undefined handle");
  std::vector<std::string> selected;
  selected.reserve(static_cast<std::size_t>(base_.nkeys()));
  const auto token = std::string(prefix);
  for (const auto& key : base_.keys()) {
    if (key.rfind(token, 0) == 0) selected.push_back(key);
  }
  return project_catalog(base_, selected, "Catalog::keyaxis().prefix");
}

Catalog CatalogKeyAxisAccessor::suffix(std::string_view suffix) const {
  PLUSS_CHECK(base_.defined(), "Catalog::keyaxis: undefined handle");
  std::vector<std::string> selected;
  selected.reserve(static_cast<std::size_t>(base_.nkeys()));
  const auto token = std::string(suffix);
  for (const auto& key : base_.keys()) {
    if (key.size() >= token.size() &&
        key.compare(key.size() - token.size(), token.size(), token) == 0) {
      selected.push_back(key);
    }
  }
  return project_catalog(base_, selected, "Catalog::keyaxis().suffix");
}

CatalogCastAccessor::CatalogCastAccessor(Catalog base,
                                         std::vector<std::string> keys,
                                         pluss::table::ShelfCastOptions options)
    : keysel_(std::move(base), std::move(keys)),
      options_(std::move(options)) {}

Catalog CatalogCastAccessor::series() const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.cast(options_).series(); });
}

Catalog CatalogCastAccessor::note() const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.cast(options_).note(); });
}

Catalog CatalogCastAccessor::timeline() const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.cast(options_).timeline(); });
}

Catalog CatalogCastAccessor::duration() const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.cast(options_).duration(); });
}

CatalogNoteAccessor::CatalogNoteAccessor(Catalog base, std::vector<std::string> keys)
    : keysel_(std::move(base), std::move(keys)) {}

#define PLUSS_CATALOG_NOTE_UNARY(method) \
  Catalog CatalogNoteAccessor::method() const { \
    return keysel_.map_selected_([](const Stream& stream) { return stream.nt().method(); }); \
  }

PLUSS_CATALOG_NOTE_UNARY(strip)
PLUSS_CATALOG_NOTE_UNARY(lstrip)
PLUSS_CATALOG_NOTE_UNARY(rstrip)
PLUSS_CATALOG_NOTE_UNARY(lower)
PLUSS_CATALOG_NOTE_UNARY(upper)
PLUSS_CATALOG_NOTE_UNARY(casefold)
PLUSS_CATALOG_NOTE_UNARY(titlecase)
PLUSS_CATALOG_NOTE_UNARY(length)

#undef PLUSS_CATALOG_NOTE_UNARY

Catalog CatalogNoteAccessor::strip(std::string_view chars) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().strip(chars); });
}

Catalog CatalogNoteAccessor::lstrip(std::string_view chars) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().lstrip(chars); });
}

Catalog CatalogNoteAccessor::rstrip(std::string_view chars) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().rstrip(chars); });
}

Catalog CatalogNoteAccessor::starts(std::string_view prefix) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().starts(prefix); });
}

Catalog CatalogNoteAccessor::ends(std::string_view suffix) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().ends(suffix); });
}

Catalog CatalogNoteAccessor::has(std::string_view needle,
                                 const pluss::table::TextOptions& options) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().has(needle, options); });
}

Catalog CatalogNoteAccessor::count(std::string_view pattern) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().count(pattern); });
}

Catalog CatalogNoteAccessor::count(std::string_view pattern,
                                   const pluss::table::TextOptions& options) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().count(pattern, options); });
}

Catalog CatalogNoteAccessor::matches(std::string_view pattern, bool full) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().matches(pattern, full); });
}

Catalog CatalogNoteAccessor::fullmatch(std::string_view pattern) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().fullmatch(pattern); });
}

namespace {

// The one key a text expansion reads, as DataFrame's single-feature rule.
Stream one_text_key(const Catalog& base, const std::vector<std::string>& keys, std::string_view method) {
  PLUSS_CHECK(keys.size() == 1, "Catalog::nt()." + std::string(method) +
                                    " requires one key; select it with keys({\"name\"}).nt()");
  const auto stream = base.keys(keys.front());
  PLUSS_CHECK(stream.kind() == StreamKind::Note, "Catalog::nt()." + std::string(method) + ": the key must hold text");
  return stream;
}

} // namespace

Catalog CatalogNoteAccessor::findall(std::string_view pattern) const {
  return one_text_key(keysel_.base_, keysel_.keys_, "findall").nt().findall(pattern);
}

Catalog CatalogNoteAccessor::findall(
    std::string_view pattern,
    const pluss::table::TextOptions& options) const {
  return one_text_key(keysel_.base_, keysel_.keys_, "findall").nt().findall(pattern, options);
}

Catalog CatalogNoteAccessor::split(
    std::string_view delimiter,
    std::int64_t limit,
    std::string prefix) const {
  return one_text_key(keysel_.base_, keysel_.keys_, "split").nt().split(delimiter, limit, prefix);
}

Catalog CatalogNoteAccessor::split(
    std::string_view pattern,
    const pluss::table::TextOptions& options) const {
  return one_text_key(keysel_.base_, keysel_.keys_, "split").nt().split(pattern, options);
}

Catalog CatalogNoteAccessor::partition(
    std::string_view separator,
    std::string prefix) const {
  return one_text_key(keysel_.base_, keysel_.keys_, "partition").nt().partition(separator, prefix);
}

Catalog CatalogNoteAccessor::pad(std::int64_t width,
                                 pluss::table::TextAlign align,
                                 char fill) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().pad(width, align, fill); });
}

Catalog CatalogNoteAccessor::chars(std::int64_t start,
                                   std::optional<std::int64_t> stop,
                                   std::int64_t step) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().chars(start, stop, step); });
}

Catalog CatalogNoteAccessor::normalize(pluss::table::UnicodeForm form) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().normalize(form); });
}

Catalog CatalogNoteAccessor::encode(std::string_view encoding) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().encode(encoding); });
}

Catalog CatalogNoteAccessor::indicate(
    std::string_view delimiter,
    std::string prefix) const {
  return one_text_key(keysel_.base_, keysel_.keys_, "indicate").nt().indicate(delimiter, prefix);
}

Catalog CatalogNoteAccessor::replace(std::string_view from, std::string_view to) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().replace(from, to); });
}

Catalog CatalogNoteAccessor::replace(std::string_view from,
                                     std::string_view to,
                                     const pluss::table::TextOptions& options) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.nt().replace(from, to, options); });
}

CatalogTimelineAccessor::CatalogTimelineAccessor(Catalog base, std::vector<std::string> keys)
    : keysel_(std::move(base), std::move(keys)) {}

#define PLUSS_CATALOG_TL_UNARY(method) \
  Catalog CatalogTimelineAccessor::method() const { \
    return keysel_.map_selected_([](const Stream& stream) { return stream.tl().method(); }); \
  }

PLUSS_CATALOG_TL_UNARY(isnat)
PLUSS_CATALOG_TL_UNARY(valid)
PLUSS_CATALOG_TL_UNARY(year)
PLUSS_CATALOG_TL_UNARY(month)
PLUSS_CATALOG_TL_UNARY(day)
PLUSS_CATALOG_TL_UNARY(hour)
PLUSS_CATALOG_TL_UNARY(minute)
PLUSS_CATALOG_TL_UNARY(second)
PLUSS_CATALOG_TL_UNARY(weekday)
PLUSS_CATALOG_TL_UNARY(yearday)
PLUSS_CATALOG_TL_UNARY(quarter)
PLUSS_CATALOG_TL_UNARY(week)
PLUSS_CATALOG_TL_UNARY(weekend)
PLUSS_CATALOG_TL_UNARY(month_start)
PLUSS_CATALOG_TL_UNARY(month_end)
PLUSS_CATALOG_TL_UNARY(leap)
PLUSS_CATALOG_TL_UNARY(weekday_name)
PLUSS_CATALOG_TL_UNARY(month_name)
PLUSS_CATALOG_TL_UNARY(iso)
PLUSS_CATALOG_TL_UNARY(date)
PLUSS_CATALOG_TL_UNARY(time)
PLUSS_CATALOG_TL_UNARY(utc)

#undef PLUSS_CATALOG_TL_UNARY

Catalog CatalogTimelineAccessor::fmt(std::string_view pattern) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.tl().fmt(pattern); });
}

Catalog CatalogTimelineAccessor::epoch(pluss::table::TimeUnit unit) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.tl().epoch(unit); });
}

Catalog CatalogTimelineAccessor::floor(std::string_view unit) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.tl().floor(unit); });
}

Catalog CatalogTimelineAccessor::ceil(std::string_view unit) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.tl().ceil(unit); });
}

Catalog CatalogTimelineAccessor::round(std::string_view unit) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.tl().round(unit); });
}

Catalog CatalogTimelineAccessor::shift(std::int64_t periods, std::string_view freq) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.tl().shift(periods, freq); });
}

Catalog CatalogTimelineAccessor::period(std::string_view freq) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.tl().period(freq); });
}

Catalog CatalogTimelineAccessor::tz(std::string_view name) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.tl().tz(name); });
}

Catalog CatalogTimelineAccessor::localize(const pluss::table::TimelineLocalizeOptions& options) const {
  return keysel_.map_selected_([&](const Stream& stream) { return stream.tl().localize(options); });
}



