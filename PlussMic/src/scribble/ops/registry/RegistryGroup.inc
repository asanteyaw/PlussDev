// Grouping on Registry (R8): DataFrame's group().by(...) and its grouped methods, on Catalog's grouping, so a ragged
// registry groups the way a Catalog does (a state without every group field belongs to no group; each value field is
// reduced over its own states; the ragged policy can change that).
//
// What a Registry adds is a group field of mixed kinds. Catalog groups on one typed key, so each cell of a mixed key is
// encoded with its kind ("Series:1", "Note:1": the number 1 and the text "1" are two groups) and the encoded key goes
// through Catalog's grouping; in the result the key comes back as the cells it was made from, kinds intact. A mixed
// value field is read under the kinds policy (passed to group, or carried with kinds(policy)); with none it is left out,
// and naming it in a reduction raises.

namespace {

using detail::RegistryAccess;
using detail::RegistryField;

struct GroupView {
  pluss::kindle::Catalog catalog;
  // For each mixed group field: the encoded text of a cell, and the cell it stands for.
  std::unordered_map<std::string, std::unordered_map<std::string, detail::SlotCell>> decode;
};

GroupView group_view(const Registry& base, const std::vector<std::string>& keys,
                     const std::vector<std::string>& named, const std::optional<Policy::Kinds>& passed,
                     std::string_view where) {
  PLUSS_CHECK(base.defined(), std::string(where) + ": undefined handle");
  for (const auto& key : keys)
    PLUSS_CHECK(base.contains(key), std::string(where) + ": unknown group field '" + key + "'", key, base.fields());
  const auto kinds = passed ? passed : base.kinds();
  GroupView view;
  std::vector<std::pair<std::string, pluss::kindle::Stream>> streams;
  for (const auto& f : RegistryAccess::fields(base)) {
    const bool is_key = std::find(keys.begin(), keys.end(), f.name) != keys.end();
    if (RegistryAccess::typed(f.slot)) {
      streams.emplace_back(f.name, pluss::kindle::Stream::from_shelf(f.slot.tabelize(), f.label));
    } else if (is_key) {
      const auto n = static_cast<std::size_t>(f.slot.size());
      std::vector<std::string> texts(n);
      std::vector<bool> valid(n, false);
      auto& dictionary = view.decode[f.name];
      for (std::size_t i = 0; i < n; ++i) {
        const auto& cell = detail::slot_at(f.slot, static_cast<std::int64_t>(i));
        const SlotValue value(cell);
        if (value.is_null()) continue;
        texts[i] = detail::payload_name(value.kind()) + ":" + value.to_str();
        valid[i] = true;
        dictionary.emplace(texts[i], cell);
      }
      auto key_stream = pluss::kindle::Stream::from_shelf(
          pluss::table::Shelf(pluss::make_note(texts), pluss::make_series(std::vector<bool>(valid))));
      if (f.label) key_stream = key_stream.with_label(*f.label);
      streams.emplace_back(f.name, std::move(key_stream));
    } else if (kinds) {
      auto read = RegistryAccess::stream(f.slot, *kinds, std::string(where) + ": field '" + f.name + "'");
      if (f.label) read = read.with_label(*f.label);
      streams.emplace_back(f.name, std::move(read));
    } else if (std::find(named.begin(), named.end(), f.name) != named.end()) {
      PLUSS_FAIL(std::string(where) + ": field '" + f.name +
                 "' has cells of mixed kinds; pass or carry a kinds policy to read it");
    }
  }
  view.catalog = pluss::kindle::Catalog(std::move(streams));
  if (const auto carried = base.ragged()) view.catalog = view.catalog.ragged(*carried);
  return view;
}

// A Catalog result as a Registry; the encoded group fields become the cells they stand for.
Registry group_result(const Registry& base, const GroupView& view, const pluss::kindle::Catalog& result) {
  auto fields = RegistryAccess::fields(RegistryAccess::registry(result, base));
  for (auto& f : fields) {
    const auto it = view.decode.find(f.name);
    if (it == view.decode.end()) continue;
    std::vector<detail::SlotCell> cells;
    cells.reserve(static_cast<std::size_t>(f.slot.size()));
    for (std::int64_t i = 0; i < f.slot.size(); ++i) {
      const SlotValue encoded(detail::slot_at(f.slot, i));
      cells.push_back(encoded.is_null() ? detail::SlotCell{std::monostate{}} : it->second.at(encoded.to_str()));
    }
    f.slot = detail::make_slot(std::move(cells));
  }
  return RegistryAccess::make(std::move(fields), base);
}

std::vector<std::string> strings_of(pluss::msharp::RangeView::Of<std::string_view> names) {
  std::vector<std::string> out;
  for (const auto name : names) out.emplace_back(name);
  return out;
}

}  // namespace

RegistryGroupBuilder Registry::group() const { return RegistryGroupBuilder(*this); }

RegistryGroupBuilder Registry::group(const pluss::table::DataFrame::GroupOptions& options) const {
  return RegistryGroupBuilder(*this, options);
}

RegistryGroupBuilder Registry::group(const pluss::table::DataFrame::GroupOptions& options,
                                     const pluss::mic::Policy::Ragged& policy) const {
  return RegistryGroupBuilder(*this, options, policy);
}

