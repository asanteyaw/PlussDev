// Structure and reshape (F6), with DataFrame's names.
//
// Key edits (assign, insert, place, reorder) change which keys there are and
// their order; DataFrame decides the order (on a one-row frame of key
// positions), so the rules are the same. Reshapes run on the row frame (D2):
// a cell that moves (stack, lengthen, transpose) keeps its absence, found by
// running the same reshape on a frame of absence flags; a cell built from
// observations (pivot) is absent when no observation fed it; a row that needs
// a key it does not have (pivot, contingency, unify) is left out.

namespace {

using pluss::table::DataFrame;
using pluss::table::Shelf;

using AbsenceMap = std::unordered_map<std::string, std::vector<bool>>;

std::vector<bool> shelf_flags(const Shelf& shelf) {
  const auto valid = shelf.notnull().as_series().items<bool>();
  const auto values = shelf.as_series().to(pluss::codem::ScalarType::Float64).items<double>();
  std::vector<bool> out(values.size());
  for (std::size_t i = 0; i < values.size(); ++i) out[i] = valid[i] && values[i] != 0.0;
  return out;
}

Catalog plain_catalog(const DataFrame& frame) {
  KindelizePolicy policy;
  policy.attach_labels = false;
  return frame.kindelize(policy);
}

// Each key keeps its present rows; absent: per key, per frame row (missing or
// empty: nothing absent). A rectangular result keeps labels only when asked; a
// ragged one always carries the frame's labels, which line its keys up.
Catalog catalog_from_frame(const DataFrame& out, const AbsenceMap& absent, bool keep_labels) {
  bool ragged = false;
  for (const auto& [key, flags] : absent)
    if (std::find(flags.begin(), flags.end(), true) != flags.end()) { ragged = true; break; }
  if (!ragged) return keep_labels ? out.kindelize() : plain_catalog(out);
  const auto labels = pluss::table::detail::clear_labels(out.labels().values());
  std::vector<std::pair<std::string, Stream>> keyed;
  keyed.reserve(out.features().size());
  for (const auto& key : out.features()) {
    const auto column = pluss::table::detail::clear_labels(out.features(key));
    const auto it = absent.find(key);
    if (it == absent.end() || it->second.empty() ||
        std::find(it->second.begin(), it->second.end(), true) == it->second.end()) {
      keyed.emplace_back(key, Stream::from_shelf(column).with_label(labels));
      continue;
    }
    std::vector<std::int64_t> keep;
    keep.reserve(it->second.size());
    for (std::size_t r = 0; r < it->second.size(); ++r)
      if (!it->second[r]) keep.push_back(static_cast<std::int64_t>(r));
    keyed.emplace_back(key, Stream::from_shelf(column.take(keep)).with_label(labels.take(keep)));
  }
  return Catalog(std::move(keyed));
}

std::vector<bool> key_absence(const RowFrame& rf, std::size_t k) {
  return rf.absent[k].empty() ? std::vector<bool>(static_cast<std::size_t>(rf.frame.ncases()), false)
                              : rf.absent[k];
}

// Absence flags (1 absent, 0 present), same keys and labels as the row frame.
// Numbers, not Bool, so every reshape keeps them numeric.
DataFrame absence_frame(const RowFrame& rf, const std::vector<std::string>& keys) {
  std::vector<std::pair<std::string, Shelf>> columns;
  columns.reserve(keys.size());
  for (std::size_t k = 0; k < keys.size(); ++k) {
    const auto flags = key_absence(rf, k);
    columns.emplace_back(keys[k], Shelf(pluss::make_series(std::vector<double>(flags.begin(), flags.end()))));
  }
  return DataFrame(std::move(columns), rf.frame.labels().values());
}

// The row frame restricted to `keys`, keeping only rows where every one of
// them has an entry.
DataFrame observed_rows(const Catalog& catalog, const RowFrame& rf, const std::vector<std::string>& keys) {
  std::vector<std::string_view> names(keys.begin(), keys.end());
  auto frame = rf.frame.features(names);
  if (rf.rectangular) return frame;
  std::vector<bool> keep(static_cast<std::size_t>(rf.frame.ncases()), true);
  for (const auto& key : keys) {
    const auto it = std::find(catalog.keys().begin(), catalog.keys().end(), key);
    PLUSS_CHECK(it != catalog.keys().end(), "Catalog: unknown key '" + key + "'", key, catalog.keys());
    const auto& flags = rf.absent[static_cast<std::size_t>(it - catalog.keys().begin())];
    for (std::size_t r = 0; r < flags.size(); ++r)
      if (flags[r]) keep[r] = false;
  }
  return frame.filter(pluss::make_series(keep));
}

// Key edits through DataFrame's own rules: column i of a one-row frame holds
// i; a new key holds -1.
DataFrame key_order_frame(const Catalog& catalog) {
  std::vector<std::pair<std::string, Shelf>> columns;
  const auto& keys = catalog.keys();
  columns.reserve(keys.size());
  for (std::size_t i = 0; i < keys.size(); ++i)
    columns.emplace_back(keys[i], Shelf(pluss::make_series(std::vector<std::int64_t>{static_cast<std::int64_t>(i)})));
  return DataFrame(std::move(columns));
}

Catalog catalog_in_key_order(const Catalog& catalog, const DataFrame& order, const std::string& new_key = {},
                             const Stream* new_value = nullptr) {
  std::vector<std::pair<std::string, Stream>> keyed;
  keyed.reserve(order.features().size());
  for (const auto& key : order.features()) {
    if (new_value != nullptr && key == new_key) {
      keyed.emplace_back(key, *new_value);
      continue;
    }
    const auto pos = order.features(key).as_series().items<std::int64_t>()[0];
    keyed.emplace_back(key, catalog.keys(catalog.keys()[static_cast<std::size_t>(pos)]));
  }
  return Catalog(std::move(keyed));
}

pluss::Note text_from(const std::vector<std::string>& values) {
  const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(values.size())};
  return pluss::make_note(std::vector<std::string>(values), shape);
}

