// Row selection on a Catalog (CatalogSearchAccessor): DataFrame's case_study() for keys that need not have the same rows.
// A row is an entry position across the keys (by label when every key is labelled, by position from the head
// otherwise). slice, take and where are Catalog's own methods, offered here with the rest; labels, span, pick, present
// and absent run DataFrame's case selection on the row frame (D2), each key keeping its own entries in the rows chosen.

namespace {

// DataFrame's case selection on the row frame.
template <typename Select>
Catalog catalog_case(const Catalog& catalog, std::string_view where, Select&& select) {
  PLUSS_CHECK(catalog.defined(), std::string(where) + ": undefined handle");
  if (catalog.empty()) return catalog;
  const auto rf = catalog_row_frame(catalog);
  // On the frame with the labels' named levels, as DataFrame keeps them; the result carries the levels it has left.
  const pluss::table::DataFrame out = select(level_frame(catalog, rf).case_study());
  return detail::CatalogLevels::with(catalog_from_rows(catalog, rf, out), result_levels(catalog, out, std::nullopt));
}

}  // namespace

CatalogSearchAccessor Catalog::search() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  return CatalogSearchAccessor(*this);
}

CatalogSearchAccessor::CatalogSearchAccessor(Catalog base) : base_(std::move(base)) {}

// ---- by position -------------------------------------------------------------------------------------------------

Catalog CatalogSearchAccessor::at(std::int64_t row) const {
  PLUSS_CHECK(base_.defined(), "Catalog::search().at: undefined handle");
  const auto rows = base_.maxentries();
  const auto index = row < 0 ? row + rows : row;
  PLUSS_CHECK(index >= 0 && index < rows, "Catalog::search().at: row " + std::to_string(row) + " is out of range");
  return slice(index, index + 1);
}

// slice, take and where are Catalog's own (the same code); search() offers them with the rest.
Catalog CatalogSearchAccessor::slice(std::int64_t start, std::int64_t stop) const { return base_.slice(start, stop); }

Catalog CatalogSearchAccessor::take(std::span<const std::int64_t> indices) const { return base_.take(indices); }

Catalog CatalogSearchAccessor::take(std::initializer_list<std::int64_t> rows) const {
  return base_.take(std::span<const std::int64_t>(rows.begin(), rows.size()));
}

Catalog CatalogSearchAccessor::take(pluss::msharp::RangeView::Int rows) const {
  const std::vector<std::int64_t> list(rows.begin(), rows.end());
  return base_.take(std::span<const std::int64_t>(list));
}

// ---- by label ----------------------------------------------------------------------------------------------------

Catalog CatalogSearchAccessor::labels(std::string_view value) const {
  return catalog_case(base_, "Catalog::search().labels", [&](const auto& cs) { return cs.labels(value); });
}
Catalog CatalogSearchAccessor::labels(std::int64_t value) const {
  return catalog_case(base_, "Catalog::search().labels", [&](const auto& cs) { return cs.labels(value); });
}
Catalog CatalogSearchAccessor::labels(double value) const {
  return catalog_case(base_, "Catalog::search().labels", [&](const auto& cs) { return cs.labels(value); });
}
Catalog CatalogSearchAccessor::labels(std::initializer_list<std::string_view> values) const {
  return labels(pluss::msharp::RangeView::Of<std::string_view>(values));
}
Catalog CatalogSearchAccessor::labels(pluss::msharp::RangeView::Of<std::string_view> values) const {
  const std::vector<std::string_view> list(values.begin(), values.end());
  return catalog_case(base_, "Catalog::search().labels",
                      [&](const auto& cs) { return cs.labels(pluss::RangeView<std::string_view>(list)); });
}
Catalog CatalogSearchAccessor::labels(std::initializer_list<std::int64_t> values) const {
  return labels(pluss::msharp::RangeView::Of<std::int64_t>(values));
}
Catalog CatalogSearchAccessor::labels(pluss::msharp::RangeView::Of<std::int64_t> values) const {
  const std::vector<std::int64_t> list(values.begin(), values.end());
  return catalog_case(base_, "Catalog::search().labels",
                      [&](const auto& cs) { return cs.labels(pluss::RangeView<std::int64_t>(list)); });
}
Catalog CatalogSearchAccessor::labels(const Stream& values) const {
  const auto shelf = pluss::table::detail::clear_labels(values.to_shelf());
  return catalog_case(base_, "Catalog::search().labels", [&](const auto& cs) { return cs.labels(shelf); });
}

