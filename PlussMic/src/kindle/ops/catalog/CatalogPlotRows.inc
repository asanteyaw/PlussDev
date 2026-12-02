// The rows a Catalog plot pairs keys on (x with y, scatter with hue, scatter_matrix/corr_heatmap pairs, 3D groups,
// stacked plots), from the one policy-aware row engine (CatalogRows.inc). The engine runs on each key's positions,
// so the drawing code reads its own values by position and no plot repeats alignment logic.

namespace {

// The position a row holds for a key that has no entry there (positions are otherwise 0 or more).
constexpr double kNoEntry = -1.0;

// Each key's positions with its labels, under the plot's policy. A padded entry (absent Fill) is marked kNoEntry and takes
// its key's pad; ForwardFill/BackwardFill bring a neighbour's position, so they need no special case.
CatalogPlotRows catalog_plot_rows(const Catalog& base, const std::vector<std::string>& keys, RaggedPolicy policy,
                                  const pluss::table::DataFramePlotOptions& plot_options, std::string_view where) {
  namespace P = pluss::mic::Policy;
  PLUSS_CHECK(!keys.empty(), std::string(where) + ": at least one key is required");
  PLUSS_CHECK(policy.absent != P::Absent::Interpolate,
              std::string(where) + ": absent Interpolate is not a plot rule; interpolate the keys first, or pad with "
                                   "a value");
  CatalogPlotRows out;
  out.skip = policy.absent == P::Absent::Skip;
  if (policy.absent == P::Absent::Fill) {
    for (const auto& key : keys) {
      const auto it = policy.fills.find(key);
      const auto& fill = it != policy.fills.end() ? std::optional<pluss::mic::FillValue>(it->second) : policy.fill;
      PLUSS_CHECK(fill.has_value(), std::string(where) + ": key '" + key + "' has no fill value");
      out.pads.push_back(fill->number(where));
    }
    policy.absent = P::Absent::Null;
    policy.materialize = P::Materialize::Pad;
    policy.fill.reset();
    policy.fills.clear();
  }

  std::vector<std::pair<std::string, Stream>> proxies;
  std::unordered_set<std::string> seen;
  for (const auto& key : keys) {
    if (!seen.insert(key).second) continue;
    const auto stream = base.keys(key);
    std::vector<std::int64_t> pos(static_cast<std::size_t>(stream.size()));
    std::iota(pos.begin(), pos.end(), std::int64_t{0});
    proxies.emplace_back(key, Stream::from_shelf(pluss::table::Shelf(pluss::make_series(pos, {stream.size()})),
                                                 stream.label()));
  }
  const Catalog positions(std::move(proxies));
  const auto rf = catalog_row_frame(positions, ResolvedPolicy{policy, true}, where);
  out.by_label = rf.labelled;
  for (const auto& key : keys) {
    out.positions.push_back(
        rf.frame.features(key).fillnull(kNoEntry).as_series().to(pluss::codem::ScalarType::Int64).host<std::int64_t>());
  }
  if (out.by_label) out.labels = catalog_shelf_to_plot_labels(rf.frame.labels().values(), plot_options);
  return out;
}

// passed (the options' ragged) > the older plot options when set > the catalog's carried policy > the plot's own
// default (the older options' defaults).
RaggedPolicy catalog_plot_policy(const Catalog& base, const std::vector<std::string>& keys,
                                 const std::optional<RaggedPolicy>& passed, pluss::table::XYAlignMode mode,
                                 pluss::table::XYAlignBy by, double pad, bool legacy_set) {
  namespace P = pluss::mic::Policy;
  if (passed) return *passed;
  if (!legacy_set) {
    if (auto carried = base.ragged()) return *carried;
  }
  auto policy = RaggedPolicy::defaults(P::Operation::Pairwise);
  const bool labelled =
      std::all_of(keys.begin(), keys.end(), [&](const std::string& key) { return base.keys(key).has_label(); });
  switch (by) {
    case pluss::table::XYAlignBy::Label:
      PLUSS_CHECK(labelled, "Catalog::plot: label alignment requires labels on every plotted key");
      policy.alignment = P::Matching::Label;
      break;
    case pluss::table::XYAlignBy::Pos: policy.alignment = P::Matching::Head; break;
    case pluss::table::XYAlignBy::Auto: policy.alignment = labelled ? P::Matching::Label : P::Matching::Head; break;
  }
  policy.absent = P::Absent::Skip;
  policy.materialize = P::Materialize::Preserve;
  switch (mode) {
    case pluss::table::XYAlignMode::Strict: policy.domain = P::Domain::Exact; break;
    case pluss::table::XYAlignMode::Inner: policy.domain = P::Domain::Longest; break;
    case pluss::table::XYAlignMode::PadScalar:
      policy.domain = P::Domain::Anchor;
      policy.anchor_stream = keys.front();
      policy.absent = P::Absent::Fill;
      policy.fill = pluss::mic::FillValue(pad);
      policy.materialize = P::Materialize::Pad;
      break;
  }
  return policy;
}

RaggedPolicy catalog_plot_policy(const Catalog& base, const std::vector<std::string>& keys,
                                 const std::optional<RaggedPolicy>& passed, const pluss::table::XYAlignOptions& align) {
  const pluss::table::XYAlignOptions fallback{};
  const bool set = align.mode != fallback.mode || align.align_by != fallback.align_by;
  return catalog_plot_policy(base, keys, passed, align.mode, align.align_by, align.pad_scalar, set);
}

RaggedPolicy catalog_plot_policy(const Catalog& base, const std::vector<std::string>& keys,
                                 const std::optional<RaggedPolicy>& passed, const CatalogPairAlignOptions& align) {
  const pluss::table::XYAlignBy by = align.align_by == PairAlignBy::Label ? pluss::table::XYAlignBy::Label
                                     : align.align_by == PairAlignBy::Pos ? pluss::table::XYAlignBy::Pos
                                                                          : pluss::table::XYAlignBy::Auto;
  const bool set = align.align != CatalogPairAlignOptions{}.align || align.align_by != PairAlignBy::Auto;
  return catalog_plot_policy(base, keys, passed, pluss::table::XYAlignMode::Inner, by, 0.0, set);
}

// The value key `k` (position in `rows.positions`) shows at `row`: its own value, its pad, or NaN (nothing drawn).
double catalog_plot_value(const CatalogPlotRows& rows, std::size_t k, std::size_t row, const std::vector<double>& values) {
  const auto pos = rows.positions[k][row];
  if (pos >= 0) return values[static_cast<std::size_t>(pos)];
  return rows.pads.empty() ? std::numeric_limits<double>::quiet_NaN() : rows.pads[k];
}

// A row every key needs: under absent Skip, a row a key has no entry in is not drawn.
bool catalog_plot_row_kept(const CatalogPlotRows& rows, std::size_t row) {
  if (!rows.skip) return true;
  for (const auto& p : rows.positions)
    if (p[row] < 0) return false;
  return true;
}

// The plot's rows as a frame for DataFrame's own drawing (stacked plots): the x key (any kind) at its positions, a
// row without x left out; each y key as its plot values (its pad, or NaN where it has no entry); row labels as the
// frame's case labels when rows are matched by label.
pluss::table::DataFrame catalog_plot_frame(const Catalog& base, std::optional<std::string_view> x_key,
                                           const std::vector<std::string>& y_keys, const RaggedPolicy& policy,
                                           const pluss::table::DataFramePlotOptions& plot_options,
                                           std::string_view where) {
  std::vector<std::string> keys;
  if (x_key) keys.emplace_back(*x_key);
  keys.insert(keys.end(), y_keys.begin(), y_keys.end());
  const auto rows = catalog_plot_rows(base, keys, policy, plot_options, where);
  const std::size_t first_y = x_key ? 1 : 0;

  std::vector<std::int64_t> kept;
  const auto n = rows.positions.front().size();
  for (std::size_t r = 0; r < n; ++r) {
    if (!catalog_plot_row_kept(rows, r)) continue;
    if (x_key && rows.positions[0][r] < 0) continue;
    kept.push_back(static_cast<std::int64_t>(r));
  }
  const auto m = static_cast<std::int64_t>(kept.size());

  std::vector<std::pair<std::string, pluss::table::Shelf>> columns;
  if (x_key) {
    std::vector<std::int64_t> at;
    at.reserve(kept.size());
    for (const auto r : kept) at.push_back(rows.positions[0][static_cast<std::size_t>(r)]);
    columns.emplace_back(std::string(*x_key), base.keys(*x_key).clear_label().to_shelf().take(at));
  }
  for (std::size_t k = first_y; k < keys.size(); ++k) {
    const auto values = catalog_stream_to_plot_numeric_values(base.keys(keys[k]));
    std::vector<double> out;
    out.reserve(kept.size());
    for (const auto r : kept) out.push_back(catalog_plot_value(rows, k, static_cast<std::size_t>(r), values));
    columns.emplace_back(keys[k], pluss::table::Shelf(pluss::make_series(out, {m})));
  }
  if (!rows.by_label) return pluss::table::DataFrame(std::move(columns));
  std::vector<std::string> labels;
  labels.reserve(kept.size());
  for (const auto r : kept) labels.push_back(rows.labels[static_cast<std::size_t>(r)]);
  return pluss::table::DataFrame(std::move(columns), pluss::table::Shelf(pluss::make_note(labels)));
}

// A stacked plot: the keys' rows (the plot's policy), drawn by DataFrame's stacked plot.
template <class DataFrameOptions, class CatalogOptions, class Draw>
pluss::pl::Studio catalog_stacked_plot(const Catalog& base, pluss::msharp::RangeView::Of<std::string_view> y_keys,
                                       std::optional<std::string_view> x_key,
                                       const pluss::table::DataFramePlotOptions& plot_options,
                                       const KeySelection& accessor_keys, const CatalogOptions& options,
                                       std::string_view where, Draw&& draw) {
  const auto resolved_x = catalog_resolve_x_key(x_key, plot_options);
  if (resolved_x) PLUSS_CHECK(base.contains(*resolved_x), std::string(where) + ": unknown x key '" + std::string(*resolved_x) + "'");
  const auto names = catalog_resolve_plot_keys(base, y_keys, where, options.keys, accessor_keys, true, resolved_x);
  std::vector<std::string> keys;
  if (resolved_x) keys.emplace_back(*resolved_x);
  keys.insert(keys.end(), names.begin(), names.end());
  const auto policy = catalog_plot_policy(base, keys, options.ragged, pluss::table::XYAlignOptions{});
  const auto frame = catalog_plot_frame(base, resolved_x, names, policy, plot_options, where);
  DataFrameOptions frame_options;
  frame_options.alpha = options.alpha;
  frame_options.line_width = options.line_width;
  const auto views = catalog_label_views(names);
  return draw(frame.plot(plot_options), pluss::msharp::RangeView::Of<std::string_view>(views), resolved_x, frame_options);
}

}  // namespace

pluss::pl::Studio CatalogPlotAccessor::area_stacked_y(pluss::msharp::RangeView::Of<std::string_view> y_keys,
                                                      std::optional<std::string_view> x_key,
                                                      const CatalogAreaStackedPlotOptions& options) const {
  return catalog_stacked_plot<pluss::table::AreaStackedPlotOptions>(
      base_, y_keys, x_key, options_, keys_, options, "Catalog::plot().area_stacked",
      [](const auto& plot, auto ys, auto x, const auto& o) {
        return x ? plot.area_stacked(*x, ys, o) : plot.area_stacked(ys, o);
      });
}

pluss::pl::Studio CatalogPlotAccessor::bar_stacked_y(pluss::msharp::RangeView::Of<std::string_view> y_keys,
                                                     std::optional<std::string_view> x_key,
                                                     const CatalogBarStackedPlotOptions& options) const {
  return catalog_stacked_plot<pluss::table::BarStackedPlotOptions>(
      base_, y_keys, x_key, options_, keys_, options, "Catalog::plot().bar_stacked",
      [](const auto& plot, auto ys, auto x, const auto& o) {
        return x ? plot.bar_stacked(*x, ys, o) : plot.bar_stacked(ys, o);
      });
}
