// Grouping (F8). A rectangular Catalog (every involved key has every row of
// the domain) is grouped by DataFrame on the row frame, so its results are
// DataFrame's. Otherwise the streams are coordinated: the groups come from the
// rows that have every group key, and each value key is reduced over its own
// rows in each group, chosen by the ragged policy (see CatalogGrouped).

namespace {

using GroupSpec = pluss::table::DataFrame::GroupSpec;
namespace pol = pluss::mic::Policy;

RaggedPolicy effective_policy(const std::optional<RaggedPolicy>& policy) {
  auto p = policy.value_or(RaggedPolicy::defaults(pol::Operation::Reduce));
  p.validate("Catalog::group");
  return p;
}

std::size_t key_index(const Catalog& catalog, const std::string& key, std::string_view where) {
  const auto it = std::find(catalog.keys().begin(), catalog.keys().end(), key);
  PLUSS_CHECK(it != catalog.keys().end(), std::string(where) + ": unknown key '" + key + "'", key, catalog.keys());
  return static_cast<std::size_t>(it - catalog.keys().begin());
}

// The text identity of each row's group (null keys get their own marker).
std::vector<std::string> group_texts(const pluss::table::DataFrame& frame, const std::vector<std::string>& keys) {
  const auto rows = static_cast<std::size_t>(frame.ncases());
  std::vector<std::string> out(rows);
  for (std::size_t k = 0; k < keys.size(); ++k) {
    const auto shelf = frame.features(keys[k]);
    const auto valid = shelf.notnull().as_series().items<bool>();
    const auto text = shelf.cast().note().as_note();
    for (std::size_t r = 0; r < rows; ++r) {
      if (k > 0) out[r].push_back('\x1f');
      if (valid[r]) out[r] += std::string(text.at(static_cast<std::int64_t>(r)));
      else out[r] += "\x1e";
    }
  }
  return out;
}

pluss::table::DataFrame frame_rows(const pluss::table::DataFrame& frame, const std::vector<bool>& keep) {
  if (std::find(keep.begin(), keep.end(), false) == keep.end()) return frame;
  return frame.filter(pluss::make_series(keep));
}

pluss::table::DataFrame frame_keys(const pluss::table::DataFrame& frame, const std::vector<std::string>& keys) {
  return frame.features(std::vector<std::string_view>(keys.begin(), keys.end()));
}

// Everything a grouped operation needs about the rows.
struct GroupPlan {
  RowFrame rf;
  RaggedPolicy policy;
  std::vector<std::string> keys;
  std::vector<bool> domain;     // rows that take part
  std::vector<bool> groupable;  // domain rows with every group key
  pluss::table::DataFrame groups;           // one row per group: the group keys, in DataFrame's group order
  std::unordered_map<std::string, std::int64_t> group_of;  // group text -> group position
  std::vector<std::int64_t> row_group;      // per row: its group position, or -1
};

GroupPlan plan_groups(const Catalog& base, const std::vector<std::string>& keys,
                      const pluss::table::DataFrame::GroupOptions& options, const std::optional<RaggedPolicy>& policy,
                      const std::vector<std::string>& involved, std::string_view where) {
  GroupPlan plan;
  // The policy passed, else the one the Catalog carries, else the Reduce defaults.
  const auto resolved = resolve_policy(base, pol::Operation::Reduce, policy);
  plan.policy = resolved.policy;
  plan.policy.validate(where);
  plan.keys = keys;
  plan.rf = catalog_row_frame(base, resolved.given ? std::optional<pol::Matching>(plan.policy.alignment) : std::nullopt);
  const auto rows = static_cast<std::size_t>(plan.rf.frame.ncases());
  const auto present = [&](const std::string& key) {
    const auto& a = plan.rf.absent[key_index(base, key, where)];
    std::vector<bool> out(rows, true);
    for (std::size_t r = 0; r < a.size(); ++r) out[r] = !a[r];
    return out;
  };
  plan.domain.assign(rows, true);
  switch (plan.policy.domain) {
    case pol::Domain::Longest:
      break;
    case pol::Domain::Shortest:
      for (const auto& key : involved) {
        const auto p = present(key);
        for (std::size_t r = 0; r < rows; ++r) plan.domain[r] = plan.domain[r] && p[r];
      }
      break;
    case pol::Domain::Exact:
      for (const auto& key : involved) {
        const auto p = present(key);
        PLUSS_CHECK(std::find(p.begin(), p.end(), false) == p.end(),
                    std::string(where) + ": key '" + key + "' lacks rows the others have (domain Exact)");
      }
      break;
    case pol::Domain::Anchor:
      plan.domain = present(*plan.policy.anchor_stream);
      break;
  }
  plan.groupable = plan.domain;
  for (const auto& key : keys) {
    const auto p = present(key);
    for (std::size_t r = 0; r < rows; ++r) plan.groupable[r] = plan.groupable[r] && p[r];
  }
  if (plan.policy.loss == pol::Loss::Error) {
    for (std::size_t r = 0; r < rows; ++r) {
      if (!plan.domain[r] || plan.groupable[r]) continue;
      for (const auto& key : involved)
        PLUSS_CHECK(!present(key)[r] || std::find(keys.begin(), keys.end(), key) != keys.end(),
                    std::string(where) + ": an entry of '" + key + "' is in a row without every group key (loss Error)");
    }
  }
  return plan;
}

// The groups in DataFrame's order (and, when `rows` is asked for, each row's
// group). Only the ragged path and the row-moving methods need them.
void index_groups(GroupPlan& plan, const pluss::table::DataFrame::GroupOptions& options, bool rows) {
  const auto& keys = plan.keys;
  const std::vector<std::string_view> names(keys.begin(), keys.end());
  const auto grouped = frame_rows(frame_keys(plan.rf.frame, keys), plan.groupable);
  plan.groups = frame_keys(grouped.group(options).by(names).count(), keys);
  const auto texts = group_texts(plan.groups, keys);
  for (std::size_t g = 0; g < texts.size(); ++g) plan.group_of.emplace(texts[g], static_cast<std::int64_t>(g));
  if (!rows) return;
  // Each row's group: DataFrame's yield lists the rows group by group, and a
  // count per group says where each group's rows end.
  const auto n = static_cast<std::int64_t>(plan.groupable.size());
  std::vector<std::int64_t> ids;
  for (std::int64_t r = 0; r < n; ++r)
    if (plan.groupable[static_cast<std::size_t>(r)]) ids.push_back(r);
  static const std::string kRow = "\x1f" "row";
  auto with_rows = grouped;
  with_rows = with_rows.assign(kRow, pluss::table::Shelf(pluss::make_series(ids)));
  const auto by_group = with_rows.group(options).by(names);
  const auto order = by_group.yield().features(kRow).as_series().items<std::int64_t>();
  const auto sizes = by_group.count({kRow}).features(kRow + "_count").as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>();
  plan.row_group.assign(static_cast<std::size_t>(n), -1);
  std::size_t at = 0;
  for (std::size_t g = 0; g < sizes.size(); ++g)
    for (std::int64_t i = 0; i < sizes[g]; ++i) plan.row_group[static_cast<std::size_t>(order[at++])] = static_cast<std::int64_t>(g);
}

// True when DataFrame on the row frame gives the answer: every involved key
// has every domain row, the domain is every row, and no policy changes how
// DataFrame reduces.
bool plain_grouping(const Catalog& base, const GroupPlan& plan, const std::vector<std::string>& involved) {
  if (std::find(plan.domain.begin(), plan.domain.end(), false) != plan.domain.end()) return false;
  if (plan.policy.nulls != pol::Nulls::Skip || plan.policy.min_support != 1) return false;
  for (const auto& key : involved) {
    const auto& a = plan.rf.absent[key_index(base, key, "Catalog::group")];
    if (std::find(a.begin(), a.end(), true) != a.end()) return false;
  }
  return true;
}

// The column of `key` for the rows of a value reduction, with its absent
// entries handled by the policy; `rows` receives which rows take part.
pluss::table::Shelf value_column(const Catalog& base, const GroupPlan& plan, const std::string& key,
                                 std::vector<bool>& rows, std::string_view where) {
  const auto& a = plan.rf.absent[key_index(base, key, where)];
  auto column = plan.rf.frame.features(key);
  const auto n = rows.size();
  const auto absent_at = [&](std::size_t r) { return !a.empty() && a[r]; };
  switch (plan.policy.absent) {
    case pol::Absent::Skip:
      for (std::size_t r = 0; r < n; ++r) rows[r] = rows[r] && !absent_at(r);
      break;
    case pol::Absent::Null:
      break;
    case pol::Absent::Error:
      for (std::size_t r = 0; r < n; ++r)
        PLUSS_CHECK(!(rows[r] && absent_at(r)), std::string(where) + ": key '" + key + "' has an absent entry in a group (absent Error)");
      break;
    case pol::Absent::Fill:
    case pol::Absent::ForwardFill:
    case pol::Absent::BackwardFill:
    case pol::Absent::Interpolate: {
      // Pad the absent entries (shared helper); a position with nothing to
      // follow stays out of its group's rows.
      std::vector<bool> where_absent(n);
      for (std::size_t r = 0; r < n; ++r) where_absent[r] = absent_at(r);
      const auto mode = plan.policy.absent == pol::Absent::Fill          ? PadMode::Value
                        : plan.policy.absent == pol::Absent::ForwardFill ? PadMode::Forward
                        : plan.policy.absent == pol::Absent::BackwardFill ? PadMode::Backward
                                                                          : PadMode::Interpolate;
      const auto plain = pluss::table::detail::clear_labels(column);
      const auto axis = pluss::table::detail::clear_labels(plan.rf.frame.labels().values());
      if (std::find(where_absent.begin(), where_absent.end(), true) == where_absent.end()) break;  // nothing to pad
      const pluss::mic::FillValue* value =
          mode == PadMode::Value ? &fill_for(plan.policy.fills, plan.policy.fill, key, plain.kind(), where) : nullptr;
      column = fill_absent(plain, where_absent, mode, value, &axis, key, where);
      if (mode != PadMode::Value) {
        const auto valid = column.notnull().as_series().items<bool>();
        for (std::size_t r = 0; r < n; ++r)
          if (where_absent[r] && !valid[r]) rows[r] = false;
      }
      break;
    }
  }
  return pluss::table::detail::clear_labels(column);
}

// One reduction of a value key (or a plain row count) per group.
struct GroupedValues {
  std::string name;
  pluss::table::Shelf values;        // one per entry of `groups`
  std::vector<std::int64_t> groups;  // the group position of each value, ascending
};

// The reductions of several specs whose rows are the same, by one DataFrame
// grouping (keys whose entries cover the same rows share it).
std::vector<GroupedValues> reduce_batch(const GroupPlan& plan, const std::vector<GroupSpec>& batch,
                                        const std::vector<bool>& rows,
                                        const std::unordered_map<std::string, pluss::table::Shelf>& values,
                                        const pluss::table::DataFrame::GroupOptions& options) {
  static const std::string kSize = "\x1f" "size";
  const bool counted = plan.policy.nulls == pol::Nulls::Propagate || plan.policy.min_support > 1;
  std::vector<std::pair<std::string, pluss::table::Shelf>> columns;
  for (const auto& key : plan.keys) columns.emplace_back(key, pluss::table::detail::clear_labels(plan.rf.frame.features(key)));
  std::vector<GroupSpec> specs = batch;
  std::unordered_set<std::string> added;
  for (const auto& spec : batch) {
    if (spec.feature.empty() || !added.insert(spec.feature).second) continue;
    columns.emplace_back(spec.feature, values.at(spec.feature));
    if (counted) specs.push_back({"\x1f" "support:" + spec.feature, spec.feature, pluss::table::GroupOp::Count});
  }
  if (counted) {
    columns.emplace_back(kSize, pluss::table::Shelf(pluss::make_series(std::vector<double>(rows.size(), 1.0))));
    specs.push_back({kSize, kSize, pluss::table::GroupOp::Count});
  }
  const auto sub = frame_rows(pluss::table::DataFrame(std::move(columns)), rows);
  const auto result = sub.group(options).by(std::vector<std::string_view>(plan.keys.begin(), plan.keys.end()))
                          .agg(pluss::msharp::RangeView::Of<GroupSpec>(specs));
  // The result's groups, in the plan's group order.
  const auto texts = group_texts(result, plan.keys);
  std::vector<std::pair<std::int64_t, std::int64_t>> order;  // group, result row
  for (std::size_t i = 0; i < texts.size(); ++i) {
    const auto it = plan.group_of.find(texts[i]);
    if (it != plan.group_of.end()) order.emplace_back(it->second, static_cast<std::int64_t>(i));
  }
  std::sort(order.begin(), order.end());
  std::vector<std::int64_t> take, groups;
  for (const auto& [g, i] : order) {
    groups.push_back(g);
    take.push_back(i);
  }
  const auto as_doubles = [&](const std::string& name) {
    return result.features(name).take(take).as_series().to(pluss::codem::ScalarType::Float64).items<double>();
  };
  const auto size = counted ? as_doubles(kSize) : std::vector<double>{};
  std::vector<GroupedValues> out;
  const auto names = result.features();
  for (std::size_t s = 0; s < batch.size(); ++s) {
    GroupedValues v;
    v.name = names[plan.keys.size() + s];
    v.groups = groups;
    v.values = pluss::table::detail::clear_labels(result.features(v.name)).take(take);
    if (counted && !batch[s].feature.empty()) {
      const auto support = as_doubles("\x1f" "support:" + batch[s].feature);
      std::vector<bool> valid = v.values.notnull().as_series().items<bool>();
      for (std::size_t i = 0; i < valid.size(); ++i) {
        if (plan.policy.nulls == pol::Nulls::Propagate && support[i] < size[i]) valid[i] = false;
        if (support[i] < static_cast<double>(plan.policy.min_support)) valid[i] = false;
      }
      v.values = pluss::table::detail::with_mask(v.values, pluss::make_series(valid));
    }
    out.push_back(std::move(v));
  }
  return out;
}

// Every spec reduced over its own rows; specs whose rows coincide share one
// grouping. The results keep the order of the specs.
std::vector<GroupedValues> reduce_specs(const Catalog& base, const GroupPlan& plan, pluss::msharp::RangeView::Of<GroupSpec> specs,
                                        const pluss::table::DataFrame::GroupOptions& options, std::string_view where) {
  std::unordered_map<std::string, pluss::table::Shelf> values;
  std::unordered_map<std::string, std::vector<bool>> rows_of;
  for (const auto& spec : specs) {
    if (spec.feature.empty() || values.contains(spec.feature)) continue;
    std::vector<bool> rows = plan.groupable;
    values.emplace(spec.feature, value_column(base, plan, spec.feature, rows, where));
    rows_of.emplace(spec.feature, std::move(rows));
  }
  std::vector<std::vector<bool>> row_sets;
  std::vector<std::vector<std::size_t>> members;
  std::vector<std::size_t> spec_index;
  for (const auto& spec : specs) {
    const auto& rows = spec.feature.empty() ? plan.groupable : rows_of.at(spec.feature);
    const auto it = std::find(row_sets.begin(), row_sets.end(), rows);
    if (it == row_sets.end()) {
      row_sets.push_back(rows);
      members.emplace_back();
    }
    members[static_cast<std::size_t>(std::find(row_sets.begin(), row_sets.end(), rows) - row_sets.begin())].push_back(spec_index.size());
    spec_index.push_back(spec_index.size());
  }
  std::vector<GroupSpec> all(specs.begin(), specs.end());
  std::vector<GroupedValues> out(all.size());
  for (std::size_t b = 0; b < row_sets.size(); ++b) {
    std::vector<GroupSpec> batch;
    for (const auto s : members[b]) batch.push_back(all[s]);
    auto reduced = reduce_batch(plan, batch, row_sets[b], values, options);
    for (std::size_t k = 0; k < members[b].size(); ++k) out[members[b][k]] = std::move(reduced[k]);
  }
  return out;
}

// The group keys and every reduction as one Catalog. When every reduction
// covers every group the result is rectangular (no labels, as DataFrame's);
// otherwise each key is labelled by group position (Preserve) or padded with
// nulls to every group (Pad).
Catalog grouped_catalog(const GroupPlan& plan, const std::vector<GroupedValues>& reductions) {
  const auto ngroups = plan.groups.ncases();
  const bool complete = std::all_of(reductions.begin(), reductions.end(),
                                    [&](const GroupedValues& v) { return static_cast<std::int64_t>(v.groups.size()) == ngroups; });
  std::vector<std::int64_t> positions(static_cast<std::size_t>(ngroups));
  std::iota(positions.begin(), positions.end(), std::int64_t{0});
  const auto labels = pluss::table::Shelf(pluss::make_series(positions));
  const bool pad = plan.policy.materialize == pol::Materialize::Pad;
  std::vector<std::pair<std::string, Stream>> keyed;
  for (const auto& key : plan.keys) {
    auto stream = Stream::from_shelf(pluss::table::detail::clear_labels(plan.groups.features(key)));
    keyed.emplace_back(key, complete || pad ? stream : stream.with_label(labels));
  }
  for (const auto& v : reductions) {
    PLUSS_CHECK(std::none_of(keyed.begin(), keyed.end(), [&](const auto& kv) { return kv.first == v.name; }),
                "CatalogGrouped::agg: duplicate output key '" + v.name + "'");
    if (complete) {
      keyed.emplace_back(v.name, Stream::from_shelf(v.values));
    } else if (pad) {
      std::vector<std::int64_t> at(static_cast<std::size_t>(ngroups), 0);
      std::vector<bool> valid(static_cast<std::size_t>(ngroups), false);
      const auto vvalid = v.values.notnull().as_series().items<bool>();
      for (std::size_t i = 0; i < v.groups.size(); ++i) {
        at[static_cast<std::size_t>(v.groups[i])] = static_cast<std::int64_t>(i);
        valid[static_cast<std::size_t>(v.groups[i])] = vvalid[i];
      }
      auto padded = v.values.size() == 0 ? v.values : v.values.take(at);
      keyed.emplace_back(v.name, Stream::from_shelf(pluss::table::detail::with_mask(padded, pluss::make_series(valid))));
    } else {
      keyed.emplace_back(v.name, Stream::from_shelf(v.values).with_label(labels.take(v.groups)));
    }
  }
  return Catalog(std::move(keyed));
}

Catalog plain_frame_catalog(const pluss::table::DataFrame& frame) {
  KindelizePolicy policy;
  policy.attach_labels = false;
  return frame.kindelize(policy);
}

std::vector<std::string> spec_keys(const std::vector<std::string>& keys, pluss::msharp::RangeView::Of<GroupSpec> specs) {
  std::vector<std::string> involved = keys;
  for (const auto& spec : specs)
    if (!spec.feature.empty()) involved.push_back(spec.feature);
  return involved;
}

} // namespace

