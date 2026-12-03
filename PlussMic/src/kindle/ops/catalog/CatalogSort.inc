// The sort builder (F9). The chain of calls is recorded and replayed on
// DataFrame's sort builder over the row frame, so the order is DataFrame's;
// the ragged policy decides which rows take part and where a row without an
// entry for a sort key goes (see CatalogSortBuilder).

namespace {

struct SortedRows {
  RowFrame rf;
  std::vector<std::int64_t> rows;  // row-frame positions, in sorted order
  bool every_row{true};            // the domain is every row
};

} // namespace

CatalogSortBuilder Catalog::sort() const { return CatalogSortBuilder(*this); }

Catalog Catalog::arrange(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) const {
  return sort().by(specs).yield();
}

CatalogSortBuilder Catalog::sort(bool ascending, bool nulls_last) const {
  return CatalogSortBuilder(*this, ascending, nulls_last);
}

CatalogSortBuilder Catalog::sort(const RaggedPolicy& policy, bool ascending, bool nulls_last) const {
  return CatalogSortBuilder(*this, ascending, nulls_last, policy);
}

CatalogSortBuilder::CatalogSortBuilder(Catalog base, bool ascending, bool nulls_last, std::optional<RaggedPolicy> policy)
    : base_(std::move(base)), ascending_(ascending), nulls_last_(nulls_last), policy_(std::move(policy)) {
  PLUSS_CHECK(base_.defined(), "Catalog::sort: undefined handle");
}

CatalogSortBuilder CatalogSortBuilder::with_(Step step, std::vector<std::string> keys) const {
  auto out = *this;
  out.steps_.push_back(std::move(step));
  for (auto& key : keys) {
    PLUSS_CHECK(base_.contains(key), "Catalog::sort: unknown key '" + key + "'", key, base_.keys());
    if (std::find(out.keys_.begin(), out.keys_.end(), key) == out.keys_.end()) out.keys_.push_back(std::move(key));
  }
  return out;
}

namespace {

std::vector<std::string> names_of(pluss::msharp::RangeView::Of<std::string_view> keys) {
  return std::vector<std::string>(keys.begin(), keys.end());
}

std::vector<std::string> names_of(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) {
  std::vector<std::string> out;
  for (const auto& spec : specs) out.push_back(spec.feature);
  return out;
}

} // namespace

#define PLUSS_CATALOG_SORT_STEP(method)                                                                           \
  CatalogSortBuilder CatalogSortBuilder::method(std::string_view key) const {                                     \
    return method(pluss::msharp::RangeView::Of<std::string_view>({key}));                                         \
  }                                                                                                               \
  CatalogSortBuilder CatalogSortBuilder::method(std::initializer_list<std::string_view> keys) const {             \
    return method(pluss::msharp::RangeView::Of<std::string_view>(keys));                                          \
  }                                                                                                               \
  CatalogSortBuilder CatalogSortBuilder::method(pluss::msharp::RangeView::Of<std::string_view> keys) const {      \
    const auto names = names_of(keys);                                                                            \
    return with_(                                                                                                 \
        [names](const pluss::table::DataFrameSortBuilder& b) {                                                    \
          return b.method(std::vector<std::string_view>(names.begin(), names.end()));                             \
        },                                                                                                        \
        names);                                                                                                   \
  }
PLUSS_CATALOG_SORT_STEP(by)
PLUSS_CATALOG_SORT_STEP(then)
PLUSS_CATALOG_SORT_STEP(within)
#undef PLUSS_CATALOG_SORT_STEP

CatalogSortBuilder CatalogSortBuilder::by(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) const {
  const std::vector<pluss::table::DataFrame::ArrangeSpec> owned(specs.begin(), specs.end());
  return with_([owned](const pluss::table::DataFrameSortBuilder& b) {
    return b.by(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec>(owned));
  }, names_of(specs));
}

CatalogSortBuilder CatalogSortBuilder::then(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) const {
  const std::vector<pluss::table::DataFrame::ArrangeSpec> owned(specs.begin(), specs.end());
  return with_([owned](const pluss::table::DataFrameSortBuilder& b) {
    return b.then(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec>(owned));
  }, names_of(specs));
}

CatalogSortBuilder CatalogSortBuilder::asc() const {
  return with_([](const pluss::table::DataFrameSortBuilder& b) { return b.asc(); });
}
CatalogSortBuilder CatalogSortBuilder::desc() const {
  return with_([](const pluss::table::DataFrameSortBuilder& b) { return b.desc(); });
}
CatalogSortBuilder CatalogSortBuilder::nulls_first() const {
  return with_([](const pluss::table::DataFrameSortBuilder& b) { return b.nulls_first(); });
}
CatalogSortBuilder CatalogSortBuilder::nulls_last() const {
  return with_([](const pluss::table::DataFrameSortBuilder& b) { return b.nulls_last(); });
}