std::vector<std::string> owned_names(pluss::msharp::RangeView::Of<std::string_view> names) {
  return std::vector<std::string>(names.begin(), names.end());
}

} // namespace

Catalog Catalog::assign(std::string_view key, const Stream& value) const {
  PLUSS_CHECK(defined(), "Catalog::assign: undefined handle");
  return set_stream(key, value);
}

Catalog Catalog::assign(std::string_view key, const std::function<Stream(const Catalog&)>& expr) const {
  PLUSS_CHECK(defined(), "Catalog::assign: undefined handle");
  PLUSS_CHECK(static_cast<bool>(expr), "Catalog::assign: expression is empty");
  return set_stream(key, expr(*this));
}

Catalog Catalog::assign(pluss::msharp::RangeView::Of<std::pair<std::string, Stream>> assignments) const {
  PLUSS_CHECK(defined(), "Catalog::assign: undefined handle");
  auto out = *this;
  for (const auto& [key, value] : assignments) out.set_stream_(key, value);
  return out;
}

Catalog Catalog::assign(std::initializer_list<std::pair<std::string_view, Stream>> assignments) const {
  PLUSS_CHECK(defined(), "Catalog::assign: undefined handle");
  auto out = *this;
  out.set_(assignments);
  return out;
}

Catalog Catalog::assign(std::initializer_list<NamedStream> assignments) const {
  PLUSS_CHECK(defined(), "Catalog::assign: undefined handle");
  auto out = *this;
  out.set_(assignments);
  return out;
}

Catalog Catalog::insert(std::int64_t key_index, std::string key, const Stream& value) const {
  PLUSS_CHECK(defined(), "Catalog::insert: undefined handle");
  PLUSS_CHECK(!key.empty(), "Catalog::insert: key cannot be empty");
  PLUSS_CHECK(value.defined(), "Catalog::insert: stream is undefined");
  PLUSS_CHECK(std::find(keys().begin(), keys().end(), key) == keys().end(),
              "Catalog::insert: duplicate key '" + key + "'");
  // Entries are per key, so the stream's length is its own.
  const auto order = key_order_frame(*this).insert(key_index, key, Shelf(pluss::make_series(std::vector<std::int64_t>{-1})));
  return catalog_in_key_order(*this, order, key, &value);
}

Catalog Catalog::place(std::string key, const Stream& value, std::string_view anchor_key, bool after) const {
  PLUSS_CHECK(defined(), "Catalog::place: undefined handle");
  PLUSS_CHECK(value.defined(), "Catalog::place: stream is undefined");
  const auto order = key_order_frame(*this).place(key, Shelf(pluss::make_series(std::vector<std::int64_t>{-1})),
                                                  anchor_key, after);
  return catalog_in_key_order(*this, order, key, &value);
}

Catalog Catalog::place(std::string_view key, std::string_view anchor_key, bool after) const {
  PLUSS_CHECK(defined(), "Catalog::place: undefined handle");
  return catalog_in_key_order(*this, key_order_frame(*this).place(key, anchor_key, after));
}

Catalog Catalog::reorder(pluss::msharp::RangeView::Of<std::string_view> keys) const {
  PLUSS_CHECK(defined(), "Catalog::reorder: undefined handle");
  return catalog_in_key_order(*this, key_order_frame(*this).reorder(keys));
}

Catalog Catalog::align(const Stream& new_labels) const { return labels().align(new_labels); }

Catalog Catalog::align(const Stream& new_labels, std::optional<double> fill) const {
  return labels().align(new_labels, fill);
}

