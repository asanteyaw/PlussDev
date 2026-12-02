// Row-coherent selection and order on Registry (R5). Every operation runs on Catalog's row engine through
// RegistryAccess::rows: a typed registry on its Catalog view, a registry with mixed fields on each field's positions
// (plus the values of the fields the operation reads, resolved by the kinds policy). Nothing here aligns or gathers.

namespace {

using detail::RegistryAccess;
using detail::RowsOptions;
using detail::RowView;

pluss::kindle::Axis catalog_axis(Axis axis) {
  return axis == Axis::Field ? pluss::kindle::Axis::Key : pluss::kindle::Axis::Entry;
}

// A Slot of flags as the Series a Catalog row operation takes.
pluss::Series flags_of(const Slot& flags, std::string_view where) {
  PLUSS_CHECK(flags.defined(), std::string(where) + ": the flags are undefined");
  return RegistryAccess::stream(flags, Policy::Kinds{}, where).to_shelf().as_series();
}

// The row engine on the fields an operation reads, named by the keys that hold their values.
template <typename Fn>
Registry reading(const Registry& self, std::vector<std::string> fields, const std::optional<Policy::Kinds>& kinds,
                 std::string_view where, Fn&& fn) {
  RowsOptions options;
  options.reads = fields;
  options.kinds = kinds;
  return RegistryAccess::rows(
      self,
      [&](const RowView& v) {
        std::vector<std::string> keys;
        keys.reserve(fields.size());
        for (const auto& f : fields) keys.push_back(v.key(f));
        const std::vector<std::string_view> views(keys.begin(), keys.end());
        return fn(v.catalog, views);
      },
      where, options);
}

std::vector<std::string> names_of(pluss::msharp::RangeView::Of<std::string_view> fields) {
  std::vector<std::string> out;
  for (const auto f : fields) out.emplace_back(f);
  return out;
}

// A Catalog holding only the fields' values (a registry with mixed fields adds position keys beside them).
pluss::kindle::Catalog values_of(const RowView& v, const std::vector<std::string>& fields) {
  if (!v.positions) return v.catalog;
  std::vector<std::string> proxies = fields;
  return v.catalog.drop(proxies);
}

Slot flags_slot(const Registry& self, const std::optional<Policy::Kinds>& kinds, std::string_view where,
                const std::function<pluss::kindle::Stream(const pluss::kindle::Catalog&)>& fn) {
  const auto all = self.fields();
  RowsOptions options;
  options.reads = all;
  options.kinds = kinds;
  const auto v = RegistryAccess::view(self, where, options);
  std::vector<std::string> value_keys;
  for (const auto& f : all) value_keys.push_back(v.key(f));
  return RegistryAccess::slot(fn(values_of(v, all)));
}

}  // namespace

Registry Registry::filter(const pluss::Series& condition) const {
  return RegistryAccess::rows(*this, [&](const RowView& v) { return v.catalog.filter(condition); }, "Registry::filter");
}

Registry Registry::filter(const Slot& condition) const {
  return filter(flags_of(condition, "Registry::filter"));
}

Registry Registry::query(const QueryFn& fn) const {
  PLUSS_CHECK(static_cast<bool>(fn), "Registry::query: query function is empty");
  return filter(fn(*this));
}

Registry Registry::arrange(pluss::msharp::RangeView::Of<std::string_view> fields, bool ascending,
                           bool nulls_last) const {
  return reading(*this, names_of(fields), std::nullopt, "Registry::arrange",
                 [&](const auto& c, const auto& keys) { return c.arrange(keys, ascending, nulls_last); });
}

Registry Registry::arrange(pluss::msharp::RangeView::Of<std::string_view> fields, bool ascending, bool nulls_last,
                           const Policy::Kinds& kinds) const {
  return reading(*this, names_of(fields), kinds, "Registry::arrange",
                 [&](const auto& c, const auto& keys) { return c.arrange(keys, ascending, nulls_last); });
}

Registry Registry::top(std::string_view field, std::int64_t n) const {
  return reading(*this, {std::string(field)}, std::nullopt, "Registry::top",
                 [&](const auto& c, const auto& keys) { return c.top(keys[0], n); });
}

