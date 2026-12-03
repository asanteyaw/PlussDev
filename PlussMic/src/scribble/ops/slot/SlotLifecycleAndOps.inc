Slot::Slot() = default;
Slot::Slot(std::vector<Value> values)
    : impl_(pluss::msharp::make_intrusive<detail::SlotImpl>(std::move(values))) {}
std::vector<detail::SlotCell> Slot::cells_of(std::span<const SlotValue> cells) {
  std::vector<detail::SlotCell> out;
  out.reserve(cells.size());
  for (std::size_t i = 0; i < cells.size(); ++i) {
    PLUSS_CHECK(cells[i].defined(), pluss::tils::OutputEngine::format("Slot: cell {} is undefined", i));
    out.push_back(cells[i].cell());
  }
  return out;
}
Slot::Slot(const pluss::Series& data, std::optional<pluss::Series> validity_mask)
    : Slot(from_shelf(pluss::table::Shelf(data, std::move(validity_mask)))) {}
Slot::Slot(const pluss::Note& data, std::optional<pluss::Series> validity_mask)
    : Slot(from_shelf(pluss::table::Shelf(data, std::move(validity_mask)))) {}
Slot::Slot(const pluss::Timeline& data, std::optional<pluss::Series> validity_mask)
    : Slot(from_shelf(pluss::table::Shelf(data, std::move(validity_mask)))) {}
Slot::Slot(const pluss::Duration& data, std::optional<pluss::Series> validity_mask)
    : Slot(from_shelf(pluss::table::Shelf(data, std::move(validity_mask)))) {}
Slot::Slot(std::vector<SlotValue> cells) : Slot(cells_of(cells)) {}
Slot::Slot(std::initializer_list<SlotValue> cells)
    : Slot(cells_of(std::span<const SlotValue>(cells.begin(), cells.size()))) {}
Slot Slot::of(Value cell) { return Slot(std::vector<Value>{std::move(cell)}); }

namespace {
// One-value Series cell of `dtype` holding `value` (the shape every Slot number cell has).
template <typename T>
detail::SlotCell slot_number_cell(T value, pluss::codem::ScalarType dtype) {
  auto out = pluss::series::zeros({1}, dtype);
  *reinterpret_cast<T*>(out.raw_data()) = value;
  return out;
}

// Full ISO 8601 date or date-time: 2025-11-11, 2025-11-11T08:30, 2025-11-11 08:30:15.25Z, ...+01:00. Shorter forms
// ("2025", "11/11") are ordinary text.
bool mix_iso_time(std::string_view text) {
  static const std::regex iso(
      R"(^\d{4}-\d{2}-\d{2}([T ]\d{2}:\d{2}(:\d{2}(\.\d{1,9})?)?(Z|[+-]\d{2}:?\d{2})?)?$)");
  return std::regex_match(text.begin(), text.end(), iso);
}
}  // namespace

namespace detail {
SlotCell mix_cell(bool value) { return slot_number_cell(value, pluss::codem::ScalarType::Bool); }
SlotCell mix_cell(std::int8_t value) { return slot_number_cell(value, pluss::codem::ScalarType::Int8); }
SlotCell mix_cell(std::int16_t value) { return slot_number_cell(value, pluss::codem::ScalarType::Int16); }
SlotCell mix_cell(std::int32_t value) { return slot_number_cell(value, pluss::codem::ScalarType::Int32); }
SlotCell mix_cell(std::int64_t value) { return slot_number_cell(value, pluss::codem::ScalarType::Int64); }
SlotCell mix_cell(std::uint8_t value) { return slot_number_cell(value, pluss::codem::ScalarType::UInt8); }
SlotCell mix_cell(std::uint16_t value) { return slot_number_cell(value, pluss::codem::ScalarType::UInt16); }
SlotCell mix_cell(std::uint32_t value) { return slot_number_cell(value, pluss::codem::ScalarType::UInt32); }
SlotCell mix_cell(std::uint64_t value) { return slot_number_cell(value, pluss::codem::ScalarType::UInt64); }
SlotCell mix_cell(float value) { return slot_number_cell(value, pluss::codem::ScalarType::Float32); }
SlotCell mix_cell(double value) { return slot_number_cell(value, pluss::codem::ScalarType::Float64); }
// Text: an ISO 8601 date or date-time is a Timeline, an ISO 8601 duration a Duration (both read by their own
// factories), any other text a Note.
SlotCell mix_cell(std::string_view text) {
  const std::vector<std::string_view> one{text};
  if (mix_iso_time(text)) return pluss::timeline::make(one);
  if (pluss::codeh::detail::impl_duration_from_iso(text)) return pluss::duration::make(one);
  return pluss::make_note(one);
}
}  // namespace detail

Slot::MixValue::MixValue(const char* text) : MixValue(std::string_view{text != nullptr ? text : ""}) {}
Slot::MixValue::MixValue(std::string_view text) : value_(detail::mix_cell(text)) {}
Slot::MixValue::MixValue(const std::string& text) : MixValue(std::string_view{text}) {}
Slot::MixValue::MixValue(SlotValue value) : value_(std::move(value)) {}
Slot::MixValue::MixValue(pluss::Series value) : value_(std::move(value)) {}
Slot::MixValue::MixValue(pluss::Note value) : value_(std::move(value)) {}
Slot::MixValue::MixValue(pluss::Timeline value) : value_(std::move(value)) {}
Slot::MixValue::MixValue(pluss::Duration value) : value_(std::move(value)) {}
Slot::MixValue::MixValue(pluss::null_t) : value_(pluss::series::null) {}

Slot Slot::mix(std::initializer_list<MixValue> values) {
  std::vector<Value> cells;
  cells.reserve(values.size());
  for (const auto& v : values) {
    PLUSS_CHECK(v.value_.defined(), pluss::tils::OutputEngine::format("Slot::mix: value {} is undefined", cells.size()));
    cells.push_back(v.value_.cell());
  }
  return Slot(std::move(cells));
}

namespace detail {
const std::vector<SlotCell>& slot_cells(const Slot& slot) { return slot.values(); }
const SlotCell& slot_at(const Slot& slot, std::int64_t i) { return slot.at(i); }
std::optional<PackedSlotView> slot_packed_view(const Slot& slot) {
  if (!slot.defined() || !slot.impl_ref_().is_packed()) return std::nullopt;
  return slot.impl_ref_().packed_view();
}
Slot make_packed_slot(PackedSlotSnapshot snapshot) {
  return Slot(pluss::msharp::make_intrusive<SlotImpl>(std::move(snapshot)));
}
Slot make_slot(std::vector<SlotCell> cells) { return Slot(std::move(cells)); }
Slot make_slot(std::initializer_list<SlotCell> cells) { return Slot(std::vector<SlotCell>(cells)); }
Slot make_slot(SlotCell cell) { return Slot::of(std::move(cell)); }
CellKind slot_state(const Slot& slot) { return slot.state(); }
std::string payload_name(SlotKind kind) { return slot_payload_name(kind); }
}  // namespace detail
Slot Slot::from_shelf(const pluss::table::Shelf& shelf) {
  PLUSS_CHECK(shelf.defined(), "Slot: cannot convert an undefined Shelf");
  auto out = shelf.size() < 32 ? slot_from_shelf_raw(shelf)
                               : Slot(pluss::msharp::make_intrusive<detail::SlotImpl>(shelf));
  out.impl_->declared_ = slot_payload_of_shelf(shelf);  // a typed column keeps its payload, empty or all null
  return out;
}
Slot::Slot(const Slot& other) = default;
Slot::Slot(Slot&& other) noexcept = default;
Slot& Slot::operator=(const Slot& other) = default;
Slot& Slot::operator=(Slot&& other) noexcept = default;
Slot::~Slot() = default;

Slot::Slot(pluss::msharp::intrusive_ptr<detail::SlotImpl> impl) : impl_(std::move(impl)) {}

bool Slot::defined() const noexcept { return static_cast<bool>(impl_); }
bool Slot::unique() const noexcept { return defined() && impl_.use_count() == 1; }

std::int64_t Slot::size() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  return static_cast<std::int64_t>(impl_ref_().size());
}

std::int64_t Slot::ncases() const { return size(); }

