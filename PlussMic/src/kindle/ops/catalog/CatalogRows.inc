// Row-coherent operations (F5, decision D2).
//
// A row is an entry position across all keys: entries match by label when
// every key is labelled, by position from the head otherwise. A row operation
// (sort, select, drop, shuffle) moves or keeps whole rows in every key at once.
//
// A rectangular catalog hands the operation to DataFrame and returns its rows
// unchanged in form (an unlabelled catalog stays unlabelled). A ragged catalog
// runs the operation on the outer-padded frame and then keeps, in each key,
// only the entries that key really has: padding is never treated as data and
// never invented. Row identity is carried as entry labels (the row's label, or
// its position in the padded frame when the keys are unlabelled), so keys whose
// remaining entries are no longer contiguous still line up by label.

namespace {

struct RowFrame {
  pluss::table::DataFrame frame;
  std::vector<std::vector<bool>> absent;  // per key, per frame row
  bool rectangular{true};
  bool labelled{false};
};

RowFrame catalog_row_frame(const Catalog& catalog, const std::vector<std::string>& keys,
                           const std::vector<Stream>& streams, std::optional<bool> by_label = std::nullopt) {
  RowFrame rf;
  rf.labelled = !streams.empty() &&
                std::all_of(streams.begin(), streams.end(), [](const Stream& s) { return s.has_label(); });
  if (by_label.has_value()) {
    PLUSS_CHECK(!*by_label || rf.labelled, "Catalog: label alignment needs every key to have entry labels");
    rf.labelled = *by_label;
  }
  TabelizePolicy policy;
  policy.align = Align::Outer;
  policy.align_by = rf.labelled ? AlignBy::Label : AlignBy::Pos;
  const auto plan = build_alignment_plan(keys, streams, policy);
  rf.frame = catalog.tabelize(policy);
  const auto rows = plan.target_len;
  rf.absent.resize(streams.size());
  for (std::size_t k = 0; k < streams.size(); ++k) {
    if (plan.source_index_by_stream[k].identity_for(streams[k].size())) continue;
    rf.rectangular = false;
    auto& absent = rf.absent[k];
    absent.resize(static_cast<std::size_t>(rows));
    for (std::int64_t r = 0; r < rows; ++r)
      absent[static_cast<std::size_t>(r)] =
          plan.source_index_by_stream[k].locate(r).state == pluss::mic::ObservationState::Absent;
  }
  return rf;
}

// The row frame as the keys line up by themselves: labels when every key has
// them, positions from the head otherwise. No policy applied.
RowFrame catalog_row_frame_auto(const Catalog& catalog) {
  std::vector<Stream> streams;
  streams.reserve(catalog.keys().size());
  for (const auto& key : catalog.keys()) streams.push_back(catalog.keys(key));
  return catalog_row_frame(catalog, catalog.keys(), streams);
}

// The row frame under a blueprint alignment: Label (every key labelled), Head
// (positions from the first entry) or Tail (positions from the last entry:
// rows are counted back from the end). Without one, labels when every key has
// them, positions from the head otherwise.
RowFrame catalog_row_frame(const Catalog& catalog, std::optional<pluss::mic::Policy::Matching> alignment) {
  using pluss::mic::Policy::Matching;
  if (!alignment) return catalog_row_frame_auto(catalog);
  std::vector<Stream> streams;
  streams.reserve(catalog.keys().size());
  for (const auto& key : catalog.keys()) streams.push_back(catalog.keys(key));
  if (*alignment != Matching::Tail) return catalog_row_frame(catalog, catalog.keys(), streams, *alignment == Matching::Label);
  // Tail: align the reversed keys from the head, then reverse the rows back.
  std::vector<Stream> reversed;
  std::vector<std::pair<std::string, Stream>> keyed;
  for (std::size_t k = 0; k < streams.size(); ++k) {
    std::vector<std::int64_t> back(static_cast<std::size_t>(streams[k].size()));
    std::iota(back.rbegin(), back.rend(), std::int64_t{0});
    reversed.push_back(streams[k].clear_label().take(back));
    keyed.emplace_back(catalog.keys()[k], reversed.back());
  }
  const Catalog flipped(std::move(keyed));
  auto rf = catalog_row_frame(flipped, flipped.keys(), reversed, false);
  const auto n = rf.frame.ncases();
  std::vector<std::int64_t> back(static_cast<std::size_t>(n)), positions(static_cast<std::size_t>(n));
  std::iota(back.rbegin(), back.rend(), std::int64_t{0});
  std::iota(positions.begin(), positions.end(), std::int64_t{0});
  rf.frame = rf.frame.take(back).labels().set(pluss::table::Shelf(pluss::make_series(positions)));
  for (auto& flags : rf.absent) std::reverse(flags.begin(), flags.end());
  return rf;
}

// ---------------------------------------------------------------------------
// The policy system. Every method that lines keys up resolves one policy: the
// one passed to the call, else the one the Catalog carries, else the
// blueprint's defaults for the method's kind of operation (with alignment
// automatic: labels when every key has them, positions otherwise). A policy
// that is passed or carried is applied literally.
// ---------------------------------------------------------------------------

struct ResolvedPolicy {
  RaggedPolicy policy;
  bool given{false};  // passed or carried (else the kind's defaults)
};

ResolvedPolicy resolve_policy(const Catalog& catalog, pluss::mic::Policy::Operation kind,
                              const std::optional<RaggedPolicy>& passed = std::nullopt) {
  if (passed) return {*passed, true};
  if (auto carried = catalog.ragged()) return {*carried, true};
  return {RaggedPolicy::defaults(kind), false};
}

// Applies a policy's domain, anchor, loss, absent and materialize rules to a
// row frame (its alignment chose the rows already).
void apply_row_policy(RowFrame& rf, const Catalog& catalog, const RaggedPolicy& policy, std::string_view where) {
  namespace P = pluss::mic::Policy;
  policy.validate(where);
  const auto& keys = catalog.keys();
  const auto n = static_cast<std::size_t>(rf.frame.ncases());
  const auto absent_at = [&](std::size_t k, std::size_t r) { return !rf.absent[k].empty() && rf.absent[k][r]; };
  std::vector<bool> domain(n, true);
  switch (policy.domain) {
    case P::Domain::Longest:
      break;
    case P::Domain::Shortest:
      for (std::size_t k = 0; k < keys.size(); ++k)
        for (std::size_t r = 0; r < n; ++r)
          if (absent_at(k, r)) domain[r] = false;
      break;
    case P::Domain::Exact:
      for (std::size_t k = 0; k < keys.size(); ++k)
        for (std::size_t r = 0; r < n; ++r)
          PLUSS_CHECK(!absent_at(k, r), std::string(where) + ": key '" + keys[k] +
                                            "' lacks rows the others have (domain Exact)");
      break;
    case P::Domain::Anchor: {
      const auto it = std::find(keys.begin(), keys.end(), *policy.anchor_stream);
      PLUSS_CHECK(it != keys.end(), std::string(where) + ": the anchor key '" + *policy.anchor_stream + "' is not in the Catalog");
      const auto a = static_cast<std::size_t>(it - keys.begin());
      for (std::size_t r = 0; r < n; ++r) domain[r] = !absent_at(a, r);
      break;
    }
  }
  if (std::find(domain.begin(), domain.end(), false) != domain.end()) {
    if (policy.loss == P::Loss::Error)
      for (std::size_t r = 0; r < n; ++r)
        if (!domain[r])
          for (std::size_t k = 0; k < keys.size(); ++k)
            PLUSS_CHECK(absent_at(k, r), std::string(where) + ": the domain leaves out an entry of '" + keys[k] + "' (loss Error)");
    rf.frame = rf.frame.filter(pluss::make_series(domain));
    for (auto& flags : rf.absent) {
      if (flags.empty()) continue;
      std::vector<bool> kept;
      for (std::size_t r = 0; r < n; ++r)
        if (domain[r]) kept.push_back(flags[r]);
      flags = std::move(kept);
    }
    if (!rf.labelled) {  // positional rows are numbered again from 0
      std::vector<std::int64_t> positions(static_cast<std::size_t>(rf.frame.ncases()));
      std::iota(positions.begin(), positions.end(), std::int64_t{0});
      rf.frame = rf.frame.labels().set(pluss::table::Shelf(pluss::make_series(positions)));
    }
  }
  const auto m = static_cast<std::size_t>(rf.frame.ncases());
  bool materialize = policy.materialize == P::Materialize::Pad;
  for (std::size_t k = 0; k < keys.size(); ++k) {
    auto& flags = rf.absent[k];
    if (flags.empty() || std::find(flags.begin(), flags.end(), true) == flags.end()) {
      flags.clear();
      continue;
    }
    switch (policy.absent) {
      case P::Absent::Skip:
        if (materialize) flags.clear();  // padded with nulls
        break;
      case P::Absent::Null:
        flags.clear();  // the row frame already holds a null there
        break;
      case P::Absent::Error:
        PLUSS_FAIL(std::string(where) + ": key '" + keys[k] + "' has an absent entry (absent Error)");
      case P::Absent::Fill:
      case P::Absent::ForwardFill:
      case P::Absent::BackwardFill:
      case P::Absent::Interpolate: {
        const auto column = pluss::table::detail::clear_labels(rf.frame.features(keys[k]));
        const auto axis = pluss::table::detail::clear_labels(rf.frame.labels().values());
        const auto mode = policy.absent == P::Absent::Fill          ? PadMode::Value
                          : policy.absent == P::Absent::ForwardFill ? PadMode::Forward
                          : policy.absent == P::Absent::BackwardFill ? PadMode::Backward
                                                                     : PadMode::Interpolate;
        const pluss::mic::FillValue* value =
            mode == PadMode::Value ? &fill_for(policy.fills, policy.fill, keys[k], column.kind(), where) : nullptr;
        rf.frame = rf.frame.assign(keys[k], fill_absent(column, flags, mode, value, &axis, keys[k], where));
        flags.clear();  // padded (a position with nothing to follow stays a null)
        break;
      }
    }
  }
  rf.rectangular = std::all_of(rf.absent.begin(), rf.absent.end(), [](const std::vector<bool>& f) { return f.empty(); });
}

// The row frame every row method reads: the Catalog's own policy (passed or
// carried), else the Rows defaults (alignment automatic, absence kept).
RowFrame catalog_row_frame(const Catalog& catalog, const ResolvedPolicy& resolved, std::string_view where) {
  if (!resolved.given) return catalog_row_frame_auto(catalog);
  auto rf = catalog_row_frame(catalog, std::optional<pluss::mic::Policy::Matching>(resolved.policy.alignment));
  apply_row_policy(rf, catalog, resolved.policy, where);
  return rf;
}

RowFrame catalog_row_frame(const Catalog& catalog) {
  return catalog_row_frame(catalog, resolve_policy(catalog, pluss::mic::Policy::Operation::Rows), "Catalog");
}

// Row positions (in rf.frame) of the rows of `out`, read from its case labels.
std::vector<std::int64_t> catalog_frame_rows(const RowFrame& rf, const pluss::table::DataFrame& out) {
  const auto source = rf.frame.labels().values();
  const auto target = out.labels().values();
  std::vector<std::int64_t> rows(static_cast<std::size_t>(target.size()), -1);
  if (!rf.labelled) {
    // Positional rows: the padded frame's labels are 0..n-1.
    const auto ids = target.as_series().to(pluss::codem::ScalarType::Int64).host<std::int64_t>();
    const auto n = rf.frame.ncases();
    for (std::size_t j = 0; j < ids.size(); ++j) rows[j] = ids[j] >= 0 && ids[j] < n ? ids[j] : -1;
    return rows;
  }
  const auto src = source.cast().note().as_note();
  const auto dst = target.cast().note().as_note();
  std::unordered_map<std::string, std::int64_t> index;
  index.reserve(static_cast<std::size_t>(src.numel()) * 2);
  for (std::int64_t i = 0; i < src.numel(); ++i) index.emplace(std::string(src.at(i)), i);
  for (std::int64_t j = 0; j < dst.numel(); ++j) {
    const auto found = index.find(std::string(dst.at(j)));
    rows[static_cast<std::size_t>(j)] = found == index.end() ? -1 : found->second;  // a new row: absent
  }
  return rows;
}

// Rebuild a Catalog from a frame whose row j came from rf.frame row rows[j]
// (-1: a row the catalog did not have). Each key keeps the entries it has;
// with keep_new, a new row keeps the values the operation gave it (a fill).
// with_labels: the result carries the frame's labels (false after a reset).
Catalog catalog_from_rows_at(const Catalog& catalog, const RowFrame& rf, const pluss::table::DataFrame& out,
                             const std::vector<std::int64_t>& rows, bool keep_new, bool with_labels) {
  const auto labels = out.labels().values();
  std::vector<std::pair<std::string, Stream>> keyed;
  keyed.reserve(out.features().size());
  for (const auto& key : out.features()) {
    const auto it = std::find(catalog.keys().begin(), catalog.keys().end(), key);
    const std::vector<bool>* absent =
        it == catalog.keys().end() ? nullptr : &rf.absent[static_cast<std::size_t>(it - catalog.keys().begin())];
    const auto column = pluss::table::detail::clear_labels(out.features(key));
    std::vector<std::int64_t> keep;
    keep.reserve(rows.size());
    bool all = true;
    for (std::size_t j = 0; j < rows.size(); ++j) {
      const auto r = rows[j];
      const bool present = r < 0 ? keep_new
                                 : (absent == nullptr || absent->empty() || !(*absent)[static_cast<std::size_t>(r)]);
      if (present) keep.push_back(static_cast<std::int64_t>(j));
      else all = false;
    }
    auto stream = all ? Stream::from_shelf(column) : Stream::from_shelf(column.take(keep));
    if (with_labels) stream = stream.with_label(all ? labels : labels.take(keep));
    keyed.emplace_back(key, std::move(stream));
  }
  return carry_policy(Catalog(std::move(keyed)), catalog);
}

// Rebuild a Catalog from the frame a row operation produced on rf.frame.
Catalog catalog_from_rows(const Catalog& catalog, const RowFrame& rf, const pluss::table::DataFrame& out) {
  if (rf.rectangular) {
    auto result = out.kindelize();
    if (rf.labelled) return carry_policy(result, catalog);
    std::vector<std::pair<std::string, Stream>> plain;
    plain.reserve(result.keys().size());
    for (const auto& key : result.keys()) plain.emplace_back(key, result.keys(key).clear_label());
    return carry_policy(Catalog(std::move(plain)), catalog);
  }
  return catalog_from_rows_at(catalog, rf, out, catalog_frame_rows(rf, out), false, true);
}

template <typename FrameOp>
Catalog catalog_row_op(const Catalog& catalog, FrameOp&& op) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  if (catalog.empty()) return catalog;
  const auto rf = catalog_row_frame(catalog);
  return catalog_from_rows(catalog, rf, op(rf.frame));
}

