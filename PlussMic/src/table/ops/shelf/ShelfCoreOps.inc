Shelf::Shelf(pluss::msharp::intrusive_ptr<detail::ShelfImpl> impl) : impl_(std::move(impl)) {}

Shelf::Shelf() = default;

namespace {

std::optional<Shelf> range_display_labels_from_options_(std::int64_t size,
                                                         const ShelfOptions& options) {
  if (!options.rangelbl) {
    return std::nullopt;
  }
  return default_shelf_cases_(size);
}

pluss::msharp::intrusive_ptr<detail::ShelfImpl> build_shelf_impl_with_options_(
    Payload payload,
    std::optional<pluss::Series> validity_mask,
    const ShelfOptions& options) {
  const auto size = std::visit([](const auto& value) { return infer_size(value); }, payload);
  return build_impl(std::move(payload),
                    std::move(validity_mask),
                    range_display_labels_from_options_(size, options),
                    std::nullopt,
                    options.rangelbl ? LabelKind::Case : LabelKind::Default);
}

} // namespace

Shelf::Shelf(const pluss::Series& data, std::optional<pluss::Series> validity_mask)
    : impl_(build_impl(Payload{data}, std::move(validity_mask))) {}

Shelf::Shelf(const pluss::Series& data, const ShelfOptions& options)
    : impl_(build_shelf_impl_with_options_(Payload{data}, std::nullopt, options)) {}

Shelf::Shelf(const pluss::Series& data,
               std::optional<pluss::Series> validity_mask,
               const ShelfOptions& options)
    : impl_(build_shelf_impl_with_options_(Payload{data}, std::move(validity_mask), options)) {}

Shelf::Shelf(const pluss::Note& data, std::optional<pluss::Series> validity_mask)
    : impl_(build_impl(Payload{data}, std::move(validity_mask))) {}

Shelf::Shelf(const pluss::Note& data, const ShelfOptions& options)
    : impl_(build_shelf_impl_with_options_(Payload{data}, std::nullopt, options)) {}

Shelf::Shelf(const pluss::Note& data,
               std::optional<pluss::Series> validity_mask,
               const ShelfOptions& options)
    : impl_(build_shelf_impl_with_options_(Payload{data}, std::move(validity_mask), options)) {}

Shelf::Shelf(const pluss::Timeline& data, std::optional<pluss::Series> validity_mask)
    : impl_(build_impl(Payload{data}, std::move(validity_mask))) {}

Shelf::Shelf(const pluss::Timeline& data, const ShelfOptions& options)
    : impl_(build_shelf_impl_with_options_(Payload{data}, std::nullopt, options)) {}

Shelf::Shelf(const pluss::Timeline& data,
               std::optional<pluss::Series> validity_mask,
               const ShelfOptions& options)
    : impl_(build_shelf_impl_with_options_(Payload{data}, std::move(validity_mask), options)) {}

Shelf::Shelf(const pluss::Duration& data, std::optional<pluss::Series> validity_mask)
    : impl_(build_impl(Payload{data}, std::move(validity_mask))) {}

Shelf::Shelf(const pluss::Duration& data, const ShelfOptions& options)
    : impl_(build_shelf_impl_with_options_(Payload{data}, std::nullopt, options)) {}

Shelf::Shelf(const pluss::Duration& data,
               std::optional<pluss::Series> validity_mask,
               const ShelfOptions& options)
    : impl_(build_shelf_impl_with_options_(Payload{data}, std::move(validity_mask), options)) {}

Shelf::Shelf(const Shelf& other) = default;
Shelf::Shelf(Shelf&& other) noexcept = default;
Shelf& Shelf::operator=(const Shelf& other) = default;
Shelf& Shelf::operator=(Shelf&& other) noexcept = default;
Shelf::~Shelf() = default;

bool Shelf::defined() const noexcept { return static_cast<bool>(impl_); }
bool Shelf::unique() const noexcept { return impl_.unique(); }
bool Shelf::same_payload_(const Shelf& other) const noexcept {
  return impl_.get() == other.impl_.get();
}

const detail::ShelfImpl& Shelf::impl_ref_() const {
  PLUSS_CHECK(defined(), "Shelf: undefined handle");
  return *impl_;
}

detail::ShelfImpl& Shelf::mut_impl_() {
  PLUSS_CHECK(defined(), "Shelf: undefined handle");
  if (!impl_.unique()) {
    impl_ = clone_impl(*impl_);
  }
  return *impl_;
}

namespace detail {

LabelKind label_kind(const Shelf& shelf) {
  return shelf.impl_ref_().label_kind_;
}

Shelf with_label_kind(const Shelf& shelf, LabelKind kind) {
  auto out = shelf;
  return with_label_kind_(out, kind);
}

Shelf& with_label_kind_(Shelf& shelf, LabelKind kind) {
  shelf.mut_impl_().label_kind_ = kind;
  return shelf;
}

} // namespace detail

std::int64_t Shelf::size() const { return impl_ref_().size_; }
std::int64_t Shelf::ncases() const { return size(); }
std::pair<std::int64_t, std::int64_t> Shelf::shape() const {
  return {size(), 1};
}
ShelfKind Shelf::kind() const { return impl_ref_().kind_; }
std::string Shelf::ptype() const {
  switch (kind()) {
    case ShelfKind::Series:
      return "Series";
    case ShelfKind::Note:
      return "Note";
    case ShelfKind::Timeline:
      return "Timeline";
    case ShelfKind::Duration:
      return "Duration";
  }
  return "Unknown";
}
std::string Shelf::dtype() const { return impl_ref_().dtype_; }
ShelfValue Shelf::value() const { return ShelfValue(*this); }

pluss::kindle::Stream Shelf::kindelize() const {
  return pluss::kindle::Stream::from_shelf(*this);
}

pluss::scribble::Slot Shelf::scribbelize() const {
  return pluss::scribble::Slot::from_shelf(*this);
}
bool Shelf::is_valid(std::int64_t row) const {
  const auto idx = normalize_index(row, size());
  if (!has_mask()) {
    return true;
  }
  const auto& mask = *validity_mask();
  if (mask.platform() == pluss::codem::Platform::CPU &&
      mask.scalar_type() == pluss::codem::ScalarType::Bool &&
      mask.is_contiguous()) {
    return reinterpret_cast<const bool*>(mask.raw_data())[static_cast<std::size_t>(idx)];
  }
  return mask.host<bool>().array().data.at(static_cast<std::size_t>(idx));
}

bool Shelf::has_mask() const { return impl_ref_().validity_mask_.has_value(); }

const std::optional<pluss::Series>& Shelf::validity_mask() const {
  return impl_ref_().validity_mask_;
}

bool Shelf::has_labels() const {
  return impl_ref_().display_labels_.has_value();
}

Shelf Shelf::display_labels() const {
  const auto& src = impl_ref_();
  PLUSS_CHECK(src.display_labels_.has_value(), "Shelf::display_labels: labels are not set");
  return *src.display_labels_;
}

Shelf Shelf::with_labels(const Shelf& labels) const {
  PLUSS_CHECK(labels.defined(), "Shelf::with_labels: labels are undefined");
  PLUSS_CHECK(labels.size() == size(), "Shelf::with_labels: labels length mismatch");
  auto clean_labels = labels.label().reset();

  const auto& src = impl_ref_();
  return Shelf(build_impl(src.payload_,
                           src.validity_mask_,
                           std::move(clean_labels),
                           src.display_name_,
                           LabelKind::Custom));
}

Shelf& Shelf::with_labels_(const Shelf& labels) {
  PLUSS_CHECK(labels.defined(), "Shelf::with_labels_: labels are undefined");
  PLUSS_CHECK(labels.size() == size(), "Shelf::with_labels_: labels length mismatch");

  auto& w = mut_impl_();
  w.display_labels_ = labels.label().reset();
  w.label_kind_ = LabelKind::Custom;
  return *this;
}

Shelf Shelf::clear_labels() const {
  const auto& src = impl_ref_();
  return Shelf(build_impl(src.payload_, src.validity_mask_, std::nullopt, src.display_name_));
}

Shelf& Shelf::clear_labels_() {
  mut_impl_().display_labels_.reset();
  mut_impl_().label_kind_ = LabelKind::Default;
  return *this;
}

bool Shelf::has_caselbl() const {
  return has_labels();
}

Shelf Shelf::caselbl() const {
  if (has_labels()) {
    return display_labels();
  }
  return default_shelf_cases_(size());
}

Shelf Shelf::caselbl(const Shelf& labels) const {
  return with_labels(labels);
}

Shelf& Shelf::caselbl_(const Shelf& labels) {
  return with_labels_(labels);
}

Shelf Shelf::rangelbl() const {
  auto out = with_labels(default_shelf_cases_(size()));
  return detail::with_label_kind(out, LabelKind::Case);
}

Shelf& Shelf::rangelbl_() {
  with_labels_(default_shelf_cases_(size()));
  detail::with_label_kind_(*this, LabelKind::Case);
  return *this;
}

Shelf Shelf::clear_caselbl() const {
  return clear_labels();
}

Shelf& Shelf::clear_caselbl_() {
  return clear_labels_();
}

ShelfLabelAccessor Shelf::label() const {
  return ShelfLabelAccessor(*this);
}

ShelfLabelAccessor::ShelfLabelAccessor(Shelf base)
    : base_(std::move(base)) {}

Shelf ShelfLabelAccessor::values() const {
  return base_.caselbl();
}

bool ShelfLabelAccessor::has() const {
  return base_.has_caselbl();
}

Shelf ShelfLabelAccessor::set(const Shelf& labels) const {
  return base_.caselbl(labels);
}

Shelf ShelfLabelAccessor::range() const {
  return base_.rangelbl();
}

Shelf ShelfLabelAccessor::reset() const {
  return base_.clear_caselbl();
}

Shelf ShelfLabelAccessor::align(const Shelf& target_labels, const AlignOptions& options) const {
  return base_.align(target_labels, options);
}

namespace {

std::string label_key_at_(const Shelf& labels, std::int64_t row) {
  return detail::valid_at(labels, row) ? shelf_scalar_string_at(labels, row) : std::string{"<NULL>"};
}

Shelf make_position_shelf_(const std::vector<std::int64_t>& positions, const Shelf* labels = nullptr) {
  auto out = Shelf(pluss::make_series(positions));
  if (labels != nullptr && labels->defined() && labels->size() == out.size()) {
    out = out.label().set(*labels);
  }
  return out;
}

Shelf make_label_note_shelf_(const std::vector<std::string>& values, std::string_view display_name) {
  return Shelf(pluss::make_note(values)).label().reset().name(std::string(display_name));
}

struct LabelSetOperands_ {
  Shelf left{};
  Shelf right{};
  bool dtype_preserving{false};
};

bool same_payload_platform_(const Shelf& left, const Shelf& right) {
  return shelf_payload_platform_(left) == shelf_payload_platform_(right);
}

Shelf series_label_as_(const Shelf& value,
                        pluss::codem::ScalarType dtype,
                        pluss::codem::Platform platform) {
  auto series = value.as_series();
  if (series.scalar_type() != dtype) {
    series = series.to(dtype);
  }
  if (series.platform() != platform) {
    series = series.to(platform);
  }
  return Shelf(series, detail::validity_mask(value)).label().reset();
}

Shelf timeline_payload_(const Shelf& value) {
  if (value.kind() == ShelfKind::Timeline) {
    return value;
  }
  PLUSS_FAIL("Shelf::label: expected temporal payload");
}

LabelSetOperands_ label_set_operands_(const Shelf& left, const Shelf& right) {
  if (left.kind() == right.kind()) {
    if (left.kind() == ShelfKind::Series) {
      const auto platform = left.as_series().platform();
      if (left.as_series().scalar_type() == right.as_series().scalar_type()) {
        const auto dtype = left.as_series().scalar_type();
        return {series_label_as_(left, dtype, platform), series_label_as_(right, dtype, platform), true};
      }
      if (is_numeric_series_type(left.as_series()) && is_numeric_series_type(right.as_series())) {
        return {
            series_label_as_(left, pluss::codem::ScalarType::Float64, platform),
            series_label_as_(right, pluss::codem::ScalarType::Float64, platform),
            true};
      }
      return {left, right, false};
    }
    if (!same_payload_platform_(left, right)) {
      return {left, right, false};
    }
    return {left.label().reset(), right.label().reset(), true};
  }

  const auto left_temporal = left.kind() == ShelfKind::Timeline;
  const auto right_temporal = right.kind() == ShelfKind::Timeline;
  if (left_temporal && right_temporal && same_payload_platform_(timeline_payload_(left), timeline_payload_(right))) {
    return {timeline_payload_(left).label().reset(), timeline_payload_(right).label().reset(), true};
  }

  if (left.kind() == ShelfKind::Series && right.kind() == ShelfKind::Series &&
      is_numeric_series_type(left.as_series()) && is_numeric_series_type(right.as_series())) {
    const auto platform = left.as_series().platform();
    return {
        series_label_as_(left, pluss::codem::ScalarType::Float64, platform),
        series_label_as_(right, pluss::codem::ScalarType::Float64, platform),
        true};
  }

  return {left, right, false};
}

Shelf label_take_reset_(const Shelf& labels, const std::vector<std::int64_t>& indices) {
  return labels.take(std::span<const std::int64_t>(indices.data(), indices.size())).label().reset();
}

Shelf label_concat_reset_(const Shelf& left,
                           const std::vector<std::int64_t>& left_indices,
                           const Shelf& right,
                           const std::vector<std::int64_t>& right_indices,
                           std::string_view display_name) {
  auto left_part = label_take_reset_(left, left_indices);
  auto right_part = label_take_reset_(right, right_indices);
  if (left_part.size() == 0) {
    return right_part.name(std::string(display_name));
  }
  if (right_part.size() == 0) {
    return left_part.name(std::string(display_name));
  }
  return left_part.append(right_part).label().reset().name(std::string(display_name));
}

std::unordered_set<std::string> label_key_set_(const Shelf& labels) {
  std::unordered_set<std::string> out;
  out.reserve(static_cast<std::size_t>(labels.size()));
  for (std::int64_t row = 0; row < labels.size(); ++row) {
    out.insert(label_key_at_(labels, row));
  }
  return out;
}

std::unordered_map<std::string, std::vector<std::int64_t>> label_positions_by_key_(const Shelf& labels) {
  std::unordered_map<std::string, std::vector<std::int64_t>> out;
  out.reserve(static_cast<std::size_t>(labels.size()));
  for (std::int64_t row = 0; row < labels.size(); ++row) {
    out[label_key_at_(labels, row)].push_back(row);
  }
  return out;
}

} // namespace

Shelf ShelfLabelAccessor::unite(const Shelf& other) const {
  const auto raw_left = values();
  const auto operands = label_set_operands_(raw_left, other);
  const auto& left = operands.left;
  const auto& right = operands.right;
  std::unordered_set<std::string> seen;
  seen.reserve(static_cast<std::size_t>(left.size() + right.size()));
  std::vector<std::string> fallback;
  fallback.reserve(static_cast<std::size_t>(left.size() + right.size()));
  std::vector<std::int64_t> left_indices;
  std::vector<std::int64_t> right_indices;
  left_indices.reserve(static_cast<std::size_t>(left.size()));
  right_indices.reserve(static_cast<std::size_t>(right.size()));
  for (std::int64_t row = 0; row < left.size(); ++row) {
    auto key = label_key_at_(left, row);
    if (seen.insert(key).second) {
      if (operands.dtype_preserving) {
        left_indices.push_back(row);
      } else {
        fallback.push_back(std::move(key));
      }
    }
  }
  for (std::int64_t row = 0; row < right.size(); ++row) {
    auto key = label_key_at_(right, row);
    if (seen.insert(key).second) {
      if (operands.dtype_preserving) {
        right_indices.push_back(row);
      } else {
        fallback.push_back(std::move(key));
      }
    }
  }
  if (!operands.dtype_preserving) {
    return make_label_note_shelf_(fallback, "unite");
  }
  return label_concat_reset_(left, left_indices, right, right_indices, "unite");
}

Shelf ShelfLabelAccessor::intersect(const Shelf& other) const {
  const auto raw_left = values();
  const auto operands = label_set_operands_(raw_left, other);
  const auto& left = operands.left;
  const auto& right = operands.right;
  const auto right_keys = label_key_set_(right);
  std::unordered_set<std::string> seen;
  seen.reserve(static_cast<std::size_t>(left.size()));
  std::vector<std::string> fallback;
  std::vector<std::int64_t> left_indices;
  for (std::int64_t row = 0; row < left.size(); ++row) {
    auto key = label_key_at_(left, row);
    if (right_keys.contains(key) && seen.insert(key).second) {
      if (operands.dtype_preserving) {
        left_indices.push_back(row);
      } else {
        fallback.push_back(std::move(key));
      }
    }
  }
  if (!operands.dtype_preserving) {
    return make_label_note_shelf_(fallback, "intersect");
  }
  return label_take_reset_(left, left_indices).name("intersect");
}

Shelf ShelfLabelAccessor::diff(const Shelf& other) const {
  const auto raw_left = values();
  const auto operands = label_set_operands_(raw_left, other);
  const auto& left = operands.left;
  const auto& right = operands.right;
  const auto right_keys = label_key_set_(right);
  std::unordered_set<std::string> seen;
  seen.reserve(static_cast<std::size_t>(left.size()));
  std::vector<std::string> fallback;
  std::vector<std::int64_t> left_indices;
  for (std::int64_t row = 0; row < left.size(); ++row) {
    auto key = label_key_at_(left, row);
    if (!right_keys.contains(key) && seen.insert(key).second) {
      if (operands.dtype_preserving) {
        left_indices.push_back(row);
      } else {
        fallback.push_back(std::move(key));
      }
    }
  }
  if (!operands.dtype_preserving) {
    return make_label_note_shelf_(fallback, "diff");
  }
  return label_take_reset_(left, left_indices).name("diff");
}

Shelf ShelfLabelAccessor::symdiff(const Shelf& other) const {
  const auto raw_left = values();
  const auto operands = label_set_operands_(raw_left, other);
  const auto& left = operands.left;
  const auto& right = operands.right;
  const auto left_keys = label_key_set_(left);
  const auto right_keys = label_key_set_(right);
  std::unordered_set<std::string> seen;
  seen.reserve(static_cast<std::size_t>(left.size() + right.size()));
  std::vector<std::string> fallback;
  std::vector<std::int64_t> left_indices;
  std::vector<std::int64_t> right_indices;
  for (std::int64_t row = 0; row < left.size(); ++row) {
    auto key = label_key_at_(left, row);
    if (!right_keys.contains(key) && seen.insert(key).second) {
      if (operands.dtype_preserving) {
        left_indices.push_back(row);
      } else {
        fallback.push_back(std::move(key));
      }
    }
  }
  for (std::int64_t row = 0; row < right.size(); ++row) {
    auto key = label_key_at_(right, row);
    if (!left_keys.contains(key) && seen.insert(key).second) {
      if (operands.dtype_preserving) {
        right_indices.push_back(row);
      } else {
        fallback.push_back(std::move(key));
      }
    }
  }
  if (!operands.dtype_preserving) {
    return make_label_note_shelf_(fallback, "symdiff");
  }
  return label_concat_reset_(left, left_indices, right, right_indices, "symdiff");
}

Shelf ShelfLabelAccessor::find(const Shelf& targets) const {
  const auto labels = values();
  const auto& target_labels = targets;
  const auto positions_by_key = label_positions_by_key_(labels);
  std::vector<std::int64_t> positions;
  positions.reserve(static_cast<std::size_t>(target_labels.size()));
  for (std::int64_t row = 0; row < target_labels.size(); ++row) {
    const auto key = label_key_at_(target_labels, row);
    const auto it = positions_by_key.find(key);
    positions.push_back(it == positions_by_key.end() || it->second.empty() ? -1 : it->second.front());
  }
  return make_position_shelf_(positions, &target_labels).name("find");
}

Shelf ShelfLabelAccessor::pos(double value) const {
  const auto singleton = Shelf(pluss::make_series({value}));
  return pos(label_key_at_(singleton, 0));
}

Shelf ShelfLabelAccessor::pos(std::string_view value) const {
  const auto labels = values();
  std::vector<std::int64_t> positions;
  for (std::int64_t row = 0; row < labels.size(); ++row) {
    if (label_key_at_(labels, row) == value) {
      positions.push_back(row);
    }
  }
  PLUSS_CHECK(!positions.empty(), "Shelf::label().pos: label not found");
  return make_position_shelf_(positions).name("pos");
}

Shelf ShelfLabelAccessor::slice(std::string_view start, std::string_view stop) const {
  const auto labels = values();
  std::optional<std::int64_t> begin;
  std::optional<std::int64_t> end;
  for (std::int64_t row = 0; row < labels.size(); ++row) {
    const auto key = label_key_at_(labels, row);
    if (!begin.has_value() && key == start) {
      begin = row;
    }
    if (key == stop) {
      end = row;
    }
  }
  PLUSS_CHECK(begin.has_value(), "Shelf::label().slice: start label not found");
  PLUSS_CHECK(end.has_value(), "Shelf::label().slice: stop label not found");
  PLUSS_CHECK(*begin <= *end, "Shelf::label().slice: start label occurs after stop label");
  return labels.slice(*begin, *end + 1).name("slice");
}

Shelf ShelfLabelAccessor::fillnull(double value) const {
  return base_.caselbl(base_.caselbl().fillnull(value));
}

Shelf ShelfLabelAccessor::fillnull(std::string_view value) const {
  return base_.caselbl(base_.caselbl().fillnull(value));
}

Shelf ShelfLabelAccessor::fillnull(const pluss::Timeline& value) const {
  return base_.caselbl(base_.caselbl().fillnull(value));
}

Shelf ShelfLabelAccessor::fillnull(const pluss::Duration& value) const {
  return base_.caselbl(base_.caselbl().fillnull(value));
}

Shelf ShelfLabelAccessor::duplicated(bool keep_first, bool keep_last) const {
  const auto labels = values();
  return labels.duplicated(keep_first, keep_last).label().set(labels).name("duplicated");
}

Shelf ShelfLabelAccessor::repeated() const {
  const auto labels = values();
  return labels.repeated().label().set(labels).name("repeated");
}

Shelf ShelfLabelAccessor::distinct(bool dropnull) const {
  return values().distinct(dropnull).name("distinct");
}

Shelf ShelfLabelAccessor::freq(std::int64_t top_n, bool dropnull) const {
  return detail::freq_count_shelf(values(), top_n, dropnull, "freq");
}

Shelf ShelfLabelAccessor::has(const Shelf& values) const {
  const auto labels = this->values();
  return labels.has(values).label().set(labels).name("has");
}

Shelf ShelfLabelAccessor::isnull() const {
  const auto labels = values();
  return labels.isnull().label().set(labels).name("isnull");
}

Shelf ShelfLabelAccessor::notnull() const {
  const auto labels = values();
  return labels.notnull().label().set(labels).name("notnull");
}