CatalogGroupBuilder Catalog::group() const { return CatalogGroupBuilder(*this); }

CatalogGroupBuilder Catalog::group(const pluss::table::DataFrame::GroupOptions& options) const {
  return CatalogGroupBuilder(*this, options);
}

CatalogGroupBuilder Catalog::group(const pluss::table::DataFrame::GroupOptions& options, const RaggedPolicy& policy) const {
  return CatalogGroupBuilder(*this, options, policy);
}

CatalogGroupBuilder::CatalogGroupBuilder(Catalog base, pluss::table::DataFrame::GroupOptions options,
                                         std::optional<RaggedPolicy> policy)
    : base_(std::move(base)), options_(options), policy_(std::move(policy)) {}

CatalogGrouped CatalogGroupBuilder::by(std::string_view key) const {
  return by(pluss::msharp::RangeView::Of<std::string_view>({key}));
}

CatalogGrouped CatalogGroupBuilder::by(std::initializer_list<std::string_view> keys) const {
  return by(pluss::msharp::RangeView::Of<std::string_view>(keys));
}

CatalogGrouped CatalogGroupBuilder::by(pluss::msharp::RangeView::Of<std::string_view> keys) const {
  PLUSS_CHECK(base_.defined(), "Catalog::group: undefined handle");
  std::vector<std::string> names;
  for (const auto key : keys) {
    PLUSS_CHECK(!key.empty(), "Catalog::group().by: key cannot be empty");
    PLUSS_CHECK(base_.contains(key), "Catalog::group().by: unknown key '" + std::string(key) + "'", key, base_.keys());
    names.emplace_back(key);
  }
  PLUSS_CHECK(!names.empty(), "Catalog::group().by: at least one key is required");
  return CatalogGrouped(base_, std::move(names), options_, policy_);
}