// Duplicate detection must tell an absent entry from a null one: the padded
// frame gets one Bool column per ragged key marking its absent rows.
pluss::table::DataFrame frame_with_absence(const RowFrame& rf, const std::vector<std::string>& keys,
                                           std::vector<std::string>& marker_names) {
  std::vector<std::pair<std::string, pluss::table::Shelf>> columns;
  for (const auto& key : rf.frame.features()) columns.emplace_back(key, rf.frame.features(key));
  for (std::size_t k = 0; k < keys.size(); ++k) {
    if (rf.absent[k].empty()) continue;
    std::string name = "\x1f" "absent:" + keys[k];
    columns.emplace_back(name, pluss::table::Shelf(pluss::make_series(std::vector<bool>(rf.absent[k]))));
    marker_names.push_back(std::move(name));
  }
  return pluss::table::DataFrame(std::move(columns), rf.frame.labels().values());
}

pluss::table::Shelf row_mask_shelf(const Stream& mask) {
  return pluss::table::detail::clear_labels(mask.to_shelf());
}

std::vector<std::string_view> as_views(pluss::msharp::RangeView::Of<std::string_view> names) {
  return std::vector<std::string_view>(names.begin(), names.end());
}

} // namespace

Catalog Catalog::arrange(pluss::msharp::RangeView::Of<std::string_view> keys, bool ascending, bool nulls_last) const {
  const auto names = as_views(keys);
  return catalog_row_op(*this, [&](const pluss::table::DataFrame& f) { return f.arrange(names, ascending, nulls_last); });
}

