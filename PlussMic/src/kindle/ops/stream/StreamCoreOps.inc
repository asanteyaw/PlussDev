pluss::table::Shelf Stream::to_shelf() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  auto out = std::visit(
      [&](const auto& payload) {
        return pluss::table::Shelf(payload, impl_ref_().validity_mask_);
      },
      impl_ref_().payload_);
  if (has_label()) {
    out = out.label().set(*label());
  }
  if (named()) out = out.name(name());
  return out;
}

pluss::table::Shelf Stream::to_shelf(std::int64_t start, std::int64_t stop) const {
  const auto t = to_shelf();
  return t.slice(start, stop);
}

pluss::table::Shelf Stream::tabelize() const {
  return to_shelf();
}

Stream Stream::kindelize() const { return *this; }

StreamValue Stream::value() const { return StreamValue(*this); }

StreamValue::StreamValue(Stream stream) : stream_(std::move(stream)) {}

bool StreamValue::defined() const noexcept { return stream_.defined(); }
StreamKind StreamValue::kind() const { return stream_.kind(); }
const Stream& StreamValue::stream() const noexcept { return stream_; }
pluss::table::ShelfValue::Payload StreamValue::payload() const {
  return stream_.to_shelf().value().payload();
}
pluss::Series StreamValue::as_series() const { return stream_.as_series(); }
pluss::Note StreamValue::as_note() const { return stream_.as_note(); }
pluss::Timeline StreamValue::as_timeline() const { return stream_.as_timeline(); }
pluss::Duration StreamValue::as_duration() const { return stream_.as_duration(); }
pluss::table::ShelfValue::HostAny StreamValue::host() const {
  PLUSS_CHECK(defined(), "StreamValue::host: value is undefined");
  PLUSS_CHECK(stream_.size() == 1, "StreamValue::host: Stream must contain exactly one value");
  if (detail::has_mask(stream_)) {
    PLUSS_CHECK(detail::validity_mask(stream_)->host<bool>()[0],
                "StreamValue::host: value is null");
  }
  return stream_.to_shelf().value().host();
}
double StreamValue::to_dbl() const { return host().to_dbl(); }
std::int64_t StreamValue::to_int() const { return host().to_int(); }
std::string StreamValue::to_str() const { return host().to_str(); }

pluss::scribble::Slot Stream::scribbelize() const {
  PLUSS_CHECK(defined(), "Stream::scribbelize: stream undefined");
  return pluss::scribble::Slot::from_shelf(to_shelf());
}

Stream Stream::head(std::int64_t n) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return rowwise_stream_transform(*this, [&](const pluss::table::Shelf& t) { return t.head(n); });
}

Stream Stream::tail(std::int64_t n) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return rowwise_stream_transform(*this, [&](const pluss::table::Shelf& t) { return t.tail(n); });
}

Stream Stream::view(std::int64_t start, std::int64_t stop) const {
  return slice(start, stop);
}

Stream Stream::top(std::int64_t n) const {
  PLUSS_CHECK(defined(), "Stream::top: undefined handle");
  const auto out = to_shelf().top(n);
  return carry_meta(Stream::from_shelf(out, shelf_output_labels(out)), *this);
}

Stream Stream::bottom(std::int64_t n) const {
  PLUSS_CHECK(defined(), "Stream::bottom: undefined handle");
  const auto out = to_shelf().bottom(n);
  return carry_meta(Stream::from_shelf(out, shelf_output_labels(out)), *this);
}

Stream Stream::slice(std::int64_t start, std::int64_t stop) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return rowwise_stream_transform(*this, [&](const pluss::table::Shelf& t) { return t.slice(start, stop); });
}

Stream Stream::take(std::span<const std::int64_t> indices) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return rowwise_stream_transform(*this, [&](const pluss::table::Shelf& t) { return t.take(indices); });
}