Shelf ShelfLabelAccessor::map(const std::function<ShelfValue(const ShelfValue&)>& fn) const {
  return base_.caselbl(values().map(fn));
}

Shelf ShelfLabelAccessor::take(pluss::msharp::RangeView::Int indices) const {
  std::vector<std::int64_t> owned;
  owned.reserve(indices.size());
  for (const auto idx : indices) {
    owned.push_back(idx);
  }
  return values().take(std::span<const std::int64_t>(owned.data(), owned.size()));
}

Shelf ShelfLabelAccessor::slice(std::int64_t start, std::int64_t stop) const {
  return values().slice(start, stop);
}

Shelf ShelfLabelAccessor::sort(bool ascending, bool nulls_last) const {
  const auto labels = values();
  std::vector<std::int64_t> positions(static_cast<std::size_t>(labels.size()));
  std::iota(positions.begin(), positions.end(), static_cast<std::int64_t>(0));
  const auto sorted = labels.label().set(Shelf(pluss::make_series(positions))).arrange(ascending, nulls_last);
  return base_.take(sorted.label().values().as_series().host<std::int64_t>());
}

bool ShelfLabelAccessor::monotonic(bool ascending, bool strict, bool nulls_last) const {
  const auto labels = values();
  for (std::int64_t row = 1; row < labels.size(); ++row) {
    const auto cmp = detail::compare_rows(labels, row - 1, row, nulls_last);
    if (ascending) {
      if (strict ? cmp >= 0 : cmp > 0) {
        return false;
      }
    } else if (strict ? cmp <= 0 : cmp < 0) {
      return false;
    }
  }
  return true;
}

Shelf Shelf::align(const Shelf& target_labels, const AlignOptions& options) const {
  return align_shelf_to_label_values_(*this, target_labels, options, "Shelf::align");
}

bool Shelf::named() const {
  return impl_ref_().display_name_.has_value();
}

std::string Shelf::name() const {
  const auto& src = impl_ref_();
  PLUSS_CHECK(src.display_name_.has_value(), "Shelf::name: name is not set");
  return *src.display_name_;
}

Shelf Shelf::name(std::string value) const {
  const auto& src = impl_ref_();
  PLUSS_CHECK(!value.empty(), "Shelf::name(value): name must not be empty");
  return Shelf(build_impl(src.payload_,
                           src.validity_mask_,
                           src.display_labels_,
                           std::move(value),
                           src.label_kind_));
}

Shelf Shelf::unname() const {
  const auto& src = impl_ref_();
  return Shelf(build_impl(src.payload_,
                           src.validity_mask_,
                           src.display_labels_,
                           std::nullopt,
                           src.label_kind_));
}

Shelf Shelf::with_mask(const pluss::Series& validity_mask) const {
  const auto& src = impl_ref_();
  return Shelf(build_impl(src.payload_,
                           validity_mask,
                           src.display_labels_,
                           src.display_name_,
                           src.label_kind_));
}

Shelf& Shelf::with_mask_(const pluss::Series& validity_mask) {
  auto& w = mut_impl_();
  validate_validity_mask(validity_mask, w.size_);
  w.validity_mask_ = validity_mask;
  return *this;
}

Shelf Shelf::clear_mask() const {
  const auto& src = impl_ref_();
  return Shelf(build_impl(src.payload_,
                           std::nullopt,
                           src.display_labels_,
                           src.display_name_,
                           src.label_kind_));
}

Shelf& Shelf::clear_mask_() {
  auto& w = mut_impl_();
  w.validity_mask_.reset();
  return *this;
}

Shelf Shelf::isnull() const {
  auto out = Shelf(shelf_non_missing_mask(*this).logical_not());
  return detail::has_labels(*this)
             ? detail::with_labels(out, detail::display_labels(*this))
             : out;
}

Shelf Shelf::notnull() const {
  auto out = Shelf(shelf_non_missing_mask(*this));
  return detail::has_labels(*this)
             ? detail::with_labels(out, detail::display_labels(*this))
             : out;
}

Shelf Shelf::isnan() const { return shelf_nonfinite_mask(*this, nonfinite::Kind::Nan, false); }
namespace {
std::int64_t shelf_count_flags(const Shelf& flags) {
  if (flags.size() == 0) {
    return 0;
  }
  return flags.as_series().to(pluss::codem::ScalarType::Int64).sum().template item<std::int64_t>();
}
}  // namespace

std::int64_t Shelf::nnull() const { return shelf_count_flags(isnull()); }
std::int64_t Shelf::nnan() const { return shelf_count_flags(isnan()); }
std::int64_t Shelf::nposinf() const { return shelf_count_flags(isposinf()); }
std::int64_t Shelf::nneginf() const { return shelf_count_flags(isneginf()); }

Shelf Shelf::notnan() const { return shelf_nonfinite_mask(*this, nonfinite::Kind::Nan, true); }
Shelf Shelf::isinf() const { return shelf_nonfinite_mask(*this, nonfinite::Kind::Inf, false); }
Shelf Shelf::isposinf() const { return shelf_nonfinite_mask(*this, nonfinite::Kind::PosInf, false); }
Shelf Shelf::isneginf() const { return shelf_nonfinite_mask(*this, nonfinite::Kind::NegInf, false); }
Shelf Shelf::notinf() const { return shelf_nonfinite_mask(*this, nonfinite::Kind::Inf, true); }
Shelf Shelf::dropnan() const { return shelf_drop_nonfinite(*this, nonfinite::Kind::Nan); }
Shelf Shelf::dropinvalid() const {
  const auto bad = invalid().as_series().to(pluss::codem::ScalarType::Bool).host<bool>();
  std::vector<std::int64_t> keep;
  keep.reserve(bad.size());
  for (std::size_t i = 0; i < bad.size(); ++i) {
    if (!bad[i]) keep.push_back(static_cast<std::int64_t>(i));
  }
  return keep.size() == bad.size() ? *this : take(keep);
}

Shelf Shelf::fillinvalid(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Shelf::fillinvalid"); return fillnull(value).fillnan(value).fillinf(value); }

Shelf Shelf::dropinf() const { return shelf_drop_nonfinite(*this, nonfinite::Kind::Inf); }
Shelf Shelf::dropposinf() const { return shelf_drop_nonfinite(*this, nonfinite::Kind::PosInf); }
Shelf Shelf::dropneginf() const { return shelf_drop_nonfinite(*this, nonfinite::Kind::NegInf); }
Shelf Shelf::fillnan(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Shelf::fillnan"); return shelf_fill_nonfinite(*this, nonfinite::Kind::Nan, value); }
Shelf Shelf::fillinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Shelf::fillinf"); return shelf_fill_nonfinite(*this, nonfinite::Kind::Inf, value); }
Shelf Shelf::fillposinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Shelf::fillposinf"); return shelf_fill_nonfinite(*this, nonfinite::Kind::PosInf, value); }
Shelf Shelf::fillneginf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Shelf::fillneginf"); return shelf_fill_nonfinite(*this, nonfinite::Kind::NegInf, value); }

Shelf Shelf::isfinite() const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::isfinite is only valid for Series payload");
  auto finite = as_series().isfinite();
  if (has_mask()) {
    finite = finite.logical_and(notnull().as_series());
  }
  return Shelf(finite);
}

Shelf Shelf::invalid() const {
  Shelf out;
  if (kind() == ShelfKind::Series) {
    auto invalid = as_series().isfinite().logical_not();
    invalid = invalid.logical_or(isnull().as_series().to(invalid.platform()));
    out = Shelf(invalid);
  } else {
    out = isnull();
  }
  return detail::has_labels(*this)
             ? detail::with_labels(out, detail::display_labels(*this))
             : out;
}

Shelf Shelf::fillnull(double value) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::fillnull(double) is only valid for Series payload");
  const auto missing = notnull().as_series().logical_not();
  if (!has_mask()) {
    return *this;
  }
  auto base = as_series();
  // A whole-number column filled with a fractional value is widened to Float64: truncating 78.75 to 78 would change the fill silently.
  // A whole-number fill keeps the column's dtype.
  if (!base.dtype().is_floating() && !base.dtype().is_complex() && value != std::trunc(value)) {
    base = base.to(base.platform() == pluss::codem::Platform::CPU ? pluss::codem::ScalarType::Float64 : pluss::codem::ScalarType::Float32);
  }
  auto out = pluss::series::where(missing, value, base);
  return Shelf(out, std::nullopt);
}

Shelf Shelf::fillnull(std::string_view value) const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::fillnull(string) is only valid for Note payload");
  if (!has_mask()) {
    return *this;
  }
  const auto valid = validity_mask()->host<bool>();
  std::vector<std::string> values;
  values.reserve(static_cast<std::size_t>(size()));
  for (std::int64_t i = 0; i < size(); ++i) {
    const auto idx = static_cast<std::size_t>(i);
    if (valid[idx]) {
      values.emplace_back(as_note().at(i));
    } else {
      values.emplace_back(value);
    }
  }
  return Shelf(rebuild_note_like(as_note(), values), std::nullopt);
}

Shelf Shelf::fillnull(const pluss::Timeline& value) const {
  PLUSS_CHECK(kind() == ShelfKind::Timeline,
              "Shelf::fillnull(Timeline) is only valid for Timeline payload");
  PLUSS_CHECK(value.defined(), "Shelf::fillnull(Timeline): replacement value is undefined");
  PLUSS_CHECK(value.numel() == 1, "Shelf::fillnull(Timeline): replacement value must be scalar (numel == 1)");
  if (!has_mask()) {
    return *this;
  }

  return Shelf(as_timeline().where(*validity_mask(), value), std::nullopt);
}

Shelf Shelf::fillnull(const pluss::Duration& value) const {
  PLUSS_CHECK(kind() == ShelfKind::Duration,
              "Shelf::fillnull(Duration) is only valid for Duration payload");
  PLUSS_CHECK(value.defined() && value.numel() == 1,
              "Shelf::fillnull(Duration): replacement must contain exactly one value");
  const auto replacement_nanos = value.host().front();
  PLUSS_CHECK(replacement_nanos != pluss::Duration::kNaT,
              "Shelf::fillnull(Duration): replacement cannot be NaT");
  const auto replacement = pluss::duration::nanos(replacement_nanos);
  auto filled = as_duration().fill_nat(replacement);
  if (has_mask()) {
    filled = filled.where(*validity_mask(), replacement);
  }
  return Shelf(std::move(filled), std::nullopt);
}

namespace {

pluss::Series shelf_put_mask_(const Shelf& bool_mask,
                               std::int64_t expected_size,
                               std::string_view where) {
  PLUSS_CHECK(bool_mask.defined(), std::string(where) + ": mask is undefined");
  PLUSS_CHECK(bool_mask.kind() == ShelfKind::Series, std::string(where) + ": mask must be a Series shelf");
  const auto& mask = bool_mask.as_series();
  (void)bool_vec_from_series(mask, expected_size, where);
  return mask;
}

void validate_shelf_put_value_(const Shelf& base,
                                const Shelf& value,
                                std::string_view where) {
  PLUSS_CHECK(value.defined(), std::string(where) + ": replacement value is undefined");
  PLUSS_CHECK(value.kind() == base.kind(),
              std::string(where) + ": replacement kind must match target shelf kind");
  PLUSS_CHECK(value.size() == 1 || value.size() == base.size(),
              std::string(where) + ": replacement value must be scalar-like or match target length");
}

std::optional<pluss::Series> nullify_matches_mask(const Shelf& t,
                                                  const pluss::Series& matches,
                                                  bool& changed);

} // namespace

Shelf Shelf::put(const Shelf& bool_mask, const Shelf& value) const {
  const auto aligned_mask = align_shelf_to_cases_(bool_mask, *this, "Shelf::put(mask)");
  const auto aligned_value = align_shelf_to_cases_(value, *this, "Shelf::put(value)", true);
  const auto mask = shelf_put_mask_(aligned_mask, size(), "Shelf::put");
  validate_shelf_put_value_(*this, aligned_value, "Shelf::put");

  if (kind() == ShelfKind::Note) {
    const auto hit = mask.host<bool>();
    auto out_valid = notnull().as_series().host<bool>();
    std::vector<std::string> out_values;
    out_values.reserve(static_cast<std::size_t>(size()));
    const bool scalar_value = aligned_value.size() == 1;
    for (std::int64_t i = 0; i < size(); ++i) {
        const auto idx = static_cast<std::size_t>(i);
      if (hit[idx]) {
        const auto rhs_row = scalar_value ? static_cast<std::int64_t>(0) : i;
        out_values.emplace_back(aligned_value.as_note().at(rhs_row));
        out_valid[idx] = detail::valid_at(aligned_value, rhs_row);
      } else {
        out_values.emplace_back(as_note().at(i));
      }
    }
    return Shelf(rebuild_note_like(as_note(), out_values), optional_mask_from_valid(out_valid));
  }

  return select({aligned_mask}, {aligned_value}, *this);
}

Shelf Shelf::put(const Shelf& bool_mask, double value) const {
  if (kind() == ShelfKind::Series) {
    const auto& s = as_series();
    return put(bool_mask, Shelf(pluss::series::full({1}, value, s.scalar_type(), s.platform())));
  }
  return put(bool_mask, Shelf(pluss::make_series(std::vector<double>{value}, {1})));
}

Shelf Shelf::put(const Shelf& bool_mask, std::string_view value) const {
  return put(bool_mask, Shelf(pluss::make_note(std::vector<std::string>{std::string(value)})));
}

Shelf Shelf::put(const Shelf& bool_mask, pluss::null_t) const {
  const auto aligned_mask = align_shelf_to_cases_(bool_mask, *this, "Shelf::put(mask)");
  const auto mask = shelf_put_mask_(aligned_mask, size(), "Shelf::put");
  bool changed = false;
  const auto new_mask = nullify_matches_mask(*this, mask, changed);
  if (!changed) {
    return *this;
  }

  switch (kind()) {
    case ShelfKind::Series:
      return Shelf(as_series(), new_mask);
    case ShelfKind::Note:
      return Shelf(as_note(), new_mask);
    case ShelfKind::Timeline:
      return Shelf(as_timeline(), new_mask);
    default:
      PLUSS_FAIL("Shelf::put(null): unsupported payload kind");
  }
}

Shelf Shelf::select(pluss::msharp::RangeView::Of<Shelf> conditions,
                      pluss::msharp::RangeView::Of<Shelf> choices,
                      const Shelf& default_value) {
  PLUSS_CHECK(!conditions.empty(), "Shelf::select: at least one condition is required");
  PLUSS_CHECK(conditions.size() == choices.size(),
              "Shelf::select: condition/choice count mismatch");
  PLUSS_CHECK(default_value.defined(), "Shelf::select: default value is undefined");

  const auto out_kind = choices[0].kind();
  PLUSS_CHECK(default_value.kind() == out_kind,
              "Shelf::select: default value kind must match choice kind");

  std::vector<pluss::Series> cond_masks;
  cond_masks.reserve(conditions.size());
  for (const auto& cond : conditions) {
    PLUSS_CHECK(cond.defined(), "Shelf::select: condition is undefined");
    PLUSS_CHECK(cond.kind() == ShelfKind::Series,
                "Shelf::select: conditions must be Series-backed boolean masks");
    PLUSS_CHECK(cond.as_series().scalar_type() == pluss::codem::ScalarType::Bool,
                "Shelf::select: conditions must use Bool dtype");
    cond_masks.push_back(cond.as_series());
  }
  const auto output_size = cond_masks.front().numel();
  for (const auto& mask : cond_masks) {
    PLUSS_CHECK(mask.numel() == output_size,
                "Shelf::select: all conditions must have the same length");
  }

  auto validity_series = [](const Shelf& t) -> pluss::Series {
    if (t.has_mask()) {
      return t.notnull().as_series();
    }
    return pluss::series::ones({1}, pluss::codem::ScalarType::Bool);
  };

  std::vector<pluss::Series> choice_validity;
  choice_validity.reserve(choices.size());
  for (const auto& choice : choices) {
    PLUSS_CHECK(choice.defined(), "Shelf::select: choice is undefined");
    PLUSS_CHECK(choice.kind() == out_kind,
                "Shelf::select: all choices must use the same payload kind");
    PLUSS_CHECK(choice.size() == 1 || choice.size() == output_size,
                "Shelf::select: each choice must be scalar-like or match condition length");
    choice_validity.push_back(validity_series(choice));
  }
  PLUSS_CHECK(default_value.size() == 1 || default_value.size() == output_size,
              "Shelf::select: default value must be scalar-like or match condition length");

  auto expand_validity = [](const pluss::Series& valid, std::int64_t output_size) {
    if (valid.numel() == output_size) {
      return valid;
    }
    PLUSS_CHECK(valid.numel() == 1,
                "Shelf::select: validity mask must match output size or be scalar-like");
    const bool keep = valid.host<bool>()[0];
    return pluss::series::full(
        {output_size},
        keep ? 1.0 : 0.0,
        pluss::codem::ScalarType::Bool,
        valid.platform());
  };

  switch (out_kind) {
    case ShelfKind::Series: {
      std::vector<pluss::Series> payloads;
      payloads.reserve(choices.size());
      for (const auto& choice : choices) {
        payloads.push_back(choice.as_series());
      }
      auto out = pluss::series::branch(
          pluss::msharp::RangeView::Of<pluss::Series>(cond_masks),
          pluss::msharp::RangeView::Of<pluss::Series>(payloads),
          default_value.as_series());

      std::vector<pluss::Series> expanded_validity;
      expanded_validity.reserve(choice_validity.size());
      for (const auto& valid : choice_validity) {
        expanded_validity.push_back(expand_validity(valid, out.numel()));
      }
      const auto out_valid = optional_mask_from_valid(
          pluss::series::branch(
              pluss::msharp::RangeView::Of<pluss::Series>(cond_masks),
              pluss::msharp::RangeView::Of<pluss::Series>(expanded_validity),
              expand_validity(validity_series(default_value), out.numel()))
              .host<bool>());
      return Shelf(out, std::move(out_valid));
    }

    case ShelfKind::Timeline: {
      auto out = default_value.as_timeline();
      for (std::size_t i = conditions.size(); i > 0; --i) {
        out = choices[i - 1].as_timeline().where(cond_masks[i - 1], out);
      }

      std::vector<pluss::Series> expanded_validity;
      expanded_validity.reserve(choice_validity.size());
      for (const auto& valid : choice_validity) {
        expanded_validity.push_back(expand_validity(valid, out.numel()));
      }
      const auto out_valid = optional_mask_from_valid(
          pluss::series::branch(
              pluss::msharp::RangeView::Of<pluss::Series>(cond_masks),
              pluss::msharp::RangeView::Of<pluss::Series>(expanded_validity),
              expand_validity(validity_series(default_value), out.numel()))
              .host<bool>());
      return Shelf(out, std::move(out_valid));
    }

    case ShelfKind::Note: {
      std::vector<std::string> out_values;
      out_values.reserve(static_cast<std::size_t>(output_size));
      auto out_valid = expand_validity(validity_series(default_value), output_size).host<bool>();
      const bool default_scalar = default_value.size() == 1;
      for (std::int64_t i = 0; i < output_size; ++i) {
        out_values.emplace_back(default_value.as_note().at(default_scalar ? 0 : i));
      }

      std::vector<std::vector<bool>> cond_hits;
      cond_hits.reserve(cond_masks.size());
      for (const auto& cond_mask : cond_masks) {
        cond_hits.push_back(cond_mask.host<bool>());
      }

      for (std::size_t cond_idx = conditions.size(); cond_idx > 0; --cond_idx) {
        const auto& choice = choices[cond_idx - 1];
        const bool scalar_choice = choice.size() == 1;
        const auto choice_valid = expand_validity(choice_validity[cond_idx - 1], output_size).host<bool>();
        const auto& hits = cond_hits[cond_idx - 1];
        for (std::int64_t row = 0; row < output_size; ++row) {
          const auto row_idx = static_cast<std::size_t>(row);
          if (!hits[row_idx]) {
            continue;
          }
          const auto rhs_row = scalar_choice ? static_cast<std::int64_t>(0) : row;
          out_values[row_idx] = std::string(choice.as_note().at(rhs_row));
          out_valid[row_idx] = choice_valid[row_idx];
        }
      }

      return Shelf(rebuild_note_like(default_value.as_note(), out_values),
                    optional_mask_from_valid(out_valid));
    }
    default:
      PLUSS_FAIL("Shelf::select: unsupported payload kind");
  }
}

Shelf Shelf::select(pluss::msharp::RangeView::Of<Shelf> conditions,
                      pluss::msharp::RangeView::Of<Shelf> choices,
                      double default_value) {
  PLUSS_CHECK(!choices.empty(), "Shelf::select(double): at least one choice is required");
  PLUSS_CHECK(choices[0].kind() == ShelfKind::Series,
              "Shelf::select(double): choices must be Series-backed");
  return select(
      conditions,
      choices,
      Shelf(pluss::series::full(
          {1},
          default_value,
          choices[0].as_series().scalar_type(),
          choices[0].as_series().platform())));
}

Shelf Shelf::select(pluss::msharp::RangeView::Of<Shelf> conditions,
                      pluss::msharp::RangeView::Of<Shelf> choices,
                      std::string_view default_value) {
  return select(
      conditions,
      choices,
      Shelf(pluss::make_note(std::vector<std::string>{std::string(default_value)})));
}

Shelf Shelf::select(pluss::msharp::RangeView::Of<Shelf> conditions,
                      pluss::msharp::RangeView::Of<Shelf> choices,
                      const pluss::Timeline& default_value) {
  PLUSS_CHECK(default_value.defined(), "Shelf::select(Timeline): default value is undefined");
  PLUSS_CHECK(default_value.numel() == 1, "Shelf::select(Timeline): default value must be scalar-like");
  return select(
      conditions,
      choices,
      Shelf(pluss::make_timeline(
          std::vector<std::string>{std::string(default_value.to_note_iso().at(0))})));
}

Shelf Shelf::select(pluss::msharp::RangeView::Of<Shelf> conditions,
                      pluss::msharp::RangeView::Of<Shelf> choices,
                      pluss::null_t) {
  PLUSS_CHECK(!choices.empty(), "Shelf::select(null): at least one choice is required");
  const auto& seed = choices[0];
  if (seed.kind() == ShelfKind::Note) {
    std::vector<std::string> empty_values(
        static_cast<std::size_t>(seed.size()), std::string{});
    auto empty = Shelf(pluss::make_note(empty_values));
    return select(
        conditions,
        choices,
        empty.with_mask(
            pluss::series::zeros(
                {empty.size()}, pluss::codem::ScalarType::Bool)));
  }
  return select(
      conditions,
      choices,
      seed.with_mask(pluss::series::zeros({seed.size()}, pluss::codem::ScalarType::Bool)));
}

Shelf Shelf::abs() const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::abs is only valid for Series payload");
  return Shelf(as_series().abs(), validity_mask());
}