Catalog Catalog::top(std::string_view key, std::int64_t n) const {
  return catalog_row_op(*this, [&](const pluss::table::DataFrame& f) { return f.top(key, n); });
}

Catalog Catalog::bottom(std::string_view key, std::int64_t n) const {
  return catalog_row_op(*this, [&](const pluss::table::DataFrame& f) { return f.bottom(key, n); });
}

Catalog Catalog::drop_duplicates(bool keep_first, bool keep_last) const {
  return drop_duplicates(pluss::msharp::RangeView::Of<std::string_view>{}, keep_first, keep_last);
}

Catalog Catalog::drop_duplicates(pluss::msharp::RangeView::Of<std::string_view> keys, bool keep_first,
                                 bool keep_last) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  if (empty()) return *this;
  const auto rf = catalog_row_frame(*this);
  std::vector<std::string_view> chosen = as_views(keys);
  if (chosen.empty()) chosen.assign(this->keys().begin(), this->keys().end());
  std::vector<std::string> markers;
  auto frame = rf.rectangular ? rf.frame : frame_with_absence(rf, this->keys(), markers);
  std::vector<std::string_view> compare(chosen.begin(), chosen.end());
  for (const auto& m : markers) compare.push_back(m);
  auto kept = frame.drop_duplicates(compare, keep_first, keep_last);
  if (!markers.empty()) {
    std::vector<std::string_view> drop(markers.begin(), markers.end());
    kept = kept.drop(drop);
  }
  return catalog_from_rows(*this, rf, kept);
}