Stream Stream::sample(std::int64_t n) const {
  PLUSS_CHECK(defined(), "Stream::sample: undefined handle");
  const auto out = to_shelf().sample(n);
  return carry_meta(Stream::from_shelf(out, shelf_output_labels(out)), *this);
}

Stream Stream::sample(std::int64_t n, std::uint64_t random_state, bool replace) const {
  PLUSS_CHECK(defined(), "Stream::sample: undefined handle");
  const auto out = to_shelf().sample(n, random_state, replace);
  return carry_meta(Stream::from_shelf(out, shelf_output_labels(out)), *this);
}

Stream Stream::sample_fraction_(double frac, std::optional<std::uint64_t> random_state,
                                bool replace) const {
  PLUSS_CHECK(defined(), "Stream::sample: undefined handle");
  const auto out = random_state.has_value()
      ? to_shelf().sample(frac, *random_state, replace)
      : to_shelf().sample(frac);
  return carry_meta(Stream::from_shelf(out, shelf_output_labels(out)), *this);
}

Stream Stream::shuffle(std::optional<std::uint64_t> random_state) const {
  PLUSS_CHECK(defined(), "Stream::shuffle: undefined handle");
  const auto out = to_shelf().shuffle(random_state);
  return carry_meta(Stream::from_shelf(out, shelf_output_labels(out)), *this);
}

Stream Stream::append(const Stream& other) const {
  PLUSS_CHECK(defined() && other.defined(), "Stream::append: undefined operand");
  const auto out = to_shelf().append(other.to_shelf());
  return carry_meta(Stream::from_shelf(out, shelf_output_labels(out)), *this);
}

Stream Stream::shift(std::int64_t periods) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) {
    return t.shift(periods);
  });
}

Stream Stream::arrange(bool ascending, bool nulls_last) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto out = to_shelf().arrange(ascending, nulls_last);
  return carry_meta(Stream::from_shelf(out, shelf_output_labels(out)), *this);
}

Stream Stream::sort(bool ascending, bool nulls_last) const {
  return arrange(ascending, nulls_last);
}

Stream Stream::interp(std::int64_t limit) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) {
    return t.interp(limit);
  });
}

Stream Stream::filter(const pluss::Series& bool_mask) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return rowwise_stream_transform(*this, [&](const pluss::table::Shelf& t) { return t.filter(bool_mask); });
}

Stream Stream::filter(const pluss::table::Shelf& bool_mask) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return rowwise_stream_transform(*this, [&](const pluss::table::Shelf& t) { return t.filter(bool_mask); });
}

Stream Stream::dropnull() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto source = to_shelf();
  const auto out = source.dropnull();
  if (!has_label()) return carry_meta(Stream::from_shelf(out), *this);
  const auto label_out = label()->filter(source.notnull().as_series());
  return carry_meta(Stream::from_shelf(out, label_out), *this);
}

Stream Stream::dropnan() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto source = to_shelf();
  const auto out = source.dropnan();
  if (!has_label()) return carry_meta(Stream::from_shelf(out), *this);
  const auto label_out = label()->filter(source.notnan().as_series());
  return carry_meta(Stream::from_shelf(out, label_out), *this);
}

Stream Stream::dropinf() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto source = to_shelf();
  const auto out = source.dropinf();
  if (!has_label()) return carry_meta(Stream::from_shelf(out), *this);
  const auto label_out = label()->filter(source.notinf().as_series());
  return carry_meta(Stream::from_shelf(out, label_out), *this);
}

Stream Stream::dropposinf() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto source = to_shelf();
  const auto out = source.dropposinf();
  if (!has_label()) return carry_meta(Stream::from_shelf(out), *this);
  const auto label_out = label()->filter(source.isposinf().as_series().logical_not());
  return carry_meta(Stream::from_shelf(out, label_out), *this);
}

Stream Stream::dropneginf() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto source = to_shelf();
  const auto out = source.dropneginf();
  if (!has_label()) return carry_meta(Stream::from_shelf(out), *this);
  const auto label_out = label()->filter(source.isneginf().as_series().logical_not());
  return carry_meta(Stream::from_shelf(out, label_out), *this);
}

