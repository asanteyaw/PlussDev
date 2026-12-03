// Native Axel snapshots are distinct from the descriptive to_json() view.
// The framing and policy bookkeeping live here; Pluss scalar payloads reuse
// their own versioned serializer instead of duplicating numeric and text codecs.
namespace {

constexpr std::string_view kAxelMagic = "PLAXEL01";
constexpr std::uint64_t kMaxItems = 100'000'000;
constexpr std::uint64_t kMaxText = 1ULL << 30;

class AxelWriter {
public:
  explicit AxelWriter(std::ostream& out) : out_(out) {}
  void byte(std::uint8_t v) { out_.put(static_cast<char>(v)); check(); }
  void number(std::uint64_t v) {
    for (int i = 0; i < 8; ++i) byte(static_cast<std::uint8_t>(v >> (8 * i)));
  }
  void text(std::string_view s) {
    number(s.size());
    out_.write(s.data(), static_cast<std::streamsize>(s.size()));
    check();
  }
  void bytes(std::span<const std::byte> data) {
    number(data.size());
    out_.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    check();
  }
  std::ostream& stream() { return out_; }
private:
  void check() { PLUSS_CHECK(out_.good(), "Axel::save: write failed"); }
  std::ostream& out_;
};

class AxelReader {
public:
  explicit AxelReader(std::istream& in) : in_(in) {}
  std::uint8_t byte() {
    const int c = in_.get();
    PLUSS_CHECK(c != std::char_traits<char>::eof(), "Axel::load: truncated snapshot");
    return static_cast<std::uint8_t>(c);
  }
  std::uint64_t number() {
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v |= std::uint64_t(byte()) << (8 * i);
    return v;
  }
  std::uint64_t count() {
    const auto n = number();
    PLUSS_CHECK(n <= kMaxItems, "Axel::load: snapshot count exceeds limit");
    return n;
  }
  std::string text() {
    const auto n = number();
    PLUSS_CHECK(n <= kMaxText, "Axel::load: snapshot text exceeds limit");
    std::string s(static_cast<std::size_t>(n), '\0');
    in_.read(s.data(), static_cast<std::streamsize>(s.size()));
    PLUSS_CHECK(in_.good(), "Axel::load: truncated snapshot text");
    return s;
  }
  std::vector<std::byte> bytes() {
    const auto n = count();
    std::vector<std::byte> data(static_cast<std::size_t>(n));
    in_.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    PLUSS_CHECK(in_.good(), "Axel::load: truncated numeric buffer");
    return data;
  }
  bool flag() {
    const auto v = byte();
    PLUSS_CHECK(v <= 1, "Axel::load: invalid snapshot flag");
    return v != 0;
  }
  std::istream& stream() { return in_; }
private:
  std::istream& in_;
};

void write_cell(AxelWriter& w, const detail::SlotCell& cell) {
  std::visit([&](const auto& v) {
    using T = std::decay_t<decltype(v)>;
    if constexpr (std::is_same_v<T, std::monostate>) {
      w.byte(0);
    } else if constexpr (std::is_same_v<T, pluss::Series>) {
      w.byte(1); pluss::io::save(v, w.stream());
    } else if constexpr (std::is_same_v<T, pluss::Note>) {
      w.byte(2); pluss::io::save(v, w.stream());
    } else if constexpr (std::is_same_v<T, pluss::Timeline>) {
      w.byte(3); pluss::io::save(v, w.stream());
    } else if constexpr (std::is_same_v<T, pluss::Duration>) {
      w.byte(4); w.number(static_cast<std::uint64_t>(v.host().at(0)));
    }
  }, cell);
}

detail::SlotCell read_cell(AxelReader& r) {
  switch (r.byte()) {
    case 0: return std::monostate{};
    case 1: return pluss::io::load<pluss::Series>(r.stream());
    case 2: return pluss::io::load<pluss::Note>(r.stream());
    case 3: return pluss::io::load<pluss::Timeline>(r.stream());
    case 4: return pluss::duration::nanos(std::vector<std::int64_t>{static_cast<std::int64_t>(r.number())}, {1});
    default: PLUSS_FAIL("Axel::load: unknown cell kind");
  }
}

void write_packed_shelf(AxelWriter& w, const pluss::table::Shelf& shelf) {
  w.byte(static_cast<std::uint8_t>(shelf.kind()));
  switch (shelf.kind()) {
    case pluss::table::ShelfKind::Series: pluss::io::save(shelf.as_series(), w.stream()); break;
    case pluss::table::ShelfKind::Note: pluss::io::save(shelf.as_note(), w.stream()); break;
    case pluss::table::ShelfKind::Timeline: pluss::io::save(shelf.as_timeline(), w.stream()); break;
    case pluss::table::ShelfKind::Duration: {
      const auto values = shelf.as_duration().host();
      w.number(values.size());
      for (auto value : values) w.number(static_cast<std::uint64_t>(value));
      break;
    }
  }
  const auto& mask = pluss::table::detail::validity_mask(shelf);
  w.byte(mask.has_value());
  if (mask) pluss::io::save(*mask, w.stream());
}

pluss::table::Shelf read_packed_shelf(AxelReader& r) {
  const auto kind = r.byte();
  PLUSS_CHECK(kind <= static_cast<std::uint8_t>(pluss::table::ShelfKind::Duration),
              "Axel::load: invalid column kind");
  std::optional<pluss::Series> mask;
  switch (static_cast<pluss::table::ShelfKind>(kind)) {
    case pluss::table::ShelfKind::Series: {
      auto data = pluss::io::load<pluss::Series>(r.stream());
      if (r.flag()) mask = pluss::io::load<pluss::Series>(r.stream());
      return pluss::table::Shelf(data, mask);
    }
    case pluss::table::ShelfKind::Note: {
      auto data = pluss::io::load<pluss::Note>(r.stream());
      if (r.flag()) mask = pluss::io::load<pluss::Series>(r.stream());
      return pluss::table::Shelf(data, mask);
    }
    case pluss::table::ShelfKind::Timeline: {
      auto data = pluss::io::load<pluss::Timeline>(r.stream());
      if (r.flag()) mask = pluss::io::load<pluss::Series>(r.stream());
      return pluss::table::Shelf(data, mask);
    }
    case pluss::table::ShelfKind::Duration: {
      std::vector<std::int64_t> values;
      for (auto n = r.count(); n > 0; --n) values.push_back(static_cast<std::int64_t>(r.number()));
      if (r.flag()) mask = pluss::io::load<pluss::Series>(r.stream());
      return pluss::table::Shelf(pluss::duration::nanos(values), mask);
    }
  }
  PLUSS_FAIL("Axel::load: invalid column kind");
}

void write_slot(AxelWriter& w, const Slot& slot) {
  PLUSS_CHECK(slot.defined(), "Axel::save: undefined slot");
  if (detail::RegistryAccess::typed(slot) && slot.size() >= 32) {
    w.byte(1);
    write_packed_shelf(w, slot.tabelize());
    return;
  }
  if (auto view = detail::slot_packed_view(slot)) {
    PLUSS_CHECK(std::endian::native == std::endian::little, "Axel::save: packed values require a little-endian host");
    w.byte(2);
    w.number(view->refs.size());
    for (const auto ref : view->refs) w.number(ref);
    for (const auto buffer : view->numeric) w.bytes(buffer);
    w.number(view->text.size());
    for (const auto& value : view->text) w.text(value);
    w.number(view->timestamps.size());
    for (const auto& [tick, zone] : view->timestamps) { w.number(static_cast<std::uint64_t>(tick)); w.text(zone); }
    w.number(view->durations.size());
    for (const auto value : view->durations) w.number(static_cast<std::uint64_t>(value));
    w.number(view->fallback.size());
    for (const auto& value : view->fallback) write_cell(w, value);
    return;
  }
  w.byte(0);
  w.number(static_cast<std::uint64_t>(slot.size()));
  for (const auto& cell : detail::slot_cells(slot)) write_cell(w, cell);
}

Slot read_slot(AxelReader& r) {
  const auto format = r.byte();
  if (format == 1) return Slot::from_shelf(read_packed_shelf(r));
  if (format == 2) {
    PLUSS_CHECK(std::endian::native == std::endian::little, "Axel::load: packed values require a little-endian host");
    detail::PackedSlotSnapshot data;
    const auto size = r.count();
    data.refs.reserve(static_cast<std::size_t>(size));
    for (std::uint64_t i = 0; i < size; ++i) data.refs.push_back(r.number());
    for (auto& buffer : data.numeric) buffer = r.bytes();
    for (auto n = r.count(); n > 0; --n) data.text.push_back(r.text());
    for (auto n = r.count(); n > 0; --n)
      data.timestamps.emplace_back(static_cast<std::int64_t>(r.number()), r.text());
    for (auto n = r.count(); n > 0; --n) data.durations.push_back(static_cast<std::int64_t>(r.number()));
    for (auto n = r.count(); n > 0; --n) data.fallback.push_back(read_cell(r));
    return detail::make_packed_slot(std::move(data));
  }
  PLUSS_CHECK(format == 0, "Axel::load: invalid slot storage format");
  const auto n = r.count();
  std::vector<detail::SlotCell> cells;
  cells.reserve(static_cast<std::size_t>(n));
  for (std::uint64_t i = 0; i < n; ++i) cells.push_back(read_cell(r));
  return detail::make_slot(std::move(cells));
}

void write_shelf(AxelWriter& w, const pluss::table::Shelf& shelf) {
  write_packed_shelf(w, shelf);
}

pluss::table::Shelf read_shelf(AxelReader& r) {
  return read_packed_shelf(r);
}

void write_fill(AxelWriter& w, const pluss::mic::FillValue& fill) {
  w.byte(static_cast<std::uint8_t>(fill.kind()));
  fill.dispatch([&](const auto& v) {
    using T = std::decay_t<decltype(v)>;
    if constexpr (std::is_same_v<T, double>) {
      static_assert(sizeof(double) == sizeof(std::uint64_t));
      w.number(std::bit_cast<std::uint64_t>(v));
    } else if constexpr (std::is_same_v<T, std::string_view>) {
      w.text(v);
    } else if constexpr (std::is_same_v<T, pluss::Timeline>) {
      pluss::io::save(v, w.stream());
    } else if constexpr (std::is_same_v<T, pluss::Duration>) {
      w.number(static_cast<std::uint64_t>(v.host().at(0)));
    }
  });
}

pluss::mic::FillValue read_fill(AxelReader& r) {
  switch (r.byte()) {
    case 0: return pluss::mic::FillValue(std::bit_cast<double>(r.number()));
    case 1: return pluss::mic::FillValue(r.text());
    case 2: return pluss::mic::FillValue(pluss::io::load<pluss::Timeline>(r.stream()));
    case 3: return pluss::mic::FillValue(pluss::duration::nanos(static_cast<std::int64_t>(r.number())));
    default: PLUSS_FAIL("Axel::load: invalid fill kind");
  }
}

void write_ragged(AxelWriter& w, const pluss::mic::Policy::Ragged& p) {
  w.byte(static_cast<std::uint8_t>(p.domain));
  w.byte(static_cast<std::uint8_t>(p.alignment));
  w.byte(static_cast<std::uint8_t>(p.absent));
  w.byte(static_cast<std::uint8_t>(p.nulls));
  w.byte(static_cast<std::uint8_t>(p.materialize));
  w.byte(static_cast<std::uint8_t>(p.loss));
  w.number(static_cast<std::uint64_t>(p.min_support));
  w.byte(p.fill.has_value());
  if (p.fill) write_fill(w, *p.fill);
  w.number(p.fills.size());
  for (const auto& [key, fill] : p.fills) { w.text(key); write_fill(w, fill); }
  w.byte(p.anchor_stream.has_value());
  if (p.anchor_stream) w.text(*p.anchor_stream);
}

pluss::mic::Policy::Ragged read_ragged(AxelReader& r) {
  pluss::mic::Policy::Ragged p;
  p.domain = static_cast<pluss::mic::Policy::Domain>(r.byte());
  p.alignment = static_cast<pluss::mic::Policy::Matching>(r.byte());
  p.absent = static_cast<pluss::mic::Policy::Absent>(r.byte());
  p.nulls = static_cast<pluss::mic::Policy::Nulls>(r.byte());
  p.materialize = static_cast<pluss::mic::Policy::Materialize>(r.byte());
  p.loss = static_cast<pluss::mic::Policy::Loss>(r.byte());
  p.min_support = static_cast<std::int64_t>(r.number());
  if (r.flag()) p.fill = read_fill(r);
  for (auto n = r.count(); n > 0; --n) {
    auto key = r.text();
    PLUSS_CHECK(p.fills.emplace(std::move(key), read_fill(r)).second, "Axel::load: duplicate fill key");
  }
  if (r.flag()) p.anchor_stream = r.text();
  p.validate("Axel::load");
  return p;
}

void write_kinds(AxelWriter& w, const Policy::Kinds& p) {
  w.byte(static_cast<std::uint8_t>(p.mixed));
  w.byte(static_cast<std::uint8_t>(p.kind));
  w.byte(static_cast<std::uint8_t>(p.others));
  w.number(p.order.size());
  for (auto kind : p.order) w.byte(static_cast<std::uint8_t>(kind));
}

Policy::Kinds read_kinds(AxelReader& r) {
  Policy::Kinds p;
  p.mixed = static_cast<Policy::Mixed>(r.byte());
  p.kind = static_cast<SlotKind>(r.byte());
  p.others = static_cast<Policy::Others>(r.byte());
  for (auto n = r.count(); n > 0; --n) p.order.push_back(static_cast<SlotKind>(r.byte()));
  p.validate("Axel::load");
  return p;
}

void write_registry(AxelWriter& w, const Registry& registry) {
  PLUSS_CHECK(registry.defined(), "Axel::save: undefined registry");
  w.text(registry.title());
  const auto fields = detail::RegistryAccess::fields(registry);
  w.number(fields.size());
  for (const auto& f : fields) {
    w.text(f.name);
    write_slot(w, f.slot);
    w.byte(f.label.has_value());
    if (f.label) write_shelf(w, *f.label);
  }
  const auto ragged = registry.ragged();
  w.byte(ragged.has_value());
  if (ragged) write_ragged(w, *ragged);
  const auto kinds = registry.kinds();
  w.byte(kinds.has_value());
  if (kinds) write_kinds(w, *kinds);
  const auto levels = detail::RegistryAccess::levels(registry);
  w.byte(levels.has_value());
  if (levels) {
    w.text(levels->separator);
    w.number(levels->names.size());
    for (const auto& name : levels->names) w.text(name);
  }
}

Registry read_registry(AxelReader& r) {
  auto title = r.text();
  const auto n = r.count();
  std::vector<detail::RegistryField> fields;
  fields.reserve(static_cast<std::size_t>(n));
  for (std::uint64_t i = 0; i < n; ++i) {
    auto name = r.text();
    auto slot = read_slot(r);
    std::optional<pluss::table::Shelf> label;
    if (r.flag()) label = read_shelf(r);
    fields.push_back({std::move(name), std::move(slot), std::move(label)});
  }
  auto registry = detail::RegistryAccess::make(std::move(fields), Registry{}).title(std::move(title));
  if (r.flag()) registry = registry.ragged(read_ragged(r));
  if (r.flag()) registry = registry.kinds(read_kinds(r));
  if (r.flag()) {
    pluss::kindle::detail::LabelLevels levels;
    levels.separator = r.text();
    for (auto count = r.count(); count > 0; --count) levels.names.push_back(r.text());
    registry = detail::RegistryAccess::with_levels(std::move(registry), std::move(levels));
  }
  return registry;
}

} // namespace

