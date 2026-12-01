namespace detail {

class AtlasImpl final : public pluss::msharp::RefCounted {
public:
  AtlasImpl(std::vector<DataFrame> frames, std::optional<Shelf> axis0_labels);
  AtlasImpl(std::vector<DataFrame> frames, std::optional<Shelf> axis0_labels,
            std::int64_t nrows, std::int64_t ncols, std::vector<std::string> names);
  pluss::msharp::intrusive_ptr<AtlasImpl> reframe(
      std::vector<DataFrame> frames, std::optional<Shelf> axis0_labels) const;
  void validate_();

  std::vector<DataFrame> frames_;
  std::optional<Shelf> axis0_labels_;
  std::int64_t nrows_{0};
  std::int64_t ncols_{0};
  std::vector<std::string> names_;
};

} // namespace detail

namespace {

std::int64_t normalize_index(std::int64_t idx, std::int64_t size) {
  std::int64_t out = idx;
  if (out < 0) {
    out += size;
  }
  PLUSS_CHECK(out >= 0 && out < size, "Atlas: frame index out of bounds");
  return out;
}

std::pair<std::int64_t, std::int64_t> normalize_slice(std::int64_t start, std::int64_t stop, std::int64_t size) {
  std::int64_t s = start < 0 ? start + size : start;
  std::int64_t e = stop < 0 ? stop + size : stop;
  s = std::clamp<std::int64_t>(s, 0, size);
  e = std::clamp<std::int64_t>(e, 0, size);
  if (e < s) {
    e = s;
  }
  return {s, e};
}

Shelf default_depth_labels_(std::int64_t depth) {
  PLUSS_CHECK(depth >= 0, "Atlas: default depth labels size must be non-negative");
  std::vector<std::int64_t> values(static_cast<std::size_t>(depth));
  std::iota(values.begin(), values.end(), std::int64_t{0});
  return Shelf(pluss::make_series(values));
}

void validate_axis0_labels(const std::optional<Shelf>& labels, std::int64_t depth) {
  if (!labels.has_value()) {
    return;
  }
  PLUSS_CHECK(labels->defined(), "Atlas: axis0 labels are undefined");
  PLUSS_CHECK(labels->size() == depth, "Atlas: axis0 labels length must equal depth");
}

struct AtlasColumnType {
  ShelfKind kind;
  std::string dtype;
};

void validate_schema_compat(const DataFrame& ref, const DataFrame& cur, std::int64_t nrows,
                            const std::vector<std::string>& names,
                            const std::vector<AtlasColumnType>& types) {
  PLUSS_CHECK(cur.ncases() == nrows, "Atlas: all frames must have identical row count (strict cube)");
  PLUSS_CHECK(cur.nfeatures() == static_cast<std::int64_t>(names.size()),
              "Atlas: all frames must have identical feature count");
  PLUSS_CHECK(cur.features() == names, "Atlas: all frames must have identical column names/order");
  const auto reference_labels = ref.labels().values();
  const auto current_labels = cur.labels().values();
  PLUSS_CHECK(reference_labels.kind() == current_labels.kind() &&
                  reference_labels.dtype() == current_labels.dtype(),
              "Atlas: case label kinds must match across frames");
  PLUSS_CHECK(reference_labels.eq(current_labels).all(false).to_int() != 0,
              "Atlas: case labels must identify the same observations in the same order");

  for (std::size_t i = 0; i < names.size(); ++i) {
    const auto& name = names[i];
    const auto cur_col = cur.features(name);
    PLUSS_CHECK(types[i].kind == cur_col.kind(), "Atlas: column kind mismatch across frames");
    PLUSS_CHECK(types[i].dtype == cur_col.dtype(), "Atlas: column dtype mismatch across frames");
  }
}

std::int64_t find_note_label(const Shelf& labels, std::string_view key) {
  PLUSS_CHECK(labels.kind() == ShelfKind::Note, "Atlas::loc(string): axis0 labels must be Note");
  const auto& note = labels.as_note();
  for (std::int64_t i = 0; i < labels.size(); ++i) {
    if (note.at(i) == key) {
      return i;
    }
  }
  return -1;
}

std::int64_t find_int_label(const Shelf& labels, std::int64_t key) {
  PLUSS_CHECK(labels.kind() == ShelfKind::Series, "Atlas::loc(int64): axis0 labels must be numeric Series");
  const auto& s = labels.as_series();
  const auto vals = s.host<std::int64_t>();
  for (std::int64_t i = 0; i < labels.size(); ++i) {
    if (vals[static_cast<std::size_t>(i)] == key) {
      return i;
    }
  }
  return -1;
}

std::vector<std::int64_t> timeline_ticks(const Shelf& labels) {
  if (labels.kind() == ShelfKind::Timeline) {
    return labels.as_timeline().ticks();
  }
  PLUSS_FAIL("Atlas::loc(Timeline): axis0 labels must be Timeline");
}

std::int64_t find_timeline_label(const Shelf& labels, const pluss::Timeline& key) {
  PLUSS_CHECK(key.defined(), "Atlas::loc(Timeline): key is undefined");
  PLUSS_CHECK(key.numel() == 1, "Atlas::loc(Timeline): key must be scalar Timeline");
  const auto key_ticks = key.ticks();
  const auto all_ticks = timeline_ticks(labels);
  for (std::int64_t i = 0; i < labels.size(); ++i) {
    if (all_ticks[static_cast<std::size_t>(i)] == key_ticks[0]) {
      return i;
    }
  }
  return -1;
}

std::string label_string_at(const Shelf& labels, std::int64_t i) {
  switch (labels.kind()) {
    case ShelfKind::Series: {
      const auto s = labels.as_series();
      switch (s.scalar_type()) {
        case pluss::codem::ScalarType::Int64:
          return std::to_string(s.host<std::int64_t>().array().data.at(static_cast<std::size_t>(i)));
        case pluss::codem::ScalarType::Float64:
          return std::to_string(s.host<double>().array().data.at(static_cast<std::size_t>(i)));
        default:
          return std::to_string(i);
      }
    }
    case ShelfKind::Note:
      return std::string(labels.as_note().at(i));
    case ShelfKind::Timeline:
      return std::to_string(labels.as_timeline().ticks()[static_cast<std::size_t>(i)]);
    default:
      return std::to_string(i);
  }
}

} // namespace