Stream Stream::dropinvalid() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto source = to_shelf();
  const auto out = source.dropinvalid();
  if (!has_label()) return carry_meta(Stream::from_shelf(out), *this);
  const auto label_out = label()->filter(source.invalid().as_series().logical_not());
  return carry_meta(Stream::from_shelf(out, label_out), *this);
}

Stream Stream::ffill(std::int64_t limit) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.ffill(limit); });
}

Stream Stream::bfill(std::int64_t limit) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.bfill(limit); });
}

Stream Stream::distinct(DistinctOptions options) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto out = to_shelf().distinct(options.dropnull);
  if (out.label().has()) {
    return Stream::from_shelf(out, out.label().values());
  }
  return Stream::from_shelf(out);
}

Stream Stream::freq(FreqOptions options) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto out = pluss::table::detail::freq_count_shelf(
      to_shelf(), options.top, options.dropnull, "freq");
  if (out.label().has()) {
    return Stream::from_shelf(out, out.label().values());
  }
  return Stream::from_shelf(out);
}

StreamValue Stream::ndistinct(DistinctOptions options) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().ndistinct(options.dropnull).shelf()));
}

Stream Stream::map(const std::function<Stream(const Stream&)>& fn) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Stream::map: function is empty");
  const auto out = fn(*this);
  PLUSS_CHECK(out.defined(), "Stream::map: function returned undefined stream");
  PLUSS_CHECK(out.size() == size(),
              "Stream::map: output stream length must match input stream length");
  return out;
}

Stream Stream::map(const std::function<StreamValue(const StreamValue&)>& fn) const {
  PLUSS_CHECK(defined(), "Stream::map: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Stream::map: function is empty");
  const auto out = to_shelf().map([&](const pluss::table::ShelfValue& cell) {
    const auto mapped = fn(StreamValue(Stream::from_shelf(cell.shelf())));
    return pluss::table::ShelfValue(mapped.stream().to_shelf());
  });
  return carry_meta(Stream::from_shelf(out, shelf_output_labels(out)), *this);
}

Stream Stream::flow(const std::function<Stream(const Stream&)>& fn) const {
  PLUSS_CHECK(defined(), "Stream::flow: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Stream::flow: callback is empty");
  auto out = fn(*this);
  PLUSS_CHECK(out.defined(), "Stream::flow: callback returned undefined");
  return out;
}

Stream Stream::fold(const std::function<Stream(const Stream&)>& fn,
                    pluss::table::ResultShape shape) const {
  PLUSS_CHECK(static_cast<bool>(fn), "Stream::fold: callback is empty");
  auto out = flow(fn);
  if (shape == pluss::table::ResultShape::Reduce) {
    PLUSS_CHECK(out.size() == 1, "Stream::fold: Reduce requires one value");
  } else if (shape == pluss::table::ResultShape::Preserve) {
    PLUSS_CHECK(out.size() == size(),
                "Stream::fold: Preserve requires input length");
  }
  return out;
}

Stream Stream::transform(const std::function<Stream(const Stream&)>& fn,
                         pluss::table::ResultShape shape) const {
  return fold(fn, shape);
}

StreamGroupBuilder Stream::group(const pluss::table::ShelfGroupOptions& options) const {
  PLUSS_CHECK(defined(), "Stream::group: undefined handle");
  return StreamGroupBuilder(*this, options);
}

StreamGroupBuilder::StreamGroupBuilder(Stream value, pluss::table::ShelfGroupOptions options)
    : value_(std::move(value)), options_(std::move(options)) {}

StreamGrouped StreamGroupBuilder::by(const Stream& key) const {
  PLUSS_CHECK(key.defined(), "Stream::group: key is undefined");
  return StreamGrouped(value_.to_shelf().group(options_).by(key.to_shelf()));
}

