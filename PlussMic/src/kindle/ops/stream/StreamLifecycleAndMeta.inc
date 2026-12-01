Stream::Stream(pluss::msharp::intrusive_ptr<detail::StreamImpl> impl) : impl_(std::move(impl)) {}

Stream::Stream() = default;

Stream::Stream(const pluss::Series& data,
               std::optional<pluss::Series> validity_mask,
               std::optional<pluss::table::Shelf> cases)
    : impl_(pluss::msharp::make_intrusive<detail::StreamImpl>(Payload{data}, std::move(validity_mask), std::move(cases))) {}

Stream::Stream(const pluss::Note& data,
               std::optional<pluss::Series> validity_mask,
               std::optional<pluss::table::Shelf> cases)
    : impl_(pluss::msharp::make_intrusive<detail::StreamImpl>(Payload{data}, std::move(validity_mask), std::move(cases))) {}

Stream::Stream(const pluss::Timeline& data,
               std::optional<pluss::Series> validity_mask,
               std::optional<pluss::table::Shelf> cases)
    : impl_(pluss::msharp::make_intrusive<detail::StreamImpl>(Payload{data}, std::move(validity_mask), std::move(cases))) {}

Stream::Stream(const pluss::Duration& data,
               std::optional<pluss::Series> validity_mask,
               std::optional<pluss::table::Shelf> cases)
    : impl_(pluss::msharp::make_intrusive<detail::StreamImpl>(Payload{data}, std::move(validity_mask), std::move(cases))) {}

Stream::Stream(const Stream& other) = default;
Stream::Stream(Stream&& other) noexcept = default;
Stream& Stream::operator=(const Stream& other) = default;
Stream& Stream::operator=(Stream&& other) noexcept = default;
Stream::~Stream() = default;

Stream Stream::from_shelf(const pluss::table::Shelf& shelf, std::optional<pluss::table::Shelf> cases) {
  PLUSS_CHECK(shelf.defined(), "Stream::from_shelf requires a defined shelf");
  auto with_name = [&](Stream out) {
    return shelf.named() ? out.name(shelf.name()) : out;
  };
  switch (shelf.kind()) {
    case pluss::table::ShelfKind::Series:
      return with_name(Stream(shelf.as_series(), pluss::table::detail::validity_mask(shelf), std::move(cases)));
    case pluss::table::ShelfKind::Note:
      return with_name(Stream(shelf.as_note(), pluss::table::detail::validity_mask(shelf), std::move(cases)));
    case pluss::table::ShelfKind::Timeline:
      return with_name(Stream(shelf.as_timeline(), pluss::table::detail::validity_mask(shelf), std::move(cases)));
    case pluss::table::ShelfKind::Duration:
      return with_name(Stream(shelf.as_duration(), pluss::table::detail::validity_mask(shelf), std::move(cases)));
  }
  pluss::codem::throw_error("Stream::from_shelf: unsupported shelf kind");
}

bool Stream::defined() const noexcept { return static_cast<bool>(impl_); }
bool Stream::unique() const noexcept { return defined() && impl_.use_count() == 1; }

std::int64_t Stream::size() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return impl_ref_().size_;
}

std::int64_t Stream::ncases() const { return size(); }

std::int64_t Stream::nrecords() const {
  return size();
}

bool Stream::empty() const {
  return size() == 0;
}

std::pair<std::int64_t, std::int64_t> Stream::shape() const {
  return {size(), 1};
}

StreamKind Stream::kind() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return impl_ref_().kind_;
}

std::string Stream::ptype() const {
  switch (kind()) {
    case StreamKind::Series:
      return "Series";
    case StreamKind::Note:
      return "Note";
    case StreamKind::Timeline:
      return "Timeline";
    case StreamKind::Duration:
      return "Duration";
  }
  PLUSS_FAIL("Stream::ptype: unknown StreamKind");
}

std::string Stream::dtype() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return impl_ref_().dtype_;
}

bool Stream::named() const { return has_meta("name"); }

std::string Stream::name() const {
  PLUSS_CHECK(named(), "Stream::name: name is not set");
  return *meta("name");
}

Stream Stream::name(std::string value) const {
  PLUSS_CHECK(!value.empty(), "Stream::name: name must not be empty");
  return with_meta("name", std::move(value));
}

Stream Stream::unname() const { return drop_meta("name"); }