detail::AtlasImpl::AtlasImpl(std::vector<DataFrame> frames, std::optional<Shelf> axis0_labels)
    : frames_(std::move(frames)), axis0_labels_(std::move(axis0_labels)) {
  validate_();
}

detail::AtlasImpl::AtlasImpl(std::vector<DataFrame> frames, std::optional<Shelf> axis0_labels,
                             std::int64_t nrows, std::int64_t ncols,
                             std::vector<std::string> names)
    : frames_(std::move(frames)), axis0_labels_(std::move(axis0_labels)),
      nrows_(frames_.empty() ? 0 : nrows), ncols_(frames_.empty() ? 0 : ncols),
      names_(frames_.empty() ? std::vector<std::string>{} : std::move(names)) {
  validate_axis0_labels(axis0_labels_, static_cast<std::int64_t>(frames_.size()));
}

pluss::msharp::intrusive_ptr<detail::AtlasImpl> detail::AtlasImpl::reframe(
    std::vector<DataFrame> frames, std::optional<Shelf> axis0_labels) const {
  // Only call for subsets, permutations, or relabeling of these validated frames.
  return pluss::msharp::make_intrusive<AtlasImpl>(
      std::move(frames), std::move(axis0_labels), nrows_, ncols_, names_);
}

void detail::AtlasImpl::validate_() {
  if (frames_.empty()) {
    nrows_ = 0;
    ncols_ = 0;
    names_.clear();
    validate_axis0_labels(axis0_labels_, 0);
    return;
  }

  const auto& ref = frames_.front();
  PLUSS_CHECK(ref.defined(), "Atlas: frame[0] is undefined");
  nrows_ = ref.ncases();
  ncols_ = ref.nfeatures();
  names_ = ref.features();

  std::vector<AtlasColumnType> types;
  types.reserve(names_.size());
  for (const auto& name : names_) {
    const auto column = ref.features(name);
    types.push_back({column.kind(), column.dtype()});
  }

  for (std::size_t i = 1; i < frames_.size(); ++i) {
    PLUSS_CHECK(frames_[i].defined(), "Atlas: frame[" + std::to_string(i) + "] is undefined");
    validate_schema_compat(ref, frames_[i], nrows_, names_, types);
  }
  validate_axis0_labels(axis0_labels_, static_cast<std::int64_t>(frames_.size()));
}