StreamGrouped StreamGroupBuilder::by(const pluss::table::Shelf& key) const {
  return StreamGrouped(value_.to_shelf().group(options_).by(key));
}

StreamGrouped::StreamGrouped(pluss::table::ShelfGrouped grouped)
    : grouped_(std::move(grouped)) {}

Catalog StreamGrouped::agg(
    pluss::msharp::RangeView::Of<pluss::table::ShelfGroupSpec> specs) const {
  return grouped_.agg(specs).kindelize();
}
Catalog StreamGrouped::agg(
    std::initializer_list<pluss::table::ShelfGroupSpec> specs) const {
  return grouped_.agg(specs).kindelize();
}
Stream StreamGrouped::transform(pluss::table::GroupOp op) const {
  const auto out = grouped_.transform(op);
  return Stream::from_shelf(out, shelf_output_labels(out));
}
Stream StreamGrouped::filter(const pluss::Series& keep) const {
  const auto out = grouped_.filter(keep);
  return Stream::from_shelf(out, shelf_output_labels(out));
}
Stream StreamGrouped::filter(const pluss::table::Shelf& keep) const {
  const auto out = grouped_.filter(keep);
  return Stream::from_shelf(out, shelf_output_labels(out));
}
#define PLUSS_STREAM_GROUP_TERMINAL(method) \
  Catalog StreamGrouped::method() const { return grouped_.method().kindelize(); }
PLUSS_STREAM_GROUP_TERMINAL(count)
PLUSS_STREAM_GROUP_TERMINAL(ndistinct)
PLUSS_STREAM_GROUP_TERMINAL(sum)
PLUSS_STREAM_GROUP_TERMINAL(mean)
PLUSS_STREAM_GROUP_TERMINAL(median)
PLUSS_STREAM_GROUP_TERMINAL(min)
PLUSS_STREAM_GROUP_TERMINAL(max)
PLUSS_STREAM_GROUP_TERMINAL(std)
PLUSS_STREAM_GROUP_TERMINAL(var)
PLUSS_STREAM_GROUP_TERMINAL(mode)
#undef PLUSS_STREAM_GROUP_TERMINAL

Stream Stream::put(const pluss::table::Shelf& bool_mask, const Stream& value) const {
  PLUSS_CHECK(value.defined(), "Stream::put: replacement is undefined");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& shelf) {
    return shelf.put(bool_mask, value.to_shelf());
  });
}

Stream Stream::put(const pluss::table::Shelf& bool_mask, double value) const {
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& shelf) {
    return shelf.put(bool_mask, value);
  });
}

Stream Stream::put(const pluss::table::Shelf& bool_mask, std::string_view value) const {
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& shelf) {
    return shelf.put(bool_mask, value);
  });
}

Stream Stream::put(const pluss::table::Shelf& bool_mask, pluss::null_t value) const {
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& shelf) {
    return shelf.put(bool_mask, value);
  });
}

Stream Stream::describe(bool render) const {
  const auto out = to_shelf().describe(render);
  return Stream::from_shelf(out, shelf_output_labels(out));
}

Catalog Stream::extract(
    std::string_view pattern,
    pluss::msharp::RangeView::Of<std::string_view> names) const {
  return to_shelf().extract(pattern, names).kindelize();
}

Catalog Stream::catify(std::string_view column) const {
  PLUSS_CHECK(defined(), "Stream::catify: undefined handle");
  const auto key = column.empty() ? (named() ? name() : std::string("x")) : std::string(column);
  return Catalog(std::vector<std::pair<std::string, Stream>>{{key, *this}});
}

std::string Stream::info_string() const {
  auto out = to_shelf().info_string();
  out.replace(0, std::string("Shelf Info").size(), "Stream Info");
  return out;
}

void Stream::info() const { info(std::cout); }

void Stream::info(std::ostream& os) const { os << info_string() << '\n'; }

