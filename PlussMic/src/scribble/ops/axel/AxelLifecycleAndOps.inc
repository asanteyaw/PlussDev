Axel::Axel() = default;
Axel::Axel(std::vector<Registry> registries, std::optional<Slot> labels)
    : impl_(pluss::msharp::make_intrusive<detail::AxelImpl>(std::move(registries), std::move(labels))) {}
Axel::Axel(const Axel& other) = default;
Axel::Axel(Axel&& other) noexcept = default;
Axel& Axel::operator=(const Axel& other) = default;
Axel& Axel::operator=(Axel&& other) noexcept = default;
Axel::~Axel() = default;

Axel::Axel(pluss::msharp::intrusive_ptr<detail::AxelImpl> impl) : impl_(std::move(impl)) {}

bool Axel::defined() const noexcept { return static_cast<bool>(impl_); }
bool Axel::unique() const noexcept { return defined() && impl_.use_count() == 1; }

std::int64_t Axel::depth() const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  return static_cast<std::int64_t>(impl_ref_().registries_.size());
}

std::int64_t Axel::size() const {
  return depth();
}

std::int64_t Axel::nfields() const {
  if (empty()) return 0;
  const auto count = registries().front().nfields();
  for (const auto& reg : registries())
    PLUSS_CHECK(reg.nfields() == count,
                "Axel::nfields: registries have different field counts; use minfields()/maxfields()");
  return count;
}

std::int64_t Axel::minfields() const {
  std::int64_t count = empty() ? 0 : registries().front().nfields();
  for (const auto& reg : registries()) count = std::min(count, reg.nfields());
  return count;
}

std::int64_t Axel::maxfields() const {
  std::int64_t count = 0;
  for (const auto& reg : registries()) count = std::max(count, reg.nfields());
  return count;
}

std::int64_t Axel::nstates() const {
  if (empty()) return 0;
  const auto count = registries().front().nstate();
  for (const auto& reg : registries())
    PLUSS_CHECK(reg.nstate() == count,
                "Axel::nstates: registries have different state counts; use minstates()/maxstates()");
  return count;
}

std::int64_t Axel::minstates() const {
  std::int64_t count = empty() ? 0 : registries().front().minstate();
  for (const auto& reg : registries()) count = std::min(count, reg.minstate());
  return count;
}

std::int64_t Axel::maxstates() const {
  std::int64_t count = 0;
  for (const auto& reg : registries()) count = std::max(count, reg.maxstate());
  return count;
}

std::tuple<std::int64_t, std::int64_t, std::int64_t> Axel::shape() const {
  return {depth(), maxstates(), maxfields()};
}

bool Axel::empty() const { return depth() == 0; }

AxelLabelAccessor Axel::label() const { return AxelLabelAccessor(*this); }

Axel Axel::fields(std::span<const std::string_view> keys_sel) const {
  const auto names = normalize_names(keys_sel);
  PLUSS_CHECK(!names.empty(), "Axel::fields: at least one field is required");
  return map_registries([&](const Registry& reg) { return reg.fields(names); });
}

Axel Axel::fields(std::initializer_list<std::string_view> keys_sel) const {
  return fields(std::span<const std::string_view>(keys_sel.begin(), keys_sel.size()));
}

AxelFieldAxisAccessor Axel::fieldaxis() const {
  return AxelFieldAxisAccessor(*this);
}

AxelCastAccessor Axel::cast() const {
  return AxelCastAccessor(*this, {}, {});
}

AxelCastAccessor Axel::cast(const pluss::table::ShelfCastOptions& options) const {
  return AxelCastAccessor(*this, {}, options);
}

AxelNoteAccessor Axel::nt() const {
  return AxelNoteAccessor(*this, {});
}

AxelTimelineAccessor Axel::tl() const {
  return AxelTimelineAccessor(*this, {});
}

Registry Axel::registry(std::int64_t i) const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  const auto n = depth();
  const auto index = i < 0 && i >= -n ? i + n : i;
  PLUSS_CHECK(index >= 0 && index < n, "Axel::registry: index out of bounds");
  return impl_ref_().registries_[static_cast<std::size_t>(index)];
}

Registry Axel::dloc(std::int64_t i) const {
  return registry(i);
}

