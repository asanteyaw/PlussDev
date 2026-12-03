// Sorting on Registry (R9): DataFrame's sort builder, run on Catalog's. The builder records its steps; a terminal
// (order, yield, head, tail) replays them on Catalog's builder over the values of the fields they name, read under the
// kinds policy (a field of mixed kinds is read as its chosen kind), and brings the rows back through the router, so the
// states of every field move together and absence stays absence.

namespace {

using detail::RegistryAccess;

}  // namespace

RegistrySortBuilder Registry::sort(bool ascending, bool nulls_last) const {
  return RegistrySortBuilder(*this, ascending, nulls_last);
}

RegistrySortBuilder Registry::sort(const pluss::mic::Policy::Ragged& policy, bool ascending, bool nulls_last) const {
  return RegistrySortBuilder(*this, ascending, nulls_last, policy);
}

RegistrySortBuilder Registry::sort(const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds, bool ascending,
                                   bool nulls_last) const {
  return RegistrySortBuilder(*this, ascending, nulls_last, policy, kinds);
}

Registry Registry::arrange(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) const {
  return sort().by(specs).yield();
}

Registry Registry::arrange(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs,
                           const Policy::Kinds& kinds) const {
  return RegistrySortBuilder(*this, true, true, std::nullopt, kinds).by(specs).yield();
}

RegistrySortBuilder::RegistrySortBuilder(Registry base, bool ascending, bool nulls_last,
                                         std::optional<pluss::mic::Policy::Ragged> policy,
                                         std::optional<Policy::Kinds> kinds)
    : base_(std::move(base)),
      ascending_(ascending),
      nulls_last_(nulls_last),
      policy_(std::move(policy)),
      kinds_(std::move(kinds)) {}

RegistrySortBuilder RegistrySortBuilder::with_(Step step) const {
  auto out = *this;
  out.steps_.push_back(std::move(step));
  return out;
}

namespace {
std::vector<std::string> strings_from(pluss::msharp::RangeView::Of<std::string_view> names) {
  std::vector<std::string> out;
  for (const auto name : names) out.emplace_back(name);
  return out;
}
std::vector<pluss::table::DataFrame::ArrangeSpec> specs_from(
    pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) {
  return std::vector<pluss::table::DataFrame::ArrangeSpec>(specs.begin(), specs.end());
}
}  // namespace

#define PLUSS_REGISTRY_SORT_STEP(method, kind)                                                                       \
  RegistrySortBuilder RegistrySortBuilder::method(std::string_view field) const {                                    \
    return with_({Step::Kind::kind, {std::string(field)}, {}, false});                                               \
  }                                                                                                                  \
  RegistrySortBuilder RegistrySortBuilder::method(std::initializer_list<std::string_view> fields) const {            \
    return with_({Step::Kind::kind, std::vector<std::string>(fields.begin(), fields.end()), {}, false});             \
  }                                                                                                                  \
  RegistrySortBuilder RegistrySortBuilder::method(pluss::msharp::RangeView::Of<std::string_view> fields) const {     \
    return with_({Step::Kind::kind, strings_from(fields), {}, false});                                               \
  }
PLUSS_REGISTRY_SORT_STEP(by, By)
PLUSS_REGISTRY_SORT_STEP(then, Then)
PLUSS_REGISTRY_SORT_STEP(within, Within)
#undef PLUSS_REGISTRY_SORT_STEP

RegistrySortBuilder RegistrySortBuilder::by(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) const {
  return with_({Step::Kind::By, {}, specs_from(specs), true});
}

RegistrySortBuilder RegistrySortBuilder::then(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> specs) const {
  return with_({Step::Kind::Then, {}, specs_from(specs), true});
}

RegistrySortBuilder RegistrySortBuilder::asc() const { return with_({Step::Kind::Asc, {}, {}, false}); }
RegistrySortBuilder RegistrySortBuilder::desc() const { return with_({Step::Kind::Desc, {}, {}, false}); }
RegistrySortBuilder RegistrySortBuilder::nulls_first() const { return with_({Step::Kind::NullsFirst, {}, {}, false}); }
RegistrySortBuilder RegistrySortBuilder::nulls_last() const { return with_({Step::Kind::NullsLast, {}, {}, false}); }

// The fields the recorded steps read.
std::vector<std::string> RegistrySortBuilder::named_() const {
  std::vector<std::string> out;
  const auto add = [&](const std::string& name) {
    if (std::find(out.begin(), out.end(), name) == out.end()) out.push_back(name);
  };
  for (const auto& step : steps_) {
    for (const auto& name : step.names) add(name);
    for (const auto& spec : step.specs) add(spec.feature);
  }
  return out;
}

pluss::kindle::CatalogSortBuilder RegistrySortBuilder::start_(const pluss::kindle::Catalog& catalog) const {
  return policy_ ? catalog.sort(*policy_, ascending_, nulls_last_) : catalog.sort(ascending_, nulls_last_);
}

// The recorded steps on Catalog's builder, naming the keys that hold each field's values.
pluss::kindle::CatalogSortBuilder RegistrySortBuilder::replay_(pluss::kindle::CatalogSortBuilder builder,
                                                               const detail::RowView& view) const {
  for (const auto& step : steps_) {
    std::vector<std::string> keys;
    for (const auto& name : step.names) keys.push_back(view.key(name));
    const std::vector<std::string_view> views(keys.begin(), keys.end());
    auto specs = step.specs;
    for (auto& spec : specs) spec.feature = view.key(spec.feature);
    const pluss::msharp::RangeView::Of<std::string_view> names(views);
    const pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec> spec_view(specs);
    switch (step.kind) {
      case Step::Kind::By: builder = step.with_specs ? builder.by(spec_view) : builder.by(names); break;
      case Step::Kind::Then: builder = step.with_specs ? builder.then(spec_view) : builder.then(names); break;
      case Step::Kind::Within: builder = builder.within(names); break;
      case Step::Kind::Asc: builder = builder.asc(); break;
      case Step::Kind::Desc: builder = builder.desc(); break;
      case Step::Kind::NullsFirst: builder = builder.nulls_first(); break;
      case Step::Kind::NullsLast: builder = builder.nulls_last(); break;
    }
  }
  return builder;
}

namespace {
detail::RowsOptions sort_reads(const std::vector<std::string>& names, const std::optional<Policy::Kinds>& kinds) {
  detail::RowsOptions options;
  options.reads = names;
  options.kinds = kinds;
  return options;
}
}  // namespace

Slot RegistrySortBuilder::order() const {
  const auto view = RegistryAccess::view(base_, "Registry::sort().order", sort_reads(named_(), kinds_));
  return RegistryAccess::slot(replay_(start_(view.catalog), view).order());
}

Registry RegistrySortBuilder::yield() const {
  return RegistryAccess::rows(
      base_, [&](const detail::RowView& v) { return replay_(start_(v.catalog), v).yield(); },
      "Registry::sort().yield", sort_reads(named_(), kinds_));
}

Registry RegistrySortBuilder::head(std::int64_t n) const {
  return RegistryAccess::rows(
      base_, [&](const detail::RowView& v) { return replay_(start_(v.catalog), v).head(n); },
      "Registry::sort().head", sort_reads(named_(), kinds_));
}

Registry RegistrySortBuilder::tail(std::int64_t n) const {
  return RegistryAccess::rows(
      base_, [&](const detail::RowView& v) { return replay_(start_(v.catalog), v).tail(n); },
      "Registry::sort().tail", sort_reads(named_(), kinds_));
}