Stream Stream::select(pluss::msharp::RangeView::Of<pluss::table::Shelf> conditions,
                      pluss::msharp::RangeView::Of<Stream> choices,
                      const Stream& default_value) {
  PLUSS_CHECK(!choices.empty(), "Stream::select: at least one choice is required");
  PLUSS_CHECK(default_value.defined(), "Stream::select: default value is undefined");

  std::vector<pluss::table::Shelf> choice_shelves;
  choice_shelves.reserve(choices.size());
  bool any_labels = default_value.has_label();
  for (const auto& choice : choices) {
    PLUSS_CHECK(choice.defined(), "Stream::select: choice is undefined");
    any_labels = any_labels || choice.has_label();
    choice_shelves.push_back(choice.to_shelf());
  }

  const auto out_shelf = pluss::table::Shelf::select(
      conditions,
      pluss::msharp::RangeView::Of<pluss::table::Shelf>(choice_shelves),
      default_value.to_shelf());

  if (!any_labels) {
    return Stream::from_shelf(out_shelf);
  }

  PLUSS_CHECK(default_value.has_label(),
              "Stream::select: label presence must match across choices and default");
  std::vector<pluss::table::Shelf> choice_labels;
  choice_labels.reserve(choices.size());
  for (const auto& choice : choices) {
    PLUSS_CHECK(choice.has_label(),
                "Stream::select: label presence must match across choices and default");
    choice_labels.push_back(*choice.label());
  }

  const auto out_label = pluss::table::Shelf::select(
      conditions,
      pluss::msharp::RangeView::Of<pluss::table::Shelf>(choice_labels),
      *default_value.label());
  return Stream::from_shelf(out_shelf, out_label);
}

Stream Stream::astype(pluss::codem::ScalarType dtype) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.astype(dtype); });
}

StreamValue Stream::sum() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().sum().shelf()));
}

StreamValue Stream::prod() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().prod().shelf()));
}

StreamValue Stream::count(bool count_true) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().count(count_true).shelf()));
}

StreamValue Stream::any(bool skipnull) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().any(skipnull).shelf()));
}

StreamValue Stream::all(bool skipnull) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().all(skipnull).shelf()));
}

StreamValue Stream::mean() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().mean().shelf()));
}

StreamValue Stream::median() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().median().shelf()));
}

Stream Stream::percentiles(pluss::msharp::RangeView::Double points,
                           std::int64_t min_count) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().percentiles(points, min_count));
}

Stream Stream::mode(bool drop_nulls) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return Stream::from_shelf(to_shelf().mode(drop_nulls));
}

Stream Stream::rank(pluss::table::RankTieRule ties,
                    pluss::table::RankNullRule nulls,
                    bool ascending,
                    bool percentage) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) {
    return t.rank(ties, nulls, ascending, percentage);
  });
}

Stream Stream::duplicated(bool keep_first, bool keep_last) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) {
    return t.duplicated(keep_first, keep_last);
  });
}

Stream Stream::repeated() const {
  PLUSS_CHECK(defined(), "Stream::repeated: undefined handle");
  return Stream::from_shelf(to_shelf().repeated(), copy_label(*this));
}

double Stream::corr(const Stream& other, pluss::table::ShelfCorrMethod method) const {
  PLUSS_CHECK(defined() && other.defined(), "Stream::corr: undefined operand");
  return to_shelf().corr(other.to_shelf(), method);
}

StreamValue Stream::corr_with(const Stream& other,
                         pluss::table::ShelfCorrMethod method,
                         std::int64_t min_count) const {
  PLUSS_CHECK(defined() && other.defined(), "Stream::corr_with: undefined operand");
  return StreamValue(Stream::from_shelf(to_shelf().corr_with(other.to_shelf(), method, min_count).shelf()));
}

StreamValue Stream::covar(const Stream& other,
                     const pluss::table::StatisticOptions& options) const {
  PLUSS_CHECK(defined() && other.defined(), "Stream::covar: undefined operand");
  return StreamValue(Stream::from_shelf(to_shelf().covar(other.to_shelf(), options).shelf()));
}