Shelf Shelf::clip(double min_value, double max_value) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::clip is only valid for Series payload");
  return Shelf(as_series().clamp(min_value, max_value), validity_mask());
}

Shelf Shelf::round(std::int64_t decimals) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::round is only valid for Series payload");
  auto s = as_series();
  if (decimals == 0) {
    return Shelf(s.round(), validity_mask());
  }
  const auto scale = std::pow(10.0, static_cast<double>(decimals));
  return Shelf(s.mul(scale).round().div(scale), validity_mask());
}

Shelf Shelf::log() const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::log is only valid for Series payload");
  auto s = as_series();
  if (s.scalar_type() != pluss::codem::ScalarType::Float16
      && s.scalar_type() != pluss::codem::ScalarType::BFloat16
      && s.scalar_type() != pluss::codem::ScalarType::Float32
      && s.scalar_type() != pluss::codem::ScalarType::Float64) {
    s = s.to(pluss::codem::ScalarType::Float64);
  }
  return Shelf(s.log(), validity_mask());
}

Shelf Shelf::exp() const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::exp is only valid for Series payload");
  auto s = as_series();
  if (s.scalar_type() != pluss::codem::ScalarType::Float16
      && s.scalar_type() != pluss::codem::ScalarType::BFloat16
      && s.scalar_type() != pluss::codem::ScalarType::Float32
      && s.scalar_type() != pluss::codem::ScalarType::Float64) {
    s = s.to(pluss::codem::ScalarType::Float64);
  }
  return Shelf(s.exp(), validity_mask());
}

Shelf& Shelf::fillnull_(double value) {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::fillnull_(double) is only valid for Series payload");
  if (!has_mask()) {
    return *this;
  }
  auto& w = mut_impl_();
  auto* s = std::get_if<pluss::Series>(&w.payload_);
  PLUSS_CHECK(s != nullptr, "Shelf::fillnull_: internal payload mismatch");
  *s = s->where(w.validity_mask_->logical_not(), value);
  w.validity_mask_.reset();
  return *this;
}

Shelf& Shelf::fillnull_(std::string_view value) {
  *this = fillnull(value);
  return *this;
}

Shelf& Shelf::fillnull_(const pluss::Timeline& value) {
  *this = fillnull(value);
  return *this;
}

Shelf& Shelf::fillnull_(const pluss::Duration& value) {
  *this = fillnull(value);
  return *this;
}

ShelfView Shelf::head(std::int64_t n, bool render) const {
  const auto clipped = std::clamp<std::int64_t>(n, 0, size());
  auto out = slice(0, clipped);
  return ShelfView(std::move(out), render, "head");
}

ShelfView Shelf::tail(std::int64_t n, bool render) const {
  const auto clipped = std::clamp<std::int64_t>(n, 0, size());
  auto out = slice(size() - clipped, size());
  return ShelfView(std::move(out), render, "tail");
}

ShelfView Shelf::view(std::int64_t start, std::int64_t stop, bool render) const {
  auto out = slice(start, stop);
  return ShelfView(std::move(out), render, "view");
}

ShelfView Shelf::top(std::int64_t n, bool render) const {
  const auto clipped = std::clamp<std::int64_t>(n, 0, size());
  auto out = arrange(false, true).slice(0, clipped);
  return ShelfView(std::move(out), render, "top");
}

ShelfView Shelf::bottom(std::int64_t n, bool render) const {
  const auto clipped = std::clamp<std::int64_t>(n, 0, size());
  auto out = arrange(true, true).slice(0, clipped);
  return ShelfView(std::move(out), render, "bottom");
}

namespace {

std::optional<pluss::Series> append_validity_mask_(const Shelf& left,
                                                   const Shelf& right,
                                                   pluss::codem::Platform platform) {
  if (!detail::has_mask(left) && !detail::has_mask(right)) {
    return std::nullopt;
  }
  auto left_mask = detail::has_mask(left)
      ? *detail::validity_mask(left)
      : pluss::series::ones({left.size()}, pluss::codem::ScalarType::Bool, platform);
  auto right_mask = detail::has_mask(right)
      ? *detail::validity_mask(right)
      : pluss::series::ones({right.size()}, pluss::codem::ScalarType::Bool, platform);
  if (left_mask.platform() != platform) {
    left_mask = left_mask.to(platform);
  }
  if (right_mask.platform() != platform) {
    right_mask = right_mask.to(platform);
  }
  std::vector<pluss::Series> tail{right_mask};
  return left_mask.unite(tail, 0);
}

Shelf append_payload_(const Shelf& left, const Shelf& right, std::string_view where) {
  PLUSS_CHECK(left.kind() == right.kind(),
              std::string(where) + ": payload kinds must match");
  switch (left.kind()) {
    case ShelfKind::Series: {
      PLUSS_CHECK(left.as_series().scalar_type() == right.as_series().scalar_type(),
                  std::string(where) + ": Series dtypes must match");
      PLUSS_CHECK(left.as_series().platform() == right.as_series().platform(),
                  std::string(where) + ": Series platforms must match");
      std::vector<pluss::Series> tail{right.as_series()};
      auto values = left.as_series().unite(tail, 0);
      return Shelf(values, append_validity_mask_(left, right, values.platform()));
    }
    case ShelfKind::Note: {
      std::vector<std::string> values;
      values.reserve(static_cast<std::size_t>(left.size() + right.size()));
      for (const auto value : left.as_note().vector()) {
        values.emplace_back(value);
      }
      for (const auto value : right.as_note().vector()) {
        values.emplace_back(value);
      }
      return Shelf(pluss::make_note(values),
                    append_validity_mask_(left, right, pluss::codem::Platform::CPU));
    }
    case ShelfKind::Timeline: {
      PLUSS_CHECK(shelf_payload_platform_(left) == shelf_payload_platform_(right),
                  std::string(where) + ": Timeline platforms must match");
      auto values = left.as_timeline().concat(right.as_timeline());
      return Shelf(values, append_validity_mask_(left, right, shelf_payload_platform_(left)));
    }
    case ShelfKind::Duration: {
      auto values = left.as_duration().host();
      const auto right_values = right.as_duration().host();
      values.insert(values.end(), right_values.begin(), right_values.end());
      return Shelf(pluss::duration::nanos(values),
                    append_validity_mask_(left, right, pluss::codem::Platform::CPU));
    }
  }
  PLUSS_FAIL(std::string(where) + ": unsupported Shelf kind");
}

std::vector<std::int64_t> shelf_sample_indices_(std::int64_t total,
                                                 std::int64_t draw,
                                                 bool replace,
                                                 std::mt19937_64& rng) {
  std::vector<std::int64_t> idx;
  idx.reserve(static_cast<std::size_t>(draw));
  if (draw == 0 || total == 0) {
    return idx;
  }
  if (replace) {
    std::uniform_int_distribution<std::int64_t> dist(0, total - 1);
    for (std::int64_t i = 0; i < draw; ++i) {
      idx.push_back(dist(rng));
    }
    return idx;
  }

  idx.resize(static_cast<std::size_t>(total));
  std::iota(idx.begin(), idx.end(), std::int64_t{0});
  std::shuffle(idx.begin(), idx.end(), rng);
  idx.resize(static_cast<std::size_t>(draw));
  return idx;
}

} // namespace

Shelf Shelf::append(const Shelf& other) const {
  auto out = append_payload_(*this, other, "Shelf::append");
  PLUSS_CHECK(has_caselbl() == other.has_caselbl(),
              "Shelf::append: both Shelves must either have case labels or both be unlabeled");
  if (has_caselbl()) {
    out = out.caselbl(append_payload_(caselbl(), other.caselbl(), "Shelf::append(caselbl)"));
  }
  return out;
}

Shelf Shelf::sample(std::int64_t n) const {
  return sample(n, std::random_device{}(), false);
}

Shelf Shelf::sample(std::int64_t n, std::uint64_t random_state, bool replace) const {
  PLUSS_CHECK(n >= 0, "Shelf::sample: n must be >= 0");
  const auto total = size();
  const auto draw = replace ? n : std::min<std::int64_t>(n, total);
  std::mt19937_64 rng(random_state);
  return take(shelf_sample_indices_(total, draw, replace, rng));
}

Shelf Shelf::sample_fraction_(double frac,
                                std::optional<std::uint64_t> random_state,
                                bool replace) const {
  PLUSS_CHECK(std::isfinite(frac), "Shelf::sample: frac must be finite");
  PLUSS_CHECK(frac >= 0.0, "Shelf::sample: frac must be >= 0");
  PLUSS_CHECK(replace || frac <= 1.0, "Shelf::sample: frac > 1 requires replace = true");
  const auto draw = static_cast<std::int64_t>(
      std::llround(frac * static_cast<double>(size())));
  return sample(draw, random_state.value_or(std::random_device{}()), replace);
}

Shelf Shelf::shuffle(std::optional<std::uint64_t> random_state) const {
  std::vector<std::int64_t> idx(static_cast<std::size_t>(size()));
  std::iota(idx.begin(), idx.end(), std::int64_t{0});
  std::mt19937_64 rng(random_state.value_or(std::random_device{}()));
  std::shuffle(idx.begin(), idx.end(), rng);
  return take(idx);
}

Shelf Shelf::shift(std::int64_t periods) const {
  const auto n = size();
  if (n <= 0 || periods == 0) {
    return *this;
  }

  std::vector<std::int64_t> out_rows(static_cast<std::size_t>(n), 0);
  std::iota(out_rows.begin(), out_rows.end(), static_cast<std::int64_t>(0));

  std::vector<std::int64_t> indices(static_cast<std::size_t>(n), 0);
  std::transform(out_rows.begin(), out_rows.end(), indices.begin(), [&](std::int64_t out_row) {
    const auto src_row = out_row - periods;
    return (src_row >= 0 && src_row < n) ? src_row : static_cast<std::int64_t>(0);
  });

  std::vector<bool> out_valid(static_cast<std::size_t>(n), false);
  std::optional<std::vector<bool>> src_valid = std::nullopt;
  if (has_mask()) {
    src_valid = validity_mask()->host<bool>();
  }

  std::transform(out_rows.begin(), out_rows.end(), out_valid.begin(), [&](std::int64_t out_row) {
    const auto src_row = out_row - periods;
    if (src_row < 0 || src_row >= n) {
      return false;
    }
    return src_valid.has_value() ? (*src_valid)[static_cast<std::size_t>(src_row)] : true;
  });

  auto shifted = take(indices);
  if (std::all_of(out_valid.begin(), out_valid.end(), [](bool v) { return v; })) {
    return shifted.clear_mask();
  }

  auto mask = pluss::series::zeros({n}, pluss::codem::ScalarType::Bool);
  auto* p = reinterpret_cast<bool*>(mask.raw_data());
  std::copy(out_valid.begin(), out_valid.end(), p);
  return shifted.with_mask(mask);
}

Shelf Shelf::slice(std::int64_t start, std::int64_t stop) const {
  const auto [s, e] = normalize_slice(start, stop, size());
  // A contiguous range of a numeric payload is a block copy, not a gather.
  const auto& src = impl_ref_();
  if (const auto* series = std::get_if<pluss::Series>(&src.payload_); series != nullptr && series->dim() == 1) {
    auto payload = series->slice(0, s, e).contiguous();
    std::optional<pluss::Series> mask = std::nullopt;
    if (src.validity_mask_.has_value()) mask = src.validity_mask_->slice(0, s, e).contiguous();
    std::optional<Shelf> labels = std::nullopt;
    if (src.display_labels_.has_value()) labels = src.display_labels_->slice(s, e).label().reset();
    return Shelf(build_impl(Payload(std::move(payload)), std::move(mask), std::move(labels), src.display_name_,
                            src.label_kind_));
  }
  std::vector<std::int64_t> indices;
  indices.reserve(static_cast<std::size_t>(e - s));
  for (std::int64_t i = s; i < e; ++i) {
    indices.push_back(i);
  }
  return take(indices);
}

Shelf Shelf::take(std::span<const std::int64_t> indices) const {
  const auto& src = impl_ref_();
  Payload out_payload = std::visit([&](const auto& payload) -> Payload {
    using T = std::decay_t<decltype(payload)>;
    if constexpr (std::is_same_v<T, pluss::Series>) {
      std::vector<std::int64_t> idx_norm;
      idx_norm.reserve(indices.size());
      for (const auto raw_idx : indices) {
        idx_norm.push_back(normalize_index(raw_idx, src.size_));
      }
      auto idx_series = int64_index_series(idx_norm);
      if (idx_series.platform() != payload.platform()) {
        idx_series = idx_series.to(payload.platform());
      }
      return payload.take(idx_series);
    } else if constexpr (std::is_same_v<T, pluss::Note>) {
      const auto values = note_take_strings(payload, indices, src.size_);
      if (static_cast<const pluss::coden::NoteBase&>(payload).is_bytes()) {
        std::vector<std::string_view> views;
        views.reserve(values.size());
        for (const auto& v : values) views.emplace_back(v);
        const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(views.size())};
        return pluss::coden::ops_internal::note_from_bytes(
            std::span<const std::string_view>(views.data(), views.size()),
            std::span<const std::int64_t>(shape.data(), shape.size()));
      }
      std::vector<std::string_view> views;
      views.reserve(values.size());
      for (const auto& v : values) views.emplace_back(v);
      const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(views.size())};
      return pluss::coden::ops_internal::note_from_utf8(
          std::span<const std::string_view>(views.data(), views.size()),
          std::span<const std::int64_t>(shape.data(), shape.size()));
    } else if constexpr (std::is_same_v<T, pluss::Timeline>) {
      return timeline_take(payload, indices, src.size_);
    } else {
      return duration_take(payload, indices, src.size_);
    }
  }, src.payload_);

  std::optional<pluss::Series> out_mask = std::nullopt;
  if (src.validity_mask_.has_value()) {
    std::vector<std::int64_t> idx_norm;
    idx_norm.reserve(indices.size());
    for (const auto raw_idx : indices) {
      idx_norm.push_back(normalize_index(raw_idx, src.size_));
    }
    auto idx_series = int64_index_series(idx_norm);
    if (idx_series.platform() != src.validity_mask_->platform()) {
      idx_series = idx_series.to(src.validity_mask_->platform());
    }
    out_mask = src.validity_mask_->take(idx_series);
  }

  std::optional<Shelf> out_display_labels = std::nullopt;
  if (src.display_labels_.has_value()) {
    out_display_labels = src.display_labels_->take(indices).label().reset();
  }

  return Shelf(build_impl(std::move(out_payload),
                           std::move(out_mask),
                           std::move(out_display_labels),
                           src.display_name_,
                           src.label_kind_));
}

Shelf Shelf::filter(const pluss::Series& bool_mask) const {
  const auto indices = true_indices_from_mask(bool_mask, size());
  return take(indices);
}

Shelf Shelf::filter(const Shelf& bool_mask) const {
  PLUSS_CHECK(bool_mask.kind() == ShelfKind::Series,
              "Shelf::filter: bool mask must be a Bool-typed Series shelf");
  return filter(bool_mask.as_series());
}

Shelf Shelf::dropnull() const {
  if (!has_mask()) {
    return *this;
  }
  const auto valid = validity_mask()->host<bool>();
  std::vector<std::int64_t> indices;
  indices.reserve(valid.size());
  for (std::size_t i = 0; i < valid.size(); ++i) {
    if (valid[i]) {
      indices.push_back(static_cast<std::int64_t>(i));
    }
  }
  auto out = take(indices);
  if (out.has_mask()) {
    return out.clear_mask();
  }
  return out;
}

Shelf Shelf::arrange(bool ascending, bool nulls_last) const {
  if (size() <= 1) {
    return *this;
  }

  if (kind() == ShelfKind::Series && is_numeric_series_type(as_series())) {
    const auto values = as_series();

    if (!has_mask()) {
      const auto order = values.argsort(/*dim=*/0, /*descending=*/!ascending, /*stable=*/true)
                             .host<std::int64_t>();
      return take(order);
    }

    const auto valid = validity_mask()->host<bool>();
    std::vector<std::int64_t> valid_idx;
    std::vector<std::int64_t> null_idx;
    valid_idx.reserve(static_cast<std::size_t>(size()));
    null_idx.reserve(static_cast<std::size_t>(size()));
    for (std::int64_t i = 0; i < size(); ++i) {
      if (valid[static_cast<std::size_t>(i)]) {
        valid_idx.push_back(i);
      } else {
        null_idx.push_back(i);
      }
    }

    std::vector<std::int64_t> sorted_valid_global_idx;
    sorted_valid_global_idx.reserve(valid_idx.size());
    if (!valid_idx.empty()) {
      const auto valid_order_local = values.take(int64_index_series(valid_idx))
                                         .argsort(/*dim=*/0, /*descending=*/!ascending, /*stable=*/true)
                                         .host<std::int64_t>();
      for (const auto local_idx : valid_order_local) {
        sorted_valid_global_idx.push_back(valid_idx[static_cast<std::size_t>(local_idx)]);
      }
    }

    std::vector<std::int64_t> order;
    order.reserve(static_cast<std::size_t>(size()));
    if (nulls_last) {
      order.insert(order.end(), sorted_valid_global_idx.begin(), sorted_valid_global_idx.end());
      order.insert(order.end(), null_idx.begin(), null_idx.end());
    } else {
      order.insert(order.end(), null_idx.begin(), null_idx.end());
      order.insert(order.end(), sorted_valid_global_idx.begin(), sorted_valid_global_idx.end());
    }

    return take(order);
  }

  if (kind() == ShelfKind::Timeline) {
    const auto ticks = as_timeline().ticks();
    std::optional<std::vector<bool>> valid = std::nullopt;
    if (has_mask()) {
      valid = validity_mask()->host<bool>();
    }

    std::vector<std::int64_t> indices(static_cast<std::size_t>(size()));
    std::iota(indices.begin(), indices.end(), static_cast<std::int64_t>(0));

    std::stable_sort(indices.begin(), indices.end(), [&](std::int64_t lhs, std::int64_t rhs) {
      if (valid.has_value()) {
        const bool lv = (*valid)[static_cast<std::size_t>(lhs)];
        const bool rv = (*valid)[static_cast<std::size_t>(rhs)];
        if (lv != rv) {
          return nulls_last ? lv : !lv;
        }
      }

      const auto lt = ticks[static_cast<std::size_t>(lhs)];
      const auto rt = ticks[static_cast<std::size_t>(rhs)];
      if (lt == rt) {
        return false;
      }
      return ascending ? (lt < rt) : (lt > rt);
    });

    return take(indices);
  }

  if (kind() == ShelfKind::Note || (kind() == ShelfKind::Series && !is_numeric_series_type(as_series()))) {
    std::vector<std::string> keys;
    keys.reserve(static_cast<std::size_t>(size()));
    if (kind() == ShelfKind::Note) {
      const auto& note = as_note();
      for (std::int64_t i = 0; i < size(); ++i) {
        keys.emplace_back(note.at(i));
      }
    } else {
      for (std::int64_t i = 0; i < size(); ++i) {
        keys.emplace_back(shelf_scalar_string_at(*this, i));
      }
    }

    std::optional<std::vector<bool>> valid = std::nullopt;
    if (has_mask()) {
      valid = validity_mask()->host<bool>();
    }

    std::vector<std::int64_t> indices(static_cast<std::size_t>(size()));
    std::iota(indices.begin(), indices.end(), static_cast<std::int64_t>(0));

    std::stable_sort(indices.begin(), indices.end(), [&](std::int64_t lhs, std::int64_t rhs) {
      if (valid.has_value()) {
        const bool lv = (*valid)[static_cast<std::size_t>(lhs)];
        const bool rv = (*valid)[static_cast<std::size_t>(rhs)];
        if (lv != rv) {
          return nulls_last ? lv : !lv;
        }
      }

      const auto& lk = keys[static_cast<std::size_t>(lhs)];
      const auto& rk = keys[static_cast<std::size_t>(rhs)];
      if (lk == rk) {
        return false;
      }
      return ascending ? (lk < rk) : (lk > rk);
    });

    return take(indices);
  }

  std::vector<std::int64_t> indices(static_cast<std::size_t>(size()));
  std::iota(indices.begin(), indices.end(), static_cast<std::int64_t>(0));

  std::stable_sort(indices.begin(), indices.end(), [&](std::int64_t lhs, std::int64_t rhs) {
    const auto lhs_valid = is_valid(lhs);
    const auto rhs_valid = is_valid(rhs);
    if (lhs_valid != rhs_valid) {
      if (nulls_last) {
        return lhs_valid;
      }
      return !lhs_valid;
    }

    const auto cmp = compare_rows(lhs, rhs, nulls_last);
    if (cmp == 0) {
      return false;
    }
    return ascending ? (cmp < 0) : (cmp > 0);
  });

  return take(indices);
}

ShelfSortBuilder Shelf::sort(bool ascending, bool nulls_last) const {
  return ShelfSortBuilder(*this, ascending, nulls_last);
}

ShelfSortBuilder::ShelfSortBuilder(Shelf base, bool ascending, bool nulls_last)
    : base_(std::move(base)), ascending_(ascending), nulls_last_(nulls_last) {}

Shelf ShelfSortBuilder::asc() const {
  return base_.arrange(true, nulls_last_);
}

Shelf ShelfSortBuilder::desc() const {
  return base_.arrange(false, nulls_last_);
}

Shelf ShelfSortBuilder::done() const {
  return base_.arrange(ascending_, nulls_last_);
}

ShelfSortBuilder::operator Shelf() const {
  return done();
}

Shelf Shelf::ffill(std::int64_t limit) const {
  return forward_fill_shelf(*this, limit);
}

Shelf Shelf::bfill(std::int64_t limit) const {
  return backward_fill_shelf(*this, limit);
}

Shelf Shelf::interp(std::int64_t limit) const {
  PLUSS_CHECK(limit == -1 || limit >= 0, "Shelf::interp: limit must be -1 or >= 0");
  PLUSS_CHECK(kind() == ShelfKind::Series && is_numeric_series_type(as_series()),
              "Shelf::interp is only valid for numeric Series payload");
  if (limit == 0 || size() == 0) {
    return *this;
  }
  auto valid = notnull().as_series().host<bool>();
  if (all_true(valid)) {
    return *this;
  }

  const auto source = as_series().to(pluss::codem::ScalarType::Float64);
  const auto platform = as_series().platform();
  const auto values = source.host<double>();
  std::vector<double> out = values;

  std::int64_t left = -1;
  for (std::int64_t i = 0; i < size(); ++i) {
    if (valid[static_cast<std::size_t>(i)]) {
      if (left >= 0 && i - left > 1) {
        const auto gap = i - left - 1;
        const auto fill_count = limit < 0 ? gap : std::min<std::int64_t>(gap, limit);
        const auto left_value = values[static_cast<std::size_t>(left)];
        const auto right_value = values[static_cast<std::size_t>(i)];
        for (std::int64_t k = 1; k <= fill_count; ++k) {
          const auto pos = left + k;
          const auto weight = static_cast<double>(k) / static_cast<double>(gap + 1);
          out[static_cast<std::size_t>(pos)] =
              left_value + (right_value - left_value) * weight;
          valid[static_cast<std::size_t>(pos)] = true;
        }
      }
      left = i;
    }
  }

  auto series = pluss::series::empty(
      {size()}, pluss::codem::ScalarType::Float64, platform);
  if (!out.empty()) {
    auto cpu = pluss::series::empty({size()}, pluss::codem::ScalarType::Float64);
    std::memcpy(cpu.raw_data(), out.data(), out.size() * sizeof(double));
    series = platform == pluss::codem::Platform::CPU ? cpu : cpu.to(platform);
  }
  if (all_true(valid)) {
    return Shelf(series);
  }
  auto mask = bool_series_from_bools(valid);
  if (mask.platform() != platform) {
    mask = mask.to(platform);
  }
  return Shelf(series, mask);
}

