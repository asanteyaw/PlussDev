// Registry's bookkeeping, in one place (declared in scribble/RegistryAccess.h). Methods call these; they do not
// build field lists, move labels, carry policies or reach Catalog themselves.

namespace detail {

namespace {

using pluss::codem::ScalarType;

std::vector<std::int64_t> host_positions(const pluss::table::Shelf& positions) {
  // -1 marks an absent position (a null in the proxy: the proxies themselves hold no nulls).
  return positions.fillnull(-1.0).as_series().to(ScalarType::Int64).items<std::int64_t>();
}

pluss::table::Shelf position_shelf(std::int64_t n) {
  std::vector<std::int64_t> pos(static_cast<std::size_t>(n));
  std::iota(pos.begin(), pos.end(), std::int64_t{0});
  return pluss::table::Shelf(pluss::make_series(pos, {n}));
}

// The fill a proxy result's absent positions take for `name`: the per-field one, else the registry-wide one.
std::optional<pluss::mic::FillValue> fill_for(const pluss::mic::Policy::Ragged& p, const std::string& name) {
  if (const auto it = p.fills.find(name); it != p.fills.end()) return it->second;
  return p.fill;
}

}  // namespace

Registry RegistryAccess::make(std::vector<RegistryField> fields, const Registry& from) {
  std::vector<std::pair<std::string, Slot>> pairs;
  pairs.reserve(fields.size());
  for (auto& f : fields) pairs.emplace_back(f.name, f.slot);
  Registry out(std::move(pairs));
  auto& impl = *out.impl_;
  for (std::size_t i = 0; i < fields.size(); ++i) {
    auto& label = fields[i].label;
    if (label) {
      PLUSS_CHECK(label->size() == impl.slots_[i].size(),
                  pluss::tils::OutputEngine::format("Registry: field '{}' has {} states but {} labels", fields[i].name,
                                                    impl.slots_[i].size(), label->size()));
    }
    impl.labels_[i] = std::move(label);
  }
  return from.defined() ? carry(std::move(out), from) : out;
}

std::vector<RegistryField> RegistryAccess::fields(const Registry& registry) {
  PLUSS_CHECK(registry.defined(), "Registry: undefined handle");
  const auto& impl = registry.impl_ref_();
  std::vector<RegistryField> out;
  out.reserve(impl.keys_.size());
  for (std::size_t i = 0; i < impl.keys_.size(); ++i) out.push_back({impl.keys_[i], impl.slots_[i], impl.labels_[i]});
  return out;
}

const std::optional<pluss::table::Shelf>& RegistryAccess::label(const Registry& registry, std::size_t i) {
  return registry.impl_ref_().labels_.at(i);
}

Registry RegistryAccess::carry(Registry out, const Registry& from) {
  if (!from.defined() || !out.defined()) return out;
  const auto& src = from.impl_ref_();
  if (!src.ragged_ && !src.kinds_ && !out.impl_ref_().ragged_ && !out.impl_ref_().kinds_) return out;
  auto& dst = out.mut_impl_();
  dst.ragged_ = src.ragged_;
  dst.kinds_ = src.kinds_;
  return out;
}

Registry RegistryAccess::each(const Registry& registry, const FieldFn& fn) {
  std::vector<RegistryField> out;
  for (auto& f : fields(registry)) {
    if (auto g = fn(std::move(f))) out.push_back(std::move(*g));
  }
  return make(std::move(out), registry);
}

Registry RegistryAccess::values(const Registry& registry, const std::function<Slot(const Slot&)>& fn,
                                std::string_view where) {
  return each(registry, [&](RegistryField f) -> std::optional<RegistryField> {
    auto slot = fn(f.slot);
    PLUSS_CHECK(slot.defined(), std::string(where) + ": the result for field '" + f.name + "' is undefined");
    PLUSS_CHECK(!f.label || slot.size() == f.slot.size(),
                pluss::tils::OutputEngine::format("{}: field '{}' has state labels and changed length ({} to {})",
                                                  where, f.name, f.slot.size(), slot.size()));
    f.slot = std::move(slot);
    return f;
  });
}

Registry RegistryAccess::reshaped(const Registry& registry, const std::function<Slot(const Slot&)>& fn) {
  return each(registry, [&](RegistryField f) -> std::optional<RegistryField> {
    auto slot = fn(f.slot);
    if (!f.label || slot.size() != f.slot.size()) f.label.reset();
    f.slot = std::move(slot);
    return f;
  });
}

Registry RegistryAccess::filtered(const Registry& registry, const std::function<Slot(const Slot&)>& plain,
                                  const std::function<Slot(const Slot&)>& dropped) {
  return each(registry, [&](RegistryField f) -> std::optional<RegistryField> {
    if (!f.label) {
      f.slot = plain(f.slot);
      return f;
    }
    // A labelled field: the positions to drop, so cells and labels leave together.
    const auto mask = dropped(f.slot).tabelize().fillnull(0.0).as_series().to(ScalarType::Int64).items<std::int64_t>();
    std::vector<std::int64_t> idx;
    idx.reserve(mask.size());
    for (std::size_t i = 0; i < mask.size(); ++i) {
      if (mask[i] == 0) idx.push_back(static_cast<std::int64_t>(i));
    }
    if (idx.size() == mask.size()) return f;
    f.slot = f.slot.take(idx);
    f.label = f.label->take(idx);
    return f;
  });
}

Registry RegistryAccess::cells(const Registry& registry, std::string_view key, std::span<const std::int64_t> indices,
                               std::string_view where) {
  PLUSS_CHECK(registry.has(key), std::string(where) + ": unknown field '" + std::string(key) + "'");
  return each(registry, [&](RegistryField f) -> std::optional<RegistryField> {
    if (f.name != key) return f;
    f.slot = f.slot.take(indices);
    if (f.label) f.label = f.label->take(indices);
    return f;
  });
}

Registry RegistryAccess::grow(const Registry& registry, std::string_view key, const Slot& grown,
                              std::string_view where) {
  PLUSS_CHECK(registry.has(key), std::string(where) + ": unknown field '" + std::string(key) + "'");
  return each(registry, [&](RegistryField f) -> std::optional<RegistryField> {
    if (f.name != key) return f;
    PLUSS_CHECK(!f.label, std::string(where) + ": field '" + f.name +
                              "' has state labels and the new states have none; label them (labels()) first");
    f.slot = grown;
    return f;
  });
}

std::optional<RegistryAccess::Ragged> RegistryAccess::ragged(const Registry& registry,
                                                             const std::optional<Ragged>& passed) {
  if (passed) return passed;
  return registry.impl_ref_().ragged_;
}

Policy::Kinds RegistryAccess::kinds(const Registry& registry, const std::optional<Policy::Kinds>& passed) {
  if (passed) return *passed;
  if (const auto& k = registry.impl_ref_().kinds_) return *k;
  return Policy::Kinds{};
}

bool RegistryAccess::typed(const Registry& registry) { return registry.streamable(); }

pluss::kindle::Catalog RegistryAccess::catalog(const Registry& registry, std::string_view where) {
  registry.ensure_streamable(where);
  const auto& impl = registry.impl_ref_();
  std::vector<std::pair<std::string, pluss::kindle::Stream>> streams;
  streams.reserve(impl.keys_.size());
  for (std::size_t i = 0; i < impl.keys_.size(); ++i) {
    streams.emplace_back(impl.keys_[i], pluss::kindle::Stream::from_shelf(impl.slots_[i].tabelize(), impl.labels_[i]));
  }
  pluss::kindle::Catalog out(std::move(streams));
  return impl.ragged_ ? out.ragged(*impl.ragged_) : out;
}

Registry RegistryAccess::registry(const pluss::kindle::Catalog& catalog, const Registry& from) {
  std::vector<RegistryField> out;
  out.reserve(static_cast<std::size_t>(catalog.nkeys()));
  for (const auto& key : catalog.keys()) {
    const auto stream = catalog.keys(key);
    out.push_back({key, Slot::from_shelf(stream.clear_label().to_shelf()), stream.label()});
  }
  return make(std::move(out), from);
}

Registry RegistryAccess::rows(const Registry& registry, const std::optional<Ragged>& passed, const RowOp& op,
                              std::string_view where) {
  PLUSS_CHECK(registry.defined(), std::string(where) + ": registry undefined");
  if (typed(registry)) {
    auto view = catalog(registry, where);
    if (passed) view = view.ragged(*passed);
    return RegistryAccess::registry(op(view, passed), registry);
  }

  // Mixed fields: Catalog sees each field as its own positions. Absent positions come back null (the proxies have
  // no nulls of their own) and the registry turns them into fills itself, since a fill can be of any kind.
  auto policy = ragged(registry, passed);
  Ragged proxy_policy = policy.value_or(Ragged::defaults(pluss::mic::Policy::Operation::Rows));
  const bool fills = proxy_policy.absent == pluss::mic::Policy::Absent::Fill;
  PLUSS_CHECK(proxy_policy.absent != pluss::mic::Policy::Absent::Interpolate,
              std::string(where) + ": absent Interpolate reads numbers along a field; this registry has fields of "
                                   "mixed kinds (select the numeric fields, or fill with a value)");
  if (fills) {
    proxy_policy.absent = pluss::mic::Policy::Absent::Null;
    proxy_policy.materialize = pluss::mic::Policy::Materialize::Pad;
    proxy_policy.fill.reset();
    proxy_policy.fills.clear();
  }
  const auto source = fields(registry);
  std::vector<std::pair<std::string, pluss::kindle::Stream>> proxies;
  proxies.reserve(source.size());
  for (const auto& f : source) {
    proxies.emplace_back(f.name, pluss::kindle::Stream::from_shelf(position_shelf(f.slot.size()), f.label));
  }
  pluss::kindle::Catalog view(std::move(proxies));
  if (policy) view = view.ragged(proxy_policy);
  const auto result = op(view, policy ? std::optional<Ragged>(proxy_policy) : std::nullopt);

  std::unordered_map<std::string, const RegistryField*> by_name;
  for (const auto& f : source) by_name.emplace(f.name, &f);
  std::vector<RegistryField> out;
  out.reserve(static_cast<std::size_t>(result.nkeys()));
  for (const auto& key : result.keys()) {
    const auto it = by_name.find(key);
    PLUSS_CHECK(it != by_name.end(), std::string(where) + ": the row plan returned an unknown field '" + key + "'");
    const auto stream = result.keys(key);
    const auto fill = fills ? fill_for(*policy, key) : std::nullopt;
    out.push_back({key, gather(it->second->slot, stream.clear_label().to_shelf(), fill, where), stream.label()});
  }
  return make(std::move(out), registry);
}

Slot::Value RegistryAccess::cell(const pluss::mic::FillValue& fill, const Slot& field, std::string_view where) {
  // Slot's own fill makes the cell, so a fill cell is exactly what fillnull would write.
  const Slot one(Slot::Value{std::monostate{}});
  const auto made = fill.dispatch([&](const auto& v) { return one.fillnull(v); }).at(0);
  if (!fill.is_number() || field.kind() != SlotKind::Series || !field.streamable()) return made;
  const auto dtype = field.tabelize().as_series().scalar_type();
  (void)where;
  return std::get<pluss::Series>(made).to(dtype);
}

Slot RegistryAccess::gather(const Slot& slot, const pluss::table::Shelf& positions,
                            const std::optional<pluss::mic::FillValue>& fill, std::string_view where) {
  auto idx = host_positions(positions);
  const auto n = slot.size();
  bool absent = false;
  bool identity = static_cast<std::int64_t>(idx.size()) == n;
  for (std::size_t i = 0; i < idx.size(); ++i) {
    if (idx[i] < 0) {
      idx[i] = n;  // the extra cell appended below
      absent = true;
    }
    identity = identity && idx[i] == static_cast<std::int64_t>(i);
  }
  if (identity) return slot;
  if (!absent) return slot.take(idx);
  const auto extra = fill ? cell(*fill, slot, where) : Slot::Value{std::monostate{}};
  return slot.push(extra).take(idx);
}

}  // namespace detail

// -- carried policies -------------------------------------------------------------------------------------------

Registry Registry::ragged(const pluss::mic::Policy::Ragged& policy) const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  policy.validate("Registry::ragged");
  auto out = *this;
  out.mut_impl_().ragged_ = policy;
  return out;
}

Registry Registry::ragged(std::nullopt_t) const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  auto out = *this;
  out.mut_impl_().ragged_.reset();
  return out;
}

std::optional<pluss::mic::Policy::Ragged> Registry::ragged() const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  return impl_ref_().ragged_;
}

Registry Registry::kinds(const Policy::Kinds& policy) const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  policy.validate("Registry::kinds");
  auto out = *this;
  out.mut_impl_().kinds_ = policy;
  return out;
}

Registry Registry::kinds(std::nullopt_t) const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  auto out = *this;
  out.mut_impl_().kinds_.reset();
  return out;
}

std::optional<Policy::Kinds> Registry::kinds() const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  return impl_ref_().kinds_;
}