StreamValue Stream::matmul(const Stream& other) const {
  PLUSS_CHECK(defined() && other.defined(), "Stream::matmul: undefined operand");
  return StreamValue(Stream::from_shelf(to_shelf().matmul(other.to_shelf()).shelf()));
}

StreamValue Stream::min() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().min().shelf()));
}

StreamValue Stream::max() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().max().shelf()));
}

StreamValue Stream::csmin() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().csmin().shelf()));
}

StreamValue Stream::csmax() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().csmax().shelf()));
}

StreamValue Stream::var(bool unbiased) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().var(unbiased).shelf()));
}

StreamValue Stream::var(const pluss::table::StatisticOptions& options) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().var(options).shelf()));
}

StreamValue Stream::std(bool unbiased) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().std(unbiased).shelf()));
}

StreamValue Stream::std(const pluss::table::StatisticOptions& options) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().std(options).shelf()));
}

StreamValue Stream::se(pluss::table::ErrorTarget target,
                  const pluss::table::StatisticOptions& options) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().se(target, options).shelf()));
}

StreamValue Stream::skew(std::int64_t min_count) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().skew(min_count).shelf()));
}

StreamValue Stream::kurtosis(std::int64_t min_count) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return StreamValue(Stream::from_shelf(to_shelf().kurtosis(min_count).shelf()));
}

const pluss::Series& Stream::as_series() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto* p = std::get_if<pluss::Series>(&impl_ref_().payload_);
  PLUSS_CHECK(p != nullptr, "Stream payload is not Series");
  return *p;
}

const pluss::Note& Stream::as_note() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto* p = std::get_if<pluss::Note>(&impl_ref_().payload_);
  PLUSS_CHECK(p != nullptr, "Stream payload is not Note");
  return *p;
}

const pluss::Timeline& Stream::as_timeline() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto* p = std::get_if<pluss::Timeline>(&impl_ref_().payload_);
  PLUSS_CHECK(p != nullptr, "Stream payload is not Timeline");
  return *p;
}

const pluss::Duration& Stream::as_duration() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto* p = std::get_if<pluss::Duration>(&impl_ref_().payload_);
  PLUSS_CHECK(p != nullptr, "Stream payload is not Duration");
  return *p;
}

std::string Stream::to_string() const {
  return display::render(*this);
}