CatalogGrouped::CatalogGrouped(Catalog base, std::vector<std::string> keys, pluss::table::DataFrame::GroupOptions options,
                               std::optional<RaggedPolicy> policy)
    : base_(std::move(base)), keys_(std::move(keys)), options_(options), policy_(std::move(policy)) {}

Catalog CatalogGrouped::agg(pluss::msharp::RangeView::Of<GroupSpec> specs) const {
  PLUSS_CHECK(specs.size() != 0, "CatalogGrouped::agg: at least one GroupSpec is required");
  const auto involved = spec_keys(keys_, specs);
  auto plan = plan_groups(base_, keys_, options_, policy_, involved, "CatalogGrouped::agg");
  if (plain_grouping(base_, plan, involved)) {
    const auto frame = plan.rf.frame.features(std::vector<std::string_view>(involved.begin(), involved.end()));
    return carry_policy(plain_frame_catalog(frame.group(options_).by(std::vector<std::string_view>(keys_.begin(), keys_.end())).agg(specs)), base_);
  }
  index_groups(plan, options_, false);
  return carry_policy(grouped_catalog(plan, reduce_specs(base_, plan, specs, options_, "CatalogGrouped::agg")), base_);
}

Catalog CatalogGrouped::agg(std::initializer_list<GroupSpec> specs) const {
  return agg(pluss::msharp::RangeView::Of<GroupSpec>(specs));
}