Shelf Shelf::bucketize(pluss::msharp::RangeView::Double bins,
                         pluss::msharp::RangeView::Int labels,
                         bool right,
                         bool include_lowest) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::bucketize is only valid for Series payload");
  PLUSS_CHECK(is_numeric_series_type(as_series()),
              "Shelf::bucketize is only valid for numeric Series payload");

  std::vector<double> edges(bins.begin(), bins.end());
  PLUSS_CHECK(edges.size() >= 2, "Shelf::bucketize: bins must contain at least two edges");
  for (std::size_t i = 0; i < edges.size(); ++i) {
    PLUSS_CHECK(!std::isnan(edges[i]),
                "Shelf::bucketize: bin edges must not be NaN");
    if (i > 0) {
      PLUSS_CHECK(edges[i] > edges[i - 1],
                  "Shelf::bucketize: bin edges must be strictly increasing");
    }
  }

  const auto bucket_count = static_cast<std::int64_t>(edges.size() - 1);
  std::vector<std::int64_t> label_values;
  if (labels.size() == 0) {
    label_values.resize(static_cast<std::size_t>(bucket_count));
    std::iota(label_values.begin(), label_values.end(), static_cast<std::int64_t>(0));
  } else {
    PLUSS_CHECK(static_cast<std::int64_t>(labels.size()) == bucket_count,
                "Shelf::bucketize: labels size must equal bins.size() - 1");
    label_values.assign(labels.begin(), labels.end());
  }

  auto x = as_series().to(pluss::codem::ScalarType::Float64);
  const auto platform = x.platform();
  auto out = pluss::series::full({x.numel()},
                                 static_cast<double>(label_values.front()),
                                 pluss::codem::ScalarType::Int64).to(platform);
  auto assigned = pluss::series::zeros({x.numel()}, pluss::codem::ScalarType::Bool).to(platform);

  pluss::Series base_valid = pluss::series::undefined();
  if (has_mask()) {
    base_valid = notnull().as_series();
    if (base_valid.platform() != platform) {
      base_valid = base_valid.to(platform);
    }
  } else {
    base_valid = pluss::series::ones({x.numel()}, pluss::codem::ScalarType::Bool).to(platform);
  }

  for (std::int64_t i = 0; i < bucket_count; ++i) {
    const double left = edges[static_cast<std::size_t>(i)];
    const double right_edge = edges[static_cast<std::size_t>(i + 1)];

    pluss::Series lower = pluss::series::undefined();
    if (right) {
      lower = (i == 0 && include_lowest) ? x.ge(left) : x.gt(left);
    } else {
      lower = x.ge(left);
    }
    const auto upper = right ? x.le(right_edge) : x.lt(right_edge);
    auto mask = lower.logical_and(upper).logical_and(base_valid);

    out = pluss::series::where(mask, static_cast<double>(label_values[static_cast<std::size_t>(i)]), out);
    assigned = assigned.logical_or(mask);
  }

  const auto assigned_count = assigned.count().to(pluss::codem::Platform::CPU).host<std::int64_t>().front();
  if (assigned_count == x.numel()) {
    return Shelf(out);
  }
  return Shelf(out, assigned);
}

Shelf Shelf::distinct(bool dropnull) const {
  std::vector<std::int64_t> keep_indices;
  keep_indices.reserve(static_cast<std::size_t>(size()));

  std::unordered_set<std::string> seen;
  seen.reserve(static_cast<std::size_t>(size()));
  bool null_emitted = false;

  std::optional<std::vector<bool>> valid;
  if (has_mask()) {
    valid = validity_mask()->host<bool>();
  }

  for (std::int64_t i = 0; i < size(); ++i) {
    const bool is_valid = !valid.has_value() || (*valid)[static_cast<std::size_t>(i)];
    if (!is_valid) {
      if (!dropnull && !null_emitted) {
        keep_indices.push_back(i);
        null_emitted = true;
      }
      continue;
    }

    const auto key = shelf_scalar_string_at(*this, i);
    if (seen.insert(key).second) {
      keep_indices.push_back(i);
    }
  }

  return take(keep_indices);
}

Shelf Shelf::freq() const {
  return freq(ShelfFreqOptions{});
}

Shelf Shelf::freq(ShelfFreqOptions options) const {
  PLUSS_CHECK(options.top >= 0, "Shelf::freq: top must be >= 0");

  struct FreqRow {
    std::string key;
    std::int64_t count{0};
  };

  std::vector<FreqRow> rows;
  rows.reserve(static_cast<std::size_t>(std::max<std::int64_t>(16, size() / 8)));
  std::unordered_map<std::string, std::size_t> index_by_key;
  index_by_key.reserve(rows.capacity());

  std::optional<std::vector<bool>> valid;
  if (has_mask()) {
    valid = validity_mask()->host<bool>();
  }

  for (std::int64_t i = 0; i < size(); ++i) {
    const bool is_valid = !valid.has_value() || (*valid)[static_cast<std::size_t>(i)];
    if (!is_valid && options.dropnull) {
      continue;
    }
    const std::string key = is_valid ? shelf_scalar_string_at(*this, i) : "NULL";
    const auto [it, inserted] = index_by_key.emplace(key, rows.size());
    if (inserted) {
      rows.push_back(FreqRow{key, 1});
    } else {
      rows[it->second].count += 1;
    }
  }

  if (options.sort) {
    std::stable_sort(rows.begin(), rows.end(), [&options](const FreqRow& lhs, const FreqRow& rhs) {
      if (lhs.count == rhs.count) {
        return false;
      }
      return options.ascending ? (lhs.count < rhs.count) : (lhs.count > rhs.count);
    });
  }
  if (options.top > 0 && static_cast<std::size_t>(options.top) < rows.size()) {
    rows.resize(static_cast<std::size_t>(options.top));
  }

  std::vector<std::string> labels;
  labels.reserve(rows.size());
  std::vector<std::int64_t> counts;
  counts.reserve(rows.size());
  for (const auto& row : rows) {
    labels.push_back(row.key);
    counts.push_back(row.count);
  }

  auto label_shelf = Shelf(make_utf8_note(labels));
  auto count_series = pluss::series::empty({static_cast<std::int64_t>(counts.size())},
                                           pluss::codem::ScalarType::Int64);
  if (!counts.empty()) {
    std::memcpy(count_series.raw_data(), counts.data(), counts.size() * sizeof(std::int64_t));
  }
  auto count_shelf = Shelf(count_series).label().set(label_shelf);
  if (options.kind == ShelfFreqKind::Prop) {
    if (count_shelf.size() == 0) {
      return Shelf(pluss::series::empty({0}, pluss::codem::ScalarType::Float64))
          .label().set(label_shelf)
          .name("prop");
    }
    const auto total =
        static_cast<double>(count_shelf.sum().shelf().as_series().host<std::int64_t>().front());
    return count_shelf.div(total).label().set(label_shelf).name("prop");
  }
  return count_shelf.name("count");
}

Shelf detail::freq_count_shelf(const Shelf& shelf,
                                 std::int64_t top_n,
                                 bool dropnull,
                                 std::string_view display_name) {
  auto out = shelf.freq(ShelfFreqOptions{.dropnull = dropnull, .top = top_n});
  if (!display_name.empty()) {
    out = out.name(std::string(display_name));
  }
  return out;
}

ShelfValue Shelf::ndistinct(bool dropnull) const {
  auto value = pluss::series::empty({1}, pluss::codem::ScalarType::Int64);
  reinterpret_cast<std::int64_t*>(value.raw_data())[0] = distinct(dropnull).size();
  return ShelfValue(Shelf(value));
}

Shelf Shelf::duplicated(bool keep_first, bool keep_last) const {
  PLUSS_CHECK(!(keep_first && keep_last),
              "Shelf::duplicated: keep_first and keep_last cannot both be true");
  std::vector<bool> duplicated_mask(static_cast<std::size_t>(size()), false);
  std::optional<std::vector<bool>> valid;
  if (has_mask()) {
    valid = validity_mask()->host<bool>();
  }

  std::unordered_map<std::string, std::vector<std::int64_t>> rows_by_key;
  rows_by_key.reserve(static_cast<std::size_t>(size()));
  for (std::int64_t row = 0; row < size(); ++row) {
    const bool observed = !valid.has_value() || (*valid)[static_cast<std::size_t>(row)];
    const auto key = observed ? shelf_scalar_string_at(*this, row) : std::string{"NULL"};
    rows_by_key[key].push_back(row);
  }

  for (const auto& [_, rows] : rows_by_key) {
    if (rows.size() <= 1) {
      continue;
    }
    const std::size_t start = keep_first ? 1 : 0;
    const std::size_t stop = keep_last ? rows.size() - 1 : rows.size();
    for (std::size_t i = start; i < stop; ++i) {
      duplicated_mask[static_cast<std::size_t>(rows[i])] = true;
    }
  }
  return Shelf(bool_series_from_bools(duplicated_mask));
}

Shelf Shelf::repeated() const {
  std::vector<bool> repeated_mask(static_cast<std::size_t>(size()), false);
  std::optional<std::vector<bool>> valid;
  if (has_mask()) {
    valid = validity_mask()->host<bool>();
  }

  std::unordered_map<std::string, std::vector<std::int64_t>> rows_by_key;
  rows_by_key.reserve(static_cast<std::size_t>(size()));
  for (std::int64_t row = 0; row < size(); ++row) {
    const bool observed = !valid.has_value() || (*valid)[static_cast<std::size_t>(row)];
    const auto key = observed ? shelf_scalar_string_at(*this, row) : std::string{"NULL"};
    rows_by_key[key].push_back(row);
  }

  for (const auto& [_, rows] : rows_by_key) {
    if (rows.size() <= 1) {
      continue;
    }
    for (const auto row : rows) {
      repeated_mask[static_cast<std::size_t>(row)] = true;
    }
  }
  return Shelf(bool_series_from_bools(repeated_mask));
}

ShelfView Shelf::describe(bool render) const {
  const auto name = named() ? this->name() : std::string("value");

  if (kind() == ShelfKind::Series && is_numeric_series_type(as_series())) {
    auto desc_frame = DataFrame({{name, *this}}).describe(false);
    auto out = desc_frame.features(name);
    return ShelfView(std::move(out), render, "describe");
  }

  if (kind() == ShelfKind::Note) {
    const auto non_null = count(true).as_series().host<std::int64_t>().front();
    const auto distinct_count = distinct(/*dropnull=*/true).count(true).as_series().host<std::int64_t>().front();
    auto counts = freq();

    std::string top_value = "NULL";
    std::int64_t top_freq = 0;
    if (counts.size() > 0) {
      top_value = shelf_scalar_string_at(counts.label().values(), 0);
      top_freq = counts.as_series().host<std::int64_t>().front();
    }

    std::vector<std::string> summary_values{
        std::to_string(non_null),
        std::to_string(distinct_count),
        top_value,
        std::to_string(top_freq),
    };

    std::vector<std::string_view> summary_views;
    summary_views.reserve(summary_values.size());
    for (const auto& v : summary_values) {
      summary_views.emplace_back(v);
    }
    const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(summary_views.size())};
    auto payload = pluss::coden::ops_internal::note_from_utf8(
        std::span<const std::string_view>(summary_views.data(), summary_views.size()),
        std::span<const std::int64_t>(shape.data(), shape.size()));

    auto out = Shelf(payload)
                   .label().set(Shelf(make_utf8_note({"count", "unique", "top", "freq"})))
                   .name(name);
    return ShelfView(std::move(out), render, "describe");
  }

  PLUSS_FAIL("Shelf::describe supports numeric Series and Note payloads");
}

ShelfValue Shelf::sum() const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::sum is only valid for Series payload");
  auto s = as_series();
  if (has_mask()) {
    s = s.masked_select(notnull().as_series());
  }
  PLUSS_CHECK(s.numel() > 0, "Shelf::sum on an empty (all-null) selection");
  return ShelfValue(Shelf(s.sum().reshape({1})));
}

ShelfValue Shelf::prod() const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::prod is only valid for Series payload");
  auto s = as_series();
  if (has_mask()) {
    s = s.masked_select(notnull().as_series());
  }
  PLUSS_CHECK(s.numel() > 0, "Shelf::prod on an empty (all-null) selection");
  return ShelfValue(Shelf(s.prod().reshape({1})));
}

ShelfValue Shelf::count(bool count_true) const {
  if (kind() == ShelfKind::Series) {
    auto s = as_series();
    if (has_mask()) {
      s = s.masked_select(notnull().as_series());
    }
    return ShelfValue(Shelf(s.count(count_true).reshape({1})));
  }

  PLUSS_CHECK(count_true, "Shelf::count(false) is only valid for Bool Series payload");
  std::int64_t total = size();
  if (has_mask()) {
    const auto valid = notnull().as_series().host<bool>();
    total = static_cast<std::int64_t>(std::count(valid.begin(), valid.end(), true));
  }
  auto out = pluss::series::empty({1}, pluss::codem::ScalarType::Int64);
  reinterpret_cast<std::int64_t*>(out.raw_data())[0] = total;
  return ShelfValue(Shelf(out));
}

ShelfValue Shelf::any(bool skipnull) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::any is only valid for Series payload");
  auto s = as_series();
  PLUSS_CHECK(s.scalar_type() == pluss::codem::ScalarType::Bool,
              "Shelf::any is only valid for Bool Series payload");

  if (has_mask()) {
    PLUSS_CHECK(skipnull,
                "Shelf::any(skipnull=false) is not supported for nullable Bool Series payload");
    const auto valid = notnull().as_series();
    s = s.logical_and(valid);
  }

  const auto true_count = s.count(true).host<std::int64_t>().front();
  return ShelfValue(Shelf(bool_series_from_bools({true_count > 0})));
}

ShelfValue Shelf::all(bool skipnull) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::all is only valid for Series payload");
  auto s = as_series();
  PLUSS_CHECK(s.scalar_type() == pluss::codem::ScalarType::Bool,
              "Shelf::all is only valid for Bool Series payload");

  if (has_mask()) {
    PLUSS_CHECK(skipnull,
                "Shelf::all(skipnull=false) is not supported for nullable Bool Series payload");
    const auto valid = notnull().as_series();
    s = s.logical_or(valid.logical_not());
  }

  const auto true_count = s.count(true).host<std::int64_t>().front();
  return ShelfValue(Shelf(bool_series_from_bools({true_count == s.numel()})));
}

ShelfValue Shelf::mean() const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::mean is only valid for Series payload");
  auto s = as_series();
  if (has_mask()) {
    s = s.masked_select(notnull().as_series());
  }
  if (is_numeric_series_type(s)) {
    s = s.to(
        s.platform() == pluss::codem::Platform::CPU
            ? pluss::codem::ScalarType::Float64
            : pluss::codem::ScalarType::Float32);
  }
  PLUSS_CHECK(s.numel() > 0, "Shelf::mean on an empty (all-null) selection");
  return ShelfValue(Shelf(s.mean().reshape({1})));
}

ShelfValue Shelf::median() const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::median is only valid for Series payload");
  auto s = as_series();
  if (has_mask()) {
    s = s.masked_select(notnull().as_series());
  }
  if (is_numeric_series_type(s)) {
    s = s.to(
        s.platform() == pluss::codem::Platform::CPU
            ? pluss::codem::ScalarType::Float64
            : pluss::codem::ScalarType::Float32);
  }
  PLUSS_CHECK(s.numel() > 0, "Shelf::median on an empty (all-null) selection");
  // Interpolated median (the average of the two middle values for an even count), as describe() and percentiles() report it.
  return ShelfValue(Shelf(s.quantile(0.5).reshape({1})));
}

ShelfValue Shelf::min() const {
  auto observed = has_mask() ? dropnull() : *this;
  PLUSS_CHECK(observed.size() > 0, "Shelf::min on an empty (all-null) selection");
  switch (observed.kind()) {
    case ShelfKind::Series:
      return ShelfValue(Shelf(observed.as_series().min().reshape({1})));
    case ShelfKind::Note: {
      const auto sorted = observed.arrange(true, true);
      return ShelfValue(Shelf(make_utf8_note({std::string(sorted.as_note().at(0))})));
    }
    case ShelfKind::Timeline: {
      const auto sorted = observed.arrange(true, true);
      const auto ticks = sorted.as_timeline().ticks();
      return ShelfValue(Shelf(rebuild_timeline_like(sorted.as_timeline(), {ticks.front()})));
    }
    case ShelfKind::Duration: {
      const auto sorted = observed.arrange(true, true);
      return ShelfValue(Shelf(pluss::duration::nanos(
          std::vector<std::int64_t>{sorted.as_duration().host().front()})));
    }
  }
  PLUSS_FAIL("Shelf::min: unsupported payload kind");
}

ShelfValue Shelf::max() const {
  auto observed = has_mask() ? dropnull() : *this;
  PLUSS_CHECK(observed.size() > 0, "Shelf::max on an empty (all-null) selection");
  switch (observed.kind()) {
    case ShelfKind::Series:
      return ShelfValue(Shelf(observed.as_series().max().reshape({1})));
    case ShelfKind::Note: {
      const auto sorted = observed.arrange(false, true);
      return ShelfValue(Shelf(make_utf8_note({std::string(sorted.as_note().at(0))})));
    }
    case ShelfKind::Timeline: {
      const auto sorted = observed.arrange(false, true);
      const auto ticks = sorted.as_timeline().ticks();
      return ShelfValue(Shelf(rebuild_timeline_like(sorted.as_timeline(), {ticks.front()})));
    }
    case ShelfKind::Duration: {
      const auto sorted = observed.arrange(false, true);
      return ShelfValue(Shelf(pluss::duration::nanos(
          std::vector<std::int64_t>{sorted.as_duration().host().front()})));
    }
  }
  PLUSS_FAIL("Shelf::max: unsupported payload kind");
}

ShelfValue Shelf::csmin() const {
  PLUSS_CHECK(size() > 0, "Shelf::csmin on an empty Shelf");
  std::int64_t best = -1;
  for (std::int64_t row = 0; row < size(); ++row) {
    if (!is_valid(row)) {
      continue;
    }
    if (best < 0 || compare_rows(row, best, true) < 0) {
      best = row;
    }
  }
  PLUSS_CHECK(best >= 0, "Shelf::csmin on an all-null Shelf");
  const std::array<std::int64_t, 1> index{best};
  return ShelfValue(caselbl().take(std::span<const std::int64_t>(index.data(), index.size())));
}

ShelfValue Shelf::csmax() const {
  PLUSS_CHECK(size() > 0, "Shelf::csmax on an empty Shelf");
  std::int64_t best = -1;
  for (std::int64_t row = 0; row < size(); ++row) {
    if (!is_valid(row)) {
      continue;
    }
    if (best < 0 || compare_rows(row, best, true) > 0) {
      best = row;
    }
  }
  PLUSS_CHECK(best >= 0, "Shelf::csmax on an all-null Shelf");
  const std::array<std::int64_t, 1> index{best};
  return ShelfValue(caselbl().take(std::span<const std::int64_t>(index.data(), index.size())));
}

ShelfValue Shelf::var(bool unbiased) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::var is only valid for Series payload");
  auto s = as_series();
  if (has_mask()) {
    s = s.masked_select(notnull().as_series());
  }
  if (is_numeric_series_type(s)) {
    s = s.to(
        s.platform() == pluss::codem::Platform::CPU
            ? pluss::codem::ScalarType::Float64
            : pluss::codem::ScalarType::Float32);
  }
  PLUSS_CHECK(s.numel() > 0, "Shelf::var on an empty (all-null) selection");
  return ShelfValue(Shelf(s.var(unbiased).reshape({1})));
}

ShelfValue Shelf::std(bool unbiased) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::std is only valid for Series payload");
  auto s = as_series();
  if (has_mask()) {
    s = s.masked_select(notnull().as_series());
  }
  if (is_numeric_series_type(s)) {
    s = s.to(
        s.platform() == pluss::codem::Platform::CPU
            ? pluss::codem::ScalarType::Float64
            : pluss::codem::ScalarType::Float32);
  }
  PLUSS_CHECK(s.numel() > 0, "Shelf::std on an empty (all-null) selection");
  return ShelfValue(Shelf(s.std(unbiased).reshape({1})));
}

double Shelf::corr(const Shelf& other, ShelfCorrMethod method) const {
  PLUSS_CHECK(kind() == ShelfKind::Series && other.kind() == ShelfKind::Series,
              "Shelf::corr: both operands must be Series");
  PLUSS_CHECK(is_numeric_series_type(as_series()) && is_numeric_series_type(other.as_series()),
              "Shelf::corr: both operands must be numeric Series");
  const auto aligned = align_shelf_pair_for_cases_(*this, other, "Shelf::corr");
  if (aligned.aligned) {
    return aligned.left.corr(aligned.right, method);
  }

  auto lhs = as_series().to(pluss::codem::ScalarType::Float64);
  auto rhs = other.as_series().to(pluss::codem::ScalarType::Float64);

  auto valid = lhs.isfinite().logical_and(rhs.isfinite());
  if (has_mask()) {
    valid = valid.logical_and(notnull().as_series());
  }
  if (other.has_mask()) {
    valid = valid.logical_and(other.notnull().as_series());
  }

  const auto lhs_valid = lhs.masked_select(valid);
  const auto rhs_valid = rhs.masked_select(valid);
  if (lhs_valid.numel() < 2 || rhs_valid.numel() < 2 || lhs_valid.numel() != rhs_valid.numel()) {
    return std::numeric_limits<double>::quiet_NaN();
  }

  switch (method) {
    case ShelfCorrMethod::Pearson: {
      // Vectorized Pearson path: keep heavy math in Series kernels.
      const auto mean_l = lhs_valid.mean().item<double>();
      const auto mean_r = rhs_valid.mean().item<double>();
      const auto dl = lhs_valid - mean_l;
      const auto dr = rhs_valid - mean_r;
      const auto sxy = (dl * dr).sum().item<double>();
      const auto sxx = (dl * dl).sum().item<double>();
      const auto syy = (dr * dr).sum().item<double>();

      if (!(sxx > 0.0) || !(syy > 0.0)) {
        return std::numeric_limits<double>::quiet_NaN();
      }
      const double corr = sxy / std::sqrt(sxx * syy);
      if (!std::isfinite(corr)) {
        return std::numeric_limits<double>::quiet_NaN();
      }
      return std::clamp(corr, -1.0, 1.0);
    }
    case ShelfCorrMethod::Spearman: {
      const auto x = lhs_valid.host<double>();
      const auto y = rhs_valid.host<double>();
      const auto rx = rank_average_ties_(x);
      const auto ry = rank_average_ties_(y);
      return pearson_corr_from_vectors_(rx, ry);
    }
    case ShelfCorrMethod::KendallTau: {
      const auto x = lhs_valid.host<double>();
      const auto y = rhs_valid.host<double>();
      return kendall_tau_b_from_vectors_(x, y);
    }
    default: {
      const auto mean_l = lhs_valid.mean().item<double>();
      const auto mean_r = rhs_valid.mean().item<double>();
      const auto dl = lhs_valid - mean_l;
      const auto dr = rhs_valid - mean_r;
      const auto sxy = (dl * dr).sum().item<double>();
      const auto sxx = (dl * dl).sum().item<double>();
      const auto syy = (dr * dr).sum().item<double>();
      if (!(sxx > 0.0) || !(syy > 0.0)) {
        return std::numeric_limits<double>::quiet_NaN();
      }
      const double corr = sxy / std::sqrt(sxx * syy);
      if (!std::isfinite(corr)) {
        return std::numeric_limits<double>::quiet_NaN();
      }
      return std::clamp(corr, -1.0, 1.0);
    }
  }
}