std::string Stream::to_json() const {
  if (!defined()) return "{ \"_type\": \"Stream\", \"defined\": false }";

  std::ostringstream oss;
  oss << "{\n";
  oss << "  \"_type\": \"Stream\",\n";
  oss << "  \"defined\": true,\n";
  oss << "  \"kind\": \"" << ptype() << "\",\n";
  oss << "  \"dtype\": \"" << json_escape(dtype()) << "\",\n";
  oss << "  \"size\": " << size() << ",\n";
  oss << "  \"values\": [";

  switch (kind()) {
    case StreamKind::Series: {
      const auto& s = as_series();
      if (s.scalar_type() == pluss::codem::ScalarType::Bool) {
        const auto values = s.host<bool>();
        for (std::size_t i = 0; i < values.size(); ++i) {
          if (i == 0) oss << "\n";
          oss << "    " << (values[i] ? "true" : "false");
          if (i + 1 < values.size()) oss << ",";
          oss << "\n";
        }
      } else if (s.scalar_type() == pluss::codem::ScalarType::Int64) {
        const auto values = s.host<std::int64_t>();
        for (std::size_t i = 0; i < values.size(); ++i) {
          if (i == 0) oss << "\n";
          oss << "    " << values[i];
          if (i + 1 < values.size()) oss << ",";
          oss << "\n";
        }
      } else {
        const auto values = s.to(pluss::codem::ScalarType::Float64).host<double>();
        for (std::size_t i = 0; i < values.size(); ++i) {
          if (i == 0) oss << "\n";
          oss << "    " << values[i];
          if (i + 1 < values.size()) oss << ",";
          oss << "\n";
        }
      }
      break;
    }
    case StreamKind::Note: {
      const auto& note = as_note();
      for (std::int64_t i = 0; i < note.numel(); ++i) {
        if (i == 0) oss << "\n";
        oss << "    \"" << json_escape(note.at(i)) << "\"";
        if (i + 1 < note.numel()) oss << ",";
        oss << "\n";
      }
      break;
    }
    case StreamKind::Timeline: {
      const auto values = as_timeline().ticks();
      for (std::size_t i = 0; i < values.size(); ++i) {
        if (i == 0) oss << "\n";
        oss << "    " << values[i];
        if (i + 1 < values.size()) oss << ",";
        oss << "\n";
      }
      break;
    }
    case StreamKind::Duration: {
      const auto values = as_duration().host();
      for (std::size_t i = 0; i < values.size(); ++i) {
        if (i == 0) oss << "\n";
        oss << "    " << values[i];
        if (i + 1 < values.size()) oss << ",";
        oss << "\n";
      }
      break;
    }
  }

  if (size() > 0) oss << "  ";
  oss << "]";

  if (detail::has_mask(*this)) {
    const auto valid = detail::validity_mask(*this)->host<bool>();
    oss << ",\n";
    oss << "  \"validity\": [";
    for (std::size_t i = 0; i < valid.size(); ++i) {
      if (i == 0) oss << "\n";
      oss << "    " << (valid[i] ? "true" : "false");
      if (i + 1 < valid.size()) oss << ",";
      oss << "\n";
    }
    if (!valid.empty()) oss << "  ";
    oss << "]";
  }

  if (has_label()) {
    const auto label_values = label()->cast().note().as_note();
    oss << ",\n";
    oss << "  \"labels\": [";
    for (std::int64_t i = 0; i < label_values.numel(); ++i) {
      if (i == 0) oss << "\n";
      oss << "    \"" << json_escape(label_values.at(i)) << "\"";
      if (i + 1 < label_values.numel()) oss << ",";
      oss << "\n";
    }
    if (label_values.numel() > 0) oss << "  ";
    oss << "]";
  }

  oss << "\n}";
  return oss.str();
}

detail::StreamImpl& Stream::mut_impl_() {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  if (impl_.use_count() > 1) {
    auto cloned = pluss::msharp::make_intrusive<detail::StreamImpl>(
        impl_ref_().payload_, impl_ref_().validity_mask_, impl_ref_().cases_);
    cloned->meta_ = impl_ref_().meta_;
    cloned->sync_fields();
    impl_ = std::move(cloned);
  }
  return *impl_;
}

const detail::StreamImpl& Stream::impl_ref_() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return *impl_;
}

std::ostream& operator<<(std::ostream& os, const Stream& stream) {
  display::print(os, stream);
  return os;
}