std::uint64_t Slot::stamp() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  const auto mix = [](std::uint64_t h, std::uint64_t v) { return h ^ (v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2)); };
  std::uint64_t h = mix(0, static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(impl_.get())));
  h = mix(h, static_cast<std::uint64_t>(size()));
  for (const auto& cell : values()) {
    if (const auto* series = std::get_if<pluss::Series>(&cell)) h = mix(h, static_cast<std::uint64_t>(series->storage_version()));
    else if (const auto* timeline = std::get_if<pluss::Timeline>(&cell))
      h = mix(h, static_cast<std::uint64_t>(timeline->epoch_nanos().storage_version()));
  }
  return h;
}

bool Slot::empty() const { return size() == 0; }

std::pair<std::int64_t, std::int64_t> Slot::shape() const {
  return {size(), 1};
}

CellKind Slot::state() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  return slot_profile(impl_ref_()).kind;
}

SlotKind Slot::kind() const {
  // The payload the cells show; when they show none (empty, or only nulls), the payload of the typed column the
  // slot came from, else Mixed (a slot built cell by cell with no evidence can take any payload).
  if (const auto payload = slot_payload(state())) return *payload;
  return impl_ref_().declared_.value_or(SlotKind::Mixed);
}

std::string Slot::ptype() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  return slot_payload_name(kind());  // nulls are missing values inside a payload, never a payload
}

Slot Slot::dtype() const {
  PLUSS_CHECK(defined(), "Slot::dtype: undefined handle");
  std::vector<Value> out;
  out.reserve(static_cast<std::size_t>(size()));
  for (const auto& cell : values()) {
    if (std::holds_alternative<std::monostate>(cell)) {
      out.emplace_back(std::monostate{});
    } else {
      out.emplace_back(pluss::make_note(std::vector<std::string>{Slot::of(cell).tabelize().dtype()}));
    }
  }
  return Slot(std::move(out));
}

const std::vector<detail::SlotCell>& Slot::values() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  return impl_ref_().values();
}

const detail::SlotCell& Slot::at(std::int64_t i) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(i >= 0 && i < size(), "Slot::at: index out of bounds");
  return impl_ref_().at(static_cast<std::size_t>(i));
}

SlotValue Slot::value(std::int64_t i) const { return SlotValue(at(i)); }

SlotValue Slot::value() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(size() == 1, pluss::tils::OutputEngine::format(
                               "Slot::value: the slot has {} cells; pick one out first (slice, take, head)", size()));
  return SlotValue(at(0));
}

// -- SlotValue ------------------------------------------------------------------------------------------------------

SlotValue::SlotValue(detail::SlotCell value) : value_(slot_cell_rank1(std::move(value))) {
  validate_slot_cell(*value_, 0);
}
SlotValue::SlotValue(pluss::null_t) : value_(detail::SlotCell{std::monostate{}}) {}
SlotValue::SlotValue(pluss::Series value) : SlotValue(detail::SlotCell{std::move(value)}) {}
SlotValue::SlotValue(pluss::Note value) : SlotValue(detail::SlotCell{std::move(value)}) {}
SlotValue::SlotValue(pluss::Timeline value) : SlotValue(detail::SlotCell{std::move(value)}) {}
SlotValue::SlotValue(pluss::Duration value) : SlotValue(detail::SlotCell{std::move(value)}) {}
bool SlotValue::defined() const noexcept { return value_.has_value(); }
bool SlotValue::is_null() const { return std::holds_alternative<std::monostate>(cell()); }
CellKind SlotValue::state() const { return slot_kind_of_value(cell()); }
SlotKind SlotValue::kind() const {
  const auto payload = slot_payload(state());
  PLUSS_CHECK(payload.has_value(), "SlotValue: the cell is null and has no payload; check is_null() first");
  return *payload;
}
const detail::SlotCell& SlotValue::cell() const {
  PLUSS_CHECK(defined(), "SlotValue: value is undefined");
  return *value_;
}

namespace {
// The payload of `kind` a cell holds, or pluss::Error naming what it holds instead.
template <typename Payload>
const Payload& slot_value_as(const SlotValue& value, const detail::SlotCell& cell, CellKind kind) {
  const auto held = slot_kind_of_value(cell);
  PLUSS_CHECK(held == kind, "SlotValue: the cell holds " + slot_kind_name(held) + ", not " + slot_kind_name(kind));
  (void)value;
  return *std::get_if<Payload>(&cell);
}
}  // namespace

pluss::Series SlotValue::as_series() const { return slot_value_as<pluss::Series>(*this, cell(), CellKind::Series); }
pluss::Note SlotValue::as_note() const { return slot_value_as<pluss::Note>(*this, cell(), CellKind::Note); }
pluss::Timeline SlotValue::as_timeline() const {
  return slot_value_as<pluss::Timeline>(*this, cell(), CellKind::Timeline);
}
pluss::Duration SlotValue::as_duration() const {
  return slot_value_as<pluss::Duration>(*this, cell(), CellKind::Duration);
}
pluss::table::ShelfValue::HostAny SlotValue::host() const {
  PLUSS_CHECK(!is_null(), "SlotValue: the cell is null and has no value");
  return Slot::of(cell()).tabelize().value().host();
}
double SlotValue::to_dbl() const { return host().to_dbl(); }
std::int64_t SlotValue::to_int() const { return host().to_int(); }
std::string SlotValue::to_str() const { return host().to_str(); }

Slot Slot::push(const SlotValue& value) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  auto out = *this;
  out.push_(value);
  return out;
}

Slot& Slot::push_(const SlotValue& value) {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(value.defined(), "Slot::push: the value is undefined");
  validate_slot_cell(value.cell(), size());
  auto& impl = mut_impl_();
  impl.push(value.cell());
  return *this;
}

Slot Slot::head(std::int64_t n) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  const auto clipped = std::clamp<std::int64_t>(n, 0, size());
  return slice(0, clipped);
}

Slot Slot::tail(std::int64_t n) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  const auto clipped = std::clamp<std::int64_t>(n, 0, size());
  return slice(size() - clipped, size());
}

Slot Slot::view(std::int64_t start, std::int64_t stop) const {
  return slice(start, stop);
}

Slot Slot::top(std::int64_t n) const {
  PLUSS_CHECK(defined(), "Slot::top: undefined handle");
  if (empty()) return *this;
  const auto family = state();
  PLUSS_CHECK(family != CellKind::Mixed && family != CellKind::Null,
              "Slot::top requires one comparable payload kind");
  return slot_from_shelf(slot_family_shelf(*this, family, "Slot::top").top(n));
}

Slot Slot::bottom(std::int64_t n) const {
  PLUSS_CHECK(defined(), "Slot::bottom: undefined handle");
  if (empty()) return *this;
  const auto family = state();
  PLUSS_CHECK(family != CellKind::Mixed && family != CellKind::Null,
              "Slot::bottom requires one comparable payload kind");
  return slot_from_shelf(slot_family_shelf(*this, family, "Slot::bottom").bottom(n));
}

Slot Slot::slice(std::int64_t start, std::int64_t stop) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  const auto [s, e] = normalize_slice(start, stop, size());
  std::vector<Value> out;
  out.reserve(static_cast<std::size_t>(e - s));
  for (std::int64_t i = s; i < e; ++i) {
    out.push_back(at(i));
  }
  return keep_name_(Slot(std::move(out)));
}

Slot Slot::take(std::span<const std::int64_t> indices) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (impl_ref_().is_packed()) return keep_name_(Slot(impl_ref_().gather(indices)));
  std::vector<Value> out;
  out.reserve(indices.size());
  for (const auto idx : indices) {
    out.push_back(at(idx));
  }
  return keep_name_(Slot(std::move(out)));
}

Slot Slot::sample(std::int64_t n) const {
  return sample(n, std::random_device{}(), false);
}

Slot Slot::sample(std::int64_t n, std::uint64_t random_state, bool replace) const {
  PLUSS_CHECK(defined(), "Slot::sample: undefined handle");
  const auto rows = slot_sample_rows(size(), n, random_state, replace);
  return take(rows);
}

Slot Slot::sample_fraction_(double frac, std::optional<std::uint64_t> random_state,
                            bool replace) const {
  PLUSS_CHECK(defined(), "Slot::sample: undefined handle");
  PLUSS_CHECK(std::isfinite(frac), "Slot::sample: frac must be finite");
  PLUSS_CHECK(frac >= 0.0, "Slot::sample: frac must be >= 0");
  PLUSS_CHECK(replace || frac <= 1.0, "Slot::sample: frac > 1 requires replace = true");
  const auto draw = static_cast<std::int64_t>(std::llround(frac * static_cast<double>(size())));
  return sample(draw, random_state.value_or(std::random_device{}()), replace);
}