Stream Stream::isnull() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().isnull(), copy_label(*this));
}

Stream Stream::notnull() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().notnull(), copy_label(*this));
}

Stream Stream::invalid() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().invalid(), copy_label(*this));
}

Stream Stream::isnan() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().isnan(), copy_label(*this));
}

Stream Stream::notnan() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().notnan(), copy_label(*this));
}

Stream Stream::isinf() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().isinf(), copy_label(*this));
}

Stream Stream::isposinf() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().isposinf(), copy_label(*this));
}

Stream Stream::isneginf() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().isneginf(), copy_label(*this));
}

Stream Stream::notinf() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().notinf(), copy_label(*this));
}

Stream Stream::isfinite() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().isfinite(), copy_label(*this));
}

std::int64_t Stream::nnull() const { return to_shelf().nnull(); }
std::int64_t Stream::nnan() const { return to_shelf().nnan(); }
std::int64_t Stream::nposinf() const { return to_shelf().nposinf(); }
std::int64_t Stream::nneginf() const { return to_shelf().nneginf(); }

Stream Stream::fillnan(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Stream::fillnan");
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.fillnan(value); });
}

Stream Stream::fillinvalid(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Stream::fillinvalid");
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.fillinvalid(value); });
}

Stream Stream::fillinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Stream::fillinf");
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.fillinf(value); });
}

Stream Stream::fillposinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Stream::fillposinf");
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.fillposinf(value); });
}

Stream Stream::fillneginf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Stream::fillneginf");
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.fillneginf(value); });
}

Stream Stream::fillnull(double value) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.fillnull(value); });
}

Stream Stream::fillnull(std::string_view value) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.fillnull(value); });
}

Stream Stream::fillnull(const pluss::Timeline& value) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.fillnull(value); });
}

Stream Stream::fillnull(const pluss::Duration& value) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) {
    return t.fillnull(value);
  });
}

Stream& Stream::fillnull_(double value) { return *this = fillnull(value); }
Stream& Stream::fillnull_(std::string_view value) { return *this = fillnull(value); }
Stream& Stream::fillnull_(const pluss::Timeline& value) { return *this = fillnull(value); }
Stream& Stream::fillnull_(const pluss::Duration& value) { return *this = fillnull(value); }

Stream Stream::abs() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [](const pluss::table::Shelf& t) { return t.abs(); });
}

Stream Stream::clip(double min_value, double max_value) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.clip(min_value, max_value); });
}

Stream Stream::log() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [](const pluss::table::Shelf& t) { return t.log(); });
}

Stream Stream::exp() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [](const pluss::table::Shelf& t) { return t.exp(); });
}

Stream Stream::add(double other) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.add(other); });
}

Stream Stream::add(const Stream& other) const {
  PLUSS_CHECK(defined() && other.defined(), "Stream::add: undefined operand");
  return *this + other;
}

Stream Stream::sub(double other) const { return *this - other; }
Stream Stream::sub(const Stream& other) const { return *this - other; }
Stream Stream::mul(double other) const { return *this * other; }
Stream Stream::mul(const Stream& other) const { return *this * other; }
Stream Stream::div(double other) const { return *this / other; }
Stream Stream::div(const Stream& other) const { return *this / other; }
Stream Stream::mod(double other) const { return *this % other; }
Stream Stream::mod(const Stream& other) const { return *this % other; }

Stream Stream::pow(double other) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.pow(other); });
}

Stream Stream::pow(const Stream& other) const {
  PLUSS_CHECK(defined() && other.defined(), "Stream::pow: undefined operand");
  return carry_meta(Stream::from_shelf(to_shelf().pow(other.to_shelf()), copy_label(*this)), *this);
}

Stream Stream::round(std::int64_t decimals) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.round(decimals); });
}

Stream Stream::bucketize(pluss::msharp::RangeView::Double bins,
                         pluss::msharp::RangeView::Int labels,
                         bool right,
                         bool include_lowest) const {
  PLUSS_CHECK(defined(), "Stream::bucketize: undefined operand");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& shelf) {
    return shelf.bucketize(bins, labels, right, include_lowest);
  });
}

Stream Stream::window(std::int64_t width, pluss::table::ShelfWindowOp op,
                      std::int64_t min_periods) const {
  PLUSS_CHECK(defined(), "Stream::window: undefined operand");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& shelf) {
    return shelf.window(width, op, min_periods);
  });
}