Shelf Shelf::lower() const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::lower: expected Note payload");
  return Shelf(as_note().lower(), validity_mask());
}

Shelf Shelf::strip() const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::strip is only valid for Note payload");
  return Shelf(as_note().strip(), validity_mask());
}

Shelf Shelf::strip(std::string_view chars) const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::strip(chars) is only valid for Note payload");
  return Shelf(as_note().strip(chars), validity_mask());
}

Shelf Shelf::lstrip() const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::lstrip is only valid for Note payload");
  return Shelf(as_note().lstrip(), validity_mask());
}

Shelf Shelf::lstrip(std::string_view chars) const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::lstrip(chars) is only valid for Note payload");
  return Shelf(as_note().lstrip(chars), validity_mask());
}

Shelf Shelf::rstrip() const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::rstrip is only valid for Note payload");
  return Shelf(as_note().rstrip(), validity_mask());
}

Shelf Shelf::rstrip(std::string_view chars) const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::rstrip(chars) is only valid for Note payload");
  return Shelf(as_note().rstrip(chars), validity_mask());
}

namespace {

std::optional<pluss::Series> nullify_matches_mask(const Shelf& t, const pluss::Series& matches, bool& changed) {
  auto valid = detail::has_mask(t) ? detail::validity_mask(t)->host<bool>()
                                           : std::vector<bool>(static_cast<std::size_t>(t.size()), true);
  const auto hit = matches.host<bool>();

  changed = false;
  for (std::int64_t i = 0; i < t.size(); ++i) {
    const auto idx = static_cast<std::size_t>(i);
    if (valid[idx] && hit[idx]) {
      valid[idx] = false;
      changed = true;
    }
  }

  if (!changed) {
    return detail::validity_mask(t);
  }
  return optional_mask_from_valid(valid);
}

} // namespace

Shelf Shelf::replace(std::string_view from, std::string_view to) const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::replace: expected Note payload");
  return Shelf(as_note().replace(from, to), validity_mask());
}

Shelf Shelf::replace(double from, double to) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::replace(double, double) is only valid for Series payload");
  auto mask = compare(from, ShelfBinaryCompareOp::Eq).as_series();
  return Shelf(pluss::series::where(mask, to, as_series()), validity_mask());
}

Shelf Shelf::replace(double from, pluss::null_t) const {
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::replace(double, null) is only valid for Series payload");
  bool changed = false;
  const auto new_mask = nullify_matches_mask(*this, compare(from, ShelfBinaryCompareOp::Eq).as_series(), changed);
  if (!changed) {
    return *this;
  }
  return Shelf(as_series(), new_mask);
}

Shelf Shelf::replace(pluss::null_t, double to) const {
  return fillnull(to);
}

Shelf Shelf::replace(const pluss::Series& from, const pluss::Series& to) const {
  PLUSS_CHECK(from.defined(), "Shelf::replace(Series, Series): from Series is undefined");
  PLUSS_CHECK(to.defined(), "Shelf::replace(Series, Series): to Series is undefined");
  PLUSS_CHECK(from.numel() == 1, "Shelf::replace(Series, Series): from Series must be scalar");
  PLUSS_CHECK(to.numel() == 1, "Shelf::replace(Series, Series): to Series must be scalar");
  double lhs = 0.0;
  double rhs = 0.0;
  PLUSS_CHECK(extract_numeric_value(from, 0, lhs),
              "Shelf::replace(Series, Series): from Series must be numeric or bool");
  PLUSS_CHECK(extract_numeric_value(to, 0, rhs),
              "Shelf::replace(Series, Series): to Series must be numeric or bool");
  return replace(lhs, rhs);
}

Shelf Shelf::replace(const pluss::Series& from, pluss::null_t to) const {
  PLUSS_CHECK(from.defined(), "Shelf::replace(Series, null): from Series is undefined");
  PLUSS_CHECK(from.numel() == 1, "Shelf::replace(Series, null): from Series must be scalar");
  double lhs = 0.0;
  PLUSS_CHECK(extract_numeric_value(from, 0, lhs),
              "Shelf::replace(Series, null): from Series must be numeric or bool");
  return replace(lhs, to);
}

Shelf Shelf::replace(pluss::null_t from, const pluss::Series& to) const {
  PLUSS_CHECK(to.defined(), "Shelf::replace(null, Series): to Series is undefined");
  PLUSS_CHECK(to.numel() == 1, "Shelf::replace(null, Series): to Series must be scalar");
  double rhs = 0.0;
  PLUSS_CHECK(extract_numeric_value(to, 0, rhs),
              "Shelf::replace(null, Series): to Series must be numeric or bool");
  return replace(from, rhs);
}

Shelf Shelf::replace(const pluss::Note& from, const pluss::Note& to) const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::replace(Note, Note) is only valid for Note payload");
  PLUSS_CHECK(from.defined(), "Shelf::replace(Note, Note): from Note is undefined");
  PLUSS_CHECK(to.defined(), "Shelf::replace(Note, Note): to Note is undefined");
  PLUSS_CHECK(from.numel() == 1, "Shelf::replace(Note, Note): from Note must be scalar");
  PLUSS_CHECK(to.numel() == 1, "Shelf::replace(Note, Note): to Note must be scalar");

  const auto from_text = std::string(from.at(0));
  const auto to_text = std::string(to.at(0));
  const auto valid = has_mask() ? validity_mask()->host<bool>()
                                         : std::vector<bool>(static_cast<std::size_t>(size()), true);
  std::vector<std::string> values;
  values.reserve(static_cast<std::size_t>(size()));
  bool changed = false;
  for (std::int64_t i = 0; i < size(); ++i) {
    auto text = std::string(as_note().at(i));
    if (valid[static_cast<std::size_t>(i)] && text == from_text) {
      text = to_text;
      changed = true;
    }
    values.push_back(std::move(text));
  }
  if (!changed) {
    return *this;
  }
  return Shelf(rebuild_note_like(as_note(), values), validity_mask());
}

Shelf Shelf::replace(const pluss::Note& from, pluss::null_t to) const {
  PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::replace(Note, null) is only valid for Note payload");
  PLUSS_CHECK(from.defined(), "Shelf::replace(Note, null): from Note is undefined");
  PLUSS_CHECK(from.numel() == 1, "Shelf::replace(Note, null): from Note must be scalar");

  const auto from_text = std::string(from.at(0));
  auto valid = has_mask() ? validity_mask()->host<bool>()
                                   : std::vector<bool>(static_cast<std::size_t>(size()), true);
  bool changed = false;
  for (std::int64_t i = 0; i < size(); ++i) {
    const auto idx = static_cast<std::size_t>(i);
    if (valid[idx] && as_note().at(i) == from_text) {
      valid[idx] = false;
      changed = true;
    }
  }
  if (!changed) {
    return *this;
  }
  return Shelf(as_note(), optional_mask_from_valid(valid));
}

Shelf Shelf::replace(pluss::null_t, const pluss::Note& to) const {
  PLUSS_CHECK(to.defined(), "Shelf::replace(null, Note): to Note is undefined");
  PLUSS_CHECK(to.numel() == 1, "Shelf::replace(null, Note): to Note must be scalar");
  return fillnull(to.at(0));
}

namespace {
// Which entries of a Timeline / Duration shelf equal one scalar value. (A positional compare needs two equal-length operands; a
// replacement value is a single value that is matched against every entry.)
pluss::Series timeline_scalar_matches_(const pluss::Timeline& column, const pluss::Timeline& value) {
  const auto ticks = column.ticks();
  const auto target = value.ticks()[0];
  std::vector<bool> hit(ticks.size());
  for (std::size_t i = 0; i < ticks.size(); ++i) hit[i] = ticks[i] == target;
  return pluss::make_series(hit);
}
pluss::Series duration_scalar_matches_(const pluss::Duration& column, const pluss::Duration& value) {
  const auto ticks = column.host();
  const auto target = value.host().front();
  std::vector<bool> hit(ticks.size());
  for (std::size_t i = 0; i < ticks.size(); ++i) hit[i] = ticks[i] == target;
  return pluss::make_series(hit);
}
}  // namespace

Shelf Shelf::replace(const pluss::Timeline& from, const pluss::Timeline& to) const {
  PLUSS_CHECK(kind() == ShelfKind::Timeline,
              "Shelf::replace(Timeline, Timeline) is only valid for Timeline payload");
  PLUSS_CHECK(from.defined(), "Shelf::replace(Timeline, Timeline): from Timeline is undefined");
  PLUSS_CHECK(to.defined(), "Shelf::replace(Timeline, Timeline): to Timeline is undefined");
  PLUSS_CHECK(from.numel() == 1, "Shelf::replace(Timeline, Timeline): from Timeline must be scalar");
  PLUSS_CHECK(to.numel() == 1, "Shelf::replace(Timeline, Timeline): to Timeline must be scalar");

  const auto keep = timeline_scalar_matches_(as_timeline(), from).logical_not();
  return Shelf(as_timeline().where(keep, to), validity_mask());
}

Shelf Shelf::replace(const pluss::Timeline& from, pluss::null_t to) const {
  PLUSS_CHECK(kind() == ShelfKind::Timeline,
              "Shelf::replace(Timeline, null) is only valid for Timeline payload");
  PLUSS_CHECK(from.defined(), "Shelf::replace(Timeline, null): from Timeline is undefined");
  PLUSS_CHECK(from.numel() == 1, "Shelf::replace(Timeline, null): from Timeline must be scalar");
  bool changed = false;
  const auto new_mask = nullify_matches_mask(*this, timeline_scalar_matches_(as_timeline(), from), changed);
  if (!changed) {
    return *this;
  }
  return Shelf(as_timeline(), new_mask);
}

Shelf Shelf::replace(pluss::null_t, const pluss::Timeline& to) const {
  return fillnull(to);
}

Shelf Shelf::replace(
    const pluss::Duration& from,
    const pluss::Duration& to) const {
  PLUSS_CHECK(kind() == ShelfKind::Duration,
              "Shelf::replace(Duration, Duration) is only valid for Duration payload");
  PLUSS_CHECK(from.defined() && from.numel() == 1,
              "Shelf::replace(Duration, Duration): from must contain exactly one value");
  PLUSS_CHECK(to.defined() && to.numel() == 1,
              "Shelf::replace(Duration, Duration): to must contain exactly one value");
  const auto from_scalar = pluss::duration::nanos(from.host().front());
  const auto to_scalar = pluss::duration::nanos(to.host().front());
  return Shelf(
      as_duration().where(as_duration().ne(from_scalar), to_scalar),
      validity_mask());
}

Shelf Shelf::replace(const pluss::Duration& from, pluss::null_t) const {
  PLUSS_CHECK(kind() == ShelfKind::Duration,
              "Shelf::replace(Duration, null) is only valid for Duration payload");
  PLUSS_CHECK(from.defined() && from.numel() == 1,
              "Shelf::replace(Duration, null): from must contain exactly one value");
  bool changed = false;
  const auto new_mask = nullify_matches_mask(
      *this, duration_scalar_matches_(as_duration(), from), changed);
  return changed ? Shelf(as_duration(), new_mask) : *this;
}

Shelf Shelf::replace(pluss::null_t, const pluss::Duration& to) const {
  return fillnull(to);
}

Shelf Shelf::has(double value) const {
  return eq(value);
}

Shelf Shelf::has(std::string_view value) const {
  return eq(value);
}

Shelf Shelf::has(const Shelf& values) const {
  PLUSS_CHECK(values.defined(), "Shelf::has: values Shelf is undefined");
  auto out = Shelf(pluss::series::zeros({size()}, pluss::codem::ScalarType::Bool));
  if (detail::has_labels(*this)) {
    out = detail::with_labels(out, detail::display_labels(*this));
  }
  // The numeric fast path routes through has(double) -> eq(double), which only
  // accepts a Series-backed receiver. Take it only when *this* is numeric too;
  // otherwise fall back to string-form comparison (matching how freq()/
  // distinct()/duplicated() group across payload kinds) so that, e.g.,
  // note_shelf.has(numeric_shelf) yields all-false instead of throwing.
  const bool self_numeric = kind() == ShelfKind::Series && is_numeric_series_type(as_series());
  for (std::int64_t i = 0; i < values.size(); ++i) {
    if (!values.is_valid(i)) {
      continue;
    }
    if (self_numeric && values.kind() == ShelfKind::Series &&
        is_numeric_series_type(values.as_series())) {
      double scalar = 0.0;
      PLUSS_CHECK(extract_numeric_value(values.as_series(), i, scalar),
                  "Shelf::has: failed to extract numeric membership value");
      out = out.lor(has(scalar));
    } else {
      out = out.lor(has(shelf_scalar_string_at(values, i)));
    }
  }
  return out;
}

Shelf Shelf::year() const {
  if (kind() == ShelfKind::Timeline) {
    return Shelf(as_timeline().year(), validity_mask());
  }
  PLUSS_FAIL("Shelf::year is only valid for Timeline payload");
}

Shelf Shelf::month() const {
  if (kind() == ShelfKind::Timeline) {
    return Shelf(as_timeline().month(), validity_mask());
  }
  PLUSS_FAIL("Shelf::month is only valid for Timeline payload");
}

Shelf Shelf::day() const {
  if (kind() == ShelfKind::Timeline) {
    return Shelf(as_timeline().day(), validity_mask());
  }
  PLUSS_FAIL("Shelf::day is only valid for Timeline payload");
}

Shelf Shelf::hour() const {
  if (kind() == ShelfKind::Timeline) {
    return Shelf(as_timeline().hour(), validity_mask());
  }
  PLUSS_FAIL("Shelf::hour is only valid for Timeline payload");
}

Shelf Shelf::math_(double other, ShelfBinaryMathOp op, bool reverse) const {
  if (kind() != ShelfKind::Series || !is_numeric_series_type(as_series())) {
    return *this;
  }
  return carry_case_labels_for_alignment_(
      Shelf(apply_math_series_scalar(as_series(), other, op, reverse), validity_mask()),
      *this);
}

Shelf Shelf::math_(const Shelf& other, ShelfBinaryMathOp op) const {
  if (kind() != ShelfKind::Series || !is_numeric_series_type(as_series())) {
    return *this;
  }
  PLUSS_CHECK(other.kind() == ShelfKind::Series && is_numeric_series_type(other.as_series()),
              "Shelf::math_: rhs must be numeric Series");
  return aligned_numeric_binary_(*this, other, op, "Shelf::math_");
}

Shelf Shelf::compare(double other, ShelfBinaryCompareOp op) const {
  if (kind() == ShelfKind::Series) {
    return carry_case_labels_for_alignment_(
        Shelf(apply_compare_series_scalar(as_series(), other, op), validity_mask()),
        *this);
  }

  auto out = pluss::series::zeros({size()}, pluss::codem::ScalarType::Bool);
  auto* p = reinterpret_cast<bool*>(out.raw_data());

  std::optional<std::vector<bool>> valid;
  if (has_mask()) {
    valid = validity_mask()->host<bool>();
  }

  for (std::int64_t i = 0; i < size(); ++i) {
    if (valid.has_value() && !(*valid)[static_cast<std::size_t>(i)]) {
      p[i] = false;
      continue;
    }
    const auto text = shelf_scalar_string_at(*this, i);
    double num = 0.0;
    bool bv = false;
    if (parse_double_exact(text, num)) {
      p[i] = compare_numbers(num, other, op);
    } else if (parse_bool_like(text, bv)) {
      p[i] = compare_numbers(bv ? 1.0 : 0.0, other, op);
    } else {
      p[i] = false;
    }
  }
  return carry_case_labels_for_alignment_(Shelf(out, validity_mask()), *this);
}

Shelf Shelf::compare(std::string_view other, ShelfBinaryCompareOp op) const {
  if (kind() == ShelfKind::Note) {
    pluss::Note raw = pluss::note::undefined();
    switch (op) {
      case ShelfBinaryCompareOp::Eq:
        raw = (as_note() == other);
        break;
      case ShelfBinaryCompareOp::Ne:
        raw = (as_note() != other);
        break;
      case ShelfBinaryCompareOp::Lt:
        raw = (as_note() < other);
        break;
      case ShelfBinaryCompareOp::Le:
        raw = (as_note() <= other);
        break;
      case ShelfBinaryCompareOp::Gt:
        raw = (as_note() > other);
        break;
      case ShelfBinaryCompareOp::Ge:
        raw = (as_note() >= other);
        break;
    }
    return carry_case_labels_for_alignment_(Shelf(bool_series_from_u8(raw), validity_mask()), *this);
  }

  if (kind() == ShelfKind::Timeline) {
    try {
      return compare(pluss::make_timeline(other), op);
    } catch (const std::exception& e) {
      PLUSS_FAIL("Shelf::compare(string): temporal rhs literal '" + std::string(other)
                 + "' could not be parsed as Timeline: " + e.what());
    }
  }

  auto out = pluss::series::zeros({size()}, pluss::codem::ScalarType::Bool);
  auto* p = reinterpret_cast<bool*>(out.raw_data());

  std::optional<std::vector<bool>> valid;
  if (has_mask()) {
    valid = validity_mask()->host<bool>();
  }

  const std::string rhs_text(other);
  for (std::int64_t i = 0; i < size(); ++i) {
    if (valid.has_value() && !(*valid)[static_cast<std::size_t>(i)]) {
      p[i] = false;
      continue;
    }
    const auto lhs_text = shelf_scalar_string_at(*this, i);
    switch (op) {
      case ShelfBinaryCompareOp::Eq:
        p[i] = lhs_text == rhs_text;
        break;
      case ShelfBinaryCompareOp::Ne:
        p[i] = lhs_text != rhs_text;
        break;
      case ShelfBinaryCompareOp::Lt:
        p[i] = lhs_text < rhs_text;
        break;
      case ShelfBinaryCompareOp::Le:
        p[i] = lhs_text <= rhs_text;
        break;
      case ShelfBinaryCompareOp::Gt:
        p[i] = lhs_text > rhs_text;
        break;
      case ShelfBinaryCompareOp::Ge:
        p[i] = lhs_text >= rhs_text;
        break;
    }
  }
  return carry_case_labels_for_alignment_(Shelf(out, validity_mask()), *this);
}

Shelf Shelf::compare(const pluss::Series& other, ShelfBinaryCompareOp op) const {
  PLUSS_CHECK(other.defined(), "Shelf::compare(Series): rhs Series is undefined");
  if (other.dim() == 0) {
    double rhs_value = 0.0;
    PLUSS_CHECK(extract_numeric_value(other, 0, rhs_value),
                "Shelf::compare(Series): scalar rhs Series must be numeric or bool");
    return compare(rhs_value, op);
  }
  PLUSS_CHECK(other.dim() == 1, "Shelf::compare(Series): rhs Series must be scalar or 1D");
  if (other.numel() != size()) {
    throw ::pluss::Error("Shelf::compare(Series): positional comparison requires identical lengths");
  }
  return compare(Shelf(other), op);
}

Shelf Shelf::compare(const pluss::Note& other, ShelfBinaryCompareOp op) const {
  PLUSS_CHECK(other.defined(), "Shelf::compare(Note): rhs Note is undefined");
  if (other.dim() == 0) {
    return compare(other.at(0), op);
  }
  PLUSS_CHECK(other.dim() == 1, "Shelf::compare(Note): rhs Note must be scalar or 1D");
  if (other.numel() != size()) {
    throw ::pluss::Error("Shelf::compare(Note): positional comparison requires identical lengths");
  }
  return compare(Shelf(other), op);
}

Shelf Shelf::compare(const pluss::Timeline& other, ShelfBinaryCompareOp op) const {
  PLUSS_CHECK(other.defined(), "Shelf::compare(Timeline): rhs Timeline is undefined");
  if (other.dim() == 0 && kind() == ShelfKind::Timeline) {
    return carry_case_labels_for_alignment_(
        Shelf(apply_compare_timeline_timeline(as_timeline(), other, op), validity_mask()),
        *this);
  }
  PLUSS_CHECK(other.dim() == 1, "Shelf::compare(Timeline): rhs Timeline must be scalar or 1D");
  if (other.numel() != size()) {
    throw ::pluss::Error("Shelf::compare(Timeline): positional comparison requires identical lengths");
  }
  return compare(Shelf(other), op);
}

Shelf Shelf::compare(const pluss::Duration& other, ShelfBinaryCompareOp op) const {
  PLUSS_CHECK(other.defined(), "Shelf::compare(Duration): rhs Duration is undefined");
  PLUSS_CHECK(kind() == ShelfKind::Duration,
              "Shelf::compare(Duration): lhs must be Duration-backed");

  if (other.dim() == 0 || other.numel() == 1) {
    const auto scalar = other.host().front();
    const auto expanded = pluss::duration::nanos(
        std::vector<std::int64_t>(static_cast<std::size_t>(size()), scalar));
    return compare(Shelf(expanded), op);
  }
  PLUSS_CHECK(other.dim() == 1,
              "Shelf::compare(Duration): rhs Duration must be scalar or 1D");
  PLUSS_CHECK(other.numel() == size(),
              "Shelf::compare(Duration): positional comparison requires identical lengths");
  return compare(Shelf(other), op);
}

Shelf Shelf::compare(const Shelf& other, ShelfBinaryCompareOp op) const {
  if (other.size() != size()) {
    throw ::pluss::Error("Shelf::compare: positional alignment requires identical lengths");
  }
  return aligned_compare_(*this, other, op, "Shelf::compare");
}