Slot Slot::shuffle(std::optional<std::uint64_t> random_state) const {
  PLUSS_CHECK(defined(), "Slot::shuffle: undefined handle");
  const auto rows = slot_sample_rows(size(), std::nullopt, random_state, false);
  return take(rows);
}

Slot Slot::append(const Slot& other) const {
  return concat(other);
}

Slot Slot::shift(std::int64_t periods) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  const auto family = state();
  if (family != CellKind::Mixed && family != CellKind::Null && family != CellKind::Empty) {
    return slot_from_shelf(slot_family_shelf(*this, family, "Slot::shift").shift(periods));
  }
  const auto n = size();
  std::vector<Value> out(static_cast<std::size_t>(n), std::monostate{});
  if (periods >= n || periods <= -n) return Slot(std::move(out));
  for (std::int64_t i = 0; i < n; ++i) {
    const auto source = i - periods;
    if (source >= 0 && source < n) out[static_cast<std::size_t>(i)] = at(source);
  }
  return Slot(std::move(out));
}

Slot Slot::arrange(bool ascending, bool nulls_last) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  const auto family = state();
  PLUSS_CHECK(family != CellKind::Mixed && family != CellKind::Null && family != CellKind::Empty,
              "Slot::arrange requires one non-null payload kind");
  return slot_from_shelf(
      slot_family_shelf(*this, family, "Slot::arrange").arrange(ascending, nulls_last));
}

Slot Slot::sort(bool ascending, bool nulls_last) const {
  return arrange(ascending, nulls_last);
}

SlotGroupBuilder Slot::group(const pluss::table::ShelfGroupOptions& options) const {
  PLUSS_CHECK(defined(), "Slot::group: undefined handle");
  PLUSS_CHECK(state() != CellKind::Mixed && state() != CellKind::Null,
              "Slot::group: requires one payload kind");
  return SlotGroupBuilder(*this, options);
}

SlotGroupBuilder::SlotGroupBuilder(Slot value, pluss::table::ShelfGroupOptions options)
    : value_(std::move(value)), options_(std::move(options)) {}

SlotGrouped SlotGroupBuilder::by(const Slot& key) const {
  PLUSS_CHECK(key.defined(), "Slot::group: key is undefined");
  // With a mixed-kind choice the values are some cells of a larger Slot: take
  // the key at the same cells.
  const auto aligned = positions_.empty() ? key : key.take(positions_);
  return SlotGrouped(pluss::kindle::Stream::from_shelf(value_.tabelize())
      .group(options_).by(aligned.tabelize()));
}

SlotGrouped SlotGroupBuilder::by(const pluss::table::Shelf& key) const {
  const auto aligned = positions_.empty() ? key : key.take(std::span<const std::int64_t>(positions_));
  return SlotGrouped(pluss::kindle::Stream::from_shelf(value_.tabelize())
      .group(options_).by(aligned));
}

SlotGrouped::SlotGrouped(pluss::kindle::StreamGrouped grouped)
    : grouped_(std::move(grouped)) {}

Registry SlotGrouped::agg(
    pluss::msharp::RangeView::Of<pluss::table::ShelfGroupSpec> specs) const {
  return grouped_.agg(specs).scribbelize();
}
Registry SlotGrouped::agg(
    std::initializer_list<pluss::table::ShelfGroupSpec> specs) const {
  return grouped_.agg(specs).scribbelize();
}
Slot SlotGrouped::transform(pluss::table::GroupOp op) const {
  return Slot::from_shelf(grouped_.transform(op).to_shelf());
}
Slot SlotGrouped::filter(const pluss::Series& keep) const {
  return Slot::from_shelf(grouped_.filter(keep).to_shelf());
}
Slot SlotGrouped::filter(const pluss::table::Shelf& keep) const {
  return Slot::from_shelf(grouped_.filter(keep).to_shelf());
}
#define PLUSS_SLOT_GROUP_TERMINAL(method) \
  Registry SlotGrouped::method() const { return grouped_.method().scribbelize(); }
PLUSS_SLOT_GROUP_TERMINAL(count)
PLUSS_SLOT_GROUP_TERMINAL(ndistinct)
PLUSS_SLOT_GROUP_TERMINAL(sum)
PLUSS_SLOT_GROUP_TERMINAL(mean)
PLUSS_SLOT_GROUP_TERMINAL(median)
PLUSS_SLOT_GROUP_TERMINAL(min)
PLUSS_SLOT_GROUP_TERMINAL(max)
PLUSS_SLOT_GROUP_TERMINAL(std)
PLUSS_SLOT_GROUP_TERMINAL(var)
PLUSS_SLOT_GROUP_TERMINAL(mode)
#undef PLUSS_SLOT_GROUP_TERMINAL

Slot Slot::describe(bool render) const {
  PLUSS_CHECK(defined(), "Slot::describe: undefined handle");
  PLUSS_CHECK(state() != CellKind::Mixed && state() != CellKind::Null,
              "Slot::describe: requires one payload kind");
  return Slot::from_shelf(tabelize().describe(render));
}

Registry Slot::extract(
    std::string_view pattern,
    pluss::msharp::RangeView::Of<std::string_view> names) const {
  PLUSS_CHECK(state() == CellKind::Note, "Slot::extract: requires Note cells");
  return tabelize().extract(pattern, names).scribbelize();
}

Registry Slot::regify(std::string_view field) const {
  PLUSS_CHECK(defined(), "Slot::regify: undefined handle");
  return Registry(std::vector<std::pair<std::string, Slot>>{
      {field.empty() ? std::string("x") : std::string(field), *this}});
}

std::string Slot::info_string() const {
  PLUSS_CHECK(defined(), "Slot::info_string: undefined handle");
  std::ostringstream out;
  out << "Slot Info\n  size: " << size() << "\n  kind: " << ptype();
  if (ptype() == "Mixed") {
    const auto counts = type_counts();
    std::vector<std::pair<std::string, std::int64_t>> sorted(counts.begin(), counts.end());
    std::sort(sorted.begin(), sorted.end());
    for (const auto& [type, count] : sorted)
      out << "\n  " << type << ": " << count;
  }
  return out.str();
}

void Slot::info() const { info(std::cout); }
void Slot::info(std::ostream& os) const { os << info_string() << '\n'; }

pluss::kindle::StreamPlotAccessor Slot::plot() const {
  PLUSS_CHECK(defined(), "Slot::plot: undefined handle");
  return pluss::kindle::Stream::from_shelf(tabelize()).plot();
}

pluss::kindle::StreamPlotAccessor Slot::plot(const pluss::table::DataFramePlotOptions& options) const {
  PLUSS_CHECK(defined(), "Slot::plot: undefined handle");
  return pluss::kindle::Stream::from_shelf(tabelize()).plot(options);
}

SlotTimeSeriesAccessor Slot::ts() const {
  PLUSS_CHECK(defined(), "Slot::ts: undefined handle");
  return SlotTimeSeriesAccessor(*this);
}

SlotTimeSeriesAccessor::SlotTimeSeriesAccessor(Slot base) : base_(std::move(base)) {}
pluss::kindle::StreamTimeSeriesAccessor SlotTimeSeriesAccessor::stream_ts() const {
  return pluss::kindle::Stream::from_shelf(base_.tabelize()).ts();
}
#define PLUSS_SLOT_TS_PERIOD(method) \
  Slot SlotTimeSeriesAccessor::method(std::int64_t periods) const { \
    if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, \
        "Slot::ts()." #method, [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).method(periods); }); \
    return Slot::from_shelf(stream_ts().method(periods).to_shelf()); \
  }
PLUSS_SLOT_TS_PERIOD(returns)
PLUSS_SLOT_TS_PERIOD(log_returns)
PLUSS_SLOT_TS_PERIOD(diff)
PLUSS_SLOT_TS_PERIOD(lag)
PLUSS_SLOT_TS_PERIOD(lead)
#undef PLUSS_SLOT_TS_PERIOD