Stream Catalog::duplicated(bool keep_first, bool keep_last) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  const auto rf = catalog_row_frame(*this);
  std::vector<std::string> markers;
  const auto frame = rf.rectangular ? rf.frame : frame_with_absence(rf, keys(), markers);
  const auto flags = frame.duplicated(keep_first, keep_last);
  auto out = Stream::from_shelf(pluss::table::detail::clear_labels(flags));
  return rf.rectangular && !rf.labelled ? out : out.with_label(rf.frame.labels().values());
}

Stream Catalog::repeated() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  const auto rf = catalog_row_frame(*this);
  std::vector<std::string> markers;
  const auto frame = rf.rectangular ? rf.frame : frame_with_absence(rf, keys(), markers);
  auto out = Stream::from_shelf(pluss::table::detail::clear_labels(frame.repeated()));
  return rf.rectangular && !rf.labelled ? out : out.with_label(rf.frame.labels().values());
}

Catalog Catalog::mask(const Stream& bool_mask, pluss::msharp::RangeView::Of<std::string_view> keys) const {
  const auto names = as_views(keys);
  const auto m = row_mask_shelf(bool_mask);
  return catalog_row_op(*this, [&](const pluss::table::DataFrame& f) { return f.mask(m, names); });
}

Catalog Catalog::put(const Stream& bool_mask, const Stream& value) const {
  const auto m = row_mask_shelf(bool_mask);
  const auto v = pluss::table::detail::clear_labels(value.to_shelf());
  return catalog_row_op(*this, [&](const pluss::table::DataFrame& f) { return f.put(m, v); });
}

Catalog Catalog::put(const Stream& bool_mask, double value) const {
  const auto m = row_mask_shelf(bool_mask);
  return catalog_row_op(*this, [&](const pluss::table::DataFrame& f) { return f.put(m, value); });
}