Shelf Shelf::between(double a, double b, bool inclusive) const {
  return between(a, b, inclusive, inclusive);
}

Shelf Shelf::between(double a, double b, bool include_left, bool include_right) const {
  PLUSS_CHECK(kind() == ShelfKind::Series,
              "Shelf::between(double,double,...): requires Series payload; use temporal overloads for date/time shelves");
  PLUSS_CHECK(is_numeric_series_type(as_series()),
              "Shelf::between(double,double,...): Series payload must be numeric");

  auto lower = a;
  auto upper = b;
  if (lower > upper) {
    std::swap(lower, upper);
    std::swap(include_left, include_right);
  }

  const auto left = include_left ? compare(lower, ShelfBinaryCompareOp::Ge)
                                 : compare(lower, ShelfBinaryCompareOp::Gt);
  const auto right = include_right ? compare(upper, ShelfBinaryCompareOp::Le)
                                   : compare(upper, ShelfBinaryCompareOp::Lt);
  return (left & right);
}

Shelf Shelf::between(std::string_view lo, std::string_view hi, bool inclusive) const {
  return between(lo, hi, inclusive, inclusive);
}

Shelf Shelf::between(std::string_view lo, std::string_view hi, bool include_left, bool include_right) const {
  PLUSS_CHECK(kind() == ShelfKind::Timeline,
              "Shelf::between(string,string,...): requires Timeline payload");

  auto lower = pluss::make_timeline(lo);
  auto upper = pluss::make_timeline(hi);
  if ((lower > upper).host<bool>().front()) {
    std::swap(lower, upper);
    std::swap(include_left, include_right);
  }

  const auto axis = as_timeline();
  const auto left = include_left ? axis.ge(lower) : axis.gt(lower);
  const auto right = include_right ? axis.le(upper) : axis.lt(upper);
  return Shelf(left.logical_and(right), validity_mask());
}

Shelf Shelf::between(const Shelf& lo, const Shelf& hi, bool inclusive) const {
  return between(lo, hi, inclusive, inclusive);
}

Shelf Shelf::between(const Shelf& lo, const Shelf& hi, bool include_left, bool include_right) const {
  PLUSS_CHECK(lo.defined() && hi.defined(), "Shelf::between(Shelf,Shelf,...): lower/upper bounds must be defined");
  const auto left = include_left ? (*this >= lo) : (*this > lo);
  const auto right = include_right ? (*this <= hi) : (*this < hi);
  return (left & right);
}

int Shelf::compare_rows(std::int64_t lhs_row, std::int64_t rhs_row, bool nulls_last) const {
  const auto l = normalize_index(lhs_row, size());
  const auto r = normalize_index(rhs_row, size());

  const bool lv = is_valid(l);
  const bool rv = is_valid(r);
  if (!lv || !rv) {
    if (!lv && !rv) {
      return 0;
    }
    if (nulls_last) {
      return lv ? -1 : 1;
    }
    return lv ? 1 : -1;
  }

  auto cmp_numeric = [](double a, double b) -> int {
    if (a < b) {
      return -1;
    }
    if (a > b) {
      return 1;
    }
    return 0;
  };
  auto cmp_string = [](const std::string& a, const std::string& b) -> int {
    if (a < b) {
      return -1;
    }
    if (a > b) {
      return 1;
    }
    return 0;
  };

  switch (kind()) {
    case ShelfKind::Series: {
      const auto& s = as_series();
      if (is_numeric_series_type(s)) {
        double lv_num = 0.0;
        double rv_num = 0.0;
        const bool ok_l = extract_numeric_value(s, l, lv_num);
        const bool ok_r = extract_numeric_value(s, r, rv_num);
        if (ok_l && ok_r) {
          return cmp_numeric(lv_num, rv_num);
        }
      }
      return cmp_string(shelf_scalar_string_at(*this, l), shelf_scalar_string_at(*this, r));
    }
    case ShelfKind::Note:
      return cmp_string(std::string(as_note().at(l)), std::string(as_note().at(r)));
    case ShelfKind::Timeline: {
      const auto ticks = as_timeline().ticks();
      const auto lv_tick = ticks[static_cast<std::size_t>(l)];
      const auto rv_tick = ticks[static_cast<std::size_t>(r)];
      if (lv_tick < rv_tick) {
        return -1;
      }
      if (lv_tick > rv_tick) {
        return 1;
      }
      return 0;
    }
    case ShelfKind::Duration: {
      const auto nanos = as_duration().host();
      const auto lv_nanos = nanos[static_cast<std::size_t>(l)];
      const auto rv_nanos = nanos[static_cast<std::size_t>(r)];
      if (lv_nanos < rv_nanos) {
        return -1;
      }
      if (lv_nanos > rv_nanos) {
        return 1;
      }
      return 0;
    }
  }
  PLUSS_FAIL("Shelf::compare_rows: unsupported payload kind");
}

Shelf Shelf::window(std::int64_t window_size, ShelfWindowOp op, std::int64_t min_periods) const {
  PLUSS_CHECK(window_size > 0, "Shelf::window: window must be > 0");
  PLUSS_CHECK(min_periods > 0, "Shelf::window: min_periods must be > 0");
  PLUSS_CHECK(min_periods <= window_size, "Shelf::window: min_periods cannot exceed window");
  PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::window: only Series payload supports rolling ops");
  PLUSS_CHECK(is_numeric_series_type(as_series()), "Shelf::window: Series payload must be numeric");

  const auto n = size();
  auto out = pluss::series::empty({n}, pluss::codem::ScalarType::Float64);
  auto* out_data = reinterpret_cast<double*>(out.raw_data());
  std::vector<bool> out_valid(static_cast<std::size_t>(n), false);

  std::vector<bool> in_valid(static_cast<std::size_t>(n), true);
  if (has_mask()) {
    in_valid = validity_mask()->host<bool>();
  }

  std::vector<double> values(static_cast<std::size_t>(n), 0.0);
  for (std::int64_t i = 0; i < n; ++i) {
    if (!in_valid[static_cast<std::size_t>(i)]) {
      continue;
    }
    double v = 0.0;
    const bool ok = extract_numeric_value(as_series(), i, v);
    PLUSS_CHECK(ok, "Shelf::window: failed numeric extraction");
    values[static_cast<std::size_t>(i)] = v;
  }

  std::vector<double> prefix_sum(static_cast<std::size_t>(n + 1), 0.0);
  std::vector<std::int64_t> prefix_count(static_cast<std::size_t>(n + 1), 0);
  for (std::int64_t i = 0; i < n; ++i) {
    prefix_sum[static_cast<std::size_t>(i + 1)] =
        prefix_sum[static_cast<std::size_t>(i)] + (in_valid[static_cast<std::size_t>(i)] ? values[static_cast<std::size_t>(i)] : 0.0);
    prefix_count[static_cast<std::size_t>(i + 1)] =
        prefix_count[static_cast<std::size_t>(i)] + (in_valid[static_cast<std::size_t>(i)] ? 1 : 0);
  }

  auto valid_count_in_window = [&](std::int64_t start, std::int64_t stop_exclusive) {
    return prefix_count[static_cast<std::size_t>(stop_exclusive)] - prefix_count[static_cast<std::size_t>(start)];
  };

  if (op == ShelfWindowOp::RollingSum || op == ShelfWindowOp::RollingMean) {
    for (std::int64_t i = 0; i < n; ++i) {
      const auto start = std::max<std::int64_t>(0, i - window_size + 1);
      const auto stop = i + 1;
      const auto cnt = valid_count_in_window(start, stop);
      if (cnt < min_periods) {
        out_data[i] = 0.0;
        continue;
      }
      const auto sum =
          prefix_sum[static_cast<std::size_t>(stop)] - prefix_sum[static_cast<std::size_t>(start)];
      out_data[i] = (op == ShelfWindowOp::RollingMean)
                        ? (sum / static_cast<double>(cnt))
                        : sum;
      out_valid[static_cast<std::size_t>(i)] = true;
    }
    return Shelf(out, optional_mask_from_valid(out_valid));
  }

  const bool is_min = (op == ShelfWindowOp::RollingMin);
  std::deque<std::int64_t> mono;
  for (std::int64_t i = 0; i < n; ++i) {
    if (in_valid[static_cast<std::size_t>(i)]) {
      while (!mono.empty()) {
        const auto back_idx = mono.back();
        const auto lhs = values[static_cast<std::size_t>(back_idx)];
        const auto rhs = values[static_cast<std::size_t>(i)];
        const bool pop = is_min ? (lhs >= rhs) : (lhs <= rhs);
        if (!pop) {
          break;
        }
        mono.pop_back();
      }
      mono.push_back(i);
    }

    const auto start = std::max<std::int64_t>(0, i - window_size + 1);
    while (!mono.empty() && mono.front() < start) {
      mono.pop_front();
    }

    const auto cnt = valid_count_in_window(start, i + 1);
    if (cnt < min_periods || mono.empty()) {
      out_data[i] = 0.0;
      continue;
    }
    out_data[i] = values[static_cast<std::size_t>(mono.front())];
    out_valid[static_cast<std::size_t>(i)] = true;
  }

  return Shelf(out, optional_mask_from_valid(out_valid));
}

namespace {

std::int64_t cast_days_from_civil_(std::int64_t y, unsigned m, unsigned d) noexcept {
  y -= m <= 2;
  const auto era = (y >= 0 ? y : y - 399) / 400;
  const auto yoe = static_cast<unsigned>(y - era * 400);
  const auto doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const auto doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<std::int64_t>(doe) - 719468;
}

bool cast_parse_ndigits_(std::string_view text,
                         std::size_t start,
                         std::size_t count,
                         int* out) {
  PLUSS_CHECK(out != nullptr, "cast_parse_ndigits_: output pointer is null");
  if (start + count > text.size()) return false;
  int value = 0;
  for (std::size_t i = 0; i < count; ++i) {
    const char ch = text[start + i];
    if (ch < '0' || ch > '9') return false;
    value = value * 10 + static_cast<int>(ch - '0');
  }
  *out = value;
  return true;
}

std::optional<std::int64_t> cast_timeline_tick_from_fixed_pattern_(
    std::string_view text,
    std::string_view pattern) {
  auto build = [](int y, int mo, int d, int hh, int mm, int ss) -> std::optional<std::int64_t> {
    const auto ymd = std::chrono::year(y) / std::chrono::month(static_cast<unsigned>(mo)) /
        std::chrono::day(static_cast<unsigned>(d));
    if (!ymd.ok()) return std::nullopt;
    if (hh < 0 || hh > 23 || mm < 0 || mm > 59 || ss < 0 || ss > 60) return std::nullopt;
    const auto seconds =
        cast_days_from_civil_(y, static_cast<unsigned>(mo), static_cast<unsigned>(d)) * 86'400LL +
        static_cast<std::int64_t>(hh) * 3'600LL +
        static_cast<std::int64_t>(mm) * 60LL +
        static_cast<std::int64_t>(ss);
    if (seconds < std::numeric_limits<std::int64_t>::min() / 1'000'000'000LL ||
        seconds > std::numeric_limits<std::int64_t>::max() / 1'000'000'000LL) {
      return std::nullopt;
    }
    return seconds * 1'000'000'000LL;
  };

  int y = 0;
  int mo = 0;
  int d = 0;
  int hh = 0;
  int mm = 0;
  int ss = 0;

  if (pattern == "%Y-%m-%d") {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return std::nullopt;
    if (!cast_parse_ndigits_(text, 0, 4, &y) ||
        !cast_parse_ndigits_(text, 5, 2, &mo) ||
        !cast_parse_ndigits_(text, 8, 2, &d)) {
      return std::nullopt;
    }
    return build(y, mo, d, 0, 0, 0);
  }

  if (pattern == "%Y/%m/%d") {
    if (text.size() != 10 || text[4] != '/' || text[7] != '/') return std::nullopt;
    if (!cast_parse_ndigits_(text, 0, 4, &y) ||
        !cast_parse_ndigits_(text, 5, 2, &mo) ||
        !cast_parse_ndigits_(text, 8, 2, &d)) {
      return std::nullopt;
    }
    return build(y, mo, d, 0, 0, 0);
  }

  if (pattern == "%Y-%m-%d %H:%M:%S" || pattern == "%Y-%m-%dT%H:%M:%S") {
    const char sep = pattern == "%Y-%m-%dT%H:%M:%S" ? 'T' : ' ';
    if (text.size() != 19 || text[4] != '-' || text[7] != '-' || text[10] != sep || text[13] != ':' || text[16] != ':') {
      return std::nullopt;
    }
    if (!cast_parse_ndigits_(text, 0, 4, &y) ||
        !cast_parse_ndigits_(text, 5, 2, &mo) ||
        !cast_parse_ndigits_(text, 8, 2, &d) ||
        !cast_parse_ndigits_(text, 11, 2, &hh) ||
        !cast_parse_ndigits_(text, 14, 2, &mm) ||
        !cast_parse_ndigits_(text, 17, 2, &ss)) {
      return std::nullopt;
    }
    return build(y, mo, d, hh, mm, ss);
  }

  if (pattern == "%Y/%m/%d %H:%M:%S") {
    if (text.size() != 19 || text[4] != '/' || text[7] != '/' || text[10] != ' ' || text[13] != ':' || text[16] != ':') {
      return std::nullopt;
    }
    if (!cast_parse_ndigits_(text, 0, 4, &y) ||
        !cast_parse_ndigits_(text, 5, 2, &mo) ||
        !cast_parse_ndigits_(text, 8, 2, &d) ||
        !cast_parse_ndigits_(text, 11, 2, &hh) ||
        !cast_parse_ndigits_(text, 14, 2, &mm) ||
        !cast_parse_ndigits_(text, 17, 2, &ss)) {
      return std::nullopt;
    }
    return build(y, mo, d, hh, mm, ss);
  }

  return std::nullopt;
}

std::optional<std::int64_t> cast_timeline_tick_from_pattern_(
    std::string_view text,
    std::string_view pattern) {
  if (const auto fixed = cast_timeline_tick_from_fixed_pattern_(text, pattern); fixed.has_value()) {
    return fixed;
  }
  std::tm tm{};
  tm.tm_mday = 1;
  std::istringstream input{std::string(text)};
  const auto fmt = std::string(pattern);
  input >> std::get_time(&tm, fmt.c_str());
  if (input.fail()) {
    return std::nullopt;
  }
  input >> std::ws;
  if (!input.eof()) {
    return std::nullopt;
  }
  const auto year = static_cast<std::int64_t>(tm.tm_year) + 1900;
  const auto month = static_cast<unsigned>(tm.tm_mon + 1);
  const auto day = static_cast<unsigned>(tm.tm_mday);
  if (month < 1 || month > 12 || day < 1 || day > 31 ||
      tm.tm_hour < 0 || tm.tm_hour > 23 ||
      tm.tm_min < 0 || tm.tm_min > 59 ||
      tm.tm_sec < 0 || tm.tm_sec > 60) {
    return std::nullopt;
  }
  const auto seconds =
      cast_days_from_civil_(year, month, day) * 86'400LL +
      static_cast<std::int64_t>(tm.tm_hour) * 3'600LL +
      static_cast<std::int64_t>(tm.tm_min) * 60LL +
      static_cast<std::int64_t>(tm.tm_sec);
  if (seconds < std::numeric_limits<std::int64_t>::min() / 1'000'000'000LL ||
      seconds > std::numeric_limits<std::int64_t>::max() / 1'000'000'000LL) {
    return std::nullopt;
  }
  return seconds * 1'000'000'000LL;
}

std::optional<std::int64_t> cast_timeline_tick_from_utf8_(std::string_view text) {
  std::array<std::string_view, 1> views{text};
  std::array<std::int64_t, 1> shape{1};
  try {
    const auto parsed = pluss::codeh::ops_internal::timeline_from_utf8(
        std::span<const std::string_view>(views.data(), views.size()),
        std::span<const std::int64_t>(shape.data(), shape.size()));
    auto ticks = parsed.ticks();
    if (ticks.empty() || !parsed.isvalid().all().item<bool>()) {
      return std::nullopt;
    }
    return ticks.front();
  } catch (...) {
    return std::nullopt;
  }
}

Shelf cast_note_to_timeline_(
    const Shelf& source,
    const ShelfCastOptions& options,
    std::string_view where) {
  const auto n = source.size();
  std::vector<std::int64_t> ticks(static_cast<std::size_t>(n), 0);
  std::vector<bool> valid = pluss::table::detail::has_mask(source)
      ? pluss::table::detail::validity_mask(source)->host<bool>()
      : std::vector<bool>(static_cast<std::size_t>(n), true);
  const auto& notes = source.as_note();
  for (std::int64_t i = 0; i < n; ++i) {
    const auto pos = static_cast<std::size_t>(i);
    if (!valid[pos]) {
      valid[pos] = false;
      continue;
    }
    const auto text = notes.at(i);
    const auto tick = options.format.empty()
                          ? cast_timeline_tick_from_utf8_(text)
                          : cast_timeline_tick_from_pattern_(text, options.format);
    if (tick.has_value()) {
      ticks[pos] = *tick;
      continue;
    }
    if (options.invalid == ParseInvalid::Null) {
      valid[pos] = false;
      continue;
    }
    PLUSS_FAIL(std::string(where) + ": could not parse datetime value '" + std::string(text) + "'");
  }
  const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(ticks.size())};
  auto out = pluss::codeh::ops_internal::timeline_from_epoch_nanos(
      std::span<const std::int64_t>(ticks.data(), ticks.size()),
      std::span<const std::int64_t>(shape.data(), shape.size()));
  return Shelf(out, bool_series_from_bools(valid));
}

std::optional<std::int64_t> cast_duration_nanos_from_text_(std::string_view text) {
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) {
    text.remove_prefix(1);
  }
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
    text.remove_suffix(1);
  }
  if (text.empty()) {
    return std::nullopt;
  }

  std::int64_t nanos = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), nanos);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return nanos;
}

} // namespace

ShelfCastAccessor Shelf::cast() const {
  return ShelfCastAccessor(*this);
}

ShelfCastAccessor Shelf::cast(const ShelfCastOptions& options) const {
  return ShelfCastAccessor(*this, options);
}

ShelfCastAccessor::ShelfCastAccessor(Shelf base, ShelfCastOptions options)
    : base_(std::move(base)), options_(std::move(options)) {}

Shelf ShelfCastAccessor::series() const {
  return base_.cast_(ShelfCastTarget::Series, options_);
}

Shelf ShelfCastAccessor::note() const {
  return base_.cast_(ShelfCastTarget::Note, options_);
}

Shelf ShelfCastAccessor::timeline() const {
  return base_.cast_(ShelfCastTarget::Timeline, options_);
}

Shelf ShelfCastAccessor::duration() const {
  return base_.cast_(ShelfCastTarget::Duration, options_);
}

Shelf Shelf::cast_(ShelfCastTarget target, std::optional<pluss::codem::ScalarType> series_dtype) const {
  return cast_(target, ShelfCastOptions{.series_dtype = series_dtype});
}