// Rows of `other` after rows of this catalog. A key one side lacks is absent
// in that side's rows (never null).
Catalog Catalog::extend(const Catalog& other, pluss::table::FrameMatchRule keys_rule, bool fresh_labels,
                        bool reject_repeated_labels) const {
  PLUSS_CHECK(defined() && other.defined(), "Catalog::extend: undefined handle");
  if (other.empty()) return *this;
  if (empty()) return other;
  const auto left = catalog_row_frame(*this);
  const auto right = catalog_row_frame(other);
  const bool labelled = left.labelled && right.labelled;
  const auto out = left.frame.extend(right.frame, keys_rule, labelled ? fresh_labels : true, reject_repeated_labels);
  const auto n1 = static_cast<std::size_t>(left.frame.ncases());
  const auto n2 = static_cast<std::size_t>(right.frame.ncases());
  AbsenceMap absent;
  for (const auto& key : out.features()) {
    std::vector<bool> flags(n1 + n2, false);
    const auto side = [&](const Catalog& c, const RowFrame& rf, std::size_t offset, std::size_t n) {
      const auto it = std::find(c.keys().begin(), c.keys().end(), key);
      if (it == c.keys().end()) {
        std::fill(flags.begin() + static_cast<std::ptrdiff_t>(offset),
                  flags.begin() + static_cast<std::ptrdiff_t>(offset + n), true);
        return;
      }
      const auto& a = rf.absent[static_cast<std::size_t>(it - c.keys().begin())];
      for (std::size_t r = 0; r < a.size(); ++r) flags[offset + r] = a[r];
    };
    side(*this, left, 0, n1);
    side(other, right, n1, n2);
    absent.emplace(key, std::move(flags));
  }
  return catalog_from_frame(out, absent, labelled);
}

Catalog Catalog::unify(std::string_view left_on, const Catalog& right, std::string_view right_on, std::string_view how,
                       std::string right_suffix, std::string_view validate) const {
  const std::array<std::string_view, 1> l{left_on};
  const std::array<std::string_view, 1> r{right_on};
  return unify(pluss::msharp::RangeView::Of<std::string_view>(l), right,
               right_on.empty() ? pluss::msharp::RangeView::Of<std::string_view>{}
                                : pluss::msharp::RangeView::Of<std::string_view>(r),
               how, std::move(right_suffix), validate);
}

// A join on key values. A row missing a join key takes no part in the join;
// a cell from a side the result row did not match is absent, not null.
Catalog Catalog::unify(pluss::msharp::RangeView::Of<std::string_view> left_on, const Catalog& right,
                       pluss::msharp::RangeView::Of<std::string_view> right_on, std::string_view how,
                       std::string right_suffix, std::string_view validate) const {
  PLUSS_CHECK(defined() && right.defined(), "Catalog::unify: undefined handle");
  const auto lon = owned_names(left_on);
  const auto ron = right_on.size() == 0 ? lon : owned_names(right_on);
  const auto lf = catalog_row_frame(*this);
  const auto rf = catalog_row_frame(right);
  if (lf.rectangular && rf.rectangular) {
    const auto out = lf.frame.unify(left_on, rf.frame, right_on, how, right_suffix, validate);
    return lf.labelled && rf.labelled ? out.kindelize() : plain_catalog(out);
  }
  static const std::string lrow = "\x1f" "row:left";
  static const std::string rrow = "\x1f" "row:right";
  const auto with_rows = [&](const Catalog& c, const RowFrame& f, const std::vector<std::string>& on,
                             const std::string& marker) {
    std::vector<std::int64_t> ids(static_cast<std::size_t>(f.frame.ncases()));
    std::iota(ids.begin(), ids.end(), std::int64_t{0});
    std::vector<std::pair<std::string, Shelf>> columns;
    for (const auto& key : f.frame.features()) columns.emplace_back(key, f.frame.features(key));
    columns.emplace_back(marker, Shelf(pluss::make_series(ids)));
    DataFrame framed(std::move(columns), f.frame.labels().values());
    std::vector<bool> keep(ids.size(), true);
    for (const auto& key : on) {
      const auto it = std::find(c.keys().begin(), c.keys().end(), key);
      PLUSS_CHECK(it != c.keys().end(), "Catalog::unify: unknown key '" + key + "'", key, c.keys());
      const auto& a = f.absent[static_cast<std::size_t>(it - c.keys().begin())];
      for (std::size_t r = 0; r < a.size(); ++r)
        if (a[r]) keep[r] = false;
    }
    return framed.filter(pluss::make_series(keep));
  };
  const auto lframe = with_rows(*this, lf, lon, lrow);
  const auto rframe = with_rows(right, rf, ron, rrow);
  std::vector<std::string_view> lv(lon.begin(), lon.end()), rv(ron.begin(), ron.end());
  auto out = lframe.unify(lv, rframe, rv, how, right_suffix, validate);
  const auto origin = [&](const std::string& marker) {
    const auto shelf = out.features(marker);
    const auto valid = shelf.notnull().as_series().items<bool>();
    const auto ids = shelf.as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>();
    std::vector<std::int64_t> rows(ids.size(), -1);
    for (std::size_t i = 0; i < ids.size(); ++i)
      if (valid[i]) rows[i] = ids[i];
    return rows;
  };
  const auto lrows = origin(lrow);
  const auto rrows = origin(rrow);
  out = out.drop(std::vector<std::string_view>{lrow, rrow});
  const auto flags_for = [&](const Catalog& c, const RowFrame& f, const std::string& key,
                             const std::vector<std::int64_t>& rows) {
    const auto it = std::find(c.keys().begin(), c.keys().end(), key);
    const auto* a = &f.absent[static_cast<std::size_t>(it - c.keys().begin())];
    std::vector<bool> flags(rows.size());
    for (std::size_t i = 0; i < rows.size(); ++i)
      flags[i] = rows[i] < 0 || (!a->empty() && (*a)[static_cast<std::size_t>(rows[i])]);
    return flags;
  };
  AbsenceMap absent;
  for (const auto& key : out.features()) {
    const bool is_on = std::find(lon.begin(), lon.end(), key) != lon.end();
    if (is_on) continue;  // a join key holds the matched value on every row
    if (std::find(keys().begin(), keys().end(), key) != keys().end()) {
      absent.emplace(key, flags_for(*this, lf, key, lrows));
      continue;
    }
    std::string source = key;
    if (std::find(right.keys().begin(), right.keys().end(), source) == right.keys().end() &&
        source.size() > right_suffix.size() &&
        source.compare(source.size() - right_suffix.size(), right_suffix.size(), right_suffix) == 0)
      source.resize(source.size() - right_suffix.size());
    if (std::find(right.keys().begin(), right.keys().end(), source) != right.keys().end())
      absent.emplace(key, flags_for(right, rf, source, rrows));
  }
  return catalog_from_frame(out, absent, lf.labelled && rf.labelled);
}