Slot SlotTimeSeriesAccessor::rolling(std::int64_t window,
    pluss::table::WindowStatistic statistic,
    const pluss::table::WindowOptions& options) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, "Slot::ts().rolling",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).rolling(window, statistic, options); });
  return Slot::from_shelf(stream_ts().rolling(window, statistic, options).to_shelf());
}
Slot SlotTimeSeriesAccessor::rolling(const Slot& axis, std::string_view duration,
    pluss::table::WindowStatistic statistic,
    const pluss::table::StatisticOptions& options,
    pluss::table::WindowClosure closure) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, "Slot::ts().rolling",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).rolling(slot_kind_arg(axis, base_, kp, "Slot::ts().rolling"), duration, statistic, options, closure); });
  return Slot::from_shelf(stream_ts().rolling(
      pluss::kindle::Stream::from_shelf(axis.tabelize()), duration,
      statistic, options, closure).to_shelf());
}
Slot SlotTimeSeriesAccessor::rolling(const Slot& axis, const Slot& groups,
    std::string_view duration, pluss::table::WindowStatistic statistic,
    const pluss::table::StatisticOptions& options,
    pluss::table::WindowClosure closure) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, "Slot::ts().rolling",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).rolling(slot_kind_arg(axis, base_, kp, "Slot::ts().rolling"), slot_kind_arg(groups, base_, kp, "Slot::ts().rolling"), duration, statistic, options, closure); });
  return Slot::from_shelf(stream_ts().rolling(
      pluss::kindle::Stream::from_shelf(axis.tabelize()),
      pluss::kindle::Stream::from_shelf(groups.tabelize()), duration,
      statistic, options, closure).to_shelf());
}
Slot SlotTimeSeriesAccessor::timed(const Slot& axis, std::int64_t duration_nanos,
    pluss::table::TimeWindowStatistic statistic,
    const pluss::table::StatisticOptions& options,
    pluss::table::WindowClosure closure) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, "Slot::ts().timed",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).timed(slot_kind_arg(axis, base_, kp, "Slot::ts().timed"), duration_nanos, statistic, options, closure); });
  return Slot::from_shelf(stream_ts().timed(
      pluss::kindle::Stream::from_shelf(axis.tabelize()), duration_nanos,
      statistic, options, closure).to_shelf());
}
Slot SlotTimeSeriesAccessor::grouped(const Slot& groups, std::int64_t window,
    pluss::table::WindowStatistic statistic,
    const pluss::table::WindowOptions& options) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, "Slot::ts().grouped",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).grouped(slot_kind_arg(groups, base_, kp, "Slot::ts().grouped"), window, statistic, options); });
  return Slot::from_shelf(stream_ts().grouped(
      pluss::kindle::Stream::from_shelf(groups.tabelize()), window,
      statistic, options).to_shelf());
}
Slot SlotTimeSeriesAccessor::expanding(pluss::table::WindowStatistic statistic,
    const pluss::table::StatisticOptions& options) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, "Slot::ts().expanding",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).expanding(statistic, options); });
  return Slot::from_shelf(stream_ts().expanding(statistic, options).to_shelf());
}
Slot SlotTimeSeriesAccessor::ewm(double alpha, pluss::table::WindowStatistic statistic,
    bool adjusted, bool bias_corrected, std::int64_t min_count,
    bool ignore_nulls) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, "Slot::ts().ewm",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).ewm(alpha, statistic, adjusted, bias_corrected, min_count, ignore_nulls); });
  return Slot::from_shelf(stream_ts().ewm(alpha, statistic, adjusted,
      bias_corrected, min_count, ignore_nulls).to_shelf());
}
Slot SlotTimeSeriesAccessor::zscore_rolling(std::int64_t window,
    std::int64_t min_periods, double epsilon) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, "Slot::ts().zscore_rolling",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).zscore_rolling(window, min_periods, epsilon); });
  return Slot::from_shelf(stream_ts().zscore_rolling(window, min_periods, epsilon).to_shelf());
}
Slot SlotTimeSeriesAccessor::fill_gaps(pluss::subsp::stats::ts::GapFillMode mode,
    std::optional<double> constant) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Transform, "Slot::ts().fill_gaps",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).fill_gaps(mode, constant); });
  return Slot::from_shelf(stream_ts().fill_gaps(mode, constant).to_shelf());
}
Slot SlotTimeSeriesAccessor::align_to(const Slot& source_axis, const Slot& target_axis,
    pluss::table::TsAlignMode mode) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Select, "Slot::ts().align_to",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).align_to(slot_kind_arg(source_axis, base_, kp, "Slot::ts().align_to"), target_axis, mode); });
  return Slot::from_shelf(stream_ts().align_to(
      pluss::kindle::Stream::from_shelf(source_axis.tabelize()),
      pluss::kindle::Stream::from_shelf(target_axis.tabelize()), mode).to_shelf());
}
Slot SlotTimeSeriesAccessor::align_to(const Slot& source_axis, const Slot& target_axis,
    pluss::table::TsAlignMode mode,
    pluss::subsp::stats::ts::GapFillMode fill_mode,
    std::optional<double> constant) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Select, "Slot::ts().align_to",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).align_to(slot_kind_arg(source_axis, base_, kp, "Slot::ts().align_to"), target_axis, mode, fill_mode, constant); });
  return Slot::from_shelf(stream_ts().align_to(
      pluss::kindle::Stream::from_shelf(source_axis.tabelize()),
      pluss::kindle::Stream::from_shelf(target_axis.tabelize()),
      mode, fill_mode, constant).to_shelf());
}
Registry SlotTimeSeriesAccessor::lag_block(
    pluss::msharp::RangeView::Int lags) const { 
  if (kinds_) return slot_kinds_accessor_registry(base_, *kinds_, CellKind::Series, "Slot::ts().lag_block",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).lag_block(lags); });
return stream_ts().lag_block(lags).scribbelize(); }
Registry SlotTimeSeriesAccessor::rolling_block(
    pluss::msharp::RangeView::Int windows,
    const pluss::table::TsRollingBlockOptions& options) const {
  if (kinds_) return slot_kinds_accessor_registry(base_, *kinds_, CellKind::Series, "Slot::ts().rolling_block",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).rolling_block(windows, options); });
  return stream_ts().rolling_block(windows, options).scribbelize();
}
Registry SlotTimeSeriesAccessor::calendar(const Slot& axis) const {
  if (kinds_) return slot_kinds_accessor_registry(base_, *kinds_, CellKind::Series, "Slot::ts().calendar",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).calendar(slot_kind_arg(axis, base_, kp, "Slot::ts().calendar")); });
  return stream_ts().calendar(pluss::kindle::Stream::from_shelf(axis.tabelize())).scribbelize();
}
Slot SlotTimeSeriesAccessor::sort(const Slot& axis, bool ascending,
    bool nulls_last) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Series, SlotFamily::Select, "Slot::ts().sort",
      [&](const SlotKindPart& kp) { return SlotTimeSeriesAccessor(kp.part).sort(slot_kind_arg(axis, base_, kp, "Slot::ts().sort"), ascending, nulls_last); });
  return Slot::from_shelf(stream_ts().sort(
      pluss::kindle::Stream::from_shelf(axis.tabelize()),
      ascending, nulls_last).to_shelf());
}

namespace {
std::vector<bool> slot_condition_hits(const pluss::table::Shelf& condition,
                                      std::int64_t count, std::string_view where) {
  PLUSS_CHECK(condition.defined(), std::string(where) + ": mask is undefined");
  PLUSS_CHECK(condition.kind() == pluss::table::ShelfKind::Series &&
                  condition.as_series().scalar_type() == pluss::codem::ScalarType::Bool,
              std::string(where) + ": mask must contain Bool values");
  PLUSS_CHECK(condition.size() == count, std::string(where) + ": mask length mismatch");
  PLUSS_CHECK(condition.nnull() == 0, std::string(where) + ": mask must not contain nulls");
  return condition.as_series().host<bool>();
}
}

Slot Slot::put(const pluss::table::Shelf& bool_mask, const Slot& replacement) const {
  PLUSS_CHECK(defined() && replacement.defined(), "Slot::put: undefined handle");
  PLUSS_CHECK(replacement.size() == 1 || replacement.size() == size(),
              "Slot::put: replacement must have one cell or match target length");
  const auto hits = slot_condition_hits(bool_mask, size(), "Slot::put");
  if (state() != CellKind::Mixed && state() != CellKind::Null &&
      replacement.state() == state() && streamable() && replacement.streamable()) {
    return Slot::from_shelf(tabelize().put(bool_mask, replacement.tabelize()));
  }
  std::vector<Value> out = values();
  for (std::int64_t i = 0; i < size(); ++i)
    if (hits[static_cast<std::size_t>(i)])
      out[static_cast<std::size_t>(i)] = replacement.at(replacement.size() == 1 ? 0 : i);
  return Slot(std::move(out));
}