Registry Axel::loc(std::string_view label) const {
  PLUSS_CHECK(labels().has_value(), "Axel::loc(string): depth labels are not set");
  for (std::int64_t i = 0; i < depth(); ++i) {
    const auto value = depth_label_at(*labels(), i);
    if (!value.is_null() && value.kind() == SlotKind::Note && value.to_str() == label) return registry(i);
  }
  throw pluss::Error("Axel::loc(string): label not found");
}

Registry Axel::loc(std::int64_t label) const {
  PLUSS_CHECK(labels().has_value(), "Axel::loc(int64): depth labels are not set");
  for (std::int64_t i = 0; i < depth(); ++i) {
    const auto value = depth_label_at(*labels(), i);
    if (!value.is_null() && value.kind() == SlotKind::Series &&
        value.to_dbl() == static_cast<double>(label) && value.to_int() == label) return registry(i);
  }
  throw pluss::Error("Axel::loc(int64): label not found");
}

Registry Axel::loc(const pluss::Timeline& label) const {
  PLUSS_CHECK(label.defined() && label.numel() == 1,
              "Axel::loc(Timeline): label must be a scalar Timeline");
  PLUSS_CHECK(labels().has_value(), "Axel::loc(Timeline): depth labels are not set");
  const auto wanted = label.ticks()[0];
  for (std::int64_t i = 0; i < depth(); ++i) {
    const auto value = depth_label_at(*labels(), i);
    if (!value.is_null() && value.kind() == SlotKind::Timeline &&
        value.as_timeline().ticks()[0] == wanted) return registry(i);
  }
  throw pluss::Error("Axel::loc(Timeline): label not found");
}

Registry Axel::squeeze() const {
  PLUSS_CHECK(depth() == 1, "Axel::squeeze requires depth == 1");
  return registry(0);
}

const std::vector<Registry>& Axel::registries() const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  return impl_ref_().registries_;
}

const std::optional<Slot>& Axel::labels() const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  return impl_ref_().labels_;
}

Axel Axel::head(std::int64_t n) const {
  const auto clipped = std::clamp<std::int64_t>(n, 0, depth());
  return slice(0, clipped);
}

Axel Axel::tail(std::int64_t n) const {
  const auto clipped = std::clamp<std::int64_t>(n, 0, depth());
  return slice(depth() - clipped, depth());
}

Axel Axel::slice(std::int64_t start, std::int64_t stop) const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  const auto [s, e] = normalize_slice(start, stop, depth());
  const auto& source = registries();
  std::vector<Registry> out_regs;
  out_regs.reserve(static_cast<std::size_t>(e - s));
  out_regs.insert(out_regs.end(), source.begin() + s, source.begin() + e);

  std::optional<Slot> out_labels = std::nullopt;
  if (labels().has_value()) out_labels = labels()->slice(s, e);
  return Axel(std::move(out_regs), std::move(out_labels));
}

Axel Axel::sort_depth(bool ascending, bool nulls_last) const {
  std::vector<std::int64_t> order(static_cast<std::size_t>(depth()));
  std::iota(order.begin(), order.end(), 0);
  if (labels().has_value()) {
    const auto label_state = detail::slot_state(*labels());
    PLUSS_CHECK(label_state != detail::CellKind::Mixed,
                "Axel::sort_depth: mixed depth labels require an explicit common kind");
    if (label_state != detail::CellKind::Empty && label_state != detail::CellKind::Null) {
      const auto typed = labels()->tabelize();
      std::stable_sort(order.begin(), order.end(), [&](std::int64_t a, std::int64_t b) {
        const auto cmp = pluss::table::detail::compare_rows(typed, a, b, nulls_last);
        return ascending ? cmp < 0 : cmp > 0;
      });
    }
  } else if (!ascending) {
    std::reverse(order.begin(), order.end());
  }
  std::vector<Registry> out;
  out.reserve(order.size());
  for (auto i : order) out.push_back(registries()[static_cast<std::size_t>(i)]);
  return Axel(std::move(out), labels().has_value()
                                  ? std::optional<Slot>(labels()->take(order)) : std::nullopt);
}

Axel Axel::relabel_depth(const Slot& new_labels) const {
  PLUSS_CHECK(new_labels.defined(), "Axel::relabel_depth: labels are undefined");
  return Axel(registries(), new_labels);
}