std::uint64_t Stream::fingerprint() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  std::uint64_t h = 0xcbf29ce484222325ULL;
  const auto mix = [&](std::uint64_t v) { h = (h ^ v) * 0x100000001b3ULL; h ^= h >> 29; };
  const auto n = size();
  mix(static_cast<std::uint64_t>(kind()));
  mix(static_cast<std::uint64_t>(n));
  std::vector<bool> present(static_cast<std::size_t>(n), true);
  if (pluss::kindle::detail::has_mask(*this)) present = pluss::kindle::detail::validity_mask(*this)->host<bool>();
  for (std::int64_t i = 0; i < n; ++i) mix(present[static_cast<std::size_t>(i)] ? 1u : 0u);
  const auto mix_double = [&](double v) {
    if (v == 0.0) v = 0.0;  // fold -0 into +0
    std::uint64_t bits;
    std::memcpy(&bits, &v, sizeof bits);
    mix(bits);
  };
  switch (kind()) {
    case StreamKind::Series: {
      const auto s = as_series();
      mix(static_cast<std::uint64_t>(s.scalar_type()));
      if (s.dtype().is_complex()) {
        const auto re = s.real().to(pluss::codem::ScalarType::Float64).items<double>();
        const auto im = s.imag().to(pluss::codem::ScalarType::Float64).items<double>();
        for (std::int64_t i = 0; i < n; ++i)
          if (present[static_cast<std::size_t>(i)]) { mix_double(re[static_cast<std::size_t>(i)]); mix_double(im[static_cast<std::size_t>(i)]); }
      } else if (s.dtype().is_floating()) {
        const auto v = s.to(pluss::codem::ScalarType::Float64).items<double>();
        for (std::int64_t i = 0; i < n; ++i)
          if (present[static_cast<std::size_t>(i)]) mix_double(v[static_cast<std::size_t>(i)]);
      } else {
        const auto v = s.to(pluss::codem::ScalarType::Int64).items<std::int64_t>();
        for (std::int64_t i = 0; i < n; ++i)
          if (present[static_cast<std::size_t>(i)]) mix(static_cast<std::uint64_t>(v[static_cast<std::size_t>(i)]));
      }
      break;
    }
    case StreamKind::Note: {
      const auto note = as_note();
      for (std::int64_t i = 0; i < n; ++i)
        if (present[static_cast<std::size_t>(i)]) mix(std::hash<std::string_view>{}(note.at(i)));
      break;
    }
    case StreamKind::Timeline: {
      const auto ticks = as_timeline().ticks();
      for (std::int64_t i = 0; i < n; ++i)
        if (present[static_cast<std::size_t>(i)]) mix(static_cast<std::uint64_t>(ticks[static_cast<std::size_t>(i)]));
      break;
    }
    case StreamKind::Duration: {
      const auto nanos = as_duration().host();
      for (std::int64_t i = 0; i < n; ++i)
        if (present[static_cast<std::size_t>(i)]) mix(static_cast<std::uint64_t>(nanos[static_cast<std::size_t>(i)]));
      break;
    }
  }
  if (has_label()) mix(Stream::from_shelf(*label()).fingerprint());
  return h;
}

std::uint64_t Stream::stamp() const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  const auto mix = [](std::uint64_t h, std::uint64_t v) {
    h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    return h;
  };
  std::uint64_t h = mix(0, static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(impl_.get())));
  h = mix(h, static_cast<std::uint64_t>(size()));
  switch (kind()) {
    case StreamKind::Series:
      h = mix(h, static_cast<std::uint64_t>(as_series().storage_version()));
      break;
    case StreamKind::Timeline:
      h = mix(h, static_cast<std::uint64_t>(as_timeline().epoch_nanos().storage_version()));
      break;
    default:
      break;  // Note and Duration payloads are never edited in place
  }
  if (detail::has_mask(*this)) {
    h = mix(h, static_cast<std::uint64_t>(detail::validity_mask(*this)->storage_version()));
  }
  return h;
}

// Value replacement delegates to Shelf and keeps the stream's labels.
Stream Stream::replace(double from, double to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(double from, pluss::null_t to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(pluss::null_t from, double to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(const pluss::Series& from, const pluss::Series& to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(const pluss::Series& from, pluss::null_t to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(pluss::null_t from, const pluss::Series& to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(const pluss::Note& from, const pluss::Note& to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(const pluss::Note& from, pluss::null_t to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(pluss::null_t from, const pluss::Note& to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(const pluss::Timeline& from, const pluss::Timeline& to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(const pluss::Timeline& from, pluss::null_t to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(pluss::null_t from, const pluss::Timeline& to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(const pluss::Duration& from, const pluss::Duration& to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(const pluss::Duration& from, pluss::null_t to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
Stream Stream::replace(pluss::null_t from, const pluss::Duration& to) const {
  PLUSS_CHECK(defined(), "Stream: undefined handle");
  return unary_stream_same_label(*this, [&](const pluss::table::Shelf& t) { return t.replace(from, to); });
}