Slot Slot::put(const pluss::table::Shelf& mask, double value) const {
  return put(mask, Slot::of(pluss::make_series(std::vector<double>{value})));
}
Slot Slot::put(const pluss::table::Shelf& mask, std::string_view value) const {
  return put(mask, Slot::of(pluss::make_note(std::vector<std::string>{std::string(value)})));
}
Slot Slot::put(const pluss::table::Shelf& mask, pluss::null_t) const {
  return put(mask, Slot::of(std::monostate{}));
}

Slot Slot::select(pluss::msharp::RangeView::Of<pluss::table::Shelf> conditions,
                  pluss::msharp::RangeView::Of<Slot> choices,
                  const Slot& default_value) {
  PLUSS_CHECK(!conditions.empty() && conditions.size() == choices.size(),
              "Slot::select: conditions and choices must have the same nonzero count");
  PLUSS_CHECK(default_value.defined(), "Slot::select: default is undefined");
  const auto n = conditions[0].size();
  PLUSS_CHECK(default_value.size() == 1 || default_value.size() == n,
              "Slot::select: default length mismatch");
  std::vector<std::vector<bool>> hits;
  hits.reserve(conditions.size());
  for (std::size_t j = 0; j < conditions.size(); ++j) {
    PLUSS_CHECK(choices[j].defined() && (choices[j].size() == 1 || choices[j].size() == n),
                "Slot::select: choice length mismatch");
    hits.push_back(slot_condition_hits(conditions[j], n, "Slot::select"));
  }
  if (default_value.streamable() &&
      std::all_of(choices.begin(), choices.end(), [&](const Slot& choice) {
        return choice.streamable() && choice.state() == default_value.state();
      })) {
    std::vector<pluss::table::Shelf> shelves;
    shelves.reserve(choices.size());
    for (const auto& choice : choices) shelves.push_back(choice.tabelize());
    return Slot::from_shelf(pluss::table::Shelf::select(
        conditions, pluss::msharp::RangeView::Of<pluss::table::Shelf>(shelves),
        default_value.tabelize()));
  }
  std::vector<Value> out;
  out.reserve(static_cast<std::size_t>(n));
  for (std::int64_t i = 0; i < n; ++i) {
    std::size_t chosen = 0;
    while (chosen < hits.size() && !hits[chosen][static_cast<std::size_t>(i)]) ++chosen;
    const auto& source = chosen == hits.size() ? default_value : choices[chosen];
    out.push_back(source.at(source.size() == 1 ? 0 : i));
  }
  return Slot(std::move(out));
}

Slot Slot::interp(std::int64_t limit) const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::interp").interp(limit));
}

Slot Slot::replace(double from, double to) const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::replace").replace(from, to));
}
Slot Slot::replace(double from, pluss::null_t to) const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::replace").replace(from, to));
}
Slot Slot::replace(pluss::null_t from, double to) const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::replace").replace(from, to));
}

Slot Slot::ffill(std::int64_t limit) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(limit >= -1, "Slot::ffill: limit must be -1 or >= 0");
  const auto family = state();
  if (family != CellKind::Mixed && family != CellKind::Null && family != CellKind::Empty) {
    return slot_from_shelf(slot_family_shelf(*this, family, "Slot::ffill").ffill(limit));
  }
  auto out = values();
  std::optional<Value> last;
  std::int64_t filled = 0;
  for (auto& cell : out) {
    if (!std::holds_alternative<std::monostate>(cell)) {
      last = cell;
      filled = 0;
    } else if (last.has_value() && (limit < 0 || filled < limit)) {
      cell = *last;
      ++filled;
    }
  }
  return Slot(std::move(out));
}

Slot Slot::bfill(std::int64_t limit) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(limit >= -1, "Slot::bfill: limit must be -1 or >= 0");
  const auto family = state();
  if (family != CellKind::Mixed && family != CellKind::Null && family != CellKind::Empty) {
    return slot_from_shelf(slot_family_shelf(*this, family, "Slot::bfill").bfill(limit));
  }
  auto out = values();
  std::optional<Value> next;
  std::int64_t filled = 0;
  for (std::size_t i = out.size(); i > 0; --i) {
    auto& cell = out[i - 1];
    if (!std::holds_alternative<std::monostate>(cell)) {
      next = cell;
      filled = 0;
    } else if (next.has_value() && (limit < 0 || filled < limit)) {
      cell = *next;
      ++filled;
    }
  }
  return Slot(std::move(out));
}

Slot Slot::filter(const std::function<bool(const SlotValue&)>& predicate) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(static_cast<bool>(predicate), "Slot::filter: predicate is empty");
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& v : values()) {
    if (predicate(SlotValue(v))) out.push_back(v);
  }
  return keep_name_(Slot(std::move(out)));
}

Slot Slot::filter(const pluss::table::Shelf& bool_mask) const {
  PLUSS_CHECK(defined(), "Slot::filter: undefined handle");
  std::vector<std::int64_t> rows(static_cast<std::size_t>(size()));
  std::iota(rows.begin(), rows.end(), std::int64_t{0});
  const auto selected = pluss::table::Shelf(pluss::make_series(std::move(rows)))
                            .filter(bool_mask).as_series().host<std::int64_t>();
  return take(selected);
}

Slot Slot::transform(const std::function<SlotValue(const SlotValue&)>& fn) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Slot::transform: fn is empty");
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& v : values()) {
    const auto made = fn(SlotValue(v));
    PLUSS_CHECK(made.defined(), "Slot::transform: the function returned an undefined value");
    out.push_back(made.cell());
  }
  return Slot(std::move(out));
}

Slot Slot::map(const std::function<SlotValue(const SlotValue&)>& fn) const {
  PLUSS_CHECK(defined(), "Slot::map: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Slot::map: callback is empty");
  std::vector<Value> out;
  out.reserve(static_cast<std::size_t>(size()));
  for (const auto& cell : values()) {
    if (std::holds_alternative<std::monostate>(cell)) {
      out.push_back(cell);
      continue;
    }
    const auto made = fn(SlotValue(cell));
    PLUSS_CHECK(made.defined(), "Slot::map: the callback returned an undefined value");
    out.push_back(made.cell());
  }
  return Slot(std::move(out));
}

Slot Slot::flow(const std::function<Slot(const Slot&)>& fn) const {
  PLUSS_CHECK(defined(), "Slot::flow: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Slot::flow: callback is empty");
  auto out = fn(*this);
  PLUSS_CHECK(out.defined(), "Slot::flow: callback returned undefined");
  return out;
}

Slot Slot::fold(const std::function<Slot(const Slot&)>& fn,
                pluss::table::ResultShape shape) const {
  PLUSS_CHECK(static_cast<bool>(fn), "Slot::fold: callback is empty");
  auto out = flow(fn);
  if (shape == pluss::table::ResultShape::Reduce) {
    PLUSS_CHECK(out.size() == 1, "Slot::fold: Reduce requires one value");
  } else if (shape == pluss::table::ResultShape::Preserve) {
    PLUSS_CHECK(out.size() == size(),
                "Slot::fold: Preserve requires input length");
  }
  return out;
}

Slot Slot::transform(const std::function<Slot(const Slot&)>& fn,
                     pluss::table::ResultShape shape) const {
  return fold(fn, shape);
}

Slot Slot::concat(const Slot& other) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(other.defined(), "Slot::concat: other slot is undefined");
  if (impl_ref_().is_packed() && other.impl_ref_().is_packed())
    return Slot(detail::SlotImpl::concat(impl_ref_(), other.impl_ref_()));
  std::vector<Value> out;
  out.reserve(values().size() + other.values().size());
  out.insert(out.end(), values().begin(), values().end());
  out.insert(out.end(), other.values().begin(), other.values().end());
  return Slot(std::move(out));
}

std::unordered_map<std::string, std::int64_t> Slot::type_counts() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  std::unordered_map<std::string, std::int64_t> out;
  out.reserve(values().size());
  for (const auto& v : values()) {
    out[value_type_name(v)] += 1;
  }
  return out;
}

Slot Slot::isnull() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::isnull").isnull());
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    out.push_back(bool_slot_value(slot_value_isnull(value)));
  }
  return Slot(std::move(out));
}

