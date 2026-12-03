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

// The levels a Catalog carries, if its labels still join that many: every label splits into exactly one part per level
// name. A result whose labels changed (a plain label set, an align) therefore has none, whatever it was carried from.
std::optional<detail::LabelLevels> live_levels(const Catalog& catalog, const RowFrame& rf) {
  auto levels = detail::CatalogLevels::get(catalog);
  if (!levels || levels->names.empty() || !rf.labelled) return std::nullopt;
  const auto text = rf.frame.labels().values().cast().note().as_note();
  for (std::int64_t i = 0; i < text.numel(); ++i) {
    const std::string_view label = text.at(i);
    std::size_t parts = 1;
    for (auto at = label.find(levels->separator); at != std::string_view::npos;
         at = label.find(levels->separator, at + levels->separator.size()))
      ++parts;
    if (parts != levels->names.size()) return std::nullopt;
  }
  return levels;
}

// The row frame with its labels as DataFrame keeps named levels: the composite label is split on the separator into
// one column per level, and those columns become the label axis again (the keys' columns stand aside under temporary
// names while they do).
pluss::table::DataFrame level_frame(const Catalog& catalog, const RowFrame& rf) {
  const auto levels = live_levels(catalog, rf);
  if (!levels) return rf.frame;
  const auto text = rf.frame.labels().values().cast().note().as_note();
  const auto rows = static_cast<std::size_t>(text.numel());
  const auto width = levels->names.size();
  std::vector<std::vector<std::string>> parts(width, std::vector<std::string>(rows));
  for (std::size_t r = 0; r < rows; ++r) {
    const std::string_view label = text.at(static_cast<std::int64_t>(r));
    std::size_t begin = 0;
    for (std::size_t level = 0; level < width; ++level) {
      const auto end = level + 1 == width ? std::string_view::npos : label.find(levels->separator, begin);
      parts[level][r] = std::string(label.substr(begin, end == std::string_view::npos ? end : end - begin));
      begin = end == std::string_view::npos ? label.size() : end + levels->separator.size();
    }
  }
  std::vector<std::pair<std::string, pluss::table::Shelf>> columns;
  for (std::size_t level = 0; level < width; ++level)
    columns.emplace_back(levels->names[level], pluss::table::Shelf(pluss::make_note(parts[level])));
  const auto keys = rf.frame.features();
  std::vector<std::string> temporary;
  for (std::size_t k = 0; k < keys.size(); ++k) {
    temporary.push_back(std::string("\x1F") + "k" + std::to_string(k));
    columns.emplace_back(temporary.back(), pluss::table::detail::clear_labels(rf.frame.features(keys[k])));
  }
  auto joined = pluss::table::DataFrame(std::move(columns)).labels().set(levels->names, true, levels->separator);
  std::vector<std::pair<std::string_view, std::string_view>> renames;
  for (std::size_t k = 0; k < keys.size(); ++k) renames.emplace_back(temporary[k], keys[k]);
  return keys.empty() ? joined : joined.rename(pluss::msharp::RangeView::Of<std::pair<std::string_view, std::string_view>>(renames));
}

// The levels a label edit's result frame has, as the result Catalog carries them.
std::optional<detail::LabelLevels> result_levels(const Catalog& catalog, const pluss::table::DataFrame& out,
                                                 const std::optional<std::string>& separator) {
  auto names = out.labels().names();
  if (names.empty()) return std::nullopt;
  detail::LabelLevels levels;
  levels.names = std::move(names);
  const auto carried = detail::CatalogLevels::get(catalog);
  levels.separator = separator ? *separator : carried ? carried->separator : std::string("\x1F");
  return levels;
}

// A label edit that keeps every row where it is.
template <typename Edit>
Catalog relabel_rows(const Catalog& catalog, Edit&& edit, bool with_labels = true,
                     const std::optional<std::string>& separator = std::nullopt) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  if (catalog.empty()) return catalog;
  const auto rf = catalog_row_frame(catalog);
  const auto out = edit(level_frame(catalog, rf));
  auto result = catalog_from_rows_at(catalog, rf, out, identity_rows(out.ncases()), false, with_labels);
  return detail::CatalogLevels::with(std::move(result), with_labels ? result_levels(catalog, out, separator) : std::nullopt);
}

// A label edit that moves or selects rows, followed by label.
template <typename Edit>
Catalog move_rows(const Catalog& catalog, Edit&& edit, bool keep_new = false) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  if (catalog.empty()) return catalog;
  const auto rf = catalog_row_frame(catalog);
  const auto out = edit(level_frame(catalog, rf));
  // Rectangular: DataFrame's rows are the result (labels may repeat).
  auto result = rf.rectangular && rf.labelled
                    ? out.kindelize()
                    : rf.rectangular ? catalog_from_rows(catalog, rf, out)
                                     : catalog_from_rows_at(catalog, rf, out, catalog_frame_rows(rf, out), keep_new, true);
  return detail::CatalogLevels::with(std::move(result), result_levels(catalog, out, std::nullopt));
}

template <typename Query>
auto query_labels(const Catalog& catalog, Query&& query) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  const auto rf = catalog_row_frame(catalog);
  return query(level_frame(catalog, rf).labels());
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
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().set(names, drop_keys, separator); },
                      true, std::string(separator));
}

Catalog CatalogLabelAccessor::set(const pluss::table::DataFrame::SetLabelOptions& options) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().set(options); }, true,
                      options.separator);
}