Axel Axel::align_depth(const Slot& new_labels) const {
  PLUSS_CHECK(labels().has_value(), "Axel::align_depth: current axel has no depth labels");
  PLUSS_CHECK(new_labels.defined(), "Axel::align_depth: labels are undefined");
  std::unordered_map<std::string, std::int64_t> positions;
  positions.reserve(static_cast<std::size_t>(depth()));
  for (std::int64_t i = 0; i < depth(); ++i)
    positions.emplace(depth_label_key(depth_label_at(*labels(), i)), i);
  std::vector<Registry> out;
  out.reserve(static_cast<std::size_t>(new_labels.size()));
  for (std::int64_t i = 0; i < new_labels.size(); ++i) {
    const auto key = depth_label_key(depth_label_at(new_labels, i));
    const auto it = positions.find(key);
    PLUSS_CHECK(it != positions.end(), "Axel::align_depth: label not found '" + key + "'");
    out.push_back(registries()[static_cast<std::size_t>(it->second)]);
  }
  return Axel(std::move(out), new_labels);
}

AxelLabelAccessor::AxelLabelAccessor(Axel axel) : axel_(std::move(axel)) {}

bool AxelLabelAccessor::has() const { return axel_.labels().has_value(); }

Slot AxelLabelAccessor::values() const {
  if (has()) return *axel_.labels();
  return positional_depth_labels(axel_.depth());
}

Axel AxelLabelAccessor::set(const Slot& new_labels) const { return axel_.relabel_depth(new_labels); }
Axel AxelLabelAccessor::range() const {
  return set(positional_depth_labels(axel_.depth()));
}
Axel AxelLabelAccessor::reset() const { return Axel(axel_.registries()); }
Axel AxelLabelAccessor::sort(bool ascending, bool nulls_last) const {
  return axel_.sort_depth(ascending, nulls_last);
}
Axel AxelLabelAccessor::align(const Slot& new_labels) const { return axel_.align_depth(new_labels); }

Axel Axel::map_registries(const std::function<Registry(const Registry&)>& fn) const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Axel::map_registries: fn is empty");
  const auto& source = impl_ref_();
  std::vector<Registry> out;
  out.reserve(source.registries_.size());
  for (const auto& registry : source.registries_) {
    auto r = fn(registry);
    PLUSS_CHECK(r.defined(), "Axel::map_registries: function returned undefined Registry");
    out.push_back(std::move(r));
  }
  return Axel(std::move(out), source.labels_);
}

Axel Axel::map(const std::function<SlotValue(const SlotValue&)>& fn) const {
  PLUSS_CHECK(static_cast<bool>(fn), "Axel::map: callback is empty");
  return map_registries([&](const Registry& registry) {
    return registry.map([&](const Slot& slot) { return slot.map(fn); });
  });
}

Axel Axel::flow(const std::function<Axel(const Axel&)>& fn) const {
  PLUSS_CHECK(static_cast<bool>(fn), "Axel::flow: callback is empty");
  auto result = fn(*this);
  PLUSS_CHECK(result.defined(), "Axel::flow: callback returned an undefined Axel");
  return result;
}

Registry Axel::aggregate_depth(
    const std::function<Registry(const std::vector<Registry>&)>& fn) const {
  PLUSS_CHECK(defined(), "Axel::aggregate_depth: axel undefined");
  PLUSS_CHECK(static_cast<bool>(fn), "Axel::aggregate_depth: reducer function is empty");
  auto result = fn(registries());
  PLUSS_CHECK(result.defined(), "Axel::aggregate_depth: reducer returned undefined Registry");
  return result;
}