Slot Slot::notnull() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::notnull").notnull());
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    out.push_back(bool_slot_value(!slot_value_isnull(value)));
  }
  return Slot(std::move(out));
}

Slot Slot::invalid() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::invalid").invalid());
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    out.push_back(bool_slot_value(slot_value_invalid(value)));
  }
  return Slot(std::move(out));
}

Slot Slot::isnan() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::isnan").isnan());
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    out.push_back(bool_slot_value(slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::Nan)));
  }
  return Slot(std::move(out));
}

Slot Slot::notnan() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::notnan").notnan());
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    out.push_back(bool_slot_value(!slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::Nan)));
  }
  return Slot(std::move(out));
}

Slot Slot::isinf() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::isinf").isinf());
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    out.push_back(bool_slot_value(slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::Inf)));
  }
  return Slot(std::move(out));
}

Slot Slot::isposinf() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::isposinf").isposinf());
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    out.push_back(bool_slot_value(slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::PosInf)));
  }
  return Slot(std::move(out));
}

Slot Slot::isneginf() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::isneginf").isneginf());
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    out.push_back(bool_slot_value(slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::NegInf)));
  }
  return Slot(std::move(out));
}

std::int64_t Slot::nnull() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  return static_cast<std::int64_t>(std::count_if(values().begin(), values().end(), slot_value_isnull));
}

std::int64_t Slot::nnan() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) return slot_family_shelf(*this, state(), "Slot::nnan").nnan();
  return static_cast<std::int64_t>(std::count_if(values().begin(), values().end(), [](const Value& value) {
    return slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::Nan);
  }));
}

std::int64_t Slot::nposinf() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) return slot_family_shelf(*this, state(), "Slot::nposinf").nposinf();
  return static_cast<std::int64_t>(std::count_if(values().begin(), values().end(), [](const Value& value) {
    return slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::PosInf);
  }));
}

std::int64_t Slot::nneginf() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) return slot_family_shelf(*this, state(), "Slot::nneginf").nneginf();
  return static_cast<std::int64_t>(std::count_if(values().begin(), values().end(), [](const Value& value) {
    return slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::NegInf);
  }));
}

Slot Slot::notinf() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::notinf").notinf());
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    out.push_back(bool_slot_value(!slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::Inf)));
  }
  return Slot(std::move(out));
}

Slot Slot::isfinite() const {
  return slot_from_shelf(slot_numeric_shelf(*this, "Slot::isfinite").isfinite());
}

Slot Slot::dropnan() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return keep_name_(slot_from_shelf(slot_family_shelf(*this, state(), "Slot::dropnan").dropnan()));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    if (!slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::Nan)) out.push_back(value);
  }
  return keep_name_(Slot(std::move(out)));
}

Slot Slot::dropinvalid() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return keep_name_(slot_from_shelf(slot_family_shelf(*this, state(), "Slot::dropinvalid").dropinvalid()));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    if (!slot_value_invalid(value)) out.push_back(value);
  }
  return keep_name_(Slot(std::move(out)));
}

Slot Slot::fillinvalid(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Slot::fillinvalid");
  return fillnull(value).fillnan(value).fillinf(value);
}

Slot Slot::dropinf() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return keep_name_(slot_from_shelf(slot_family_shelf(*this, state(), "Slot::dropinf").dropinf()));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    if (!slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::Inf)) out.push_back(value);
  }
  return keep_name_(Slot(std::move(out)));
}

Slot Slot::dropposinf() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return keep_name_(slot_from_shelf(slot_family_shelf(*this, state(), "Slot::dropposinf").dropposinf()));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    if (!slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::PosInf)) out.push_back(value);
  }
  return keep_name_(Slot(std::move(out)));
}

Slot Slot::dropneginf() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return keep_name_(slot_from_shelf(slot_family_shelf(*this, state(), "Slot::dropneginf").dropneginf()));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    if (!slot_value_has_nonfinite(value, pluss::table::nonfinite::Kind::NegInf)) out.push_back(value);
  }
  return keep_name_(Slot(std::move(out)));
}

Slot Slot::fillnan(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Slot::fillnan");
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::fillnan").fillnan(value));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& cell : values()) {
    out.push_back(slot_value_fill_nonfinite(cell, pluss::table::nonfinite::Kind::Nan, value));
  }
  return Slot(std::move(out));
}

Slot Slot::fillinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Slot::fillinf");
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::fillinf").fillinf(value));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& cell : values()) {
    out.push_back(slot_value_fill_nonfinite(cell, pluss::table::nonfinite::Kind::Inf, value));
  }
  return Slot(std::move(out));
}

Slot Slot::fillposinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Slot::fillposinf");
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::fillposinf").fillposinf(value));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& cell : values()) {
    out.push_back(slot_value_fill_nonfinite(cell, pluss::table::nonfinite::Kind::PosInf, value));
  }
  return Slot(std::move(out));
}

Slot Slot::fillneginf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Slot::fillneginf");
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::fillneginf").fillneginf(value));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& cell : values()) {
    out.push_back(slot_value_fill_nonfinite(cell, pluss::table::nonfinite::Kind::NegInf, value));
  }
  return Slot(std::move(out));
}

Slot Slot::fillnull(double value) const {
  return fill_slot_nulls(
      *this,
      pluss::table::ShelfCastTarget::Series,
      "Slot::fillnull(double)",
      scalar_fill_value_for_target(pluss::table::ShelfCastTarget::Series, value, {}, nullptr, nullptr));
}

Slot Slot::fillnull(std::string_view value) const {
  return fill_slot_nulls(
      *this,
      pluss::table::ShelfCastTarget::Note,
      "Slot::fillnull(string)",
      scalar_fill_value_for_target(pluss::table::ShelfCastTarget::Note, 0.0, value, nullptr, nullptr));
}

Slot Slot::fillnull(const pluss::Timeline& value) const {
  return fill_slot_nulls(
      *this,
      pluss::table::ShelfCastTarget::Timeline,
      "Slot::fillnull(Timeline)",
      scalar_fill_value_for_target(pluss::table::ShelfCastTarget::Timeline, 0.0, {}, &value, nullptr));
}

Slot Slot::fillnull(const pluss::Duration& value) const {
  return fill_slot_nulls(
      *this,
      pluss::table::ShelfCastTarget::Duration,
      "Slot::fillnull(Duration)",
      scalar_fill_value_for_target(pluss::table::ShelfCastTarget::Duration,
                                   0.0, {}, nullptr, &value));
}

Slot& Slot::fillnull_(double value) { return *this = fillnull(value); }
Slot& Slot::fillnull_(std::string_view value) { return *this = fillnull(value); }
Slot& Slot::fillnull_(const pluss::Timeline& value) { return *this = fillnull(value); }
Slot& Slot::fillnull_(const pluss::Duration& value) { return *this = fillnull(value); }

Slot Slot::dropnull() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return keep_name_(slot_from_shelf(slot_family_shelf(*this, state(), "Slot::dropnull").dropnull()));
  }
  std::vector<Value> out;
  out.reserve(values().size());
  for (const auto& value : values()) {
    const bool missing = slot_value_isnull(value);
    if (!missing) out.push_back(value);
  }
  return keep_name_(Slot(std::move(out)));
}

Slot Slot::distinct(pluss::kindle::DistinctOptions options) const {
  return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::distinct").distinct(options.dropnull));
}

Slot Slot::freq(pluss::kindle::FreqOptions options) const {
  return slot_from_shelf(pluss::table::detail::freq_count_shelf(
      slot_family_shelf(*this, state(), "Slot::freq"), options.top, options.dropnull, "freq"));
}

SlotValue Slot::ndistinct(pluss::kindle::DistinctOptions options) const {
  return SlotValue(slot_value_from_shelf_payload(slot_family_shelf(*this, state(), "Slot::ndistinct")
                             .ndistinct(options.dropnull).shelf()));
}

SlotCastAccessor Slot::cast() const {
  return SlotCastAccessor(*this, {});
}

SlotCastAccessor Slot::cast(const pluss::table::ShelfCastOptions& options) const {
  return SlotCastAccessor(*this, options);
}

SlotNoteAccessor Slot::nt() const {
  return SlotNoteAccessor(*this);
}

SlotTimelineAccessor Slot::tl() const {
  return SlotTimelineAccessor(*this);
}