void Axel::save(std::string_view filepath) const {
  PLUSS_CHECK(defined(), "Axel::save: axel undefined");
  PLUSS_CHECK(!filepath.empty(), "Axel::save: filepath cannot be empty");
  std::ofstream out(std::string(filepath), std::ios::binary | std::ios::trunc);
  PLUSS_CHECK(out.is_open(), "Axel::save: failed to open file '" + std::string(filepath) + "'");
  AxelWriter writer(out);
  writer.text(kAxelMagic);
  writer.number(registries().size());
  for (const auto& registry : registries()) write_registry(writer, registry);
  writer.byte(labels().has_value());
  if (labels()) write_slot(writer, *labels());
  out.flush();
  PLUSS_CHECK(out.good(), "Axel::save: flush failed");
}

Axel Axel::load(std::string_view filepath) {
  PLUSS_CHECK(!filepath.empty(), "Axel::load: filepath cannot be empty");
  std::ifstream in(std::string(filepath), std::ios::binary);
  PLUSS_CHECK(in.is_open(), "Axel::load: failed to open file '" + std::string(filepath) + "'");
  AxelReader reader(in);
  PLUSS_CHECK(reader.text() == kAxelMagic, "Axel::load: invalid snapshot or unsupported version");
  std::vector<Registry> registries;
  for (auto n = reader.count(); n > 0; --n) registries.push_back(read_registry(reader));
  std::optional<Slot> labels;
  if (reader.flag()) labels = read_slot(reader);
  PLUSS_CHECK(in.peek() == std::char_traits<char>::eof(), "Axel::load: trailing snapshot data");
  return Axel(std::move(registries), std::move(labels));
}