namespace {
enum class AxelDepthOp : std::uint8_t { Sum, Mean, Min, Max, Var, Std };

Registry reduce_axel_depth_(const Axel& axel, const AxelDepthReduceOptions& options,
                            AxelDepthOp op) {
  PLUSS_CHECK(axel.defined(), "Axel depth reduction: axel undefined");
  PLUSS_CHECK(!axel.empty(), "Axel depth reduction: no registries");
  PLUSS_CHECK(options.states.axis == Axis::Field,
              "Axel depth reduction: states axis must be Field");

  const auto& slices = axel.registries();
  std::vector<std::vector<detail::RegistryField>> by_depth;
  std::vector<std::unordered_map<std::string, std::size_t>> positions;
  by_depth.reserve(slices.size());
  positions.reserve(slices.size());
  for (const auto& slice : slices) {
    auto fields = detail::RegistryAccess::fields(slice);
    std::unordered_map<std::string, std::size_t> at;
    at.reserve(fields.size());
    for (std::size_t i = 0; i < fields.size(); ++i) at.emplace(fields[i].name, i);
    by_depth.push_back(std::move(fields));
    positions.push_back(std::move(at));
  }

  std::vector<std::string> names;
  if (options.fields == AxelFieldDomain::Right) {
    for (const auto& field : by_depth.back()) names.push_back(field.name);
  } else {
    for (const auto& field : by_depth.front()) names.push_back(field.name);
  }
  if (options.fields == AxelFieldDomain::Outer) {
    std::unordered_set<std::string> seen(names.begin(), names.end());
    for (std::size_t d = 1; d < by_depth.size(); ++d) {
      for (const auto& field : by_depth[d]) {
        if (seen.insert(field.name).second) names.push_back(field.name);
      }
    }
  } else if (options.fields == AxelFieldDomain::Inner) {
    names.erase(std::remove_if(names.begin(), names.end(), [&](const std::string& name) {
      return std::any_of(positions.begin() + 1, positions.end(),
                         [&](const auto& at) { return !at.contains(name); });
    }), names.end());
  } else if (options.fields == AxelFieldDomain::Strict) {
    for (std::size_t d = 1; d < by_depth.size(); ++d) {
      PLUSS_CHECK(by_depth[d].size() == names.size(),
                  "Axel depth reduction: strict field alignment requires identical fields and order");
      for (std::size_t i = 0; i < names.size(); ++i) {
        PLUSS_CHECK(by_depth[d][i].name == names[i],
                    "Axel depth reduction: strict field alignment requires identical fields and order");
      }
    }
  }

  std::vector<detail::RegistryField> result;
  result.reserve(names.size());
  for (const auto& name : names) {
    std::vector<detail::RegistryField> across_depth;
    across_depth.reserve(slices.size());
    std::size_t labeled = 0;
    for (std::size_t d = 0; d < slices.size(); ++d) {
      const auto it = positions[d].find(name);
      if (it == positions[d].end()) continue;
      const auto& source = by_depth[d][it->second];
      if (source.label) ++labeled;
      across_depth.push_back({"depth_" + std::to_string(d), source.slot, source.label});
    }
    PLUSS_CHECK(!across_depth.empty(),
                "Axel depth reduction: selected field has no observations");
    const auto count = across_depth.size();
    auto matching = options.matching;
    if (matching == AxelDepthMatching::Auto) {
      PLUSS_CHECK(labeled == 0 || labeled == count,
                  "Axel depth reduction: some slices label field '" + name +
                      "' and others do not; choose Position or Label explicitly");
      matching = labeled ? AxelDepthMatching::Label : AxelDepthMatching::Position;
    }
    PLUSS_CHECK(matching != AxelDepthMatching::Label || labeled == count,
                "Axel depth reduction: label matching requires labels on every participating slice");

    auto depth_registry = detail::RegistryAccess::make(std::move(across_depth), Registry{});
    auto numeric = detail::RegistryAccess::numeric_catalog(
        depth_registry, "Axel depth reduction", options.states.kinds,
        options.states.ragged, true, false);
    pluss::kindle::CatalogReduceOptions reduce;
    reduce.axis = pluss::kindle::Axis::Key;
    reduce.align_by = matching == AxelDepthMatching::Label
                          ? pluss::kindle::AlignBy::Label : pluss::kindle::AlignBy::Pos;
    reduce.skipnull = options.states.skipnull;
    reduce.unbiased = options.states.unbiased;
    reduce.ragged = options.states.ragged;
    pluss::kindle::Stream reduced;
    switch (op) {
      case AxelDepthOp::Sum: reduced = numeric.sum(reduce); break;
      case AxelDepthOp::Mean: reduced = numeric.mean(reduce); break;
      case AxelDepthOp::Min: reduced = numeric.min(reduce); break;
      case AxelDepthOp::Max: reduced = numeric.max(reduce); break;
      case AxelDepthOp::Var: reduced = numeric.var(reduce); break;
      case AxelDepthOp::Std: reduced = numeric.std(reduce); break;
    }
    result.push_back({name, detail::RegistryAccess::slot(reduced), reduced.label()});
  }
  return detail::RegistryAccess::make(std::move(result), Registry{});
}
} // namespace