Slot Slot::cast(pluss::table::ShelfCastTarget target,
                const pluss::table::ShelfCastOptions& options) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (streamable()) {
    return slot_from_shelf(cast_shelf(slot_family_shelf(*this, state(), "Slot::cast"), target, options));
  }
  if (target == pluss::table::ShelfCastTarget::Note) {
    std::vector<Value> out;
    out.reserve(values().size());
    for (const auto& value : values()) out.push_back(slot_value_to_note(value));
    return Slot(std::move(out));
  }

  return slot_map_mixed_shelf(*this, "Slot::cast", [&](const pluss::table::Shelf& shelf) {
    return cast_shelf(shelf, target, options);
  });
}

Slot Slot::astype(pluss::codem::ScalarType dtype) const {
  return cast(pluss::table::ShelfCastTarget::Series,
              pluss::table::ShelfCastOptions{.series_dtype = dtype});
}

SlotValue Slot::sum() const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::sum").sum().shelf()));
}

SlotValue Slot::prod() const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::prod").prod().shelf()));
}

SlotValue Slot::count(bool count_true) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (state() == CellKind::Empty || state() == CellKind::Null) {
    PLUSS_CHECK(count_true, "Slot::count(false) requires Bool Series cells");
    return SlotValue(pluss::make_series(std::vector<std::int64_t>{0}, {1}));
  }
  PLUSS_CHECK(state() != CellKind::Mixed,
              "Slot::count: mixed kinds have no shared count semantics");
  return SlotValue(slot_value_from_shelf_payload(
      slot_family_shelf(*this, state(), "Slot::count").count(count_true).shelf()));
}

SlotValue Slot::any(bool skipnull) const {
  return SlotValue(slot_value_from_shelf_payload(
      slot_numeric_shelf(*this, "Slot::any").any(skipnull).shelf()));
}

SlotValue Slot::all(bool skipnull) const {
  return SlotValue(slot_value_from_shelf_payload(
      slot_numeric_shelf(*this, "Slot::all").all(skipnull).shelf()));
}

SlotValue Slot::mean() const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::mean").mean().shelf()));
}

SlotValue Slot::median() const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::median").median().shelf()));
}

Slot Slot::percentiles(pluss::msharp::RangeView::Double points,
                       std::int64_t min_count) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::percentiles").percentiles(points, min_count));
}

Slot Slot::mode(bool drop_nulls) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(state() != CellKind::Mixed && state() != CellKind::Empty && state() != CellKind::Null,
              "Slot::mode requires one non-null payload kind");
  return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::mode").mode(drop_nulls));
}

Slot Slot::rank(pluss::table::RankTieRule ties,
                pluss::table::RankNullRule nulls,
                bool ascending,
                bool percentage) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::rank").rank(ties, nulls, ascending, percentage));
}

Slot Slot::duplicated(bool keep_first, bool keep_last) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  PLUSS_CHECK(state() != CellKind::Mixed && state() != CellKind::Empty && state() != CellKind::Null,
              "Slot::duplicated requires one non-null payload kind");
  return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::duplicated")
                             .duplicated(keep_first, keep_last));
}

Slot Slot::repeated() const {
  PLUSS_CHECK(defined(), "Slot::repeated: undefined handle");
  PLUSS_CHECK(state() != CellKind::Mixed && state() != CellKind::Empty && state() != CellKind::Null,
              "Slot::repeated requires one non-null payload kind");
  return slot_from_shelf(slot_family_shelf(*this, state(), "Slot::repeated").repeated());
}

SlotValue Slot::var(bool unbiased) const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::var").var(unbiased).shelf()));
}

SlotValue Slot::var(const pluss::table::StatisticOptions& options) const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::var").var(options).shelf()));
}

SlotValue Slot::std(bool unbiased) const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::std").std(unbiased).shelf()));
}

SlotValue Slot::std(const pluss::table::StatisticOptions& options) const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::std").std(options).shelf()));
}

SlotValue Slot::min() const {
  const auto family = state();
  const auto shelf = family == CellKind::Series
                         ? slot_numeric_shelf(*this, "Slot::min")
                         : slot_family_shelf(*this, family, "Slot::min");
  return SlotValue(slot_value_from_shelf_payload(shelf.min().shelf()));
}

SlotValue Slot::max() const {
  const auto family = state();
  const auto shelf = family == CellKind::Series
                         ? slot_numeric_shelf(*this, "Slot::max")
                         : slot_family_shelf(*this, family, "Slot::max");
  return SlotValue(slot_value_from_shelf_payload(shelf.max().shelf()));
}

SlotValue Slot::csmin() const {
  const auto family = state();
  return SlotValue(slot_value_from_shelf_payload(
      slot_family_shelf(*this, family, "Slot::csmin").csmin().shelf()));
}

SlotValue Slot::csmax() const {
  const auto family = state();
  return SlotValue(slot_value_from_shelf_payload(
      slot_family_shelf(*this, family, "Slot::csmax").csmax().shelf()));
}

Slot Slot::abs() const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::abs").abs());
}

Slot Slot::clip(double min_value, double max_value) const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::clip").clip(min_value, max_value));
}

Slot Slot::log() const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::log").log());
}

Slot Slot::exp() const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::exp").exp());
}

Slot Slot::add(double other) const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::add").add(other));
}

Slot Slot::add(const Slot& other) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::add")
          .add(slot_numeric_shelf(other, "Slot::add")));
}

#define PLUSS_SLOT_NUMERIC_BINARY(method)                                      \
  Slot Slot::method(double other) const {                                      \
    return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::" #method) \
                                       .method(other));                        \
  }                                                                            \
  Slot Slot::method(const Slot& other) const {                                  \
    return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::" #method) \
                                       .method(slot_numeric_shelf(other, "Slot::" #method))); \
  }

PLUSS_SLOT_NUMERIC_BINARY(sub)
PLUSS_SLOT_NUMERIC_BINARY(mul)
PLUSS_SLOT_NUMERIC_BINARY(div)
PLUSS_SLOT_NUMERIC_BINARY(mod)
PLUSS_SLOT_NUMERIC_BINARY(pow)
PLUSS_SLOT_NUMERIC_BINARY(radd)
PLUSS_SLOT_NUMERIC_BINARY(rsub)
PLUSS_SLOT_NUMERIC_BINARY(rmul)
PLUSS_SLOT_NUMERIC_BINARY(rdiv)
PLUSS_SLOT_NUMERIC_BINARY(truediv)
PLUSS_SLOT_NUMERIC_BINARY(rtruediv)
PLUSS_SLOT_NUMERIC_BINARY(floordiv)
PLUSS_SLOT_NUMERIC_BINARY(rfloordiv)
PLUSS_SLOT_NUMERIC_BINARY(rmod)
PLUSS_SLOT_NUMERIC_BINARY(rpow)

#undef PLUSS_SLOT_NUMERIC_BINARY

Slot Slot::round(std::int64_t decimals) const {
  return slot_from_numeric_shelf(slot_numeric_shelf(*this, "Slot::round").round(decimals));
}

Slot Slot::bucketize(pluss::msharp::RangeView::Double bins,
                     pluss::msharp::RangeView::Int labels,
                     bool right,
                     bool include_lowest) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::bucketize")
          .bucketize(bins, labels, right, include_lowest));
}

Slot Slot::window(std::int64_t width, pluss::table::ShelfWindowOp op,
                  std::int64_t min_periods) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::window")
          .window(width, op, min_periods));
}

Slot Slot::weigh(pluss::msharp::RangeView::Double weights,
                 pluss::table::WindowStatistic statistic,
                 std::int64_t min_count) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::weigh").weigh(weights, statistic, min_count));
}

Slot Slot::bounded(const pluss::table::WindowBoundsFn& bounds,
                   pluss::table::WindowStatistic statistic,
                   const pluss::table::WindowOptions& options) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::bounded").bounded(bounds, statistic, options));
}

double Slot::corr(const Slot& other, pluss::table::ShelfCorrMethod method) const {
  return slot_numeric_shelf(*this, "Slot::corr")
      .corr(slot_numeric_shelf(other, "Slot::corr"), method);
}

SlotValue Slot::corr_with(const Slot& other,
                     pluss::table::ShelfCorrMethod method,
                     std::int64_t min_count) const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::corr_with")
      .corr_with(slot_numeric_shelf(other, "Slot::corr_with"), method, min_count).shelf()));
}

SlotValue Slot::covar(const Slot& other,
                 const pluss::table::StatisticOptions& options) const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::covar")
      .covar(slot_numeric_shelf(other, "Slot::covar"), options).shelf()));
}