// One value per entry: each value key's entries get their group's result.
// Entries outside every group (or left out by the policy) are absent.
Catalog CatalogGrouped::transform(pluss::msharp::RangeView::Of<GroupSpec> specs) const {
  PLUSS_CHECK(specs.size() != 0, "CatalogGrouped::transform: at least one GroupSpec is required");
  const auto involved = spec_keys(keys_, specs);
  auto plan = plan_groups(base_, keys_, options_, policy_, involved, "CatalogGrouped::transform");
  if (plain_grouping(base_, plan, involved)) {
    const auto frame = plan.rf.frame.features(std::vector<std::string_view>(involved.begin(), involved.end()));
    const auto out = frame.group(options_).by(std::vector<std::string_view>(keys_.begin(), keys_.end())).transform(specs);
    return plan.rf.labelled ? out.kindelize() : plain_frame_catalog(out);
  }
  index_groups(plan, options_, true);
  const auto labels = pluss::table::detail::clear_labels(plan.rf.frame.labels().values());
  std::vector<std::pair<std::string, Stream>> keyed;
  const auto all = reduce_specs(base_, plan, specs, options_, "CatalogGrouped::transform");
  std::size_t next = 0;
  for (const auto& spec : specs) {
    const auto& reduced = all[next++];
    std::vector<bool> rows = plan.groupable;
    if (!spec.feature.empty()) (void)value_column(base_, plan, spec.feature, rows, "CatalogGrouped::transform");
    std::unordered_map<std::int64_t, std::int64_t> at;
    for (std::size_t i = 0; i < reduced.groups.size(); ++i) at.emplace(reduced.groups[i], static_cast<std::int64_t>(i));
    std::vector<std::int64_t> take, entries;
    for (std::size_t r = 0; r < rows.size(); ++r) {
      if (!rows[r] || plan.row_group[r] < 0) continue;
      const auto it = at.find(plan.row_group[r]);
      if (it == at.end()) continue;
      take.push_back(it->second);
      entries.push_back(static_cast<std::int64_t>(r));
    }
    keyed.emplace_back(reduced.name, Stream::from_shelf(reduced.values.take(take)).with_label(labels.take(entries)));
  }
  return carry_policy(Catalog(std::move(keyed)), base_);
}