Registry Axel::sum_depth(const AxelDepthReduceOptions& options) const {
  return reduce_axel_depth_(*this, options, AxelDepthOp::Sum);
}
Registry Axel::mean_depth(const AxelDepthReduceOptions& options) const {
  return reduce_axel_depth_(*this, options, AxelDepthOp::Mean);
}
Registry Axel::min_depth(const AxelDepthReduceOptions& options) const {
  return reduce_axel_depth_(*this, options, AxelDepthOp::Min);
}
Registry Axel::max_depth(const AxelDepthReduceOptions& options) const {
  return reduce_axel_depth_(*this, options, AxelDepthOp::Max);
}
Registry Axel::var_depth(const AxelDepthReduceOptions& options) const {
  return reduce_axel_depth_(*this, options, AxelDepthOp::Var);
}
Registry Axel::std_depth(const AxelDepthReduceOptions& options) const {
  return reduce_axel_depth_(*this, options, AxelDepthOp::Std);
}

Axel Axel::drop(std::span<const std::string_view> fields) const {
  return map_registries([&](const Registry& reg) { return reg.drop(fields); });
}

Axel Axel::drop(std::initializer_list<std::string_view> fields) const {
  return drop(std::span<const std::string_view>(fields.begin(), fields.size()));
}

Axel Axel::rename(std::initializer_list<std::pair<std::string_view, std::string_view>> mapping) const {
  return map_registries([&](const Registry& reg) { return reg.rename(mapping); });
}

Axel Axel::rename(std::string_view from, std::string_view to) const {
  return map_registries([&](const Registry& reg) { return reg.rename(from, to); });
}

bool Axel::has(std::string_view field) const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  for (const auto& registry : registries()) {
    if (registry.contains(field)) return true;
  }
  return false;
}

Axel Axel::isnull() const {
  return map_registries([](const Registry& reg) { return reg.isnull(); });
}

Axel Axel::notnull() const {
  return map_registries([](const Registry& reg) { return reg.notnull(); });
}

Axel Axel::invalid() const {
  return map_registries([](const Registry& reg) { return reg.invalid(); });
}

Axel Axel::fillnull(double value) const {
  return map_registries([&](const Registry& reg) { return reg.fillnull(value); });
}

Axel Axel::fillnull(std::string_view value) const {
  return map_registries([&](const Registry& reg) { return reg.fillnull(value); });
}

Axel Axel::fillnull(const pluss::Timeline& value) const {
  return map_registries([&](const Registry& reg) { return reg.fillnull(value); });
}

Axel Axel::fillnull(const pluss::Duration& value) const {
  return map_registries([&](const Registry& reg) { return reg.fillnull(value); });
}

Axel Axel::dropnull() const {
  return map_registries([](const Registry& reg) { return reg.dropnull(); });
}

Axel Axel::ffill() const {
  return map_registries([](const Registry& reg) { return reg.ffill(); });
}

Axel Axel::bfill() const {
  return map_registries([](const Registry& reg) { return reg.bfill(); });
}

Axel Axel::isnan() const {
  return map_registries([](const Registry& reg) { return reg.isnan(); });
}

Axel Axel::notnan() const {
  return map_registries([](const Registry& reg) { return reg.notnan(); });
}

Axel Axel::isinf() const {
  return map_registries([](const Registry& reg) { return reg.isinf(); });
}

Axel Axel::isposinf() const {
  return map_registries([](const Registry& reg) { return reg.isposinf(); });
}

Axel Axel::isneginf() const {
  return map_registries([](const Registry& reg) { return reg.isneginf(); });
}

Axel Axel::notinf() const {
  return map_registries([](const Registry& reg) { return reg.notinf(); });
}

Axel Axel::dropnan() const {
  return map_registries([](const Registry& reg) { return reg.dropnan(); });
}