Catalog CatalogLabelAccessor::reset(const pluss::table::DataFrame::ResetLabelOptions& options) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().reset(options); }, false);
}

Catalog CatalogLabelAccessor::sort(const pluss::table::DataFrame::SortLabelOptions& options) const {
  return move_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().sort(options); });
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

// ---- named levels, DataFrame's own operations on the level frame -------------------------------------------------

std::int64_t CatalogLabelAccessor::depth() const {
  return query_labels(base_, [](const auto& l) { return l.depth(); });
}

std::vector<std::string> CatalogLabelAccessor::names() const {
  return query_labels(base_, [](const auto& l) { return l.names(); });
}

Stream CatalogLabelAccessor::part(std::string_view name) const {
  return query_labels(base_, [&](const auto& l) { return as_label_stream(l.part(name)); });
}

Stream CatalogLabelAccessor::part(std::int64_t position) const {
  return query_labels(base_, [&](const auto& l) { return as_label_stream(l.part(position)); });
}

Catalog CatalogLabelAccessor::levels() const {
  return query_labels(base_, [](const auto& l) { return l.levels().kindelize(); });
}

Catalog CatalogLabelAccessor::swap(std::string_view left, std::string_view right) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().swap(left, right); });
}

Catalog CatalogLabelAccessor::order(pluss::msharp::RangeView::Of<std::string_view> names) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().order(names); });
}

Catalog CatalogLabelAccessor::order(std::initializer_list<std::string_view> names) const {
  return order(pluss::msharp::RangeView::Of<std::string_view>(names));
}

Catalog CatalogLabelAccessor::rename(pluss::msharp::RangeView::Of<pluss::table::DataFrame::LabelRename> renames) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().rename(renames); });
}

Catalog CatalogLabelAccessor::rename(std::initializer_list<pluss::table::DataFrame::LabelRename> renames) const {
  return rename(pluss::msharp::RangeView::Of<pluss::table::DataFrame::LabelRename>(renames));
}

Catalog CatalogLabelAccessor::names(pluss::msharp::RangeView::Of<std::string_view> names) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().names(names); });
}

Catalog CatalogLabelAccessor::names(std::initializer_list<std::string_view> names) const {
  return this->names(pluss::msharp::RangeView::Of<std::string_view>(names));
}

Catalog CatalogLabelAccessor::drop(pluss::msharp::RangeView::Of<std::string_view> names) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().drop(names); });
}

Catalog CatalogLabelAccessor::drop(std::initializer_list<std::string_view> names) const {
  return drop(pluss::msharp::RangeView::Of<std::string_view>(names));
}

// Dropping duplicated or repeated labels removes rows; dropping levels only rewrites the labels.
Catalog CatalogLabelAccessor::drop(const pluss::table::DataFrame::LabelDropOptions& options) const {
  if (options.duplicated || options.repeated)
    return move_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().drop(options); });
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().drop(options); });
}

Catalog CatalogLabelAccessor::map(const std::function<pluss::table::ShelfValue(const pluss::table::ShelfValue&)>& fn) const {
  return relabel_rows(base_, [&](const pluss::table::DataFrame& f) { return f.labels().map(fn); });
}

Stream CatalogLabelAccessor::duplicated(pluss::msharp::RangeView::Of<std::string_view> names, bool keep_first,
                                        bool keep_last) const {
  return query_labels(base_, [&](const auto& l) { return as_label_stream(l.duplicated(names, keep_first, keep_last)); });
}

Stream CatalogLabelAccessor::duplicated(std::initializer_list<std::string_view> names, bool keep_first,
                                        bool keep_last) const {
  return duplicated(pluss::msharp::RangeView::Of<std::string_view>(names), keep_first, keep_last);
}

Stream CatalogLabelAccessor::repeated(pluss::msharp::RangeView::Of<std::string_view> names) const {
  return query_labels(base_, [&](const auto& l) { return as_label_stream(l.repeated(names)); });
}

Stream CatalogLabelAccessor::repeated(std::initializer_list<std::string_view> names) const {
  return repeated(pluss::msharp::RangeView::Of<std::string_view>(names));
}

// ---- unstack: a label level becomes keys ----------------------------------------------------------------------------

Catalog Catalog::unstack(const pluss::table::DataFrame::UnstackOptions& options) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  if (empty()) return *this;
  const auto rf = catalog_row_frame(*this);
  if (rf.rectangular) {
    const auto out = level_frame(*this, rf).unstack(options);
    return detail::CatalogLevels::with(carry_policy(out.kindelize(), *this), result_levels(*this, out, std::nullopt));
  }
  // A ragged catalog unstacks each key on the entries it has, so a key never gains entries it did not have; the keys it
  // makes stay ragged the same way.
  std::vector<std::pair<std::string, Stream>> made;
  std::optional<detail::LabelLevels> levels;
  const auto carried = detail::CatalogLevels::get(*this);
  for (const auto& key : keys()) {
    const auto one = detail::CatalogLevels::with(this->keys({key}), carried).unstack(options);
    // Several value keys name what they make `<key><separator><level value>`; alone, DataFrame names it by the level value.
    for (const auto& name : one.keys()) made.emplace_back(key + options.separator + name, one.keys(name));
    if (!levels) levels = detail::CatalogLevels::get(one);
  }
  return detail::CatalogLevels::with(carry_policy(Catalog(std::move(made)), *this), levels);
}