Catalog Catalog::stack(std::string key_name, std::string value_name) const {
  PLUSS_CHECK(defined(), "Catalog::stack: undefined handle");
  const auto rf = catalog_row_frame(*this);
  auto out = rf.frame.stack(key_name, value_name);
  if (!rf.rectangular) {
    const auto flags = shelf_flags(absence_frame(rf, keys()).stack(key_name, value_name).features(value_name));
    std::vector<bool> keep(flags.size());
    for (std::size_t i = 0; i < flags.size(); ++i) keep[i] = !flags[i];
    out = out.filter(pluss::make_series(keep));
  }
  return out.kindelize();
}

Catalog Catalog::lengthen(pluss::msharp::RangeView::Of<std::string_view> id_keys,
                          pluss::msharp::RangeView::Of<std::string_view> value_keys, std::string key_name,
                          std::string value_name, bool fresh_labels) const {
  PLUSS_CHECK(defined(), "Catalog::lengthen: undefined handle");
  const auto rf = catalog_row_frame(*this);
  auto out = rf.frame.lengthen(id_keys, value_keys, key_name, value_name, fresh_labels);
  if (rf.rectangular) return fresh_labels && !rf.labelled ? plain_catalog(out) : out.kindelize();
  // A long row exists only where its value was observed; an id cell is absent
  // where that row's id entry is.
  const auto flags = absence_frame(rf, keys()).lengthen(id_keys, value_keys, key_name, value_name, fresh_labels);
  const auto value_absent = shelf_flags(flags.features(value_name));
  std::vector<bool> keep(value_absent.size());
  for (std::size_t i = 0; i < keep.size(); ++i) keep[i] = !value_absent[i];
  const auto mask = pluss::make_series(keep);  // by position
  out = out.filter(mask);
  const auto kept = flags.filter(mask);
  AbsenceMap absent;
  for (const auto& key : out.features())
    if (key != key_name && key != value_name) absent.emplace(key, shelf_flags(kept.features(key)));
  return catalog_from_frame(out, absent, !fresh_labels || rf.labelled);
}