Registry Registry::top(std::string_view field, std::int64_t n, const Policy::Kinds& kinds) const {
  return reading(*this, {std::string(field)}, kinds, "Registry::top",
                 [&](const auto& c, const auto& keys) { return c.top(keys[0], n); });
}

Registry Registry::bottom(std::string_view field, std::int64_t n) const {
  return reading(*this, {std::string(field)}, std::nullopt, "Registry::bottom",
                 [&](const auto& c, const auto& keys) { return c.bottom(keys[0], n); });
}

Registry Registry::bottom(std::string_view field, std::int64_t n, const Policy::Kinds& kinds) const {
  return reading(*this, {std::string(field)}, kinds, "Registry::bottom",
                 [&](const auto& c, const auto& keys) { return c.bottom(keys[0], n); });
}

Registry Registry::drop_duplicates(pluss::msharp::RangeView::Of<std::string_view> fields, bool keep_first,
                                   bool keep_last) const {
  return reading(*this, names_of(fields), std::nullopt, "Registry::drop_duplicates",
                 [&](const auto& c, const auto& keys) {
                   return c.drop_duplicates(pluss::msharp::RangeView::Of<std::string_view>(keys), keep_first, keep_last);
                 });
}

Registry Registry::drop_duplicates(pluss::msharp::RangeView::Of<std::string_view> fields, bool keep_first,
                                   bool keep_last, const Policy::Kinds& kinds) const {
  return reading(*this, names_of(fields), kinds, "Registry::drop_duplicates",
                 [&](const auto& c, const auto& keys) {
                   return c.drop_duplicates(pluss::msharp::RangeView::Of<std::string_view>(keys), keep_first, keep_last);
                 });
}

Registry Registry::drop_duplicates(bool keep_first, bool keep_last) const {
  return reading(*this, fields(), std::nullopt, "Registry::drop_duplicates",
                 [&](const auto& c, const auto& keys) {
                   return c.drop_duplicates(pluss::msharp::RangeView::Of<std::string_view>(keys), keep_first, keep_last);
                 });
}

Registry Registry::drop_duplicates(bool keep_first, bool keep_last, const Policy::Kinds& kinds) const {
  return reading(*this, fields(), kinds, "Registry::drop_duplicates",
                 [&](const auto& c, const auto& keys) {
                   return c.drop_duplicates(pluss::msharp::RangeView::Of<std::string_view>(keys), keep_first, keep_last);
                 });
}

Slot Registry::duplicated(bool keep_first, bool keep_last) const {
  return flags_slot(*this, std::nullopt, "Registry::duplicated",
                    [&](const auto& c) { return c.duplicated(keep_first, keep_last); });
}

Slot Registry::duplicated(bool keep_first, bool keep_last, const Policy::Kinds& kinds) const {
  return flags_slot(*this, kinds, "Registry::duplicated",
                    [&](const auto& c) { return c.duplicated(keep_first, keep_last); });
}

Slot Registry::repeated() const {
  return flags_slot(*this, std::nullopt, "Registry::repeated", [&](const auto& c) { return c.repeated(); });
}

Slot Registry::repeated(const Policy::Kinds& kinds) const {
  return flags_slot(*this, kinds, "Registry::repeated", [&](const auto& c) { return c.repeated(); });
}

Registry Registry::mask(const Slot& flags, pluss::msharp::RangeView::Of<std::string_view> fields) const {
  const auto stream = RegistryAccess::stream(flags, Policy::Kinds{}, "Registry::mask");
  RowsOptions options;
  options.keep_nulls = true;  // a masked state is a null, never a fill
  return RegistryAccess::rows(
      *this, [&](const RowView& v) { return v.catalog.mask(stream, fields); }, "Registry::mask", options);
}

Registry Registry::put(const Slot& flags, const Slot& value) const {
  PLUSS_CHECK(RegistryAccess::typed(*this),
              "Registry::put writes values into fields of one kind each; this registry has a field of mixed kinds "
              "(put into the other fields by selecting them first)");
  const auto mask_stream = RegistryAccess::stream(flags, Policy::Kinds{}, "Registry::put");
  const auto value_stream = RegistryAccess::stream(value, Policy::Kinds{}, "Registry::put");
  return RegistryAccess::rows(*this, [&](const RowView& v) { return v.catalog.put(mask_stream, value_stream); },
                              "Registry::put");
}