Axel Axel::dropinvalid() const {
  return map_registries([](const Registry& reg) { return reg.dropinvalid(); });
}

Axel Axel::dropinf() const {
  return map_registries([](const Registry& reg) { return reg.dropinf(); });
}

Axel Axel::dropposinf() const {
  return map_registries([](const Registry& reg) { return reg.dropposinf(); });
}

Axel Axel::dropneginf() const {
  return map_registries([](const Registry& reg) { return reg.dropneginf(); });
}

Axel Axel::fillnan(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillnan");
  return map_registries([&](const Registry& reg) { return reg.fillnan(value); });
}

Axel Axel::fillinvalid(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillinvalid");
  return map_registries([&](const Registry& reg) { return reg.fillinvalid(value); });
}

Axel Axel::fillinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillinf");
  return map_registries([&](const Registry& reg) { return reg.fillinf(value); });
}

Axel Axel::fillposinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillposinf");
  return map_registries([&](const Registry& reg) { return reg.fillposinf(value); });
}

Axel Axel::fillneginf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillneginf");
  return map_registries([&](const Registry& reg) { return reg.fillneginf(value); });
}

Axel Axel::distinct(pluss::kindle::DistinctOptions options) const {
  return map_registries([&](const Registry& reg) { return reg.distinct(options); });
}

Axel Axel::freq(pluss::kindle::FreqOptions options) const {
  return map_registries([&](const Registry& reg) { return reg.freq(options); });
}

Axel Axel::ndistinct(pluss::kindle::DistinctOptions options) const {
  return map_registries([&](const Registry& reg) { return reg.ndistinct(options); });
}

Axel Axel::concat_depth(const Axel& other) const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  PLUSS_CHECK(other.defined(), "Axel::concat_depth: other axel undefined");
  const auto& left = registries();
  const auto& right = other.registries();
  std::vector<Registry> out;
  out.reserve(left.size() + right.size());
  out.insert(out.end(), left.begin(), left.end());
  out.insert(out.end(), right.begin(), right.end());

  std::optional<Slot> merged_labels = std::nullopt;
  if (labels().has_value() && other.labels().has_value()) {
    merged_labels = labels()->concat(*other.labels());
  }
  return Axel(std::move(out), std::move(merged_labels));
}

pluss::kindle::Archive Axel::kindelize() const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  const auto& source = registries();
  std::vector<pluss::kindle::Catalog> out;
  out.reserve(source.size());
  for (const auto& registry : source) {
    out.push_back(registry.kindelize());
  }
  std::optional<pluss::kindle::Stream> depth_labels = std::nullopt;
  if (labels().has_value()) depth_labels = labels()->kindelize();
  return pluss::kindle::Archive(std::move(out), std::move(depth_labels));
}

pluss::table::Atlas Axel::tabelize() const {
  return tabelize(pluss::kindle::TabelizePolicy{});
}

pluss::table::Atlas Axel::tabelize(const pluss::kindle::TabelizePolicy& policy) const {
  PLUSS_CHECK(defined(), "Axel::tabelize: axel undefined");
  std::vector<pluss::table::DataFrame> frames;
  frames.reserve(static_cast<std::size_t>(depth()));
  for (const auto& current : registries()) {
    frames.push_back(current.tabelize(policy));
  }
  std::optional<pluss::table::Shelf> depth_labels;
  if (labels().has_value()) depth_labels = labels()->tabelize();
  return pluss::table::Atlas(std::move(frames), std::move(depth_labels));
}

// An Axel of this one registry (Catalog::unsqueeze gives an Archive of this one catalog).
Axel Registry::unsqueeze() const {
  PLUSS_CHECK(defined(), "Registry::unsqueeze: undefined handle");
  return Axel(std::vector<Registry>{*this});
}

Axel Registry::unsqueeze(const Slot& depth_labels) const {
  PLUSS_CHECK(defined(), "Registry::unsqueeze: undefined handle");
  PLUSS_CHECK(depth_labels.defined(), "Registry::unsqueeze: depth labels are undefined");
  PLUSS_CHECK(depth_labels.size() == 1, "Registry::unsqueeze: depth labels must have size 1");
  return Axel(std::vector<Registry>{*this}, depth_labels);
}
