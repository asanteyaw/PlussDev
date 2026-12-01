// Catalog::labels(): the entry labels, through DataFrame's label accessor on
// the row frame (see CatalogRows.inc for the row model).

namespace {

pluss::table::Shelf as_label_shelf(const Stream& stream) {
  return pluss::table::detail::clear_labels(stream.to_shelf());
}

Stream as_label_stream(const pluss::table::Shelf& shelf) {
  return Stream::from_shelf(pluss::table::detail::has_labels(shelf) ? pluss::table::detail::clear_labels(shelf) : shelf);
}

std::vector<std::int64_t> identity_rows(std::int64_t n) {
  std::vector<std::int64_t> rows(static_cast<std::size_t>(n));
  std::iota(rows.begin(), rows.end(), std::int64_t{0});
  return rows;
}

// A label edit that keeps every row where it is.
template <typename Edit>
Catalog relabel_rows(const Catalog& catalog, Edit&& edit, bool with_labels = true) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  if (catalog.empty()) return catalog;
  const auto rf = catalog_row_frame(catalog);
  const auto out = edit(rf.frame);
  return catalog_from_rows_at(catalog, rf, out, identity_rows(out.ncases()), false, with_labels);
}

// A label edit that moves or selects rows, followed by label.
template <typename Edit>
Catalog move_rows(const Catalog& catalog, Edit&& edit, bool keep_new = false) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  if (catalog.empty()) return catalog;
  const auto rf = catalog_row_frame(catalog);
  const auto out = edit(rf.frame);
  // Rectangular: DataFrame's rows are the result (labels may repeat).
  if (rf.rectangular) return rf.labelled ? out.kindelize() : catalog_from_rows(catalog, rf, out);
  return catalog_from_rows_at(catalog, rf, out, catalog_frame_rows(rf, out), keep_new, true);
}

template <typename Query>
auto query_labels(const Catalog& catalog, Query&& query) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  const auto rf = catalog_row_frame(catalog);
  return query(rf.frame.labels());
}

} // namespace

CatalogLabelAccessor Catalog::labels() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  return CatalogLabelAccessor(*this);
}

CatalogLabelAccessor::CatalogLabelAccessor(const Catalog& catalog) : base_(catalog) {}

Stream CatalogLabelAccessor::values() const {
  return query_labels(base_, [](const auto& l) { return as_label_stream(l.values()); });
}

bool CatalogLabelAccessor::has() const {
  if (base_.empty()) return false;
  for (const auto& key : base_.keys())
    if (!base_.keys(key).has_label()) return false;
  return true;
}

bool CatalogLabelAccessor::monotonic(bool ascending, bool strict, bool nulls_last) const {
  return query_labels(base_, [&](const auto& l) { return l.monotonic(ascending, strict, nulls_last); });
}

Catalog CatalogLabelAccessor::set(const Stream& labels) const {
  const auto shelf = as_label_shelf(labels);
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().set(shelf); });
}

Catalog CatalogLabelAccessor::set(const pluss::Note& labels) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().set(labels); });
}

Catalog CatalogLabelAccessor::set(std::string_view key, bool drop_key) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().set(key, drop_key); });
}

Catalog CatalogLabelAccessor::set(pluss::msharp::RangeView::Of<std::string_view> keys, bool drop_keys,
                                  std::string_view separator) const {
  const std::vector<std::string_view> names(keys.begin(), keys.end());
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().set(names, drop_keys, separator); });
}

// The keys lose their entry labels; with an entry_key name, the labels become
// a key of that name.
Catalog CatalogLabelAccessor::reset(std::string entry_key) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().reset(entry_key); }, false);
}

Catalog CatalogLabelAccessor::sort(bool ascending, bool nulls_last) const {
  return move_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().sort(ascending, nulls_last); });
}

// The rows in the order of new_labels; a label the catalog does not have is an
// absent entry in every key (or, with a fill, an entry holding the fill).
Catalog CatalogLabelAccessor::align(const Stream& new_labels) const {
  const auto shelf = as_label_shelf(new_labels);
  return move_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().align(shelf); });
}

Catalog CatalogLabelAccessor::align(const Stream& new_labels, std::optional<double> fill) const {
  const auto shelf = as_label_shelf(new_labels);
  return move_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().align(shelf, fill); },
                   fill.has_value());
}

// Integer codes of the labels, in first-occurrence order.
Stream CatalogLabelAccessor::codes() const {
  return query_labels(base_, [](const auto& l) { return as_label_stream(l.codes().features("label")); });
}

#define PLUSS_CATALOG_LABEL_QUERY(method, params, args)                                         \
  Stream CatalogLabelAccessor::method params const {                                            \
    return query_labels(base_, [&](const auto& l) { return as_label_stream(l.method args); });  \
  }
PLUSS_CATALOG_LABEL_QUERY(unite, (const Stream& other), (as_label_shelf(other)))
PLUSS_CATALOG_LABEL_QUERY(intersect, (const Stream& other), (as_label_shelf(other)))
PLUSS_CATALOG_LABEL_QUERY(diff, (const Stream& other), (as_label_shelf(other)))
PLUSS_CATALOG_LABEL_QUERY(symdiff, (const Stream& other), (as_label_shelf(other)))
PLUSS_CATALOG_LABEL_QUERY(find, (const Stream& targets), (as_label_shelf(targets)))
PLUSS_CATALOG_LABEL_QUERY(pos, (double value), (value))
PLUSS_CATALOG_LABEL_QUERY(pos, (std::string_view value), (value))
PLUSS_CATALOG_LABEL_QUERY(slice, (std::string_view start, std::string_view stop), (start, stop))
PLUSS_CATALOG_LABEL_QUERY(slice, (std::int64_t start, std::int64_t stop), (start, stop))
PLUSS_CATALOG_LABEL_QUERY(take, (pluss::msharp::RangeView::Int indices), (indices))
PLUSS_CATALOG_LABEL_QUERY(duplicated, (bool keep_first, bool keep_last), (keep_first, keep_last))
PLUSS_CATALOG_LABEL_QUERY(repeated, (), ())
PLUSS_CATALOG_LABEL_QUERY(distinct, (bool dropnull), (dropnull))
PLUSS_CATALOG_LABEL_QUERY(freq, (std::int64_t top_n, bool dropnull), (top_n, dropnull))
PLUSS_CATALOG_LABEL_QUERY(has, (double value), (value))
PLUSS_CATALOG_LABEL_QUERY(has, (std::string_view value), (value))
PLUSS_CATALOG_LABEL_QUERY(has, (const Stream& values), (as_label_shelf(values)))
PLUSS_CATALOG_LABEL_QUERY(fillnull, (const pluss::mic::FillValue& value), (value))
PLUSS_CATALOG_LABEL_QUERY(isnull, (), ())
PLUSS_CATALOG_LABEL_QUERY(notnull, (), ())
#undef PLUSS_CATALOG_LABEL_QUERY