Catalog& Catalog::put_(std::string_view key, const Stream& bool_mask, const Stream& value) {
  const auto m = row_mask_shelf(bool_mask);
  const auto v = pluss::table::detail::clear_labels(value.to_shelf());
  const std::string k(key);
  return *this = catalog_row_op(*this, [&](const pluss::table::DataFrame& f) {
    auto g = f;
    return g.put_(k, m, v);
  });
}

Catalog& Catalog::put_(std::string_view key, const Stream& bool_mask, double value) {
  const auto m = row_mask_shelf(bool_mask);
  const std::string k(key);
  return *this = catalog_row_op(*this, [&](const pluss::table::DataFrame& f) {
    auto g = f;
    return g.put_(k, m, value);
  });
}

Catalog Catalog::shuffle(std::optional<std::uint64_t> random_state) const {
  return catalog_row_op(*this, [&](const pluss::table::DataFrame& f) { return f.shuffle(random_state); });
}

// Axis::Entry shuffles the rows; Axis::Key shuffles the key order.
Catalog Catalog::reshuffle(Axis axis, std::optional<std::uint64_t> random_state) const {
  if (axis == Axis::Entry) return shuffle(random_state);
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::vector<std::int64_t> order(keys().size());
  std::iota(order.begin(), order.end(), std::int64_t{0});
  std::mt19937_64 rng(random_state.value_or(static_cast<std::uint64_t>(std::random_device{}())));
  std::shuffle(order.begin(), order.end(), rng);
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(order.size());
  for (const auto i : order) out.emplace_back(keys()[static_cast<std::size_t>(i)], this->keys(keys()[static_cast<std::size_t>(i)]));
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::view(std::int64_t start, std::int64_t stop) const {
  return catalog_row_op(*this, [&](const pluss::table::DataFrame& f) {
    return pluss::table::DataFrame(f.view(start, stop));
  });
}

Catalog Catalog::zoom(std::int64_t entry_start, std::int64_t entry_stop, std::int64_t key_start,
                      std::int64_t key_stop) const {
  return catalog_row_op(*this, [&](const pluss::table::DataFrame& f) {
    return f.zoom(entry_start, entry_stop, key_start, key_stop);
  });
}

// One row seen as text: a "dtype" and a "value" per key, labelled by the key names (DataFrame's table). It is a
// description of the row, not a selection of it, so it does not go through the row mapping; a key with no entry at
// the row shows "<absent>" (an existing null shows "<null>").
Catalog Catalog::observe(std::int64_t row) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  if (empty()) return *this;
  const auto rf = catalog_row_frame(*this);
  const auto seen = pluss::table::DataFrame(rf.frame.observe(row));
  auto result = seen.kindelize();
  if (rf.rectangular) return carry_policy(result, *this);
  const auto rows = rf.frame.ncases();
  const auto at = row < 0 ? row + rows : row;
  const auto names = seen.labels().values().cast().note().as_note();
  const auto shown = seen.features("value").cast().note().as_note();
  std::vector<std::string> values;
  values.reserve(static_cast<std::size_t>(shown.numel()));
  for (std::int64_t i = 0; i < shown.numel(); ++i) {
    const std::string name(names.at(i));
    const auto it = std::find(keys().begin(), keys().end(), name);
    const auto& gone = it == keys().end() ? std::vector<bool>{} : rf.absent[static_cast<std::size_t>(it - keys().begin())];
    values.emplace_back(!gone.empty() && at >= 0 && at < static_cast<std::int64_t>(gone.size()) && gone[static_cast<std::size_t>(at)]
                            ? std::string("<absent>")
                            : std::string(shown.at(i)));
  }
  std::vector<std::pair<std::string, Stream>> out;
  out.emplace_back("dtype", result.keys("dtype"));
  out.emplace_back("value", Stream::from_shelf(pluss::table::Shelf(pluss::make_note(values))).with_label(seen.labels().values()));
  return carry_policy(Catalog(std::move(out)), *this);
}

std::pair<Catalog, Catalog> Catalog::split(double frac) const {
  return split(frac, Axis::Entry, false);
}

namespace {

std::pair<Catalog, Catalog> split_catalog(const Catalog& catalog, double frac, Axis axis, bool shuffle,
                                          std::optional<std::uint64_t> seed) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  if (axis == Axis::Key) {
    PLUSS_CHECK(frac >= 0.0 && frac <= 1.0, "Catalog::split: frac must lie in [0, 1]");
    auto order = catalog.keys();
    if (shuffle) {
      std::mt19937_64 rng(seed.value_or(static_cast<std::uint64_t>(std::random_device{}())));
      std::shuffle(order.begin(), order.end(), rng);
    }
    const auto cut = static_cast<std::size_t>(std::llround(frac * static_cast<double>(order.size())));
    std::vector<std::pair<std::string, Stream>> a, b;
    for (std::size_t i = 0; i < order.size(); ++i) (i < cut ? a : b).emplace_back(order[i], catalog.keys(order[i]));
    return {Catalog(std::move(a)), Catalog(std::move(b))};
  }
  // Rows, through DataFrame's split on the row frame (so the same seed
  // splits the same rows as DataFrame).
  const auto rf = catalog_row_frame(catalog);
  const auto parts = seed ? rf.frame.split(frac, *seed, pluss::table::Axis::Case, shuffle)
                          : rf.frame.split(frac, pluss::table::Axis::Case, shuffle);
  return {catalog_from_rows(catalog, rf, parts.first), catalog_from_rows(catalog, rf, parts.second)};
}

} // namespace

