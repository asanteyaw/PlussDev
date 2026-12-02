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

bool Axel::empty() const { return depth() == 0; }

Axel Axel::fields(std::span<const std::string_view> keys_sel) const {
  const auto names = normalize_names(keys_sel);
  PLUSS_CHECK(!names.empty(), "Axel::fields: at least one field is required");
  return map([&](const Registry& reg) { return reg.fields(names); });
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
  PLUSS_CHECK(i >= 0 && i < depth(), "Axel::registry: index out of bounds");
  return impl_ref_().registries_[static_cast<std::size_t>(i)];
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
  std::vector<Registry> out_regs;
  out_regs.reserve(static_cast<std::size_t>(e - s));
  for (std::int64_t i = s; i < e; ++i) out_regs.push_back(registry(i));

  std::optional<Slot> out_labels = std::nullopt;
  if (labels().has_value()) out_labels = labels()->slice(s, e);
  return Axel(std::move(out_regs), std::move(out_labels));
}

Axel Axel::map(const std::function<Registry(const Registry&)>& fn) const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Axel::map: fn is empty");
  std::vector<Registry> out;
  out.reserve(static_cast<std::size_t>(depth()));
  for (std::int64_t i = 0; i < depth(); ++i) {
    auto r = fn(registry(i));
    PLUSS_CHECK(r.defined(), "Axel::map: function returned undefined Registry");
    out.push_back(std::move(r));
  }
  return Axel(std::move(out), labels());
}

Registry Axel::aggregate_depth(
    const std::function<Registry(const std::vector<Registry>&)>& fn) const {
  PLUSS_CHECK(defined(), "Axel::aggregate_depth: axel undefined");
  PLUSS_CHECK(static_cast<bool>(fn), "Axel::aggregate_depth: reducer function is empty");
  auto result = fn(registries());
  PLUSS_CHECK(result.defined(), "Axel::aggregate_depth: reducer returned undefined Registry");
  return result;
}

Axel Axel::drop(std::span<const std::string_view> fields) const {
  return map([&](const Registry& reg) { return reg.drop(fields); });
}

Axel Axel::drop(std::initializer_list<std::string_view> fields) const {
  return drop(std::span<const std::string_view>(fields.begin(), fields.size()));
}

Axel Axel::rename(std::initializer_list<std::pair<std::string_view, std::string_view>> mapping) const {
  return map([&](const Registry& reg) { return reg.rename(mapping); });
}

Axel Axel::rename(std::string_view from, std::string_view to) const {
  return map([&](const Registry& reg) { return reg.rename(from, to); });
}

bool Axel::has(std::string_view field) const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  for (std::int64_t i = 0; i < depth(); ++i) {
    if (registry(i).contains(field)) return true;
  }
  return false;
}

Axel Axel::isnull() const {
  return map([](const Registry& reg) { return reg.isnull(); });
}

Axel Axel::notnull() const {
  return map([](const Registry& reg) { return reg.notnull(); });
}

Axel Axel::invalid() const {
  return map([](const Registry& reg) { return reg.invalid(); });
}

Axel Axel::fillnull(double value) const {
  return map([&](const Registry& reg) { return reg.fillnull(value); });
}

Axel Axel::fillnull(std::string_view value) const {
  return map([&](const Registry& reg) { return reg.fillnull(value); });
}

Axel Axel::fillnull(const pluss::Timeline& value) const {
  return map([&](const Registry& reg) { return reg.fillnull(value); });
}

Axel Axel::fillnull(const pluss::Duration& value) const {
  return map([&](const Registry& reg) { return reg.fillnull(value); });
}

Axel Axel::dropnull() const {
  return map([](const Registry& reg) { return reg.dropnull(); });
}

Axel Axel::isnan() const {
  return map([](const Registry& reg) { return reg.isnan(); });
}

Axel Axel::notnan() const {
  return map([](const Registry& reg) { return reg.notnan(); });
}

Axel Axel::isinf() const {
  return map([](const Registry& reg) { return reg.isinf(); });
}

Axel Axel::isposinf() const {
  return map([](const Registry& reg) { return reg.isposinf(); });
}

Axel Axel::isneginf() const {
  return map([](const Registry& reg) { return reg.isneginf(); });
}

Axel Axel::notinf() const {
  return map([](const Registry& reg) { return reg.notinf(); });
}

Axel Axel::dropnan() const {
  return map([](const Registry& reg) { return reg.dropnan(); });
}

Axel Axel::dropinvalid() const {
  return map([](const Registry& reg) { return reg.dropinvalid(); });
}

Axel Axel::dropinf() const {
  return map([](const Registry& reg) { return reg.dropinf(); });
}

Axel Axel::dropposinf() const {
  return map([](const Registry& reg) { return reg.dropposinf(); });
}

Axel Axel::dropneginf() const {
  return map([](const Registry& reg) { return reg.dropneginf(); });
}

Axel Axel::fillnan(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillnan");
  return map([&](const Registry& reg) { return reg.fillnan(value); });
}

Axel Axel::fillinvalid(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillinvalid");
  return map([&](const Registry& reg) { return reg.fillinvalid(value); });
}

Axel Axel::fillinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillinf");
  return map([&](const Registry& reg) { return reg.fillinf(value); });
}

Axel Axel::fillposinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillposinf");
  return map([&](const Registry& reg) { return reg.fillposinf(value); });
}

Axel Axel::fillneginf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Axel::fillneginf");
  return map([&](const Registry& reg) { return reg.fillneginf(value); });
}

Axel Axel::distinct(pluss::kindle::DistinctOptions options) const {
  return map([&](const Registry& reg) { return reg.distinct(options); });
}

Axel Axel::freq(pluss::kindle::FreqOptions options) const {
  return map([&](const Registry& reg) { return reg.freq(options); });
}

Axel Axel::ndistinct(pluss::kindle::DistinctOptions options) const {
  return map([&](const Registry& reg) { return reg.ndistinct(options); });
}

Axel Axel::concat_depth(const Axel& other) const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  PLUSS_CHECK(other.defined(), "Axel::concat_depth: other axel undefined");
  std::vector<Registry> out;
  out.reserve(static_cast<std::size_t>(depth() + other.depth()));
  for (std::int64_t i = 0; i < depth(); ++i) out.push_back(registry(i));
  for (std::int64_t i = 0; i < other.depth(); ++i) out.push_back(other.registry(i));

  std::optional<Slot> merged_labels = std::nullopt;
  if (labels().has_value() && other.labels().has_value()) {
    merged_labels = labels()->concat(*other.labels());
  }
  return Axel(std::move(out), std::move(merged_labels));
}

pluss::kindle::Archive Axel::kindelize() const {
  PLUSS_CHECK(defined(), "Axel: undefined handle");
  std::vector<pluss::kindle::Catalog> out;
  out.reserve(static_cast<std::size_t>(depth()));
  for (std::int64_t i = 0; i < depth(); ++i) {
    out.push_back(registry(i).kindelize());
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