Registry Registry::put(const Slot& flags, double value) const {
  PLUSS_CHECK(RegistryAccess::typed(*this),
              "Registry::put writes values into fields of one kind each; this registry has a field of mixed kinds "
              "(put into the other fields by selecting them first)");
  const auto mask_stream = RegistryAccess::stream(flags, Policy::Kinds{}, "Registry::put");
  return RegistryAccess::rows(*this, [&](const RowView& v) { return v.catalog.put(mask_stream, value); },
                              "Registry::put");
}

Registry& Registry::put_(std::string_view field, const Slot& flags, const Slot& value) {
  PLUSS_CHECK(contains(field), "Registry::put_: unknown field '" + std::string(field) + "'", field, fields());
  const auto only = fields({std::string(field)});
  const auto mask_stream = RegistryAccess::stream(flags, Policy::Kinds{}, "Registry::put_");
  const auto value_stream = RegistryAccess::stream(value, Policy::Kinds{}, "Registry::put_");
  const auto written = RegistryAccess::rows(
      only, [&](const RowView& v) { return v.catalog.put(mask_stream, value_stream); }, "Registry::put_");
  return *this = set_slot(field, written.fields(field));
}

Registry& Registry::put_(std::string_view field, const Slot& flags, double value) {
  PLUSS_CHECK(contains(field), "Registry::put_: unknown field '" + std::string(field) + "'", field, fields());
  const auto only = fields({std::string(field)});
  const auto mask_stream = RegistryAccess::stream(flags, Policy::Kinds{}, "Registry::put_");
  const auto written = RegistryAccess::rows(
      only, [&](const RowView& v) { return v.catalog.put(mask_stream, value); }, "Registry::put_");
  return *this = set_slot(field, written.fields(field));
}

Registry Registry::shuffle(std::optional<std::uint64_t> random_state) const {
  return RegistryAccess::rows(*this, [&](const RowView& v) { return v.catalog.shuffle(random_state); },
                              "Registry::shuffle");
}

Registry Registry::reshuffle(Axis axis, std::optional<std::uint64_t> random_state) const {
  return RegistryAccess::rows(
      *this, [&](const RowView& v) { return v.catalog.reshuffle(catalog_axis(axis), random_state); },
      "Registry::reshuffle");
}

Registry Registry::view(std::int64_t start, std::int64_t stop) const {
  return RegistryAccess::rows(*this, [&](const RowView& v) { return v.catalog.view(start, stop); }, "Registry::view");
}

Registry Registry::zoom(std::int64_t state_start, std::int64_t state_stop, std::int64_t field_start,
                        std::int64_t field_stop) const {
  return RegistryAccess::rows(
      *this, [&](const RowView& v) { return v.catalog.zoom(state_start, state_stop, field_start, field_stop); },
      "Registry::zoom");
}

// One state seen as text: a "dtype" and a "value" per field, the fields as the states (a description of the state,
// not a selection of it); a field that has no such state shows "<absent>".
Registry Registry::observe(std::int64_t row) const {
  PLUSS_CHECK(RegistryAccess::typed(*this),
              "Registry::observe describes a state across fields of one kind each; this registry has a field of "
              "mixed kinds (select the other fields)");
  return RegistryAccess::registry(RegistryAccess::catalog(*this, "Registry::observe").observe(row), *this);
}

namespace {
// One run of Catalog's split, each half brought back as a Registry.
std::pair<Registry, Registry> split_rows(
    const Registry& self, std::string_view where,
    const std::function<std::pair<pluss::kindle::Catalog, pluss::kindle::Catalog>(const pluss::kindle::Catalog&)>& fn) {
  const auto v = RegistryAccess::view(self, where);
  const auto halves = fn(v.catalog);
  return {RegistryAccess::back(self, v, halves.first, where), RegistryAccess::back(self, v, halves.second, where)};
}
}  // namespace