std::pair<Catalog, Catalog> Catalog::split(double frac, Axis axis, bool shuffle) const {
  return split_catalog(*this, frac, axis, shuffle, std::nullopt);
}

std::pair<Catalog, Catalog> Catalog::split(double frac, std::uint64_t random_state, Axis axis, bool shuffle) const {
  return split_catalog(*this, frac, axis, shuffle, random_state);
}

std::pair<Catalog, Catalog> Catalog::split(double frac, const pluss::table::DataFrame::SplitOptions& options) const {
  const auto axis = options.axis == pluss::table::Axis::Feature ? Axis::Key : Axis::Entry;
  return split_catalog(*this, frac, axis, options.shuffle, options.random_state);
}

// Rows (Axis::Entry) or keys (Axis::Key) that hold an existing null; with
// all = true, only those whose existing cells are all null. An absent entry is
// not a null and never counts.
Catalog Catalog::shownull(Axis axis, bool all) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  if (axis == Axis::Key) {
    std::vector<std::pair<std::string, Stream>> out;
    for (const auto& key : keys()) {
      const auto s = this->keys(key);
      const auto nulls = s.nnull();
      if (all ? (s.size() > 0 && nulls == s.size()) : nulls > 0) out.emplace_back(key, s);
    }
    return carry_policy(Catalog(std::move(out)), *this);
  }
  const auto rf = catalog_row_frame(*this);
  const auto rows = rf.frame.ncases();
  std::vector<std::int64_t> present(static_cast<std::size_t>(rows), 0), nulls(static_cast<std::size_t>(rows), 0);
  for (std::size_t k = 0; k < keys().size(); ++k) {
    const auto column = rf.frame.features(keys()[k]);
    for (std::int64_t r = 0; r < rows; ++r) {
      if (!rf.absent[k].empty() && rf.absent[k][static_cast<std::size_t>(r)]) continue;
      ++present[static_cast<std::size_t>(r)];
      if (!pluss::table::detail::valid_at(column, r)) ++nulls[static_cast<std::size_t>(r)];
    }
  }
  std::vector<std::int64_t> keep;
  for (std::int64_t r = 0; r < rows; ++r) {
    const auto p = present[static_cast<std::size_t>(r)], n = nulls[static_cast<std::size_t>(r)];
    if (all ? (p > 0 && n == p) : n > 0) keep.push_back(r);
  }
  return catalog_from_rows(*this, rf, rf.frame.take(keep));
}

// An independent catalog: each key's stream is copied.
Catalog Catalog::copy() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(keys().size());
  for (const auto& key : keys()) {
    const auto s = this->keys(key);
    std::vector<std::int64_t> all(static_cast<std::size_t>(s.size()));
    std::iota(all.begin(), all.end(), std::int64_t{0});
    out.emplace_back(key, s.take(all));  // a gather writes fresh storage
  }
  auto result = Catalog(std::move(out));
  if (!title().empty()) result.title_(title());
  return result;
}

// Entries by label (F11): DataFrame's case selection on the row frame.
namespace {

template <typename Select>
Catalog catalog_loc(const Catalog& catalog, Select&& select) {
  PLUSS_CHECK(catalog.defined(), "Catalog::loc: undefined handle");
  if (catalog.empty()) return catalog;
  const auto rf = catalog_row_frame(catalog);
  const pluss::table::DataFrame out = select(rf.frame.case_study());
  return catalog_from_rows(catalog, rf, out);
}

} // namespace