// Entries become keys and keys become entries. A kindle Stream holds one
// kind, so keys of different kinds cannot share a new key: that is a
// Registry's job.
Catalog Catalog::transpose() const {
  PLUSS_CHECK(defined(), "Catalog::transpose: undefined handle");
  if (empty()) return *this;
  const auto first = keys(keys().front()).kind();
  for (const auto& key : keys())
    PLUSS_CHECK(keys(key).kind() == first,
                "Catalog::transpose: key '" + key + "' holds a different kind than '" + keys().front() +
                    "'; a transposed key would mix kinds (a Registry holds mixed kinds)");
  // One column-major run of every key's padded entries (one kind, so it
  // stays typed); new key r takes entry r of each key, labelled by the keys.
  const auto rf = catalog_row_frame(*this);
  const auto rows = rf.frame.ncases();
  const auto nk = static_cast<std::int64_t>(keys().size());
  const auto cells = pluss::table::detail::clear_labels(rf.frame.stack("\x1f" "key", "\x1f" "value").features("\x1f" "value"));
  const auto names = rf.frame.labels().values().cast().note().as_note();
  const auto key_labels = Shelf(text_from(keys()));
  std::vector<std::pair<std::string, Stream>> keyed;
  keyed.reserve(static_cast<std::size_t>(rows));
  for (std::int64_t r = 0; r < rows; ++r) {
    std::vector<std::int64_t> take;
    take.reserve(static_cast<std::size_t>(nk));
    for (std::int64_t k = 0; k < nk; ++k) {
      const auto& a = rf.absent[static_cast<std::size_t>(k)];
      if (!a.empty() && a[static_cast<std::size_t>(r)]) continue;
      take.push_back(k);
    }
    std::vector<std::int64_t> at(take.size());
    for (std::size_t i = 0; i < take.size(); ++i) at[i] = take[i] * rows + r;
    keyed.emplace_back(std::string(names.at(r)), Stream::from_shelf(cells.take(at)).with_label(key_labels.take(take)));
  }
  return carry_policy(Catalog(std::move(keyed)), *this);
}

namespace {

// A pivot cell is absent when no observed row fed it (a null value that was
// observed stays null).
Catalog pivot_cells(const Catalog& catalog, std::string_view label_key, std::string_view key_key,
                    std::string_view value_key, const std::function<DataFrame(const DataFrame&)>& pivot) {
  const auto rf = catalog_row_frame(catalog);
  const std::vector<std::string> used{std::string(label_key), std::string(key_key), std::string(value_key)};
  const auto frame = observed_rows(catalog, rf, used);
  const auto out = pivot(frame);
  static const std::string seen = "\x1f" "seen";
  std::vector<std::pair<std::string, Shelf>> columns;
  for (const auto& key : frame.features()) columns.emplace_back(key, frame.features(key));
  columns.emplace_back(seen, Shelf(pluss::make_series(std::vector<double>(static_cast<std::size_t>(frame.ncases()), 1.0))));
  const DataFrame counted = DataFrame(std::move(columns), frame.labels().values())
                                .pivot_table(label_key, key_key, seen, pluss::table::GroupOp::Count, true);
  AbsenceMap absent;
  for (const auto& key : out.features()) {
    const auto count = counted.features(key);
    const auto valid = count.notnull().as_series().items<bool>();
    const auto n = count.as_series().to(pluss::codem::ScalarType::Float64).items<double>();
    std::vector<bool> flags(n.size());
    for (std::size_t i = 0; i < n.size(); ++i) flags[i] = !valid[i] || n[i] == 0.0;
    absent.emplace(key, std::move(flags));
  }
  return catalog_from_frame(out, absent, true);
}

} // namespace

Catalog Catalog::pivot(std::string_view label_key, std::string_view key_key, std::string_view value_key,
                       bool dropnull_keys) const {
  PLUSS_CHECK(defined(), "Catalog::pivot: undefined handle");
  return pivot_cells(*this, label_key, key_key, value_key, [&](const DataFrame& f) {
    return DataFrame(f.pivot(label_key, key_key, value_key, dropnull_keys));
  });
}

Catalog Catalog::pivot_table(std::string_view label_key, std::string_view key_key, std::string_view value_key,
                             pluss::table::DataFrame::GroupOp op, bool dropnull_keys) const {
  PLUSS_CHECK(defined(), "Catalog::pivot_table: undefined handle");
  return pivot_cells(*this, label_key, key_key, value_key, [&](const DataFrame& f) {
    return DataFrame(f.pivot_table(label_key, key_key, value_key, op, dropnull_keys));
  });
}

Catalog Catalog::contingency(std::string_view row_key, std::string_view column_key) const {
  const std::array<std::string_view, 1> r{row_key};
  const std::array<std::string_view, 1> c{column_key};
  return contingency(pluss::msharp::RangeView::Of<std::string_view>(r), pluss::msharp::RangeView::Of<std::string_view>(c));
}