namespace {

SortedRows sorted_rows(const Catalog& base, const std::optional<RaggedPolicy>& given, const std::vector<std::string>& keys,
                       bool ascending, bool nulls_last,
                       const std::vector<std::function<pluss::table::DataFrameSortBuilder(const pluss::table::DataFrameSortBuilder&)>>& steps,
                       std::string_view where) {
  SortedRows out;
  GroupPlan plan;
  // The policy passed, else the one the Catalog carries, else the Rows defaults.
  const auto resolved = resolve_policy(base, pol::Operation::Rows, given);
  plan.policy = resolved.policy;
  plan.policy.validate(where);
  plan.rf = catalog_row_frame(base, resolved.given ? std::optional<pol::Matching>(plan.policy.alignment) : std::nullopt);
  out.rf = plan.rf;
  const auto n = static_cast<std::size_t>(plan.rf.frame.ncases());
  const auto absent_of = [&](const std::string& key) -> const std::vector<bool>& {
    return plan.rf.absent[key_index(base, key, where)];
  };
  const auto has_absent = [&](const std::string& key) {
    const auto& a = absent_of(key);
    return std::find(a.begin(), a.end(), true) != a.end();
  };
  // The rows that take part.
  std::vector<bool> domain(n, true);
  switch (plan.policy.domain) {
    case pol::Domain::Longest:
      break;
    case pol::Domain::Shortest:
      for (const auto& key : base.keys()) {
        const auto& a = absent_of(key);
        for (std::size_t r = 0; r < a.size(); ++r) domain[r] = domain[r] && !a[r];
      }
      break;
    case pol::Domain::Exact:
      for (const auto& key : base.keys())
        PLUSS_CHECK(!has_absent(key), std::string(where) + ": key '" + key + "' lacks rows the others have (domain Exact)");
      break;
    case pol::Domain::Anchor: {
      const auto& a = absent_of(*plan.policy.anchor_stream);
      for (std::size_t r = 0; r < a.size(); ++r) domain[r] = !a[r];
      break;
    }
  }
  out.every_row = std::find(domain.begin(), domain.end(), false) == domain.end();
  if (!out.every_row && plan.policy.loss == pol::Loss::Error)
    for (const auto& key : base.keys()) {
      const auto& a = absent_of(key);
      for (std::size_t r = 0; r < n; ++r)
        PLUSS_CHECK(domain[r] || (!a.empty() && a[r]),
                    std::string(where) + ": the domain leaves out an entry of '" + key + "' (loss Error)");
    }
  // What an absent sort-key entry sorts as.
  auto frame = plan.rf.frame;
  std::vector<bool> apart(n, false);  // Skip: rows kept apart, after the others
  for (const auto& key : keys) {
    if (!has_absent(key)) continue;
    const auto& a = absent_of(key);
    switch (plan.policy.absent) {
      case pol::Absent::Skip:
        for (std::size_t r = 0; r < n; ++r) apart[r] = apart[r] || a[r];
        break;
      case pol::Absent::Null:
        break;
      default: {
        std::vector<bool> rows = domain;
        frame = frame.assign(key, value_column(base, plan, key, rows, where));
        break;
      }
    }
  }
  std::vector<std::int64_t> ids;
  for (std::size_t r = 0; r < n; ++r)
    if (domain[r]) ids.push_back(static_cast<std::int64_t>(r));
  const auto sub = frame_rows(frame, domain);
  pluss::table::DataFrameSortBuilder builder(sub, ascending, nulls_last);
  for (const auto& step : steps) builder = step(builder);
  const auto order = builder.order().as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>();
  std::vector<std::int64_t> kept;
  out.rows.reserve(order.size());
  for (const auto i : order) {
    const auto r = ids[static_cast<std::size_t>(i)];
    if (apart[static_cast<std::size_t>(r)]) kept.push_back(r);
    else out.rows.push_back(r);
  }
  out.rows.insert(out.rows.end(), kept.begin(), kept.end());
  return out;
}

Catalog sorted_catalog(const Catalog& base, const SortedRows& sorted, const std::vector<std::int64_t>& rows) {
  const auto frame = sorted.rf.frame.take(rows);
  if (sorted.rf.rectangular && sorted.every_row) return catalog_from_rows(base, sorted.rf, frame);
  return catalog_from_rows_at(base, sorted.rf, frame, rows, false, true);  // both carry the policy
}

} // namespace

Stream CatalogSortBuilder::order() const {
  const auto sorted = sorted_rows(base_, policy_, keys_, ascending_, nulls_last_, steps_, "CatalogSortBuilder::order");
  return Stream(pluss::make_series(sorted.rows));
}

Catalog CatalogSortBuilder::yield() const {
  const auto sorted = sorted_rows(base_, policy_, keys_, ascending_, nulls_last_, steps_, "CatalogSortBuilder::yield");
  return sorted_catalog(base_, sorted, sorted.rows);
}

Catalog CatalogSortBuilder::head(std::int64_t n) const {
  PLUSS_CHECK(n >= 0, "CatalogSortBuilder::head: n must be >= 0");
  const auto sorted = sorted_rows(base_, policy_, keys_, ascending_, nulls_last_, steps_, "CatalogSortBuilder::head");
  const auto count = std::min<std::size_t>(static_cast<std::size_t>(n), sorted.rows.size());
  return sorted_catalog(base_, sorted, std::vector<std::int64_t>(sorted.rows.begin(), sorted.rows.begin() + static_cast<std::ptrdiff_t>(count)));
}

Catalog CatalogSortBuilder::tail(std::int64_t n) const {
  PLUSS_CHECK(n >= 0, "CatalogSortBuilder::tail: n must be >= 0");
  const auto sorted = sorted_rows(base_, policy_, keys_, ascending_, nulls_last_, steps_, "CatalogSortBuilder::tail");
  const auto count = std::min<std::size_t>(static_cast<std::size_t>(n), sorted.rows.size());
  return sorted_catalog(base_, sorted, std::vector<std::int64_t>(sorted.rows.end() - static_cast<std::ptrdiff_t>(count), sorted.rows.end()));
}