Catalog Catalog::loc(std::string_view value) const {
  return catalog_loc(*this, [&](const auto& cs) { return cs.labels(value); });
}
Catalog Catalog::loc(std::int64_t value) const {
  return catalog_loc(*this, [&](const auto& cs) { return cs.labels(value); });
}
Catalog Catalog::loc(double value) const {
  return catalog_loc(*this, [&](const auto& cs) { return cs.labels(value); });
}
Catalog Catalog::loc(std::initializer_list<std::string_view> values) const {
  return loc(pluss::msharp::RangeView::Of<std::string_view>(values));
}
Catalog Catalog::loc(pluss::msharp::RangeView::Of<std::string_view> values) const {
  const std::vector<std::string_view> list(values.begin(), values.end());
  return catalog_loc(*this, [&](const auto& cs) { return cs.labels(pluss::RangeView<std::string_view>(list)); });
}
Catalog Catalog::loc(std::initializer_list<std::int64_t> values) const {
  return loc(pluss::msharp::RangeView::Of<std::int64_t>(values));
}
Catalog Catalog::loc(pluss::msharp::RangeView::Of<std::int64_t> values) const {
  const std::vector<std::int64_t> list(values.begin(), values.end());
  return catalog_loc(*this, [&](const auto& cs) { return cs.labels(pluss::RangeView<std::int64_t>(list)); });
}
Catalog Catalog::loc(const Stream& values) const {
  const auto shelf = pluss::table::detail::clear_labels(values.to_shelf());
  return catalog_loc(*this, [&](const auto& cs) { return cs.labels(shelf); });
}
Catalog Catalog::loc(std::string_view start, std::string_view stop) const {
  return catalog_loc(*this, [&](const auto& cs) { return cs.span(start, stop); });
}
Catalog Catalog::loc(std::int64_t start, std::int64_t stop) const {
  return catalog_loc(*this, [&](const auto& cs) { return cs.span(start, stop); });
}
Catalog Catalog::loc(double start, double stop) const {
  return catalog_loc(*this, [&](const auto& cs) { return cs.span(start, stop); });
}

// Row selections of CatalogCoreOps.inc: each key cut directly when every key
// has the same rows, else the selection on the row frame (D2).
namespace {

template <typename PerKey, typename PerRow>
Catalog select_rows(const Catalog& catalog, PerKey&& per_key, PerRow&& per_row) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  if (catalog.empty()) return catalog;
  if (same_rows(catalog) && !catalog.ragged()) {
    std::vector<std::pair<std::string, Stream>> out;
    out.reserve(catalog.keys().size());
    for (const auto& key : catalog.keys()) out.emplace_back(key, per_key(catalog.keys(key)));
    return carry_policy(Catalog(std::move(out)), catalog);
  }
  const auto rf = catalog_row_frame(catalog);
  return catalog_from_rows(catalog, rf, per_row(rf.frame));
}

} // namespace

Catalog Catalog::ragged(const RaggedPolicy& policy) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  policy.validate("Catalog::ragged");
  auto out = *this;
  out.mut_impl_().policy_ = policy;
  return out;
}

Catalog Catalog::ragged(std::nullopt_t) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  auto out = *this;
  out.mut_impl_().policy_.reset();
  return out;
}

std::optional<RaggedPolicy> Catalog::ragged() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  return impl_ref_().policy_;
}

namespace {

pluss::table::DataFrame catalog_frame(const Catalog& catalog) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  return catalog_row_frame(catalog).frame;
}

} // namespace

Catalog Catalog::similarity(std::string_view field1,
                            std::string_view field2,
                            std::string_view method) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  const auto left_name = trim_copy(field1);
  const auto right_name = trim_copy(field2);
  PLUSS_CHECK(!left_name.empty() && !right_name.empty(),
              "Catalog::similarity: field names cannot be empty");
  PLUSS_CHECK(contains(left_name), "Catalog::similarity: unknown field '" + left_name + "'", left_name, keys());
  PLUSS_CHECK(contains(right_name), "Catalog::similarity: unknown field '" + right_name + "'", right_name, keys());
  PLUSS_CHECK(lowercase_copy(trim_copy(method)) == "cosine",
              "Catalog::similarity currently supports only method='cosine'");

  // A pairwise comparison: the rows both keys have (the Pairwise defaults), or
  // as the policy passed or carried says.
  const std::vector<std::string_view> pair{left_name, right_name};
  const auto sub = keys(pair);
  const auto resolved = resolve_policy(*this, pluss::mic::Policy::Operation::Pairwise);
  auto rf = catalog_row_frame(sub, resolved.given ? std::optional<pluss::mic::Policy::Matching>(resolved.policy.alignment) : std::nullopt);
  apply_row_policy(rf, sub, resolved.policy, "Catalog::similarity");
  const auto lhs = rf.frame.features(left_name).cast().note().as_note();
  const auto rhs = rf.frame.features(right_name).cast().note().as_note();
  std::vector<std::int64_t> rows;
  for (std::int64_t r = 0; r < rf.frame.ncases(); ++r) {
    const auto absent = [&](std::size_t k) { return !rf.absent[k].empty() && rf.absent[k][static_cast<std::size_t>(r)]; };
    if (!absent(0) && !absent(1)) rows.push_back(r);
  }

  std::vector<double> sim;
  sim.reserve(rows.size());
  for (const auto i : rows) {
    std::unordered_map<std::string, double> lv;
    std::unordered_map<std::string, double> rv;
    for (const auto& tok : tokenize_ascii_words(lhs.at(i))) lv[tok] += 1.0;
    for (const auto& tok : tokenize_ascii_words(rhs.at(i))) rv[tok] += 1.0;

    double dot = 0.0;
    double ln = 0.0;
    double rn = 0.0;
    for (const auto& [w, v] : lv) {
      ln += v * v;
      auto it = rv.find(w);
      if (it != rv.end()) dot += v * it->second;
    }
    for (const auto& [_, v] : rv) rn += v * v;
    const double denom = std::sqrt(ln) * std::sqrt(rn);
    sim.push_back(denom > 0.0 ? dot / denom : 0.0);
  }

  const auto sim_name = left_name + "__" + right_name + "_similarity";
  auto result = Stream(pluss::make_series(sim, {static_cast<std::int64_t>(sim.size())}));
  // Labelled by row whenever it does not cover every row, so it lines up with the keys.
  if (static_cast<std::int64_t>(rows.size()) != rf.frame.ncases() || rf.labelled)
    result = result.with_label(pluss::table::detail::clear_labels(rf.frame.labels().values()).take(rows));
  return assign(sim_name, result);
}