// Counts over the rows that have every key named; a zero count is a count.
Catalog Catalog::contingency(pluss::msharp::RangeView::Of<std::string_view> row_keys,
                             pluss::msharp::RangeView::Of<std::string_view> column_keys) const {
  PLUSS_CHECK(defined(), "Catalog::contingency: undefined handle");
  auto used = owned_names(row_keys);
  for (const auto& key : column_keys) used.emplace_back(key);
  const auto rf = catalog_row_frame(*this);
  const auto frame = observed_rows(*this, rf, used);
  return plain_catalog(frame.contingency(row_keys, column_keys).to_frame(row_keys, column_keys));
}

Catalog Catalog::tally(std::int64_t top_n, bool dropnull) const {
  return tally(pluss::msharp::RangeView::Of<std::string_view>(std::vector<std::string_view>(keys().begin(), keys().end())),
               top_n, dropnull);
}

// Counts of distinct rows over `keys`, through DataFrame::tally (its order,
// typed values). An absent entry is not a null one: each ragged key gets a
// marker of its absent rows, so a row missing a key is its own combination
// with that key absent; dropnull leaves out rows with a null or missing entry.
Catalog Catalog::tally(pluss::msharp::RangeView::Of<std::string_view> keys_view, std::int64_t top_n,
                       bool dropnull) const {
  PLUSS_CHECK(defined(), "Catalog::tally: undefined handle");
  const auto names = owned_names(keys_view);
  PLUSS_CHECK(!names.empty(), "Catalog::tally: at least one key is required");
  const auto rf = catalog_row_frame(*this);
  std::vector<std::pair<std::string, Shelf>> columns;
  std::vector<std::pair<std::string, std::string>> markers;  // key, marker
  for (const auto& key : names) columns.emplace_back(key, rf.frame.features(key));
  std::vector<bool> keep(static_cast<std::size_t>(rf.frame.ncases()), true);
  for (const auto& key : names) {
    const auto it = std::find(keys().begin(), keys().end(), key);
    PLUSS_CHECK(it != keys().end(), "Catalog::tally: unknown key '" + key + "'", key, keys());
    const auto& a = rf.absent[static_cast<std::size_t>(it - keys().begin())];
    if (a.empty()) continue;
    if (dropnull) {
      for (std::size_t r = 0; r < a.size(); ++r)
        if (a[r]) keep[r] = false;
      continue;
    }
    markers.emplace_back(key, "\x1f" "absent:" + key);
    columns.emplace_back(markers.back().second, Shelf(pluss::make_series(std::vector<bool>(a))));
  }
  DataFrame frame(std::move(columns));
  if (std::find(keep.begin(), keep.end(), false) != keep.end()) frame = frame.filter(pluss::make_series(keep));
  std::vector<std::string_view> all(names.begin(), names.end());
  for (const auto& m : markers) all.emplace_back(m.second);
  DataFrame out = frame.tally(all, top_n, dropnull);
  AbsenceMap absent;
  std::vector<std::string_view> drop;
  for (const auto& [key, marker] : markers) {
    absent.emplace(key, shelf_flags(out.features(marker)));
    drop.emplace_back(marker);
  }
  if (!drop.empty()) out = out.drop(drop);
  return catalog_from_frame(out, absent, false);
}

// One entry per summary, each computed on its key's own entries.
Catalog Catalog::aggregate(pluss::msharp::RangeView::Of<pluss::table::DataFrame::SummarySpec> specs) const {
  PLUSS_CHECK(defined(), "Catalog::aggregate: undefined handle");
  std::vector<std::pair<std::string, Shelf>> columns;
  std::optional<Shelf> label;
  for (const auto& spec : specs) {
    PLUSS_CHECK(contains(spec.feature), "Catalog::aggregate: unknown key '" + spec.feature + "'", spec.feature, keys());
    const DataFrame one({{spec.feature, pluss::table::detail::clear_labels(keys(spec.feature).to_shelf())}});
    const std::array<pluss::table::DataFrame::SummarySpec, 1> single{spec};
    const DataFrame result = one.aggregate(pluss::msharp::RangeView::Of<pluss::table::DataFrame::SummarySpec>(single));
    if (!label) label = result.labels().values();
    columns.emplace_back(spec.output, result.features(spec.output));
  }
  PLUSS_CHECK(!columns.empty(), "Catalog::aggregate: expected at least one summary");
  return DataFrame(std::move(columns), *label).kindelize();
}

// Codes (one per entry, with the key's labels) and levels (one per distinct
// value): two keys of different lengths.
Catalog Catalog::factor(std::string_view key, bool ordered, bool sort_levels) const {
  PLUSS_CHECK(defined(), "Catalog::factor: undefined handle");
  const auto stream = keys(key);
  const DataFrame one({{std::string(key), pluss::table::detail::clear_labels(stream.to_shelf())}});
  const auto encoding = one.factor(key, ordered, sort_levels);
  auto codes = Stream::from_shelf(pluss::table::detail::clear_labels(encoding.codes));
  if (stream.has_label()) codes = codes.with_label(*stream.label());
  return Catalog(std::vector<std::pair<std::string, Stream>>{
      {"codes", std::move(codes)},
      {"levels", Stream::from_shelf(pluss::table::detail::clear_labels(encoding.levels))}});
}