Stream Stream::weigh(pluss::msharp::RangeView::Double weights,
                     pluss::table::WindowStatistic statistic,
                     std::int64_t min_count) const {
  PLUSS_CHECK(defined(), "Stream::weigh: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& shelf) {
    return shelf.weigh(weights, statistic, min_count);
  });
}

Stream Stream::bounded(const pluss::table::WindowBoundsFn& bounds,
                       pluss::table::WindowStatistic statistic,
                       const pluss::table::WindowOptions& options) const {
  PLUSS_CHECK(defined(), "Stream::bounded: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& shelf) {
    return shelf.bounded(bounds, statistic, options);
  });
}

Stream Stream::cumsum(bool skip_nulls) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.cumsum(skip_nulls); });
}

Stream Stream::cumprod(bool skip_nulls) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.cumprod(skip_nulls); });
}

Stream Stream::cummin(bool skip_nulls) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.cummin(skip_nulls); });
}

Stream Stream::cummax(bool skip_nulls) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.cummax(skip_nulls); });
}

Stream Stream::scan(pluss::table::ScanStatistic statistic, bool skip_nulls) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) {
    return t.scan(statistic, skip_nulls);
  });
}

bool Stream::has_mask() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return impl_ref_().validity_mask_.has_value();
}

const std::optional<pluss::Series>& Stream::validity_mask() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return impl_ref_().validity_mask_;
}

Stream Stream::with_mask(const pluss::Series& mask) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto out = *this;
  out.with_mask_(mask);
  return out;
}

Stream& Stream::with_mask_(const pluss::Series& mask) {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto& w = mut_impl_();
  validate_mask_size(mask, w.size_);
  w.validity_mask_ = mask;
  w.sync_fields();
  return *this;
}

Stream Stream::clear_mask() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto out = *this;
  out.clear_mask_();
  return out;
}

Stream& Stream::clear_mask_() {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto& w = mut_impl_();
  w.validity_mask_.reset();
  w.sync_fields();
  return *this;
}

bool Stream::has_label() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return impl_ref_().cases_.has_value();
}

const std::optional<pluss::table::Shelf>& Stream::label() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return impl_ref_().cases_;
}

Stream Stream::with_label(const pluss::table::Shelf& label) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto out = *this;
  out.with_label_(label);
  return out;
}

Stream& Stream::with_label_(const pluss::table::Shelf& label) {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto& w = mut_impl_();
  validate_label_size(label, w.size_);
  w.cases_ = label;
  w.sync_fields();
  return *this;
}

Stream Stream::clear_label() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto out = *this;
  out.clear_label_();
  return out;
}

Stream& Stream::clear_label_() {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto& w = mut_impl_();
  w.cases_.reset();
  w.sync_fields();
  return *this;
}

bool Stream::has_meta(std::string_view key) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return impl_ref_().meta_.find(std::string(key)) != impl_ref_().meta_.end();
}

std::optional<std::string> Stream::meta(std::string_view key) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto it = impl_ref_().meta_.find(std::string(key));
  if (it == impl_ref_().meta_.end()) return std::nullopt;
  return it->second;
}

const std::unordered_map<std::string, std::string>& Stream::meta() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return impl_ref_().meta_;
}

Stream Stream::with_meta(std::string key, std::string value) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto out = *this;
  out.with_meta_(std::move(key), std::move(value));
  return out;
}

Stream& Stream::with_meta_(std::string key, std::string value) {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  PLUSS_CHECK(!key.empty(), "Stream::with_meta_: key cannot be empty");
  mut_impl_().meta_[std::move(key)] = std::move(value);
  return *this;
}

Stream Stream::with_meta(std::initializer_list<std::pair<std::string_view, std::string_view>> items) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto out = *this;
  out.with_meta_(items);
  return out;
}

Stream& Stream::with_meta_(std::initializer_list<std::pair<std::string_view, std::string_view>> items) {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  for (const auto& [k, v] : items) {
    with_meta_(std::string(k), std::string(v));
  }
  return *this;
}

Stream Stream::drop_meta(std::string_view key) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto out = *this;
  out.drop_meta_(key);
  return out;
}

Stream& Stream::drop_meta_(std::string_view key) {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  mut_impl_().meta_.erase(std::string(key));
  return *this;
}