Shelf Shelf::cast_(
    ShelfCastTarget target,
    const ShelfCastOptions& options) const {
  const auto series_dtype = options.series_dtype;
  switch (target) {
    case ShelfCastTarget::Series: {
      if (kind() == ShelfKind::Series) {
        if (!series_dtype.has_value() || as_series().scalar_type() == *series_dtype) {
          return *this;
        }
        return Shelf(as_series().to(*series_dtype), validity_mask());
      }

      if (kind() == ShelfKind::Timeline) {
        const auto ticks = as_timeline().ticks();
        auto out = pluss::series::empty({static_cast<std::int64_t>(ticks.size())}, pluss::codem::ScalarType::Int64);
        if (!ticks.empty()) {
          std::memcpy(out.raw_data(), ticks.data(), ticks.size() * sizeof(std::int64_t));
        }
        if (series_dtype.has_value() && *series_dtype != pluss::codem::ScalarType::Int64) {
          out = out.to(*series_dtype);
        }
        return Shelf(out, validity_mask());
      }

      if (kind() == ShelfKind::Duration) {
        auto out = pluss::make_series(as_duration().host(), {size()},
                                      pluss::codem::ScalarType::Int64);
        if (series_dtype.has_value() && *series_dtype != pluss::codem::ScalarType::Int64) {
          out = out.to(*series_dtype);
        }
        return Shelf(std::move(out), validity_mask());
      }

      PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::cast(Series): unsupported source type");
      const auto n = size();
      const auto dt = series_dtype.value_or(pluss::codem::ScalarType::Float64);

      if (dt == pluss::codem::ScalarType::Bool) {
        auto out = pluss::series::zeros({n}, pluss::codem::ScalarType::Bool);
        auto* p = reinterpret_cast<bool*>(out.raw_data());
        std::vector<bool> parsed_valid(static_cast<std::size_t>(n), true);
        for (std::int64_t i = 0; i < n; ++i) {
          if (!is_valid(i)) {
            parsed_valid[static_cast<std::size_t>(i)] = false;
            p[i] = false;
            continue;
          }
          bool value = false;
          if (!parse_bool_like(as_note().at(i), value)) {
            parsed_valid[static_cast<std::size_t>(i)] = false;
            p[i] = false;
            continue;
          }
          p[i] = value;
        }
        return Shelf(out, optional_mask_from_valid(parsed_valid));
      }

      auto out = pluss::series::empty({n}, pluss::codem::ScalarType::Float64);
      auto* p = reinterpret_cast<double*>(out.raw_data());
      std::vector<bool> parsed_valid(static_cast<std::size_t>(n), true);
      for (std::int64_t i = 0; i < n; ++i) {
        if (!is_valid(i)) {
          parsed_valid[static_cast<std::size_t>(i)] = false;
          p[i] = 0.0;
          continue;
        }
        double value = 0.0;
        if (!parse_double_exact(as_note().at(i), value)) {
          parsed_valid[static_cast<std::size_t>(i)] = false;
          p[i] = 0.0;
          continue;
        }
        p[i] = value;
      }
      if (dt != pluss::codem::ScalarType::Float64) {
        out = out.to(dt);
      }
      return Shelf(out, optional_mask_from_valid(parsed_valid));
    }
    case ShelfCastTarget::Note: {
      if (kind() == ShelfKind::Note) {
        return *this;
      }
      if (kind() == ShelfKind::Timeline) {
        return Shelf(as_timeline().to_note_iso(), validity_mask());
      }
      if (kind() == ShelfKind::Duration) {
        return Shelf(as_duration().to_note_iso(), validity_mask());
      }

      PLUSS_CHECK(kind() == ShelfKind::Series, "Shelf::cast(Note): unsupported source type");
      std::vector<std::string> values;
      values.reserve(static_cast<std::size_t>(size()));
      for (std::int64_t i = 0; i < size(); ++i) {
        values.emplace_back(shelf_scalar_string_at(*this, i));
      }
      return Shelf(make_utf8_note(values), validity_mask());
    }
    case ShelfCastTarget::Timeline: {
      if (kind() == ShelfKind::Timeline) {
        return *this;
      }
      PLUSS_CHECK(kind() != ShelfKind::Duration,
                  "Shelf::cast(Timeline): Duration is elapsed time, not an epoch timestamp");
      if (kind() == ShelfKind::Series) {
        PLUSS_CHECK(is_numeric_series_type(as_series()),
                    "Shelf::cast(Timeline): Series source must be numeric epoch-nanos or YYYYMMDD");
        const auto raw_f64 = as_series().to(pluss::codem::ScalarType::Float64);
        const auto platform = raw_f64.platform();

        pluss::Series active_mask =
            has_mask()
                ? validity_mask()->to(platform)
                : pluss::series::ones({size()}, pluss::codem::ScalarType::Bool).to(platform);

        const auto trunc = raw_f64.floor();
        const auto is_integral = raw_f64.eq(trunc);
        const auto in_yyyymmdd_range =
            raw_f64.ge(10000101.0).logical_and(raw_f64.le(99991231.0));
        const auto looks_like_yyyymmdd =
            is_integral.logical_and(in_yyyymmdd_range);
        const auto non_date_valid_rows =
            active_mask.logical_and(looks_like_yyyymmdd.logical_not());

        if (!non_date_valid_rows.any().item<bool>()) {
          const auto year = trunc.div(10000.0).floor().to(pluss::codem::ScalarType::Int64);
          const auto yyyymm = trunc.div(100.0).floor();
          const auto month =
              yyyymm.sub(year.to(pluss::codem::ScalarType::Float64).mul(100.0))
                  .to(pluss::codem::ScalarType::Int64);
          const auto day =
              trunc.sub(yyyymm.mul(100.0)).to(pluss::codem::ScalarType::Int64);

          auto out = pluss::timeline::from_ymd(year, month, day);
          const auto invalid_calendar_rows =
              active_mask.logical_and(out.isvalid().logical_not());
          PLUSS_CHECK(
              !invalid_calendar_rows.any().item<bool>(),
              "Shelf::cast(Timeline): invalid YYYYMMDD value(s)");
          return Shelf(std::move(out), validity_mask());
        }

        std::vector<std::int64_t> ticks(static_cast<std::size_t>(size()), 0);
        for (std::int64_t i = 0; i < size(); ++i) {
          double v = 0.0;
          const bool ok = extract_numeric_value(as_series(), i, v);
          PLUSS_CHECK(ok, "Shelf::cast(Timeline): failed numeric extraction from Series");
          ticks[static_cast<std::size_t>(i)] = static_cast<std::int64_t>(v);
        }
        const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(ticks.size())};
        auto out = pluss::codeh::ops_internal::timeline_from_epoch_nanos(
            std::span<const std::int64_t>(ticks.data(), ticks.size()),
            std::span<const std::int64_t>(shape.data(), shape.size()));
        return Shelf(out, validity_mask());
      }

      PLUSS_CHECK(kind() == ShelfKind::Note, "Shelf::cast(Timeline): unsupported source type");
      if (!options.format.empty() || options.invalid == ParseInvalid::Null) {
        return cast_note_to_timeline_(*this, options, "Shelf::cast(Timeline)");
      }
      std::vector<std::string> vals;
      vals.reserve(static_cast<std::size_t>(size()));
      for (std::int64_t i = 0; i < size(); ++i) {
        vals.emplace_back(as_note().at(i));
      }
      std::vector<std::string_view> views;
      views.reserve(vals.size());
      for (const auto& v : vals) {
        views.emplace_back(v);
      }
      const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(views.size())};
      auto out = pluss::codeh::ops_internal::timeline_from_utf8(
          std::span<const std::string_view>(views.data(), views.size()),
          std::span<const std::int64_t>(shape.data(), shape.size()));
      return Shelf(out, validity_mask());
    }
    case ShelfCastTarget::Duration: {
      if (kind() == ShelfKind::Duration) {
        return *this;
      }
      PLUSS_CHECK(options.format.empty(),
                  "Shelf::cast(Duration): format is not accepted; text must contain exact signed nanoseconds");
      if (kind() == ShelfKind::Series) {
        PLUSS_CHECK(as_series().scalar_type() == pluss::codem::ScalarType::Int64,
                    "Shelf::cast(Duration): Series source must have Int64 dtype");
        return Shelf(pluss::duration::nanos(as_series().items<std::int64_t>(), {size()}),
                      validity_mask());
      }

      PLUSS_CHECK(kind() == ShelfKind::Note,
                  "Shelf::cast(Duration): source must be an Int64 Series or decimal-nanosecond Note");
      std::vector<std::int64_t> nanos(static_cast<std::size_t>(size()), 0);
      auto valid = has_mask()
                       ? validity_mask()->host<bool>()
                       : std::vector<bool>(static_cast<std::size_t>(size()), true);
      for (std::int64_t i = 0; i < size(); ++i) {
        const auto pos = static_cast<std::size_t>(i);
        if (!valid[pos]) {
          continue;
        }
        const auto parsed = cast_duration_nanos_from_text_(as_note().at(i));
        if (parsed.has_value()) {
          nanos[pos] = *parsed;
          continue;
        }
        if (options.invalid == ParseInvalid::Null) {
          valid[pos] = false;
          continue;
        }
        PLUSS_FAIL("Shelf::cast(Duration): could not parse exact signed nanoseconds from '" +
                   std::string(as_note().at(i)) + "'");
      }
      return Shelf(pluss::duration::nanos(std::move(nanos), {size()}),
                    optional_mask_from_valid(valid));
    }
  }
  PLUSS_FAIL("Shelf::cast: unsupported target");
}

Shelf Shelf::astype(pluss::codem::ScalarType dtype) const {
  return cast_(ShelfCastTarget::Series, dtype);
}

TimeSeriesAccessor Shelf::ts() const {
  return TimeSeriesAccessor(*this);
}

TimeSeriesAccessor::TimeSeriesAccessor(Shelf base) : base_(std::move(base)) {}

namespace {

std::int64_t ts_duration_nanos_(std::string_view raw, std::string_view where) {
  auto first = raw.begin();
  auto last = raw.end();
  while (first != last && std::isspace(static_cast<unsigned char>(*first))) {
    ++first;
  }
  while (last != first && std::isspace(static_cast<unsigned char>(*(last - 1)))) {
    --last;
  }
  PLUSS_CHECK(first != last, std::string(where) + ": duration cannot be empty");

  std::int64_t value = 0;
  bool saw_digit = false;
  while (first != last && std::isdigit(static_cast<unsigned char>(*first))) {
    saw_digit = true;
    const auto digit = static_cast<std::int64_t>(*first - '0');
    PLUSS_CHECK(value <= (std::numeric_limits<std::int64_t>::max() - digit) / 10,
                std::string(where) + ": duration is too large");
    value = value * 10 + digit;
    ++first;
  }
  PLUSS_CHECK(saw_digit && value > 0, std::string(where) + ": duration must start with a positive integer");
  while (first != last && std::isspace(static_cast<unsigned char>(*first))) {
    ++first;
  }
  std::string unit(first, last);
  for (auto& ch : unit) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  PLUSS_CHECK(!unit.empty(), std::string(where) + ": duration unit is required, e.g. \"7D\", \"12H\", \"30min\"");

  std::int64_t multiplier = 0;
  if (unit == "ns" || unit == "nano" || unit == "nanos") {
    multiplier = 1;
  } else if (unit == "us" || unit == "micro" || unit == "micros") {
    multiplier = 1'000;
  } else if (unit == "ms" || unit == "milli" || unit == "millis") {
    multiplier = 1'000'000;
  } else if (unit == "s" || unit == "sec" || unit == "secs") {
    multiplier = 1'000'000'000;
  } else if (unit == "m" || unit == "min" || unit == "mins") {
    multiplier = 60LL * 1'000'000'000;
  } else if (unit == "h" || unit == "hr" || unit == "hrs") {
    multiplier = 60LL * 60LL * 1'000'000'000;
  } else if (unit == "d" || unit == "day" || unit == "days") {
    multiplier = 24LL * 60LL * 60LL * 1'000'000'000;
  } else if (unit == "w" || unit == "week" || unit == "weeks") {
    multiplier = 7LL * 24LL * 60LL * 60LL * 1'000'000'000;
  } else {
    PLUSS_FAIL(std::string(where) + ": unsupported duration unit '" + unit + "'");
  }
  PLUSS_CHECK(value <= std::numeric_limits<std::int64_t>::max() / multiplier,
              std::string(where) + ": duration is too large");
  return value * multiplier;
}

TimeWindowStatistic to_time_window_stat_(WindowStatistic statistic, std::string_view where) {
  switch (statistic) {
    case WindowStatistic::Sum:
      return TimeWindowStatistic::Sum;
    case WindowStatistic::Mean:
      return TimeWindowStatistic::Mean;
    case WindowStatistic::Var:
      return TimeWindowStatistic::Var;
    case WindowStatistic::Std:
      return TimeWindowStatistic::Std;
    default:
      PLUSS_FAIL(std::string(where) + ": supported time-window statistics are Sum, Mean, Var, and Std");
  }
}

TimeAxis ts_axis_to_index_(const Shelf& axis, std::string_view where) {
  PLUSS_CHECK(axis.defined(), std::string(where) + ": time axis is undefined");
  PLUSS_CHECK(axis.kind() == ShelfKind::Timeline,
              std::string(where) + ": time axis must be Timeline");
  return TimeAxis(axis);
}

pluss::Timeline::AsofDirection ts_asof_direction_(TsAlignMode mode) {
  switch (mode) {
    case TsAlignMode::Backward:
      return pluss::Timeline::AsofDirection::Backward;
    case TsAlignMode::Forward:
      return pluss::Timeline::AsofDirection::Forward;
    case TsAlignMode::Nearest:
      return pluss::Timeline::AsofDirection::Nearest;
    case TsAlignMode::Exact:
    default:
      return pluss::Timeline::AsofDirection::Backward;
  }
}

void ts_require_numeric_shelf_(const Shelf& value, std::string_view where) {
  PLUSS_CHECK(value.defined(), std::string(where) + ": values are undefined");
  PLUSS_CHECK(value.kind() == ShelfKind::Series && is_numeric_series_type(value.as_series()),
              std::string(where) + ": values must be numeric Series");
}

Shelf ts_align_right_to_left_(const Shelf& left,
                               const Shelf& right,
                               const Shelf& left_axis,
                               const Shelf& right_axis,
                               TsAlignMode mode,
                               std::string_view where,
                               const pluss::Timeline::TimelineIndexAccessor* left_index = nullptr,
                               const pluss::Timeline::TimelineIndexAccessor* right_index = nullptr) {
  ts_require_numeric_shelf_(left, where);
  ts_require_numeric_shelf_(right, where);
  const auto left_axis_ta = ts_axis_to_index_(left_axis, where);
  const auto right_axis_ta = ts_axis_to_index_(right_axis, where);
  const auto n_left = left_axis_ta.size();
  const auto n_right = right_axis_ta.size();
  PLUSS_CHECK(left.size() == n_left,
              std::string(where) + ": left values and left time axis length mismatch");
  PLUSS_CHECK(right.size() == n_right,
              std::string(where) + ": right values and right time axis length mismatch");

  if (mode == TsAlignMode::Exact) {
    if (n_right == 0) {
      const auto platform = right.as_series().platform();
      return Shelf(pluss::series::full({n_left},
                                std::numeric_limits<double>::quiet_NaN(),
                                pluss::Config{}.with_dtype(pluss::codem::ScalarType::Float64).with_platform(platform)),
                    pluss::series::zeros({n_left}, pluss::codem::ScalarType::Bool, platform))
          .label().set(left_axis);
    }

    const auto left_ticks = left_axis_ta.timeline().epoch_nanos().host<std::int64_t>();
    const auto right_ticks = right_axis_ta.timeline().epoch_nanos().host<std::int64_t>();
    std::unordered_map<std::int64_t, std::vector<std::int64_t>> positions;
    positions.reserve(right_ticks.size());
    for (std::int64_t row = 0; row < n_right; ++row) {
      const auto tick = right_ticks[static_cast<std::size_t>(row)];
      if (tick != pluss::Timeline::kNaT) {
        positions[tick].push_back(row);
      }
    }

    std::unordered_map<std::int64_t, std::size_t> seen;
    seen.reserve(left_ticks.size());
    std::vector<std::int64_t> rows;
    std::vector<bool> present;
    rows.reserve(left_ticks.size());
    present.reserve(left_ticks.size());
    for (const auto tick : left_ticks) {
      const auto occurrence = seen[tick]++;
      const auto found = positions.find(tick);
      if (tick != pluss::Timeline::kNaT && found != positions.end() && occurrence < found->second.size()) {
        const auto row = found->second[occurrence];
        rows.push_back(row);
        present.push_back(detail::valid_at(right, row));
      } else {
        rows.push_back(0);
        present.push_back(false);
      }
    }

    auto out = right.take(std::span<const std::int64_t>(rows.data(), rows.size()));
    auto valid = bool_series_from_bools(present);
    const auto platform = right.as_series().platform();
    if (valid.platform() != platform) {
      valid = valid.to(platform);
    }
    if (detail::has_mask(out)) {
      auto prior = *detail::validity_mask(out);
      if (prior.platform() != platform) {
        prior = prior.to(platform);
      }
      valid = valid.logical_and(prior);
    }
    auto values = out.as_series().to(pluss::codem::ScalarType::Float64);
    return Shelf(values.masked_fill(valid.logical_not(), std::numeric_limits<double>::quiet_NaN()),
                  valid)
        .label().set(left_axis);
  }

  pluss::Series idx = pluss::series::undefined();
  if (n_right == 0) {
    idx = pluss::series::full({n_left}, -1.0, pluss::codem::ScalarType::Int64);
  } else {
    // join_asof's two-pointer merge assumes both sides are nondecreasing;
    // checked() validates that (throwing on an unsorted axis) instead of the
    // kernel silently producing wrong matches.
    const auto& ordered_left = left_index != nullptr ? *left_index : left_axis_ta.ordered();
    const auto& ordered_right = right_index != nullptr ? *right_index : right_axis_ta.ordered();
    idx = ordered_left.join_asof(ordered_right, ts_asof_direction_(mode), nullptr, true);
  }

  auto valid = idx.ge(0.0);
  if (n_left == 0 || n_right == 0) {
    const auto platform = right.as_series().platform();
    return Shelf(pluss::series::full({n_left},
                              std::numeric_limits<double>::quiet_NaN(),
                              pluss::Config{}.with_dtype(pluss::codem::ScalarType::Float64).with_platform(platform)),
                  valid.to(platform));
  }

  const auto platform = right.as_series().platform();
  const auto safe_idx = idx.to(pluss::codem::ScalarType::Float64)
                            .clamp(0.0, static_cast<double>(n_right - 1))
                            .to(pluss::codem::ScalarType::Int64)
                            .to(platform);
  const auto gathered = right.as_series().to(pluss::codem::ScalarType::Float64).index_select(0, safe_idx);
  auto gathered_valid = right.notnull().as_series().to(platform).index_select(0, safe_idx);
  auto out_valid = valid.to(platform).logical_and(gathered_valid);
  auto out = Shelf(gathered.masked_fill(out_valid.logical_not(), std::numeric_limits<double>::quiet_NaN()),
                    out_valid);
  return out.label().set(left_axis);
}

std::string grouped_window_output_name_(detail::TsGroupedWindowAggOp op,
                                        std::string_view value_feature) {
  switch (op) {
    case detail::TsGroupedWindowAggOp::Sum:
      return "sum_" + std::string(value_feature);
    case detail::TsGroupedWindowAggOp::Mean:
      return "mean_" + std::string(value_feature);
    case detail::TsGroupedWindowAggOp::Min:
      return "min_" + std::string(value_feature);
    case detail::TsGroupedWindowAggOp::Max:
      return "max_" + std::string(value_feature);
    case detail::TsGroupedWindowAggOp::Count:
      return "count_" + std::string(value_feature);
  }
  PLUSS_FAIL("detail::grouped_window_aggregate: unsupported grouped window aggregate");
}

DataFrame::GroupOp grouped_window_group_op_(detail::TsGroupedWindowAggOp op) {
  switch (op) {
    case detail::TsGroupedWindowAggOp::Sum:
      return DataFrame::GroupOp::Sum;
    case detail::TsGroupedWindowAggOp::Mean:
      return DataFrame::GroupOp::Mean;
    case detail::TsGroupedWindowAggOp::Min:
      return DataFrame::GroupOp::Min;
    case detail::TsGroupedWindowAggOp::Max:
      return DataFrame::GroupOp::Max;
    case detail::TsGroupedWindowAggOp::Count:
      return DataFrame::GroupOp::Count;
  }
  PLUSS_FAIL("detail::grouped_window_aggregate: unsupported grouped window aggregate");
}

std::vector<std::string> default_group_names_(std::size_t count) {
  std::vector<std::string> out;
  out.reserve(count);
  for (std::size_t i = 0; i < count; ++i) {
    out.push_back(count == 1 ? "group" : "group_" + std::to_string(i));
  }
  return out;
}

std::vector<std::string_view> grouped_window_key_views_(const std::vector<std::string>& keys) {
  std::vector<std::string_view> out;
  out.reserve(keys.size());
  for (const auto& key : keys) {
    out.push_back(key);
  }
  return out;
}

Shelf grouped_window_axis_shelf_(const Shelf& axis,
                                   std::string_view where) {
  PLUSS_CHECK(axis.defined(),
              std::string(where) + ": time axis is undefined");
  if (axis.kind() == ShelfKind::Timeline) {
    return axis.tl().epoch(TimeUnit::Nanos).cast({.series_dtype = ScalarType::Float64}).series();
  }
  PLUSS_CHECK(axis.kind() == ShelfKind::Series &&
                  axis.as_series().scalar_type() == ScalarType::Int64,
              std::string(where) +
                  ": time axis must be Timeline or Int64 epoch-nanos Series");
  return axis.cast({.series_dtype = ScalarType::Float64}).series();
}

void set_grouped_window_axis_(DataFrame& frame,
                              const Shelf& axis,
                              std::string_view output_feature,
                              std::string_view where) {
  PLUSS_CHECK(axis.size() == frame.ncases(),
              std::string(where) + ": time axis length must match DataFrame cases");
  frame.set_(output_feature,
             grouped_window_axis_shelf_(axis, where));
}

Shelf grouped_window_mask_(const Shelf& axis,
                            const Shelf& anchor,
                            std::int64_t duration_nanos,
                            WindowClosure closure) {
  const auto lower = anchor.sub(static_cast<double>(duration_nanos));
  switch (closure) {
    case WindowClosure::Right:
      return axis.gt(lower).land(axis.le(anchor));
    case WindowClosure::Left:
      return axis.ge(lower).land(axis.lt(anchor));
    case WindowClosure::Both:
      return axis.ge(lower).land(axis.le(anchor));
    case WindowClosure::Neither:
      return axis.gt(lower).land(axis.lt(anchor));
  }
  PLUSS_FAIL("detail::grouped_window_aggregate: unsupported closure");
}

} // namespace

namespace detail {

DataFrame grouped_window_aggregate(const DataFrame& frame,
                                   const Shelf& axis,
                                   const TsGroup& groups,
                                   const Shelf* anchor,
                                   std::int64_t duration_nanos,
                                   WindowClosure closure,
                                   std::string_view value_feature,
                                   TsGroupedWindowAggOp op,
                                   std::string_view where) {
  PLUSS_CHECK(groups.defined(),
              std::string(where) + ": group keys are required");
  PLUSS_CHECK(groups.size() == frame.ncases(),
              std::string(where) + ": group length must match DataFrame cases");

  auto public_names = groups.names;
  if (public_names.empty()) {
    public_names = default_group_names_(groups.keys.size());
  }
  PLUSS_CHECK(public_names.size() == groups.keys.size(),
              std::string(where) + ": group names length must match group key count");

  auto working = frame;
  std::vector<std::string> internal_names;
  internal_names.reserve(groups.keys.size());
  for (std::size_t i = 0; i < groups.keys.size(); ++i) {
    const auto internal = "__ts_group_" + std::to_string(i) + "__";
    working.set_(internal, groups.keys[i]);
    internal_names.push_back(internal);
  }
  const auto key_views = grouped_window_key_views_(internal_names);

  constexpr std::string_view time_axis_name = "__ts_window_time__";
  constexpr std::string_view anchor_axis_name = "__ts_window_anchor__";
  set_grouped_window_axis_(working, axis, time_axis_name, where);
  if (anchor != nullptr && anchor->defined()) {
    set_grouped_window_axis_(working, *anchor, anchor_axis_name, where);
  } else {
    const auto anchors = working.group({.dropnull = true})
                             .by(pluss::msharp::RangeView::Of<std::string_view>(key_views))
                             .agg({DataFrame::GroupSpec{
                                 std::string(anchor_axis_name),
                                 std::string(time_axis_name),
                                 DataFrame::GroupOp::Max,
                             }});
    working = working.unify(pluss::msharp::RangeView::Of<std::string_view>(key_views),
                            anchors,
                            pluss::msharp::RangeView::Of<std::string_view>(key_views),
                            "keep_left",
                            "_anchor",
                            "many_to_one");
  }

  const auto mask = grouped_window_mask_(working.features(std::string(time_axis_name)),
                                         working.features(std::string(anchor_axis_name)),
                                         duration_nanos,
                                         closure);
  const auto filtered = working.filter(mask);
  DataFrame out = filtered.group({.dropnull = true})
                      .by(pluss::msharp::RangeView::Of<std::string_view>(key_views))
                      .agg({DataFrame::GroupSpec{
                          grouped_window_output_name_(op, value_feature),
                          std::string(value_feature),
                          grouped_window_group_op_(op),
                      }});
  for (std::size_t i = 0; i < internal_names.size(); ++i) {
    if (internal_names[i] != public_names[i]) {
      out.rename_(internal_names[i], public_names[i]);
    }
  }
  return out;
}

} // namespace detail

// The time-series engine (pluss::subsp::stats::ts) writes NaN where an operation has no value to report: the first lag, a return with no
// previous observation, a gap. In a Shelf those positions are missing cells, so the engine's NaN markers become NULL here (a NaN VALUE in
// the input is treated the same way by the engine, which has no other way to say "no data").
Shelf ts_result_shelf_(const pluss::Series& result) {
  if (!result.dtype().is_floating()) {
    return Shelf(result);
  }
  const auto flagged = result.isnan();
  if (!flagged.any().template item<bool>()) {
    return Shelf(result);
  }
  return Shelf(result, flagged.logical_not());
}

const pluss::Series& TimeSeriesAccessor::series_payload_(const char* op) const {
  PLUSS_CHECK(base_.defined(), std::string("TimeSeriesAccessor::") + op + ": source Shelf is undefined");
  PLUSS_CHECK(base_.kind() == ShelfKind::Series, std::string("TimeSeriesAccessor::") + op + ": source must be Series");
  PLUSS_CHECK(is_numeric_series_type(base_.as_series()),
              std::string("TimeSeriesAccessor::") + op + ": source Series must be numeric");
  return base_.as_series();
}