Catalog Catalog::flow(const std::function<Catalog(const Catalog&)>& fn) const {
  PLUSS_CHECK(defined(), "Catalog::flow: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Catalog::flow: callback is empty");
  auto result = fn(*this);
  PLUSS_CHECK(result.defined(), "Catalog::flow: callback returned undefined");
  return result;
}

Stream Catalog::fold(const std::function<Stream(const Catalog&)>& fn, pluss::table::ResultShape shape) const {
  PLUSS_CHECK(defined(), "Catalog::fold: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Catalog::fold: callback is empty");
  auto result = fn(*this);
  PLUSS_CHECK(result.defined(), "Catalog::fold: callback returned undefined");
  if (shape == pluss::table::ResultShape::Reduce) {
    PLUSS_CHECK(result.size() == 1, "Catalog::fold: Reduce requires one value");
  } else if (shape == pluss::table::ResultShape::Preserve) {
    PLUSS_CHECK(result.size() == maxentries(), "Catalog::fold: Preserve requires one value per row");
  }
  return result;
}

Archive Catalog::unsqueeze() const {
  PLUSS_CHECK(defined(), "Catalog::unsqueeze: undefined handle");
  return Archive({*this});
}

Archive Catalog::unsqueeze(const Stream& depth_labels) const {
  PLUSS_CHECK(defined(), "Catalog::unsqueeze: undefined handle");
  PLUSS_CHECK(depth_labels.defined(), "Catalog::unsqueeze: depth labels are undefined");
  PLUSS_CHECK(depth_labels.size() == 1, "Catalog::unsqueeze: depth labels must have size 1");
  return Archive({*this}, depth_labels);
}

// ---- bucketize and encode: DataFrame's, one key at a time ----------------------------------------------------------

namespace {

// A key as a one-column frame (its labels aside), so DataFrame's own column operation runs on it.
pluss::table::DataFrame key_frame(const std::string& key, const Stream& stream) {
  return pluss::table::DataFrame({{key, pluss::table::detail::clear_labels(stream.to_shelf())}});
}

Stream with_key_label(Stream stream, const Stream& like) {
  return like.has_label() ? stream.with_label(*like.label()) : stream;
}

bool bucketable(const Stream& stream) {
  const auto shelf = stream.to_shelf();
  return shelf.kind() == pluss::table::ShelfKind::Series && shelf.as_series().scalar_type() != pluss::codem::ScalarType::Bool;
}

}  // namespace

namespace {

Catalog bucketize_keys(const Catalog& base, const std::vector<std::string>& names, bool only_numeric,
                       pluss::msharp::RangeView::Double bins, pluss::msharp::RangeView::Int labels, bool right,
                       bool include_lowest) {
  PLUSS_CHECK(base.defined(), "Catalog::bucketize: undefined handle");
  auto out = base;
  bool any = false;
  for (const auto& key : names) {
    PLUSS_CHECK(base.contains(key), "Catalog::bucketize: unknown key '" + key + "'", key, base.keys());
    const auto stream = base.keys(key);
    if (!bucketable(stream)) {
      PLUSS_CHECK(only_numeric, "Catalog::bucketize: key '" + key + "' is not a numeric Series");
      continue;
    }
    any = true;
    const auto binned = key_frame(key, stream).bucketize(bins, labels, right, include_lowest);
    out = out.assign(key, with_key_label(Stream::from_shelf(pluss::table::detail::clear_labels(binned.features(key))), stream));
  }
  PLUSS_CHECK(any, "Catalog::bucketize: no numeric Series key available");
  return out;
}

}  // namespace

// Every numeric key (a key of text, times or flags is left as it is), each on its own entries.
Catalog Catalog::bucketize(pluss::msharp::RangeView::Double bins, pluss::msharp::RangeView::Int labels, bool right,
                           bool include_lowest) const {
  return bucketize_keys(*this, keys(), true, bins, labels, right, include_lowest);
}

Catalog Catalog::bucketize(std::string_view key, pluss::msharp::RangeView::Double bins, pluss::msharp::RangeView::Int labels,
                           bool right, bool include_lowest) const {
  return bucketize_keys(*this, {std::string(key)}, false, bins, labels, right, include_lowest);
}

Catalog Catalog::bucketize(pluss::msharp::RangeView::Of<std::string_view> names, pluss::msharp::RangeView::Double bins,
                           pluss::msharp::RangeView::Int labels, bool right, bool include_lowest) const {
  std::vector<std::string> named;
  for (const auto name : names) named.emplace_back(name);
  return bucketize_keys(*this, named, false, bins, labels, right, include_lowest);
}