Catalog CatalogGrouped::transform(std::initializer_list<GroupSpec> specs) const {
  return transform(pluss::msharp::RangeView::Of<GroupSpec>(specs));
}

Catalog CatalogGrouped::filter(const Stream& keep) const {
  return filter(keep.to_shelf().as_series());
}

// Keeps the rows of the groups `keep` marks (one flag per group, in group
// order); each key keeps its own entries in them.
Catalog CatalogGrouped::filter(const pluss::Series& keep) const {
  auto plan = plan_groups(base_, keys_, options_, policy_, keys_, "CatalogGrouped::filter");
  index_groups(plan, options_, true);
  const auto flags = keep.to(pluss::codem::ScalarType::Bool).items<bool>();
  PLUSS_CHECK(static_cast<std::int64_t>(flags.size()) == plan.groups.ncases(),
              "CatalogGrouped::filter: keep needs one flag per group");
  std::vector<std::int64_t> rows;
  for (std::size_t r = 0; r < plan.row_group.size(); ++r)
    if (plan.row_group[r] >= 0 && flags[static_cast<std::size_t>(plan.row_group[r])]) rows.push_back(static_cast<std::int64_t>(r));
  const auto out = plan.rf.frame.take(rows);
  if (plan.rf.rectangular) return catalog_from_rows(base_, plan.rf, out);
  return catalog_from_rows_at(base_, plan.rf, out, rows, false, true);
}