std::pair<Registry, Registry> Registry::split(double frac) const {
  return split(frac, Axis::State, false);
}

std::pair<Registry, Registry> Registry::split(double frac, Axis axis, bool shuffle) const {
  return split_rows(*this, "Registry::split",
                    [&](const auto& c) { return c.split(frac, catalog_axis(axis), shuffle); });
}

std::pair<Registry, Registry> Registry::split(double frac, std::uint64_t random_state, Axis axis, bool shuffle) const {
  return split_rows(*this, "Registry::split",
                    [&](const auto& c) { return c.split(frac, random_state, catalog_axis(axis), shuffle); });
}

Registry Registry::shownull(Axis axis, bool all) const {
  if (axis == Axis::Field) {
    std::vector<detail::RegistryField> out;
    for (auto& f : RegistryAccess::fields(*this)) {
      const auto nulls = f.slot.nnull();
      if (all ? (f.slot.size() > 0 && nulls == f.slot.size()) : nulls > 0) out.push_back(std::move(f));
    }
    return RegistryAccess::make(std::move(out), *this);
  }
  PLUSS_CHECK(RegistryAccess::typed(*this),
              "Registry::shownull finds the states with a null across fields of one kind each; this registry has a "
              "field of mixed kinds (use shownull(Axis::Field), or select the other fields)");
  return RegistryAccess::rows(
      *this, [&](const RowView& v) { return v.catalog.shownull(catalog_axis(axis), all); }, "Registry::shownull");
}

// ---- the drop family (DataFrame's rule by state; one flag per cell from the field's own Slot) -------------------

namespace {

Registry registry_drop(const Registry& self, std::string_view where, const std::function<Slot(const Slot&)>& bad,
                       std::vector<std::string> targets, bool all, std::int64_t threshold, bool by_key) {
  PLUSS_CHECK(self.defined(), "Registry: undefined handle");
  if (targets.empty()) targets = self.fields();
  const auto all_fields = RegistryAccess::fields(self);
  std::vector<pluss::kindle::detail::DropFlags> flags;
  flags.reserve(targets.size());
  for (const auto& name : targets) {
    PLUSS_CHECK(self.contains(name), std::string(where) + ": unknown field '" + name + "'", name, self.fields());
    const auto at = std::find_if(all_fields.begin(), all_fields.end(), [&](const auto& f) { return f.name == name; });
    auto stream = RegistryAccess::stream(bad(at->slot), Policy::Kinds{}, std::string(where) + ": field '" + name + "'");
    if (at->label) stream = stream.with_label(*at->label);
    flags.push_back({name, std::move(stream)});
  }
  return RegistryAccess::rows(
      self,
      [&](const RowView& v) { return pluss::kindle::detail::drop_flagged(v.catalog, flags, all, threshold, by_key); },
      where);
}

}  // namespace

#define PLUSS_REGISTRY_DROP(method, flagged)                                                                       \
  Registry Registry::method(pluss::msharp::RangeView::Of<std::string_view> fields, bool all) const {              \
    return registry_drop(*this, "Registry::" #method, [](const Slot& s) { return s.flagged(); },                  \
                         std::vector<std::string>(fields.begin(), fields.end()), all, -1, false);                  \
  }
PLUSS_REGISTRY_DROP(dropnull, isnull)
PLUSS_REGISTRY_DROP(dropnan, isnan)
PLUSS_REGISTRY_DROP(dropinf, isinf)
PLUSS_REGISTRY_DROP(dropposinf, isposinf)
PLUSS_REGISTRY_DROP(dropneginf, isneginf)
PLUSS_REGISTRY_DROP(dropinvalid, invalid)
#undef PLUSS_REGISTRY_DROP

Registry Registry::dropnull(const pluss::table::DataFrame::DropOptions& options) const {
  PLUSS_CHECK(options.axis == pluss::table::Axis::Case || options.axis == pluss::table::Axis::Feature,
              "Registry::dropnull: axis must be Axis::Case or Axis::Feature");
  return registry_drop(*this, "Registry::dropnull", [](const Slot& s) { return s.isnull(); }, options.features,
                       options.all, options.threshold, options.axis == pluss::table::Axis::Feature);
}