Catalog CatalogSearchAccessor::span(std::string_view start, std::string_view stop) const {
  return catalog_case(base_, "Catalog::search().span", [&](const auto& cs) { return cs.span(start, stop); });
}
Catalog CatalogSearchAccessor::span(std::int64_t start, std::int64_t stop) const {
  return catalog_case(base_, "Catalog::search().span", [&](const auto& cs) { return cs.span(start, stop); });
}
Catalog CatalogSearchAccessor::span(double start, double stop) const {
  return catalog_case(base_, "Catalog::search().span", [&](const auto& cs) { return cs.span(start, stop); });
}
Catalog CatalogSearchAccessor::span(const Stream& start, const Stream& stop) const {
  const auto from = pluss::table::detail::clear_labels(start.to_shelf());
  const auto to = pluss::table::detail::clear_labels(stop.to_shelf());
  return catalog_case(base_, "Catalog::search().span", [&](const auto& cs) { return cs.span(from, to); });
}

// ---- by flags ----------------------------------------------------------------------------------------------------

Catalog CatalogSearchAccessor::where(const pluss::Series& flags) const { return base_.filter(flags); }

Catalog CatalogSearchAccessor::where(const Stream& flags) const {
  PLUSS_CHECK(flags.defined(), "Catalog::search().where: the flags are undefined");
  return where(flags.to_shelf().as_series());
}

Catalog CatalogSearchAccessor::pick(const pluss::table::DataFrame::CasePick& pick) const {
  return catalog_case(base_, "Catalog::search().pick", [&](const auto& cs) { return cs.pick(pick); });
}

// ---- what ragged keys add: which rows a key reaches --------------------------------------------------------------

namespace {

// The rows where the named keys do (or do not) have an entry, all of them or any.
Catalog rows_by_reach(const Catalog& catalog, std::string_view where, const std::vector<std::string>& keys, bool reached,
                      bool all) {
  PLUSS_CHECK(catalog.defined(), std::string(where) + ": undefined handle");
  PLUSS_CHECK(!keys.empty(), std::string(where) + ": at least one key is required");
  for (const auto& key : keys)
    PLUSS_CHECK(catalog.contains(key), std::string(where) + ": unknown key '" + key + "'", key, catalog.keys());
  if (catalog.empty()) return catalog;
  const auto rf = catalog_row_frame(catalog);
  const auto rows = static_cast<std::size_t>(rf.frame.ncases());
  std::vector<bool> keep(rows, all);
  for (const auto& key : keys) {
    const auto at = static_cast<std::size_t>(std::find(catalog.keys().begin(), catalog.keys().end(), key) - catalog.keys().begin());
    const auto& gone = rf.absent[at];
    for (std::size_t r = 0; r < rows; ++r) {
      const bool has_entry = gone.empty() || !gone[r];
      const bool hit = reached ? has_entry : !has_entry;
      keep[r] = all ? (keep[r] && hit) : (keep[r] || hit);
    }
  }
  return catalog_from_rows(catalog, rf, rf.frame.filter(pluss::make_series(std::vector<bool>(keep))));
}

std::vector<std::string> owned_keys(pluss::msharp::RangeView::Of<std::string_view> keys) {
  return std::vector<std::string>(keys.begin(), keys.end());
}

}  // namespace

Catalog CatalogSearchAccessor::present(pluss::msharp::RangeView::Of<std::string_view> keys, bool all) const {
  return rows_by_reach(base_, "Catalog::search().present", owned_keys(keys), true, all);
}
Catalog CatalogSearchAccessor::present(std::initializer_list<std::string_view> keys, bool all) const {
  return present(pluss::msharp::RangeView::Of<std::string_view>(keys), all);
}
Catalog CatalogSearchAccessor::absent(pluss::msharp::RangeView::Of<std::string_view> keys, bool all) const {
  return rows_by_reach(base_, "Catalog::search().absent", owned_keys(keys), false, all);
}
Catalog CatalogSearchAccessor::absent(std::initializer_list<std::string_view> keys, bool all) const {
  return absent(pluss::msharp::RangeView::Of<std::string_view>(keys), all);
}