// ---- the drop family (DataFrame's rule on the row engine) ----------------------------------------------------

Catalog detail::drop_flagged(const Catalog& data, const std::vector<detail::DropFlags>& flags, bool all,
                             std::int64_t threshold, bool by_key) {
  PLUSS_CHECK(data.defined(), "Catalog: undefined handle");
  PLUSS_CHECK(threshold >= -1, "drop: threshold must be -1 or >= 0");
  if (flags.empty() || data.empty()) return data;
  if (by_key) {
    std::vector<std::string> gone;
    for (const auto& f : flags) {
      const auto flagged = f.bad.to_shelf().as_series().to(pluss::codem::ScalarType::Int64).sum(0).host<std::int64_t>()[0];
      const auto valid = f.bad.size() - flagged;
      const bool keep = threshold >= 0 ? valid >= threshold : all ? valid > 0 : flagged == 0;
      if (!keep) gone.push_back(f.name);
    }
    return gone.empty() ? data : data.drop(gone);
  }
  Catalog combined = data;
  std::vector<std::string> flag_keys;
  flag_keys.reserve(flags.size());
  for (const auto& f : flags) {
    flag_keys.push_back(std::string("\x1F") + "drop:" + f.name);
    combined = combined.assign(flag_keys.back(), f.bad);
  }
  const auto rf = catalog_row_frame(combined);
  std::optional<pluss::Series> valid_count;
  for (const auto& key : flag_keys) {
    // A flag the frame had to pad (the key has no entry at that row) is null: absent, so not flagged.
    const auto col = rf.frame.features(key);
    const auto flagged = col.as_series().to(pluss::codem::ScalarType::Bool).logical_and(col.notnull().as_series());
    const auto valid = flagged.logical_not().to(pluss::codem::ScalarType::Int64);
    valid_count = valid_count ? valid_count->add(valid) : valid;
  }
  const auto keep = threshold >= 0 ? valid_count->ge(static_cast<double>(threshold))
                    : all          ? valid_count->gt(0.0)
                                   : valid_count->eq(static_cast<double>(flags.size()));
  return catalog_from_rows(combined, rf, rf.frame.filter(keep)).drop(flag_keys);
}

namespace {

Catalog catalog_drop(const Catalog& self, std::string_view where,
                     const std::function<Stream(const Stream&)>& bad, std::vector<std::string> targets, bool all,
                     std::int64_t threshold, bool by_key) {
  PLUSS_CHECK(self.defined(), "Catalog: undefined handle");
  if (targets.empty()) targets = self.keys();
  std::vector<detail::DropFlags> flags;
  flags.reserve(targets.size());
  for (const auto& key : targets) {
    PLUSS_CHECK(self.contains(key), std::string(where) + ": unknown key '" + key + "'", key, self.keys());
    flags.push_back({key, bad(self.keys(key))});
  }
  return detail::drop_flagged(self, flags, all, threshold, by_key);
}

}  // namespace

#define PLUSS_CATALOG_DROP(method, flagged)                                                                         \
  Catalog Catalog::method(pluss::msharp::RangeView::Of<std::string_view> keys, bool all) const {                    \
    return catalog_drop(*this, "Catalog::" #method, [](const Stream& s) { return s.flagged(); }, std::vector<std::string>(keys.begin(), keys.end()), all, \
                        -1, false);                                                                                 \
  }
PLUSS_CATALOG_DROP(dropnull, isnull)
PLUSS_CATALOG_DROP(dropnan, isnan)
PLUSS_CATALOG_DROP(dropinf, isinf)
PLUSS_CATALOG_DROP(dropposinf, isposinf)
PLUSS_CATALOG_DROP(dropneginf, isneginf)
PLUSS_CATALOG_DROP(dropinvalid, invalid)
#undef PLUSS_CATALOG_DROP

// DataFrame's DropOptions: Axis::Case drops entries (rows), Axis::Feature drops keys; `all` and `threshold` as there.
Catalog Catalog::dropnull(const pluss::table::DataFrame::DropOptions& options) const {
  PLUSS_CHECK(options.axis == pluss::table::Axis::Case || options.axis == pluss::table::Axis::Feature,
              "Catalog::dropnull: axis must be Axis::Case or Axis::Feature");
  return catalog_drop(*this, "Catalog::dropnull", [](const Stream& s) { return s.isnull(); }, options.features,
                      options.all, options.threshold, options.axis == pluss::table::Axis::Feature);
}