Catalog CatalogGrouped::yield() const {
  auto plan = plan_groups(base_, keys_, options_, policy_, keys_, "CatalogGrouped::yield");
  index_groups(plan, options_, true);
  std::vector<std::int64_t> rows;
  for (std::int64_t g = 0; g < plan.groups.ncases(); ++g)
    for (std::size_t r = 0; r < plan.row_group.size(); ++r)
      if (plan.row_group[r] == g) rows.push_back(static_cast<std::int64_t>(r));
  const auto out = plan.rf.frame.take(rows);
  if (plan.rf.rectangular) return catalog_from_rows(base_, plan.rf, out);
  return catalog_from_rows_at(base_, plan.rf, out, rows, false, true);
}

Catalog CatalogGrouped::mode_ties(std::string_view key, std::string_view output) const {
  const std::string feature(key);
  const std::vector<std::string> involved = [&] {
    auto v = keys_;
    v.push_back(feature);
    return v;
  }();
  const auto plan = plan_groups(base_, keys_, options_, policy_, involved, "CatalogGrouped::mode_ties");
  std::vector<bool> rows = plan.groupable;
  std::vector<std::pair<std::string, pluss::table::Shelf>> columns;
  for (const auto& k : keys_) columns.emplace_back(k, pluss::table::detail::clear_labels(plan.rf.frame.features(k)));
  columns.emplace_back(feature, value_column(base_, plan, feature, rows, "CatalogGrouped::mode_ties"));
  const auto sub = frame_rows(pluss::table::DataFrame(std::move(columns)), rows);
  return plain_frame_catalog(
      sub.group(options_).by(std::vector<std::string_view>(keys_.begin(), keys_.end())).mode_ties(feature, output));
}