// The key becomes its indicator keys (one-hot) or its codes (ordinal), where it stood; the other keys are untouched.
Catalog Catalog::encode(std::string_view key, pluss::table::EncodeMode mode, const pluss::table::EncodeOptions& options) const {
  PLUSS_CHECK(defined(), "Catalog::encode: undefined handle");
  PLUSS_CHECK(contains(key), "Catalog::encode: unknown key '" + std::string(key) + "'", key, keys());
  const auto stream = keys(key);
  const auto encoded = key_frame(std::string(key), stream).encode(key, mode, options);
  std::vector<std::pair<std::string, Stream>> out;
  for (const auto& name : keys()) {
    if (name != key) {
      out.emplace_back(name, keys(name));
      continue;
    }
    for (const auto& made : encoded.features())
      out.emplace_back(made, with_key_label(Stream::from_shelf(pluss::table::detail::clear_labels(encoded.features(made))), stream));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

// ---- match: both catalogs on one set of rows and keys --------------------------------------------------------------

namespace {

// One side of a match: DataFrame's remapped frame `out`, with the entries that side never had marked absent. The k-th
// repeat of a label in `out` is the k-th row of the source with that label.
Catalog matched_side(const Catalog& source, const RowFrame& rf, const DataFrame& out, bool keep_labels) {
  const auto source_labels = rf.frame.labels().values().cast().note().as_note();
  std::unordered_map<std::string, std::vector<std::int64_t>> rows_of;
  for (std::int64_t i = 0; i < source_labels.numel(); ++i) rows_of[std::string(source_labels.at(i))].push_back(i);
  const auto out_labels = out.labels().values().cast().note().as_note();
  std::vector<std::int64_t> from(static_cast<std::size_t>(out_labels.numel()), -1);
  std::unordered_map<std::string, std::size_t> used;
  for (std::int64_t j = 0; j < out_labels.numel(); ++j) {
    const std::string label(out_labels.at(j));
    const auto it = rows_of.find(label);
    if (it == rows_of.end()) continue;
    auto& taken = used[label];
    if (taken < it->second.size()) from[static_cast<std::size_t>(j)] = it->second[taken++];
  }
  AbsenceMap absent;
  for (const auto& key : out.features()) {
    std::vector<bool> flags(from.size(), true);
    const auto at = std::find(source.keys().begin(), source.keys().end(), key);
    if (at != source.keys().end()) {
      const auto& gone = rf.absent[static_cast<std::size_t>(at - source.keys().begin())];
      for (std::size_t j = 0; j < from.size(); ++j)
        flags[j] = from[j] < 0 || (!gone.empty() && gone[static_cast<std::size_t>(from[j])]);
    }
    absent.emplace(key, std::move(flags));
  }
  return carry_policy(catalog_from_frame(out, absent, keep_labels), source);
}

}  // namespace

CatalogFrameMatch Catalog::match(const Catalog& other, const pluss::table::FrameMatchOptions& options) const {
  PLUSS_CHECK(defined() && other.defined(), "Catalog::match: undefined handle");
  if (empty() || other.empty()) return {*this, other};
  const auto left = catalog_row_frame(*this);
  const auto right = catalog_row_frame(other);
  const auto matched = left.frame.match(right.frame, options);
  const bool labelled = left.labelled && right.labelled;
  return {matched_side(*this, left, matched.left, labelled), matched_side(other, right, matched.right, labelled)};
}

// ---- join(other, suffix) and combine(other): DataFrame's, key by key -----------------------------------------------

Catalog Catalog::join(const Catalog& other, std::string collision_suffix) const {
  PLUSS_CHECK(defined() && other.defined(), "Catalog::join: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  std::unordered_set<std::string> used;
  for (const auto& key : keys()) {
    out.emplace_back(key, this->keys(key));
    used.insert(key);
  }
  for (const auto& key : other.keys()) {
    auto name = key;
    if (used.contains(name)) {
      PLUSS_CHECK(!collision_suffix.empty(),
                  "Catalog::join: collision_suffix must be non-empty when both catalogs have the key '" + key + "'");
      name = key + collision_suffix;
      for (std::size_t id = 2; used.contains(name); ++id) name = key + collision_suffix + "_" + std::to_string(id);
    }
    used.insert(name);
    out.emplace_back(std::move(name), other.keys(key));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::combine(const Catalog& other) const { return join(other); }

Catalog Catalog::combine(const Catalog& other, const pluss::table::DataFrame::CombineSpec& spec) const {
  return spec.op == pluss::table::DataFrame::CombineOp::Update ? update(other, spec.overwrite)
                                                               : join(other, spec.collision_suffix);
}