SlotValue Slot::matmul(const Slot& other) const {
  return SlotValue(slot_value_from_shelf_payload(slot_numeric_shelf(*this, "Slot::matmul")
      .matmul(slot_numeric_shelf(other, "Slot::matmul")).shelf()));
}

Slot Slot::compare(double other, pluss::table::ShelfBinaryCompareOp op) const {
  // Equality on a mixed Slot: a cell of another kind is simply not equal.
  if (slot_is_equality(op) && state() == CellKind::Mixed)
    return slot_mixed_equality(*this, CellKind::Series, op == pluss::table::ShelfBinaryCompareOp::Ne,
                               [&](const Slot& part) { return part.compare(other, op); });
  return slot_from_shelf(slot_numeric_shelf(*this, "Slot::compare").compare(other, op));
}

Slot Slot::compare(std::string_view other, pluss::table::ShelfBinaryCompareOp op) const {
  const auto family = state();
  if (slot_is_equality(op) && family == CellKind::Mixed)
    return slot_mixed_equality(*this, CellKind::Note, op == pluss::table::ShelfBinaryCompareOp::Ne,
                               [&](const Slot& part) { return part.compare(other, op); });
  return slot_from_shelf(slot_family_shelf(*this, family, "Slot::compare").compare(other, op));
}

Slot Slot::compare(const Slot& other, pluss::table::ShelfBinaryCompareOp op) const {
  const auto family = state();
  if (slot_is_equality(op) && (family == CellKind::Mixed || other.state() == CellKind::Mixed ||
                               (family != other.state() && family != CellKind::Null &&
                                other.state() != CellKind::Null && family != CellKind::Empty)))
    return slot_mixed_equality_pair(*this, other, op);
  PLUSS_CHECK(family == other.state(), "Slot::compare: operands must have the same payload kind");
  return slot_from_shelf(slot_family_shelf(*this, family, "Slot::compare")
                             .compare(slot_family_shelf(other, family, "Slot::compare"), op));
}

#define PLUSS_SLOT_NAMED_COMPARE(method, op)                               \
  Slot Slot::method(double other) const { return compare(other, op); }     \
  Slot Slot::method(std::string_view other) const { return compare(other, op); } \
  Slot Slot::method(const Slot& other) const { return compare(other, op); }

PLUSS_SLOT_NAMED_COMPARE(eq, pluss::table::ShelfBinaryCompareOp::Eq)
PLUSS_SLOT_NAMED_COMPARE(ne, pluss::table::ShelfBinaryCompareOp::Ne)
PLUSS_SLOT_NAMED_COMPARE(lt, pluss::table::ShelfBinaryCompareOp::Lt)
PLUSS_SLOT_NAMED_COMPARE(le, pluss::table::ShelfBinaryCompareOp::Le)
PLUSS_SLOT_NAMED_COMPARE(gt, pluss::table::ShelfBinaryCompareOp::Gt)
PLUSS_SLOT_NAMED_COMPARE(ge, pluss::table::ShelfBinaryCompareOp::Ge)
#undef PLUSS_SLOT_NAMED_COMPARE

#define PLUSS_SLOT_NAMED_LOGIC(method)                                          \
  Slot Slot::method(const Slot& other) const {                                  \
    return slot_from_shelf(slot_numeric_shelf(*this, "Slot::" #method)         \
        .method(slot_numeric_shelf(other, "Slot::" #method)));                 \
  }

PLUSS_SLOT_NAMED_LOGIC(land)
PLUSS_SLOT_NAMED_LOGIC(rand)
PLUSS_SLOT_NAMED_LOGIC(lor)
PLUSS_SLOT_NAMED_LOGIC(ror)
PLUSS_SLOT_NAMED_LOGIC(lxor)
PLUSS_SLOT_NAMED_LOGIC(rxor)
#undef PLUSS_SLOT_NAMED_LOGIC

Slot Slot::between(double lo, double hi, bool inclusive) const {
  return slot_from_shelf(slot_numeric_shelf(*this, "Slot::between").between(lo, hi, inclusive));
}

Slot Slot::between(double lo, double hi, bool include_left, bool include_right) const {
  return slot_from_shelf(slot_numeric_shelf(*this, "Slot::between")
                             .between(lo, hi, include_left, include_right));
}

Slot Slot::between(std::string_view lo, std::string_view hi, bool inclusive) const {
  const auto family = state();
  return slot_from_shelf(slot_family_shelf(*this, family, "Slot::between").between(lo, hi, inclusive));
}

Slot Slot::between(std::string_view lo, std::string_view hi, bool include_left, bool include_right) const {
  const auto family = state();
  return slot_from_shelf(slot_family_shelf(*this, family, "Slot::between")
                             .between(lo, hi, include_left, include_right));
}

Slot Slot::between(const Slot& lo, const Slot& hi, bool inclusive) const {
  return between(lo, hi, inclusive, inclusive);
}

Slot Slot::between(const Slot& lo, const Slot& hi, bool include_left, bool include_right) const {
  const auto family = state();
  return slot_from_shelf(slot_family_shelf(*this, family, "Slot::between")
                             .between(slot_family_shelf(lo, family, "Slot::between"),
                                      slot_family_shelf(hi, family, "Slot::between"),
                                      include_left, include_right));
}

Slot Slot::cumsum(bool skip_nulls) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::cumsum").cumsum(skip_nulls));
}

Slot Slot::cumprod(bool skip_nulls) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::cumprod").cumprod(skip_nulls));
}

Slot Slot::cummin(bool skip_nulls) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::cummin").cummin(skip_nulls));
}

Slot Slot::cummax(bool skip_nulls) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::cummax").cummax(skip_nulls));
}

Slot Slot::scan(pluss::table::ScanStatistic statistic, bool skip_nulls) const {
  return slot_from_numeric_shelf(
      slot_numeric_shelf(*this, "Slot::scan").scan(statistic, skip_nulls));
}

SlotValue Slot::se(pluss::table::ErrorTarget target,
              const pluss::table::StatisticOptions& options) const {
  return SlotValue(slot_value_from_shelf_payload(
      slot_numeric_shelf(*this, "Slot::se").se(target, options).shelf()));
}

SlotValue Slot::skew(std::int64_t min_count) const {
  return SlotValue(slot_value_from_shelf_payload(
      slot_numeric_shelf(*this, "Slot::skew").skew(min_count).shelf()));
}

SlotValue Slot::kurtosis(std::int64_t min_count) const {
  return SlotValue(slot_value_from_shelf_payload(
      slot_numeric_shelf(*this, "Slot::kurtosis").kurtosis(min_count).shelf()));
}

bool Slot::streamable() const {
  if (!defined()) return false;
  return slot_profile(impl_ref_()).stream_compatible;
}

void Slot::ensure_streamable(std::string_view where) const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  const auto& profile = slot_profile(impl_ref_());
  PLUSS_CHECK(profile.stream_compatible,
              std::string(where.empty() ? "Slot" : where) +
                  ": slot is not stream-compatible (kind=" + slot_kind_name(profile.kind) + ")");
}

pluss::kindle::Stream Slot::kindelize() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (state() == CellKind::Empty) {
    return pluss::kindle::Stream(pluss::make_note(std::vector<std::string>{}));
  }
  ensure_streamable("Slot::kindelize");
  return pluss::kindle::Stream::from_shelf(tabelize());
}

Slot Slot::scribbelize() const { return *this; }

pluss::Series Slot::as_series() const { return tabelize().as_series(); }
pluss::Note Slot::as_note() const { return tabelize().as_note(); }
pluss::Timeline Slot::as_timeline() const { return tabelize().as_timeline(); }
pluss::Duration Slot::as_duration() const { return tabelize().as_duration(); }

pluss::table::Shelf Slot::tabelize() const {
  PLUSS_CHECK(defined(), "Slot: undefined handle");
  if (state() == CellKind::Empty) {
    // A typed column that lost every cell keeps its payload: no cells of a number column are an empty number column.
    if (kind() == SlotKind::Series) return pluss::table::Shelf(pluss::series::zeros({0}, pluss::codem::ScalarType::Float64));
    return pluss::table::Shelf(pluss::make_note(std::vector<std::string>{}));
  }
  if (auto packed = impl_ref_().compact_shelf()) return *packed;
  return slot_family_shelf_raw(*this, state(), "Slot::tabelize");
}