std::unordered_map<std::string, Catalog> CatalogGrouped::split() const {
  auto plan = plan_groups(base_, keys_, options_, policy_, keys_, "CatalogGrouped::split");
  index_groups(plan, options_, true);
  std::vector<std::string> names(static_cast<std::size_t>(plan.groups.ncases()));
  for (std::size_t k = 0; k < keys_.size(); ++k) {
    const auto text = plan.groups.features(keys_[k]).cast().note().as_note();
    for (std::size_t g = 0; g < names.size(); ++g) {
      if (k > 0) names[g] += "|";
      names[g] += std::string(text.at(static_cast<std::int64_t>(g)));
    }
  }
  std::vector<std::vector<std::int64_t>> rows(names.size());
  for (std::size_t r = 0; r < plan.row_group.size(); ++r)
    if (plan.row_group[r] >= 0) rows[static_cast<std::size_t>(plan.row_group[r])].push_back(static_cast<std::int64_t>(r));
  std::unordered_map<std::string, Catalog> out;
  for (std::size_t g = 0; g < names.size(); ++g) {
    const auto frame = plan.rf.frame.take(rows[g]);
    out.emplace(names[g], plan.rf.rectangular ? catalog_from_rows(base_, plan.rf, frame)
                                              : catalog_from_rows_at(base_, plan.rf, frame, rows[g], false, true));
  }
  return out;
}

