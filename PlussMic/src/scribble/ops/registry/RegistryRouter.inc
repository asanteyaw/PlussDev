// Registry's bookkeeping, in one place (declared in scribble/RegistryAccess.h). Methods call these; they do not
// build field lists, move labels, carry policies or reach Catalog themselves.

namespace detail {

namespace {
using pluss::codem::ScalarType;

std::vector<std::int64_t> host_positions(const pluss::table::Shelf& positions) {
  // RowView::kAbsent marks an absent position (a null in the proxy: the proxies themselves hold no nulls).
  return positions.fillnull(RowView::kAbsent).as_series().to(ScalarType::Int64).items<std::int64_t>();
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
  PLUSS_CHECK(registry.contains(key), std::string(where) + ": unknown field '" + std::string(key) + "'", key, registry.fields());
  return each(registry, [&](RegistryField f) -> std::optional<RegistryField> {
    if (f.name != key) return f;
    f.slot = f.slot.take(indices);
    if (f.label) f.label = f.label->take(indices);
    return f;
  });
}

Registry RegistryAccess::grow(const Registry& registry, std::string_view key, const Slot& grown,
                              std::string_view where) {
  PLUSS_CHECK(registry.contains(key), std::string(where) + ": unknown field '" + std::string(key) + "'", key, registry.fields());
  return each(registry, [&](RegistryField f) -> std::optional<RegistryField> {
    if (f.name != key) return f;
    PLUSS_CHECK(!f.label, std::string(where) + ": field '" + f.name +
                              "' has state labels and the new states have none; label them (labels()) first");
    f.slot = grown;
    return f;
  });
}

// -- reductions and side-by-side field work ----------------------------------------------------------------------

bool RegistryAccess::fan_out(const std::vector<RegistryField>& all) {
  std::unordered_set<const void*> storage;  // two fields sharing a Slot would share its caches across threads
  std::int64_t total = 0, biggest = 0;
  for (const auto& f : all) {
    if (!storage.insert(&f.slot.impl_ref_()).second) return false;
    total += f.slot.size();
    biggest = std::max(biggest, f.slot.size());
  }
  return pluss::mic::fan_out_worth(static_cast<std::int64_t>(all.size()), total, biggest);
}

pluss::kindle::Catalog RegistryAccess::numeric_catalog(const Registry& registry, std::string_view where,
                                                       const std::optional<Policy::Kinds>& passed,
                                                       const std::optional<Ragged>& ragged, bool numeric_only,
                                                       bool skip_text) {
  const auto resolved = kinds(registry, passed);
  std::vector<std::pair<std::string, pluss::kindle::Stream>> streams;
  for (auto& f : fields(registry)) {
    const auto payload = f.slot.kind();
    const std::string at = std::string(where) + ": field '" + f.name + "'";
    if (typed(f.slot)) {
      if (numeric_only && payload != SlotKind::Series) {
        if (skip_text) continue;
        PLUSS_FAIL(at + " holds " + payload_name(payload) + " cells, not numbers; select the numeric fields first");
      }
      streams.emplace_back(f.name, pluss::kindle::Stream::from_shelf(f.slot.tabelize(), f.label));
      continue;
    }
    PLUSS_CHECK(payload != SlotKind::Mixed || resolved.mixed != Policy::Mixed::Strict,
                at + " holds cells of more than one kind; choose a kinds policy (Registry::kinds(...) or the overload "
                     "that takes one, e.g. Policy::series_only)");
    PLUSS_CHECK(!numeric_only || payload != SlotKind::Mixed || resolved.kind == SlotKind::Series,
                at + ": this reduction needs numbers, so the kinds policy must choose the Series cells");
    auto values = stream(f.slot, resolved, at);
    if (f.label) values = values.with_label(*f.label);
    streams.emplace_back(f.name, std::move(values));
  }
  pluss::kindle::Catalog out(std::move(streams));
  if (const auto policy = RegistryAccess::ragged(registry, ragged)) out = out.ragged(*policy);
  return out;
}

Registry RegistryAccess::binary(const Registry& lhs, const Registry& rhs, const BinaryOp& op,
                                const std::optional<Ragged>& passed, const std::optional<Policy::Kinds>& passed_kinds) {
  PLUSS_CHECK(lhs.defined() && rhs.defined(), op.where + ": registry undefined");
  auto left = fields(lhs);
  const auto right = fields(rhs);
  std::unordered_map<std::string, std::size_t> right_at;
  for (std::size_t j = 0; j < right.size(); ++j) right_at.emplace(right[j].name, j);
  const auto carried = lhs.impl_ref_().ragged_;  // "no policy passed: the left registry's, applied literally"
  const auto policy = passed ? passed : carried;
  const auto resolved = kinds(lhs, passed_kinds);

  // Pairs of one-kind fields: one Catalog call.
  std::vector<std::pair<std::string, pluss::kindle::Stream>> ls, rs;
  std::vector<std::size_t> typed_at;
  for (std::size_t i = 0; i < left.size(); ++i) {
    const auto it = right_at.find(left[i].name);
    if (it == right_at.end() || !typed(left[i].slot) || !typed(right[it->second].slot)) continue;
    const auto& r = right[it->second];
    ls.emplace_back(left[i].name, pluss::kindle::Stream::from_shelf(left[i].slot.tabelize(), left[i].label));
    rs.emplace_back(left[i].name, pluss::kindle::Stream::from_shelf(r.slot.tabelize(), r.label));
    typed_at.push_back(i);
  }
  if (!ls.empty()) {
    pluss::kindle::Catalog lc(std::move(ls)), rc(std::move(rs));
    if (!passed && carried) lc = lc.ragged(*carried);
    const auto result = op.typed(lc, rc, passed);
    for (const auto i : typed_at) {
      const auto stream = result.keys(left[i].name);
      left[i].slot = slot(stream);
      left[i].label = stream.label();
    }
  }
  // The other pairs (a field of mixed kinds): align the fields' positions by the same rule, gather, run Slot's method.
  for (std::size_t i = 0; i < left.size(); ++i) {
    const auto it = right_at.find(left[i].name);
    if (it == right_at.end()) continue;
    auto& l = left[i];
    const auto& r = right[it->second];
    if (typed(l.slot) && typed(r.slot)) continue;
    const std::string at = op.where + ": field '" + l.name + "'";
    PLUSS_CHECK(!op.reads_kinds || resolved.mixed != Policy::Mixed::Strict ||
                    (l.slot.kind() != SlotKind::Mixed && r.slot.kind() != SlotKind::Mixed),
                at + " holds cells of more than one kind; choose a kinds policy (Registry::kinds(...) or the overload "
                     "that takes one, e.g. Policy::series_only)");
    Ragged line_up = policy.value_or(pluss::kindle::detail::binary_default_policy());
    std::optional<pluss::mic::FillValue> fill;
    if (line_up.absent == pluss::mic::Policy::Absent::Fill) {
      fill = fill_for(line_up, l.name);
      PLUSS_CHECK(fill.has_value(), at + " has no fill value; give it one in fills");
      line_up.absent = pluss::mic::Policy::Absent::Null;  // positions come back null where absent; the fill goes in at gather
      line_up.materialize = pluss::mic::Policy::Materialize::Pad;
      line_up.fill.reset();
      line_up.fills.clear();
    }
    const auto aligned = pluss::kindle::detail::align_streams(
        pluss::kindle::Stream::from_shelf(position_shelf(l.slot.size()), l.label),
        pluss::kindle::Stream::from_shelf(position_shelf(r.slot.size()), r.label), line_up, !policy.has_value(), at);
    auto out = op.mixed(gather(l.slot, aligned.left, fill, at), gather(r.slot, aligned.right, fill, at), resolved);
    l.slot = std::move(out);
    l.label = aligned.labels;
  }
  for (const auto& r : right)
    if (std::none_of(left.begin(), left.end(), [&](const RegistryField& f) { return f.name == r.name; })) left.push_back(r);
  return make(std::move(left), lhs);
}

Slot RegistryAccess::reduce(const Registry& registry, const ReduceOp& op) {
  PLUSS_CHECK(registry.defined(), op.where + ": registry undefined");
  if (op.axis == Axis::Field) {
    const auto catalog = numeric_catalog(registry, op.where, op.kinds, op.ragged, op.numeric_across, false);
    return slot(op.across(catalog));
  }
  const auto resolved = kinds(registry, op.kinds);
  auto cells = fan<SlotValue>(registry, op.where, [&](const RegistryField& f) -> SlotValue {
    PLUSS_CHECK(f.slot.kind() != SlotKind::Mixed || resolved.mixed != Policy::Mixed::Strict,
                "holds cells of more than one kind; choose a kinds policy (Registry::kinds(...) or the overload "
                "that takes one, e.g. Policy::series_only)");
    // Slot reductions skip missing cells; skipnull = false makes the result missing where one took part.
    if (!op.skipnull && f.slot.nnull() > 0) return SlotValue(pluss::series::null);
    return op.state(f.slot, resolved);
  });
  return Slot(std::move(cells));
}

Registry RegistryAccess::per_slot(const Registry& registry, std::string_view where,
                                  const std::function<Slot(const Slot&, const Policy::Kinds&)>& fn,
                                  const std::optional<Policy::Kinds>& passed, bool reads_kinds) {
  const auto resolved = kinds(registry, passed);
  const auto all = fields(registry);
  auto slots = fan<Slot>(registry, where, [&](const RegistryField& f) -> Slot {
    PLUSS_CHECK(!reads_kinds || f.slot.kind() != SlotKind::Mixed || resolved.mixed != Policy::Mixed::Strict,
                "holds cells of more than one kind; choose a kinds policy (Registry::kinds(...) or the overload "
                "that takes one, e.g. Policy::series_only)");
    return fn(f.slot, resolved);
  });
  std::vector<RegistryField> out;
  out.reserve(all.size());
  for (std::size_t i = 0; i < all.size(); ++i) out.push_back({all[i].name, std::move(slots[i]), std::nullopt});
  return make(std::move(out), registry);
}

Registry RegistryAccess::fieldwise(const Registry& registry, const FieldwiseOp& op,
                                   const std::optional<Policy::Kinds>& passed) {
  PLUSS_CHECK(registry.defined(), op.where + ": registry undefined");
  for (const auto& name : op.only) {
    PLUSS_CHECK(registry.contains(name), op.where + ": unknown field '" + name + "'");
  }
  const std::unordered_set<std::string> only(op.only.begin(), op.only.end());
  const auto applies = [&](const RegistryField& f) { return only.empty() || only.contains(f.name); };

  auto all = fields(registry);
  // The typed fields, as one Catalog.
  std::vector<std::pair<std::string, pluss::kindle::Stream>> streams;
  std::vector<std::size_t> typed_at;
  for (std::size_t i = 0; i < all.size(); ++i) {
    if (!applies(all[i]) || !typed(all[i].slot)) continue;
    streams.emplace_back(all[i].name, pluss::kindle::Stream::from_shelf(all[i].slot.tabelize(), all[i].label));
    typed_at.push_back(i);
  }
  if (!streams.empty()) {
    const auto result = op.typed(pluss::kindle::Catalog(std::move(streams)));
    for (const auto i : typed_at) {
      const auto stream = result.keys(all[i].name);
      all[i].slot = slot(stream);
      all[i].label = stream.label();
    }
  }
  // The other fields: a Slot method under the kinds policy.
  const auto resolved = kinds(registry, passed);
  for (std::size_t i = 0; i < all.size(); ++i) {
    auto& f = all[i];
    if (!applies(f) || typed(f.slot)) continue;
    PLUSS_CHECK(!(op.reads_kinds && f.slot.kind() == SlotKind::Mixed && resolved.mixed == Policy::Mixed::Strict),
                op.where + ": field '" + f.name +
                    "' holds cells of more than one kind; choose a kinds policy (Registry::kinds(...) or the "
                    "overload that takes one, e.g. Policy::series_only)");
    auto out = op.mixed(f.slot, resolved);
    PLUSS_CHECK(out.defined() && out.size() == f.slot.size(),
                op.where + ": field '" + f.name + "' changed length; a per-field operation keeps every state");
    f.slot = std::move(out);
  }
  return make(std::move(all), registry);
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
bool RegistryAccess::typed(const Slot& field) { return field.streamable(); }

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
    out.push_back({key, slot(stream), stream.label()});
  }
  return make(std::move(out), from);
}

std::string RowView::key(std::string_view field) const {
  const auto it = reads.find(std::string(field));
  return it == reads.end() ? std::string(field) : it->second;
}

RowView RegistryAccess::view(const Registry& registry, std::string_view where, const RowsOptions& options) {
  PLUSS_CHECK(registry.defined(), std::string(where) + ": registry undefined");
  for (const auto& name : options.reads) {
    PLUSS_CHECK(registry.contains(name), std::string(where) + ": unknown field '" + name + "'", name, registry.fields());
  }
  RowView view{pluss::kindle::Catalog{}, options.ragged};
  if (!options.positions && typed(registry)) {
    view.catalog = catalog(registry, where);
    if (options.ragged) view.catalog = view.catalog.ragged(*options.ragged);
    return view;
  }

  // Mixed fields: Catalog sees each field as its own positions. Absent positions come back null (the proxies have
  // no nulls of their own) and the registry turns them into fills itself, since a fill can be of any kind.
  view.positions = true;
  view.policy = ragged(registry, options.ragged);
  Ragged proxy = view.policy.value_or(Ragged::defaults(pluss::mic::Policy::Operation::Rows));
  PLUSS_CHECK(proxy.absent != pluss::mic::Policy::Absent::Interpolate,
              std::string(where) + ": absent Interpolate reads numbers along a field; this registry has fields of "
                                   "mixed kinds (select the numeric fields, or fill with a value)");
  view.fills = proxy.absent == pluss::mic::Policy::Absent::Fill;
  if (view.fills) {
    proxy.absent = pluss::mic::Policy::Absent::Null;
    proxy.materialize = pluss::mic::Policy::Materialize::Pad;
    proxy.fill.reset();
    proxy.fills.clear();
  }
  if (view.policy) view.passed = proxy;

  const auto& impl = registry.impl_ref_();
  std::vector<std::pair<std::string, pluss::kindle::Stream>> keys;
  keys.reserve(impl.keys_.size() + options.reads.size());
  for (std::size_t i = 0; i < impl.keys_.size(); ++i) {
    keys.emplace_back(impl.keys_[i],
                      pluss::kindle::Stream::from_shelf(position_shelf(impl.slots_[i].size()), impl.labels_[i]));
  }
  // A field the operation reads also enters with its values, under a key no field name can be.
  const auto kinds_used = kinds(registry, options.kinds);
  for (const auto& name : options.reads) {
    const auto at = static_cast<std::size_t>(impl.name_to_pos_.at(name));
    auto value_key = std::string("\x1F") + name;
    auto values = stream(impl.slots_[at], kinds_used, std::string(where) + ": field '" + name + "'");
    if (impl.labels_[at]) values = values.with_label(*impl.labels_[at]);
    keys.emplace_back(value_key, std::move(values));
    view.reads.emplace(name, std::move(value_key));
  }
  view.catalog = pluss::kindle::Catalog(std::move(keys));
  if (view.policy) view.catalog = view.catalog.ragged(proxy);
  return view;
}

Registry RegistryAccess::rows(const Registry& registry, const RowOp& op, std::string_view where,
                              const RowsOptions& options) {
  const auto v = view(registry, where, options);
  return back(registry, v, op(v), where, options);
}

Registry RegistryAccess::back(const Registry& registry, const RowView& v, const pluss::kindle::Catalog& result,
                              std::string_view where, const RowsOptions& options) {
  if (!v.positions) return RegistryAccess::registry(result, registry);

  const auto& impl = registry.impl_ref_();
  std::vector<RegistryField> out;
  out.reserve(static_cast<std::size_t>(result.nkeys()));
  for (const auto& key : result.keys()) {
    if (!key.empty() && key[0] == '\x1F') continue;  // a read field's values; the field returns by its positions
    const auto stream = result.keys(key);
    const auto it = impl.name_to_pos_.find(key);
    if (it == impl.name_to_pos_.end()) {
      out.push_back({key, slot(stream), stream.label()});  // a new field the operation made (its values are real)
      continue;
    }
    auto fill = options.fill;
    if (v.fills && !options.keep_nulls) {
      if (auto f = fill_for(*v.policy, key)) fill = f;
    }
    out.push_back({key, gather(impl.slots_[static_cast<std::size_t>(it->second)], stream.clear_label().to_shelf(),
                               fill, where),
                   stream.label()});
  }
  return make(std::move(out), registry);
}

Slot RegistryAccess::slot(const pluss::kindle::Stream& stream) {
  return Slot::from_shelf(stream.clear_label().to_shelf());
}

pluss::kindle::Stream RegistryAccess::stream(const Slot& slot, const Policy::Kinds& kinds, std::string_view where) {
  return pluss::kindle::Stream::from_shelf(read_kind(slot, kinds, where).tabelize());
}

Slot RegistryAccess::per_field(const Registry& registry, const std::function<std::string(const Slot&)>& text) {
  PLUSS_CHECK(registry.defined(), "Registry: undefined handle");
  const auto& impl = registry.impl_ref_();
  std::vector<std::string> values;
  values.reserve(impl.slots_.size());
  for (const auto& s : impl.slots_) values.push_back(text(s));
  const auto n = static_cast<std::int64_t>(values.size());
  return Slot::from_shelf(pluss::table::Shelf(pluss::make_note(values, {n})));
}

detail::SlotCell RegistryAccess::cell(const pluss::mic::FillValue& fill, const Slot& field, std::string_view where) {
  // Slot's own fill makes the cell, so a fill cell is exactly what fillnull would write.
  PLUSS_CHECK(field.defined(), std::string(where) + ": field undefined");
  const auto one = make_slot(SlotCell{std::monostate{}});
  const auto made = slot_at(fill.dispatch([&](const auto& v) { return one.fillnull(v); }), 0);
  if (!fill.is_number() || field.state() != CellKind::Series || !typed(field)) return made;
  return SlotValue(made).as_series().to(field.tabelize().as_series().scalar_type());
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
  const auto extra = fill ? cell(*fill, slot, where) : detail::SlotCell{std::monostate{}};
  return slot.push(SlotValue(extra)).take(idx);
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