RegistryGroupBuilder Registry::group(const pluss::table::DataFrame::GroupOptions& options,
                                     const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const {
  return RegistryGroupBuilder(*this, options, policy, kinds);
}

RegistryGroupBuilder::RegistryGroupBuilder(Registry base, pluss::table::DataFrame::GroupOptions options,
                                           std::optional<pluss::mic::Policy::Ragged> policy,
                                           std::optional<Policy::Kinds> kinds)
    : base_(std::move(base)), options_(options), policy_(std::move(policy)), kinds_(std::move(kinds)) {}

RegistryGrouped RegistryGroupBuilder::by(std::string_view field) const {
  return RegistryGrouped(base_, {std::string(field)}, options_, policy_, kinds_);
}

RegistryGrouped RegistryGroupBuilder::by(std::initializer_list<std::string_view> fields) const {
  return RegistryGrouped(base_, std::vector<std::string>(fields.begin(), fields.end()), options_, policy_, kinds_);
}

RegistryGrouped RegistryGroupBuilder::by(pluss::msharp::RangeView::Of<std::string_view> fields) const {
  return RegistryGrouped(base_, strings_of(fields), options_, policy_, kinds_);
}

RegistryGrouped::RegistryGrouped(Registry base, std::vector<std::string> fields,
                                 pluss::table::DataFrame::GroupOptions options,
                                 std::optional<pluss::mic::Policy::Ragged> policy, std::optional<Policy::Kinds> kinds)
    : base_(std::move(base)),
      fields_(std::move(fields)),
      options_(options),
      policy_(std::move(policy)),
      kinds_(std::move(kinds)) {}

Registry RegistryGrouped::run_(const std::vector<std::string>& named_fields,
                               const std::function<pluss::kindle::Catalog(const pluss::kindle::CatalogGrouped&)>& fn) const {
  const auto view = group_view(base_, fields_, named_fields, kinds_, "Registry::group");
  const std::vector<std::string_view> keys(fields_.begin(), fields_.end());
  const auto builder = policy_ ? view.catalog.group(options_, *policy_) : view.catalog.group(options_);
  const auto grouped = builder.by(pluss::msharp::RangeView::Of<std::string_view>(keys));
  return group_result(base_, view, fn(grouped));
}

namespace {
std::vector<std::string> features_of(pluss::msharp::RangeView::Of<pluss::table::DataFrame::GroupSpec> specs) {
  std::vector<std::string> out;
  for (const auto& spec : specs) out.push_back(spec.feature);
  return out;
}
}  // namespace

Registry RegistryGrouped::agg(pluss::msharp::RangeView::Of<pluss::table::DataFrame::GroupSpec> specs) const {
  return run_(features_of(specs), [&](const auto& g) { return g.agg(specs); });
}

Registry RegistryGrouped::agg(std::initializer_list<pluss::table::DataFrame::GroupSpec> specs) const {
  return agg(pluss::msharp::RangeView::Of<pluss::table::DataFrame::GroupSpec>(specs));
}

Registry RegistryGrouped::transform(pluss::msharp::RangeView::Of<pluss::table::DataFrame::GroupSpec> specs) const {
  return run_(features_of(specs), [&](const auto& g) { return g.transform(specs); });
}

Registry RegistryGrouped::transform(std::initializer_list<pluss::table::DataFrame::GroupSpec> specs) const {
  return transform(pluss::msharp::RangeView::Of<pluss::table::DataFrame::GroupSpec>(specs));
}

Registry RegistryGrouped::filter(const pluss::Series& keep) const {
  return run_({}, [&](const auto& g) { return g.filter(keep); });
}

Registry RegistryGrouped::filter(const Slot& keep) const {
  PLUSS_CHECK(keep.defined(), "Registry::group().filter: the flags are undefined");
  return filter(RegistryAccess::stream(keep, Policy::Kinds{}, "Registry::group().filter").to_shelf().as_series());
}

#define PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(name)                                                                  \
  Registry RegistryGrouped::name() const {                                                                          \
    return run_({}, [](const auto& g) { return g.name(); });                                                        \
  }                                                                                                                 \
  Registry RegistryGrouped::name(std::string_view field) const {                                                    \
    return run_({std::string(field)}, [&](const auto& g) { return g.name(field); });                                \
  }                                                                                                                 \
  Registry RegistryGrouped::name(std::initializer_list<std::string_view> fields) const {                            \
    return run_(std::vector<std::string>(fields.begin(), fields.end()), [&](const auto& g) { return g.name(fields); }); \
  }                                                                                                                 \
  Registry RegistryGrouped::name(pluss::msharp::RangeView::Of<std::string_view> fields) const {                     \
    return run_(strings_of(fields), [&](const auto& g) { return g.name(fields); });                                 \
  }
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(count)
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(ndistinct)
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(sum)
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(mean)
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(median)
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(min)
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(max)
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(std)
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(var)
PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL(mode)
#undef PLUSS_REGISTRY_GROUPED_TERMINAL_IMPL

Registry RegistryGrouped::yield() const {
  return run_({}, [](const auto& g) { return g.yield(); });
}

Registry RegistryGrouped::mode_ties(std::string_view field, std::string_view output) const {
  return run_({std::string(field)}, [&](const auto& g) { return g.mode_ties(field, output); });
}

std::unordered_map<std::string, Registry> RegistryGrouped::split() const {
  const auto view = group_view(base_, fields_, {}, kinds_, "Registry::group");
  const std::vector<std::string_view> keys(fields_.begin(), fields_.end());
  const auto builder = policy_ ? view.catalog.group(options_, *policy_) : view.catalog.group(options_);
  const auto parts = builder.by(pluss::msharp::RangeView::Of<std::string_view>(keys)).split();
  std::unordered_map<std::string, Registry> out;
  out.reserve(parts.size());
  for (const auto& [name, part] : parts) out.emplace(name, group_result(base_, view, part));
  return out;
}