Catalog CatalogGrouped::terminal_(pluss::table::GroupOp op,
                                  std::optional<pluss::msharp::RangeView::Of<std::string_view>> keys) const {
  std::vector<GroupSpec> specs;
  if (keys) {
    for (const auto key : *keys) {
      PLUSS_CHECK(base_.contains(key), "CatalogGrouped: unknown key '" + std::string(key) + "'", key, base_.keys());
      PLUSS_CHECK(std::find(keys_.begin(), keys_.end(), std::string(key)) == keys_.end(),
                  "CatalogGrouped: key '" + std::string(key) + "' is a grouping key");
      if (std::none_of(specs.begin(), specs.end(), [&](const GroupSpec& s) { return s.feature == key; }))
        specs.push_back({{}, std::string(key), op});
    }
  } else {
    for (const auto& key : base_.keys())
      if (std::find(keys_.begin(), keys_.end(), key) == keys_.end()) specs.push_back({{}, key, op});
    if (op == pluss::table::GroupOp::Count && specs.empty()) specs.push_back({"count", {}, op});
  }
  return agg(pluss::msharp::RangeView::Of<GroupSpec>(specs));
}

#define PLUSS_CATALOG_GROUPED_TERMINAL_DEF(name, op)                                                       \
  Catalog CatalogGrouped::name() const { return terminal_(pluss::table::GroupOp::op, std::nullopt); }     \
  Catalog CatalogGrouped::name(std::string_view key) const {                                             \
    return name(pluss::msharp::RangeView::Of<std::string_view>({key}));                                  \
  }                                                                                                      \
  Catalog CatalogGrouped::name(std::initializer_list<std::string_view> keys) const {                     \
    return name(pluss::msharp::RangeView::Of<std::string_view>(keys));                                   \
  }                                                                                                      \
  Catalog CatalogGrouped::name(pluss::msharp::RangeView::Of<std::string_view> keys) const {              \
    return terminal_(pluss::table::GroupOp::op, keys);                                                   \
  }
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(count, Count)
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(ndistinct, Ndistinct)
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(sum, Sum)
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(mean, Mean)
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(median, Median)
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(min, Min)
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(max, Max)
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(std, Std)
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(var, Var)
PLUSS_CATALOG_GROUPED_TERMINAL_DEF(mode, Mode)
#undef PLUSS_CATALOG_GROUPED_TERMINAL_DEF