// series_payload_() hands back the raw underlying Series, with no knowledge of
// base_'s own boolean validity mask. Methods that delegate straight to the
// pluss::subsp::stats::ts:: free functions (which only ever see a bare Series,
// never a Shelf) would otherwise silently treat an explicitly-masked-missing
// entry as real, valid data whenever its raw storage isn't itself NaN. This
// helper closes that gap: it bakes base_'s validity mask into the returned
// Series as real NaN at every invalid position (promoting to a floating dtype
// first if needed), so downstream missingness-propagation in those free
// functions — and the plain Shelf(Series) that wraps their result — sees
// exactly the same missing positions the source Shelf does.
pluss::Series TimeSeriesAccessor::masked_series_payload_(const char* op) const {
  const auto& raw = series_payload_(op);
  if (!detail::has_mask(base_)) {
    return raw;
  }
  const auto real_dtype = raw.dtype().is_floating()
                               ? raw.scalar_type()
                               : (raw.platform() == pluss::codem::Platform::MPS
                                      ? pluss::codem::ScalarType::Float32
                                      : pluss::codem::ScalarType::Float64);
  auto real = raw.to(real_dtype);
  auto mask = *detail::validity_mask(base_);
  if (mask.platform() != real.platform()) {
    mask = mask.to(real.platform());
  }
  return real.masked_fill(mask.logical_not(), std::numeric_limits<double>::quiet_NaN());
}

Shelf TimeSeriesAccessor::returns(std::int64_t periods) const {
  return ts_result_shelf_(pluss::subsp::stats::ts::returns(masked_series_payload_("returns"), periods));
}

Shelf TimeSeriesAccessor::log_returns(std::int64_t periods) const {
  return ts_result_shelf_(pluss::subsp::stats::ts::log_returns(masked_series_payload_("log_returns"), periods));
}

Shelf TimeSeriesAccessor::diff(std::int64_t periods) const {
  return ts_result_shelf_(pluss::subsp::stats::ts::diff(masked_series_payload_("diff"), periods));
}

Shelf TimeSeriesAccessor::lag(std::int64_t periods) const {
  return ts_result_shelf_(pluss::subsp::stats::ts::lag(masked_series_payload_("lag"), periods));
}

Shelf TimeSeriesAccessor::lead(std::int64_t periods) const {
  return ts_result_shelf_(pluss::subsp::stats::ts::lead(masked_series_payload_("lead"), periods));
}

Shelf TimeSeriesAccessor::rolling(
    std::int64_t window,
    WindowStatistic statistic,
    const WindowOptions& options) const {
  (void)series_payload_("rolling");
  return base_.moving(window, statistic, options);
}

Shelf TimeSeriesAccessor::rolling(
    const Shelf& axis,
    std::string_view duration,
    WindowStatistic statistic,
    const StatisticOptions& options,
    WindowClosure closure) const {
  (void)series_payload_("rolling");
  PLUSS_CHECK(axis.kind() == ShelfKind::Timeline,
              "TimeSeriesAccessor::rolling: axis must be Timeline");
  return base_.timed(axis,
                     ts_duration_nanos_(duration, "TimeSeriesAccessor::rolling"),
                     to_time_window_stat_(statistic, "TimeSeriesAccessor::rolling"),
                     options,
                     closure);
}

Shelf TimeSeriesAccessor::rolling(
    const Shelf& axis,
    const Shelf& groups,
    std::string_view duration,
    WindowStatistic statistic,
    const StatisticOptions& options,
    WindowClosure closure) const {
  (void)series_payload_("rolling");
  PLUSS_CHECK(axis.kind() == ShelfKind::Timeline,
              "TimeSeriesAccessor::rolling: axis must be Timeline");
  PLUSS_CHECK(groups.defined(),
              "TimeSeriesAccessor::rolling: groups are undefined");
  PLUSS_CHECK(groups.size() == base_.size(),
              "TimeSeriesAccessor::rolling: groups length must match values");

  Shelf cpu_groups = groups;
  if (groups.kind() == ShelfKind::Series &&
      groups.as_series().platform() != pluss::codem::Platform::CPU) {
    cpu_groups = Shelf(
        groups.as_series().to(pluss::codem::Platform::CPU),
        groups.validity_mask());
  }

  std::unordered_map<std::string, std::vector<std::int64_t>> rows_by_group;
  rows_by_group.reserve(static_cast<std::size_t>(base_.size()));
  for (std::int64_t row = 0; row < base_.size(); ++row) {
    const auto key =
        groups.is_valid(row)
            ? std::string("\1") + shelf_scalar_string_at(cpu_groups, row)
            : std::string(1, '\0');
    rows_by_group[key].push_back(row);
  }

  const auto platform = base_.as_series().platform();
  const auto dtype = platform == pluss::codem::Platform::CPU
                         ? pluss::codem::ScalarType::Float64
                         : pluss::codem::ScalarType::Float32;
  auto output = pluss::series::zeros({base_.size()}, dtype, platform);
  auto output_valid = pluss::series::zeros(
      {base_.size()}, pluss::codem::ScalarType::Bool, platform);

  for (const auto& [key, rows] : rows_by_group) {
    (void)key;
    const auto index = pluss::make_series(
        rows,
        {static_cast<std::int64_t>(rows.size())},
        Config{}.with_dtype(pluss::codem::ScalarType::Int64).with_platform(platform));
    const auto result = base_.take(rows).ts().rolling(
        axis.take(rows), duration, statistic, options, closure);
    output = output.index_copy(0, index, result.as_series().to(dtype));
    output_valid = output_valid.index_copy(
        0, index, result.notnull().as_series().to(platform));
  }

  return Shelf(output, output_valid).label().set(axis);
}

Shelf TimeSeriesAccessor::timed(
    const Shelf& axis,
    std::int64_t duration_nanos,
    TimeWindowStatistic statistic,
    const StatisticOptions& options,
    WindowClosure closure) const {
  (void)series_payload_("timed");
  return base_.timed(axis, duration_nanos, statistic, options, closure);
}

Shelf TimeSeriesAccessor::grouped(
    const Shelf& groups,
    std::int64_t window,
    WindowStatistic statistic,
    const WindowOptions& options) const {
  (void)series_payload_("grouped");
  return base_.grouped(groups, window, statistic, options);
}

Shelf TimeSeriesAccessor::expanding(
    WindowStatistic statistic,
    const StatisticOptions& options) const {
  (void)series_payload_("expanding");
  return base_.growing(statistic, options);
}

Shelf TimeSeriesAccessor::ewm(
    double alpha,
    WindowStatistic statistic,
    bool adjusted,
    bool bias_corrected,
    std::int64_t min_count,
    bool ignore_nulls) const {
  (void)series_payload_("ewm");
  return base_.decay(alpha, statistic, adjusted, bias_corrected, min_count, ignore_nulls);
}

Shelf TimeSeriesAccessor::zscore_rolling(std::int64_t window, std::int64_t min_periods, double epsilon) const {
  return ts_result_shelf_(pluss::subsp::stats::ts::zscore_rolling(
      masked_series_payload_("zscore_rolling"), window, min_periods, epsilon));
}

Shelf TimeSeriesAccessor::fill_gaps(pluss::subsp::stats::ts::GapFillMode mode, std::optional<double> constant) const {
  return ts_result_shelf_(pluss::subsp::stats::ts::fill_gaps(masked_series_payload_("fill_gaps"), mode, constant));
}

Shelf TimeSeriesAccessor::sort(const Shelf& axis,
                                bool ascending,
                                bool nulls_last) const {
  (void)series_payload_("sort");
  PLUSS_CHECK(axis.size() == base_.size(),
              "TimeSeriesAccessor::sort: axis length must match values");
  PLUSS_CHECK(axis.kind() == ShelfKind::Timeline,
              "TimeSeriesAccessor::sort: axis must be Timeline");
  return base_.label().set(axis).label().sort(ascending, nulls_last);
}

Shelf TimeSeriesAccessor::align_to(const Shelf& source_axis,
                                    const Shelf& target_axis,
                                    TsAlignMode mode) const {
  const auto& source = series_payload_("align_to");
  const auto target_axis_ta = ts_axis_to_index_(target_axis, "TimeSeriesAccessor::align_to");
  const auto platform = source.platform();
  auto target_values = Shelf(
      pluss::series::zeros({target_axis_ta.size()}, pluss::codem::ScalarType::Float64, platform));
  return ts_align_right_to_left_(
      target_values, base_, target_axis, source_axis, mode, "TimeSeriesAccessor::align_to");
}

Shelf TimeSeriesAccessor::align_index_(
    const Shelf& other,
    const Shelf& left_axis,
    const Shelf& right_axis,
    TsAlignMode mode,
    const pluss::Timeline::TimelineIndexAccessor* left_index,
    const pluss::Timeline::TimelineIndexAccessor* right_index) const {
  return ts_align_right_to_left_(base_, other, left_axis, right_axis, mode,
                                 "DataFrameTsAccessor::binary", left_index,
                                 right_index);
}

Shelf TimeSeriesAccessor::align_to(const Shelf& source_axis,
                                    const Shelf& target_axis,
                                    TsAlignMode mode,
                                    pluss::subsp::stats::ts::GapFillMode fill_mode,
                                    std::optional<double> constant) const {
  return align_to(source_axis, target_axis, mode).ts().fill_gaps(fill_mode, constant);
}

DataFrame TimeSeriesAccessor::lag_block(pluss::msharp::RangeView::Int lags) const {
  PLUSS_CHECK(lags.size() > 0, "TimeSeriesAccessor::lag_block: expected at least one lag");
  const auto series = masked_series_payload_("lag_block");
  std::vector<std::pair<std::string, Shelf>> out;
  out.reserve(lags.size());
  for (const auto lag : lags) {
    out.emplace_back("lag" + std::to_string(lag), ts_result_shelf_(pluss::subsp::stats::ts::lag(series, lag)));
  }
  return DataFrame(std::move(out), base_.caselbl());
}

DataFrame TimeSeriesAccessor::rolling_block(pluss::msharp::RangeView::Int windows,
                                            const TsRollingBlockOptions& options) const {
  PLUSS_CHECK(windows.size() > 0, "TimeSeriesAccessor::rolling_block: expected at least one window");
  const auto series = masked_series_payload_("rolling_block");
  std::vector<std::pair<std::string, Shelf>> out;
  for (const auto w : windows) {
    if (options.include_mean) {
      out.emplace_back("roll_mean_w" + std::to_string(w),
                       ts_result_shelf_(pluss::subsp::stats::ts::rolling_mean(series, w, options.min_periods)));
    }
    if (options.include_std) {
      out.emplace_back("roll_std_w" + std::to_string(w),
                       ts_result_shelf_(pluss::subsp::stats::ts::rolling_std(series, w, options.min_periods)));
    }
    if (options.include_min) {
      out.emplace_back("roll_min_w" + std::to_string(w),
                       ts_result_shelf_(pluss::subsp::stats::ts::rolling_min(series, w, options.min_periods)));
    }
    if (options.include_max) {
      out.emplace_back("roll_max_w" + std::to_string(w),
                       ts_result_shelf_(pluss::subsp::stats::ts::rolling_max(series, w, options.min_periods)));
    }
    if (options.include_sum) {
      out.emplace_back("roll_sum_w" + std::to_string(w),
                       ts_result_shelf_(pluss::subsp::stats::ts::rolling_sum(series, w, options.min_periods)));
    }
    if (options.include_var) {
      out.emplace_back("roll_var_w" + std::to_string(w),
                       ts_result_shelf_(pluss::subsp::stats::ts::rolling_var(series, w, options.min_periods)));
    }
  }
  return DataFrame(std::move(out), base_.caselbl());
}

TimeSeriesResampler TimeSeriesAccessor::resample(const Shelf& axis,
                                                 std::string_view freq,
                                                 std::int64_t step) const {
  return TimeSeriesResampler(
      base_,
      axis,
      pluss::Timeline::ResampleOptions{.freq = std::string(freq), .step = step});
}

TimeSeriesResampler TimeSeriesAccessor::resample(
    const Shelf& axis,
    const pluss::Timeline::ResampleOptions& options) const {
  (void)series_payload_("resample");
  return TimeSeriesResampler(base_, axis, options);
}

namespace {

std::string_view time_series_resample_op_key_(pluss::subsp::stats::ts::ResampleOp op) {
  using ResampleOp = pluss::subsp::stats::ts::ResampleOp;
  switch (op) {
    case ResampleOp::Mean:
      return "mean";
    case ResampleOp::Sum:
      return "sum";
    case ResampleOp::Min:
      return "min";
    case ResampleOp::Max:
      return "max";
    case ResampleOp::First:
      return "first";
    case ResampleOp::Last:
      return "last";
    case ResampleOp::Count:
      return "count";
  }
  PLUSS_FAIL("TimeSeriesAccessor::resample: unsupported ResampleOp");
}

}  // namespace

TimeSeriesResampler::TimeSeriesResampler(Shelf base,
                                         Shelf axis,
                                         pluss::Timeline::ResampleOptions options)
    : base_(std::move(base)),
      axis_(std::move(axis)),
      options_(std::move(options)) {
  PLUSS_CHECK(base_.defined(), "TimeSeriesResampler: source Shelf is undefined");
  PLUSS_CHECK(base_.kind() == ShelfKind::Series && is_numeric_series_type(base_.as_series()),
              "TimeSeriesResampler: source Shelf must be a numeric Series");
  PLUSS_CHECK(axis_.defined(), "TimeSeriesResampler: axis Shelf is undefined");
  PLUSS_CHECK(axis_.kind() == ShelfKind::Timeline,
              "TimeSeriesResampler: axis must be Timeline");
  PLUSS_CHECK(axis_.size() == base_.size(),
              "TimeSeriesResampler: axis length must match source Shelf");
  PLUSS_CHECK(!options_.freq.empty(), "TimeSeriesResampler: freq cannot be empty");
  PLUSS_CHECK(options_.step > 0, "TimeSeriesResampler: step must be positive");
}

Shelf TimeSeriesResampler::aggregate_(pluss::subsp::stats::ts::ResampleOp op) const {
  auto resampled = base_.ts().resample(axis_, options_, op);
  return resampled.values.label().set(resampled.labels);
}

Shelf TimeSeriesResampler::mean() const {
  return aggregate_(pluss::subsp::stats::ts::ResampleOp::Mean);
}

Shelf TimeSeriesResampler::sum() const {
  return aggregate_(pluss::subsp::stats::ts::ResampleOp::Sum);
}

Shelf TimeSeriesResampler::min() const {
  return aggregate_(pluss::subsp::stats::ts::ResampleOp::Min);
}

Shelf TimeSeriesResampler::max() const {
  return aggregate_(pluss::subsp::stats::ts::ResampleOp::Max);
}

Shelf TimeSeriesResampler::first() const {
  return aggregate_(pluss::subsp::stats::ts::ResampleOp::First);
}

Shelf TimeSeriesResampler::last() const {
  return aggregate_(pluss::subsp::stats::ts::ResampleOp::Last);
}

Shelf TimeSeriesResampler::count() const {
  return aggregate_(pluss::subsp::stats::ts::ResampleOp::Count);
}

Shelf TimeSeriesResampler::asfreq(std::optional<double> fill_value) const {
  const auto axis_ta = ts_axis_to_index_(axis_, "TimeSeriesResampler::asfreq");
  const auto target_axis = Shelf(axis_ta.ordered().resample_bins(options_).labels);
  auto out = base_.ts().align_to(axis_, target_axis, TsAlignMode::Exact);
  if (!fill_value.has_value()) {
    return out;
  }
  const auto target_axis_ta = ts_axis_to_index_(target_axis, "TimeSeriesResampler::asfreq");
  const auto n_source = axis_ta.size();
  const auto n_target = target_axis_ta.size();
  Series idx = pluss::series::full({n_target}, -1.0, ScalarType::Int64);
  if (n_source > 0 && n_target > 0) {
    // join_asof's two-pointer merge assumes nondecreasing ticks on both
    // sides; checked() validates that instead of trusting it silently.
    idx = target_axis_ta.ordered().join_asof(axis_ta.ordered(), pluss::Timeline::AsofDirection::Backward, nullptr, true);
  }
  auto exact = pluss::series::zeros({n_target}, pluss::codem::ScalarType::Bool);
  if (n_source > 0 && n_target > 0) {
    const Series valid = idx.ge(0.0);
    const Series source_ticks = axis_ta.timeline().epoch_nanos().reshape({n_source});
    const Series target_ticks = target_axis_ta.timeline().epoch_nanos().reshape({n_target});
    const Series safe_idx = idx.to(ScalarType::Float64).clamp(0.0, static_cast<double>(n_source - 1)).to(ScalarType::Int64);
    const Series gathered_ticks = source_ticks.index_select(0, safe_idx);
    exact = valid.logical_and(gathered_ticks.eq(target_ticks));
  }
  return Shelf(pluss::series::where(exact.logical_not(), *fill_value, out.as_series())).label().set(target_axis);
}

Shelf TimeSeriesResampler::ffill() const {
  const auto target_axis = Shelf(ts_axis_to_index_(axis_, "TimeSeriesResampler::ffill").ordered().resample_bins(options_).labels);
  return base_.ts().align_to(axis_, target_axis, TsAlignMode::Backward);
}

Shelf TimeSeriesResampler::bfill() const {
  const auto target_axis = Shelf(ts_axis_to_index_(axis_, "TimeSeriesResampler::bfill").ordered().resample_bins(options_).labels);
  return base_.ts().align_to(axis_, target_axis, TsAlignMode::Forward);
}

Shelf TimeSeriesResampler::nearest() const {
  const auto target_axis = Shelf(ts_axis_to_index_(axis_, "TimeSeriesResampler::nearest").ordered().resample_bins(options_).labels);
  return base_.ts().align_to(axis_, target_axis, TsAlignMode::Nearest);
}

TimeSeriesResample TimeSeriesAccessor::resample(const Shelf& axis,
                                                std::string_view freq,
                                                pluss::subsp::stats::ts::ResampleOp op,
                                                std::int64_t step) const {
  return resample(axis,
                  pluss::Timeline::ResampleOptions{.freq = std::string(freq), .step = step},
                  op);
}

TimeSeriesResample TimeSeriesAccessor::resample(
    const Shelf& axis,
    const pluss::Timeline::ResampleOptions& options,
    pluss::subsp::stats::ts::ResampleOp op) const {
  PLUSS_CHECK(axis.defined(), "TimeSeriesAccessor::resample: axis Shelf is undefined");
  PLUSS_CHECK(axis.kind() == ShelfKind::Timeline,
              "TimeSeriesAccessor::resample: axis must be Timeline");
  const auto axis_ta = TimeAxis(axis);
  return resample_index_(axis_ta.ordered(), options, op);
}

TimeSeriesResample TimeSeriesAccessor::resample_index_(
    const pluss::Timeline::TimelineIndexAccessor& time_index,
    const pluss::Timeline::ResampleOptions& options,
    pluss::subsp::stats::ts::ResampleOp op) const {
  const auto bins = time_index.resample_bins(options);
  const auto values =
      op == pluss::subsp::stats::ts::ResampleOp::Count
          ? time_index.resample_sum(base_.notnull().as_series().to(pluss::codem::ScalarType::Int64), options)
          : time_index.resample_agg(
                masked_series_payload_("resample"),
                options,
                time_series_resample_op_key_(op));
  return TimeSeriesResample{
      .labels = Shelf(bins.labels),
      .values = Shelf(values),
  };
}

Shelf TimeSeriesAccessor::add(const Shelf& other,
                               const Shelf& left_axis,
                               const Shelf& right_axis,
                               TsAlignMode mode) const {
  (void)series_payload_("add");
  return base_.add(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::add"));
}

Shelf TimeSeriesAccessor::sub(const Shelf& other,
                               const Shelf& left_axis,
                               const Shelf& right_axis,
                               TsAlignMode mode) const {
  (void)series_payload_("sub");
  return base_.sub(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::sub"));
}

Shelf TimeSeriesAccessor::mul(const Shelf& other,
                               const Shelf& left_axis,
                               const Shelf& right_axis,
                               TsAlignMode mode) const {
  (void)series_payload_("mul");
  return base_.mul(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::mul"));
}

Shelf TimeSeriesAccessor::div(const Shelf& other,
                               const Shelf& left_axis,
                               const Shelf& right_axis,
                               TsAlignMode mode) const {
  (void)series_payload_("div");
  return base_.div(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::div"));
}

Shelf TimeSeriesAccessor::eq(const Shelf& other,
                              const Shelf& left_axis,
                              const Shelf& right_axis,
                              TsAlignMode mode) const {
  (void)series_payload_("eq");
  return base_.eq(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::eq"));
}

Shelf TimeSeriesAccessor::ne(const Shelf& other,
                              const Shelf& left_axis,
                              const Shelf& right_axis,
                              TsAlignMode mode) const {
  (void)series_payload_("ne");
  return base_.ne(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::ne"));
}

Shelf TimeSeriesAccessor::lt(const Shelf& other,
                              const Shelf& left_axis,
                              const Shelf& right_axis,
                              TsAlignMode mode) const {
  (void)series_payload_("lt");
  return base_.lt(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::lt"));
}

Shelf TimeSeriesAccessor::le(const Shelf& other,
                              const Shelf& left_axis,
                              const Shelf& right_axis,
                              TsAlignMode mode) const {
  (void)series_payload_("le");
  return base_.le(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::le"));
}

Shelf TimeSeriesAccessor::gt(const Shelf& other,
                              const Shelf& left_axis,
                              const Shelf& right_axis,
                              TsAlignMode mode) const {
  (void)series_payload_("gt");
  return base_.gt(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::gt"));
}

Shelf TimeSeriesAccessor::ge(const Shelf& other,
                              const Shelf& left_axis,
                              const Shelf& right_axis,
                              TsAlignMode mode) const {
  (void)series_payload_("ge");
  return base_.ge(ts_align_right_to_left_(base_, other, left_axis, right_axis, mode, "TimeSeriesAccessor::ge"));
}

DataFrame TimeSeriesAccessor::calendar(const Shelf& axis) const {
  PLUSS_CHECK(axis.defined(), "TimeSeriesAccessor::calendar: axis Shelf is undefined");
  PLUSS_CHECK(axis.kind() == ShelfKind::Timeline,
              "TimeSeriesAccessor::calendar: axis must be Timeline");
  std::vector<std::pair<std::string, Shelf>> out;
  out.reserve(5);
  out.emplace_back("axis_year", axis.year());
  out.emplace_back("axis_month", axis.month());
  out.emplace_back("axis_day", axis.day());
  out.emplace_back("axis_hour", axis.hour());
  out.emplace_back("axis_weekday", axis.tl().weekday_name());
  return DataFrame(std::move(out), axis);
}
