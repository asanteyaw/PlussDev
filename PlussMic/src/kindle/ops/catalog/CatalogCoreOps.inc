// Row selections. A row is an entry position across the keys (D2): by label
// when every key is labelled, by position from the head otherwise. When every
// key has the same rows each key is cut directly; otherwise the selection
// runs on the row frame and each key keeps its own entries in the rows chosen
// (see CatalogRows.inc).
namespace {

bool same_rows(const Catalog& catalog) {
  const auto& keys = catalog.keys();
  if (keys.empty()) return true;
  const auto first = catalog.keys(keys.front());
  for (const auto& key : keys) {
    const auto stream = catalog.keys(key);
    if (stream.size() != first.size() || stream.has_label() != first.has_label()) return false;
    if (!stream.has_label()) continue;
    const auto& a = *stream.label();
    const auto& b = *first.label();
    if (pluss::table::detail::same_payload(a, b)) continue;
    // Equal labels, as tabelize's shared-label rule reads them.
    if (a.kind() != b.kind() || pluss::table::detail::has_mask(a) || pluss::table::detail::has_mask(b) ||
        a.eq(b).all().to_int() == 0)
      return false;
  }
  return true;
}

template <typename PerKey, typename PerRow>
Catalog select_rows(const Catalog& catalog, PerKey&& per_key, PerRow&& per_row);

} // namespace

Catalog Catalog::head(std::int64_t n) const {
  return select_rows(*this, [&](const Stream& s) { return s.head(n); },
                     [&](const pluss::table::DataFrame& f) { return pluss::table::DataFrame(f.head(n, false)); });
}

Catalog Catalog::tail(std::int64_t n) const {
  return select_rows(*this, [&](const Stream& s) { return s.tail(n); },
                     [&](const pluss::table::DataFrame& f) { return pluss::table::DataFrame(f.tail(n, false)); });
}

Catalog Catalog::slice(std::int64_t start, std::int64_t stop) const {
  return select_rows(*this, [&](const Stream& s) { return s.slice(start, stop); },
                     [&](const pluss::table::DataFrame& f) { return f.slice(start, stop); });
}

Catalog Catalog::eloc(std::int64_t entry) const {
  return slice(entry, entry + 1);
}

Catalog Catalog::eloc(std::int64_t start, std::int64_t stop) const {
  return slice(start, stop);
}

Catalog Catalog::take(std::span<const std::int64_t> indices) const {
  const std::vector<std::int64_t> rows(indices.begin(), indices.end());
  return select_rows(*this, [&](const Stream& s) { return s.take(rows); },
                     [&](const pluss::table::DataFrame& f) { return f.take(pluss::msharp::RangeView::Int(rows)); });
}

// n rows at random (a row keeps every key's entries together).
Catalog Catalog::sample(std::int64_t n, std::optional<std::uint64_t> random_state) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  PLUSS_CHECK(n >= 0, "Catalog::sample: n must be >= 0");
  if (empty()) {
    return *this;
  }
  const auto nrows = same_rows(*this) ? impl_ref_().streams_.front().size() : height();
  const auto clipped = std::clamp<std::int64_t>(n, 0, nrows);
  std::vector<std::int64_t> idx(static_cast<std::size_t>(nrows));
  std::iota(idx.begin(), idx.end(), static_cast<std::int64_t>(0));
  std::mt19937_64 rng(random_state.value_or(static_cast<std::uint64_t>(std::random_device{}())));
  std::shuffle(idx.begin(), idx.end(), rng);
  idx.resize(static_cast<std::size_t>(clipped));
  return take(idx);
}

// The rows where `condition` is true (one flag per row).
Catalog Catalog::filter(const pluss::Series& condition) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  PLUSS_CHECK(condition.defined(), "Catalog::filter: condition is undefined");
  return select_rows(*this,
                     [&](const Stream& s) {
                       PLUSS_CHECK(s.size() == condition.numel(), "Catalog::filter: the condition needs one flag per row");
                       return s.filter(condition);
                     },
                     [&](const pluss::table::DataFrame& f) {
                       PLUSS_CHECK(f.ncases() == condition.numel(), "Catalog::filter: the condition needs one flag per row");
                       return f.filter(condition);
                     });
}

Catalog Catalog::where(const pluss::Series& condition) const {
  return filter(condition);
}

Catalog Catalog::query(const QueryFn& fn) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Catalog::query: query function is empty");
  const auto mask = fn(*this);
  return filter(mask);
}

Catalog Catalog::select(pluss::msharp::RangeView::Of<pluss::table::Shelf> conditions,
                        pluss::msharp::RangeView::Of<Catalog> choices,
                        const Catalog& default_value) {
  PLUSS_CHECK(!choices.empty(), "Catalog::select: at least one choice is required");
  PLUSS_CHECK(default_value.defined(), "Catalog::select: default value is undefined");
  PLUSS_CHECK(conditions.size() == choices.size(),
              "Catalog::select: condition/choice count mismatch");

  const auto& base_keys = default_value.keys();
  for (const auto& choice : choices) {
    PLUSS_CHECK(choice.defined(), "Catalog::select: choice is undefined");
    PLUSS_CHECK(choice.keys() == base_keys,
                "Catalog::select: all choices must have the same keys and order");
  }

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(base_keys.size());
  for (const auto& key : base_keys) {
    std::vector<Stream> stream_choices;
    stream_choices.reserve(choices.size());
    for (const auto& choice : choices) {
      stream_choices.push_back(choice.keys(key));
    }
    out.emplace_back(
        key,
        Stream::select(
            conditions,
            pluss::msharp::RangeView::Of<Stream>(stream_choices),
            default_value.keys(key)));
  }
  return carry_policy(Catalog(std::move(out)), default_value);
}

Catalog Catalog::drop(std::string_view field_name) const {
  return drop(std::vector<std::string>{std::string(field_name)});
}

Catalog Catalog::drop(std::span<const std::string_view> field_names) const {
  const auto names = normalize_names(field_names);
  return drop(names);
}

Catalog Catalog::drop(const std::vector<std::string>& field_names) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  const auto drop_set = normalize_name_set(field_names);
  for (const auto& n : drop_set) {
    PLUSS_CHECK(contains(n), "Catalog::drop: unknown key '" + n + "'", n, keys());
  }
  std::vector<std::pair<std::string, Stream>> kept;
  kept.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto& k = impl_ref_().keys_[i];
    if (drop_set.find(k) == drop_set.end()) kept.emplace_back(k, impl_ref_().streams_[i]);
  }
  return carry_policy(Catalog(std::move(kept)), *this);
}

Catalog Catalog::rename(std::initializer_list<std::pair<std::string_view, std::string_view>> mapping) const {
  std::unordered_map<std::string, std::string> out;
  out.reserve(mapping.size());
  for (const auto& [from, to] : mapping) {
    const auto inserted = out.emplace(std::string(from), std::string(to)).second;
    PLUSS_CHECK(inserted, "Catalog::rename: duplicate source key in mapping");
  }
  return rename(out);
}

Catalog Catalog::rename(std::string_view from, std::string_view to) const {
  return rename({{from, to}});
}

Catalog& Catalog::rename_(std::string_view from, std::string_view to) {
  *this = rename(from, to);
  return *this;
}

Catalog Catalog::rename(const std::unordered_map<std::string, std::string>& mapping) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  if (mapping.empty()) return *this;

  std::unordered_set<std::string> target_names;
  target_names.reserve(static_cast<std::size_t>(nstreams()) * 2);
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto& old_key = impl_ref_().keys_[i];
    auto it = mapping.find(old_key);
    std::string new_key = (it == mapping.end()) ? old_key : trim_copy(it->second);
    PLUSS_CHECK(!new_key.empty(), "Catalog::rename: new key cannot be empty");
    PLUSS_CHECK(target_names.insert(new_key).second, "Catalog::rename: duplicate target key '" + new_key + "'");
    out.emplace_back(std::move(new_key), impl_ref_().streams_[i]);
  }

  for (const auto& [old_key, _] : mapping) {
    PLUSS_CHECK(contains(old_key), "Catalog::rename: unknown key '" + old_key + "'");
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::sort(std::string_view by_field, bool ascending) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  const auto key = trim_copy(by_field);
  PLUSS_CHECK(!key.empty(), "Catalog::sort: by_field cannot be empty");
  return sort(std::vector<std::string>{key}, {ascending});
}

Catalog Catalog::sort(std::span<const std::string_view> fields,
                      const std::vector<bool>& ascending) const {
  std::vector<std::string> names;
  names.reserve(fields.size());
  for (const auto name : fields) {
    names.emplace_back(name);
  }
  return sort(names, ascending);
}

Catalog Catalog::sort(std::initializer_list<std::string_view> fields,
                      const std::vector<bool>& ascending) const {
  return sort(std::span<const std::string_view>(fields.begin(), fields.size()), ascending);
}

// By keys, each ascending or descending: the sort builder's rows (D2), so a
// ragged Catalog sorts too and the policy applies.
Catalog Catalog::sort(const std::vector<std::string>& fields,
                      const std::vector<bool>& ascending) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  const auto names = normalize_names(fields);
  PLUSS_CHECK(!names.empty(), "Catalog::sort: at least one field is required");
  PLUSS_CHECK(ascending.empty() || ascending.size() == names.size(),
              "Catalog::sort: ascending size must be 0 or equal to fields size");
  std::vector<pluss::table::DataFrame::ArrangeSpec> specs;
  for (std::size_t i = 0; i < names.size(); ++i) {
    PLUSS_CHECK(contains(names[i]), "Catalog::sort: unknown key '" + names[i] + "'", names[i], keys());
    specs.push_back({names[i], ascending.empty() ? true : static_cast<bool>(ascending[i]), true});
  }
  return CatalogSortBuilder(*this).by(pluss::msharp::RangeView::Of<pluss::table::DataFrame::ArrangeSpec>(specs)).yield();
}

Catalog Catalog::fillnull(double value) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto& key = impl_ref_().keys_[i];
    const auto& stream = impl_ref_().streams_[i];
    const bool selected = stream.kind() == StreamKind::Series;
    out.emplace_back(key, selected ? stream.fillnull(value) : stream);
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::fillnull(std::string_view value) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto& key = impl_ref_().keys_[i];
    const auto& stream = impl_ref_().streams_[i];
    const bool selected = stream.kind() == StreamKind::Note;
    out.emplace_back(key, selected ? stream.fillnull(value) : stream);
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::fillnull(const pluss::Timeline& value) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto& key = impl_ref_().keys_[i];
    const auto& stream = impl_ref_().streams_[i];
    const bool selected = stream.kind() == StreamKind::Timeline;
    out.emplace_back(key, selected ? stream.fillnull(value) : stream);
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::fillnull(const pluss::Duration& value) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto& key = impl_ref_().keys_[i];
    const auto& stream = impl_ref_().streams_[i];
    const bool selected = stream.kind() == StreamKind::Duration;
    out.emplace_back(key, selected ? stream.fillnull(value) : stream);
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::dropnull() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::optional<pluss::table::Shelf> keep;
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto valid = impl_ref_().streams_[i].notnull().to_shelf();
    keep = keep.has_value() ? keep->land(valid) : valid;
  }
  if (!keep.has_value()) return *this;
  const auto mask = keep->as_series();

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto& key = impl_ref_().keys_[i];
    const auto& stream = impl_ref_().streams_[i];
    out.emplace_back(key, stream.filter(mask));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::isnan() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].isnan());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::notnan() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].notnan());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::isinf() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].isinf());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::isposinf() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].isposinf());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::isneginf() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].isneginf());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::notinf() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].notinf());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::dropnan() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::optional<pluss::table::Shelf> keep;
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto kept = impl_ref_().streams_[i].notnan().to_shelf();
    keep = keep.has_value() ? keep->land(kept) : kept;
  }
  if (!keep.has_value()) return *this;
  const auto mask = keep->as_series();

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].filter(mask));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::dropinvalid() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::optional<pluss::table::Shelf> keep;
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto kept = pluss::table::Shelf(impl_ref_().streams_[i].invalid().to_shelf().as_series().logical_not());
    keep = keep.has_value() ? keep->land(kept) : kept;
  }
  if (!keep.has_value()) return *this;
  const auto mask = keep->as_series();

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].filter(mask));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::dropinf() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::optional<pluss::table::Shelf> keep;
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto kept = impl_ref_().streams_[i].notinf().to_shelf();
    keep = keep.has_value() ? keep->land(kept) : kept;
  }
  if (!keep.has_value()) return *this;
  const auto mask = keep->as_series();

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].filter(mask));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::dropposinf() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::optional<pluss::table::Shelf> keep;
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto kept = pluss::table::Shelf(impl_ref_().streams_[i].isposinf().to_shelf().as_series().logical_not());
    keep = keep.has_value() ? keep->land(kept) : kept;
  }
  if (!keep.has_value()) return *this;
  const auto mask = keep->as_series();

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].filter(mask));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::dropneginf() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::optional<pluss::table::Shelf> keep;
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto kept = pluss::table::Shelf(impl_ref_().streams_[i].isneginf().to_shelf().as_series().logical_not());
    keep = keep.has_value() ? keep->land(kept) : kept;
  }
  if (!keep.has_value()) return *this;
  const auto mask = keep->as_series();

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].filter(mask));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::fillnan(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Catalog::fillnan");
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].fillnan(value));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::fillinvalid(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Catalog::fillinvalid");
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].fillinvalid(value));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::fillinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Catalog::fillinf");
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].fillinf(value));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::fillposinf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Catalog::fillposinf");
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].fillposinf(value));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::fillneginf(const pluss::mic::FillValue& fill_value) const {
  const double value = fill_value.number("Catalog::fillneginf");
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].fillneginf(value));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::ffill() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].ffill());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::bfill() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].bfill());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

// One entry per key (labelled by the key) and one key per count: null, nan,
// posinf, neginf, finite, total. Counted by the shared Table helper, returned
// as a Catalog.
Catalog Catalog::count_kinds() const {
  std::vector<pluss::table::Shelf> columns;
  columns.reserve(keys().size());
  for (const auto& key : keys()) {
    columns.push_back(this->keys(key).to_shelf());
  }
  return pluss::table::detail::kind_counts_frame(keys(), columns).kindelize();
}

PayloadValues Catalog::payloads() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  PayloadValues out;
  for (const auto& key : keys()) {
    const auto shelf = this->keys(key).clear_label().to_shelf();
    switch (shelf.kind()) {
      case pluss::table::ShelfKind::Series:
        std::get<0>(out).push_back(shelf.as_series());
        out.series_keys.push_back(key);
        break;
      case pluss::table::ShelfKind::Note:
        std::get<1>(out).push_back(shelf.as_note());
        out.note_keys.push_back(key);
        break;
      case pluss::table::ShelfKind::Timeline:
        std::get<2>(out).push_back(shelf.as_timeline());
        out.timeline_keys.push_back(key);
        break;
      case pluss::table::ShelfKind::Duration:
        std::get<3>(out).push_back(shelf.as_duration());
        out.duration_keys.push_back(key);
        break;
    }
  }
  return out;
}

Catalog Catalog::abs() const {
  return transform([](const Stream& stream) {
    return stream.kind() == StreamKind::Series ? stream.abs() : stream;
  });
}

Catalog Catalog::clip(double min_value, double max_value) const {
  return transform([&](const Stream& stream) {
    return stream.kind() == StreamKind::Series
               ? stream.clip(min_value, max_value) : stream;
  });
}

Catalog Catalog::log() const {
  return transform([](const Stream& stream) {
    return stream.kind() == StreamKind::Series ? stream.log() : stream;
  });
}

Catalog Catalog::exp() const {
  return transform([](const Stream& stream) {
    return stream.kind() == StreamKind::Series ? stream.exp() : stream;
  });
}

namespace {
template <class Fn>
auto numeric_stream_operation(Fn fn) {
  return [fn = std::move(fn)](const Stream& stream) {
    return stream.kind() == StreamKind::Series ? fn(stream) : stream;
  };
}
} // namespace

Catalog Catalog::round(std::int64_t decimals) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.round(decimals); }));
}

Catalog Catalog::add(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.add(other); }));
}

Catalog Catalog::radd(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.radd(other); }));
}

Catalog Catalog::sub(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.sub(other); }));
}

Catalog Catalog::rsub(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.rsub(other); }));
}

Catalog Catalog::mul(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.mul(other); }));
}

Catalog Catalog::rmul(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.rmul(other); }));
}

Catalog Catalog::div(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.div(other); }));
}

Catalog Catalog::rdiv(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.rdiv(other); }));
}

Catalog Catalog::pow(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.pow(other); }));
}

Catalog Catalog::rpow(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.rpow(other); }));
}

Catalog Catalog::eq(double other) const {
  return transform([=](const Stream& s) { return s.eq(other); });
}

Catalog Catalog::eq(std::string_view other) const {
  const std::string text(other);
  return transform([=](const Stream& s) { return s.eq(text); });
}

Catalog Catalog::has(double value) const { return eq(value); }

Catalog Catalog::has(std::string_view value) const { return eq(value); }

Catalog Catalog::has(const Stream& values) const {
  PLUSS_CHECK(values.defined(), "Catalog::has: values are undefined");
  const auto probe = values.to_shelf();
  return transform([&](const Stream& s) {
    auto flags = Stream::from_shelf(pluss::table::detail::clear_labels(s.to_shelf().has(probe)));
    return s.has_label() ? flags.with_label(*s.label()) : flags;
  });
}

Catalog Catalog::ne(double other) const {
  return transform([=](const Stream& s) { return s.ne(other); });
}

Catalog Catalog::ne(std::string_view other) const {
  const std::string text(other);
  return transform([=](const Stream& s) { return s.ne(text); });
}

Catalog Catalog::lt(double other, bool strict) const {
  return transform([=](const Stream& s) { return strict ? s.lt(other) : s.le(other); });
}

Catalog Catalog::lt(std::string_view other, bool strict) const {
  const std::string text(other);
  return transform([=](const Stream& s) { return strict ? s.lt(text) : s.le(text); });
}

Catalog Catalog::gt(double other, bool strict) const {
  return transform([=](const Stream& s) { return strict ? s.gt(other) : s.ge(other); });
}

Catalog Catalog::gt(std::string_view other, bool strict) const {
  const std::string text(other);
  return transform([=](const Stream& s) { return strict ? s.gt(text) : s.ge(text); });
}

Catalog Catalog::cumsum(bool skip_nulls) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.cumsum(skip_nulls); }));
}

Catalog Catalog::cumprod(bool skip_nulls) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.cumprod(skip_nulls); }));
}

Catalog Catalog::cummin(bool skip_nulls) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.cummin(skip_nulls); }));
}

Catalog Catalog::cummax(bool skip_nulls) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.cummax(skip_nulls); }));
}

Catalog Catalog::isnull() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].isnull());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

namespace {
Catalog catalog_observation_state(const Catalog& catalog, pluss::mic::ObservationState requested,
                                  const TabelizePolicy& policy) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  const auto plan = build_alignment_plan(catalog.keys(), [&] {
    std::vector<Stream> streams;
    streams.reserve(catalog.keys().size());
    for (const auto& key : catalog.keys()) streams.push_back(catalog.keys(key));
    return streams;
  }(), policy);
  const auto length = plan.target_len;
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(catalog.keys().size());
  for (std::size_t key_i = 0; key_i < catalog.keys().size(); ++key_i) {
    const auto& key = catalog.keys()[key_i];
    const auto stream = catalog.keys(key);
    const auto source_valid = validity_or_all_true(stream);
    auto mask = pluss::series::zeros({length}, pluss::codem::ScalarType::Bool);
    auto* data = reinterpret_cast<bool*>(mask.raw_data());
    for (std::int64_t entry = 0; entry < length; ++entry) {
      auto location = plan.source_index_by_stream[key_i].locate(entry);
      if (location.physical_position) {
        location = location.with_validity(source_valid[static_cast<std::size_t>(*location.physical_position)]);
      }
      data[entry] = location.state == requested;
    }
    out.emplace_back(key, Stream(std::move(mask), std::nullopt, plan.label_axis));
  }
  return Catalog(std::move(out));
}
} // namespace

Catalog Catalog::isnull(const TabelizePolicy& policy) const {
  return catalog_observation_state(*this, pluss::mic::ObservationState::Null, policy);
}

Catalog Catalog::isabsent(const TabelizePolicy& policy) const {
  return catalog_observation_state(*this, pluss::mic::ObservationState::Absent, policy);
}

Catalog Catalog::notnull(const TabelizePolicy& policy) const {
  return catalog_observation_state(*this, pluss::mic::ObservationState::Value, policy);
}

Catalog Catalog::fillabsent(const pluss::mic::FillValue& fill_value, const TabelizePolicy& requested) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  TabelizePolicy policy = requested;
  PLUSS_CHECK(policy.align == Align::Outer,
              "Catalog::fillabsent: outer alignment is required to retain all entries");
  policy.fill = FillPolicy::Null;
  policy.fill_scalar.reset();
  const auto plan = build_alignment_plan(impl_ref_().keys_, impl_ref_().streams_, policy);
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(impl_ref_().streams_.size());
  for (std::size_t i = 0; i < impl_ref_().streams_.size(); ++i) {
    const auto& stream = impl_ref_().streams_[i];
    // The fill applies to keys of its own kind (a number to numeric keys, text
    // to text keys, a time to time keys, a duration to duration keys); other
    // keys pass through, as with fillnull.
    const bool matches =
        (fill_value.kind() == pluss::mic::FillValue::Kind::Number && stream.kind() == StreamKind::Series) ||
        (fill_value.kind() == pluss::mic::FillValue::Kind::Text && stream.kind() == StreamKind::Note) ||
        (fill_value.kind() == pluss::mic::FillValue::Kind::Timeline && stream.kind() == StreamKind::Timeline) ||
        (fill_value.kind() == pluss::mic::FillValue::Kind::Duration && stream.kind() == StreamKind::Duration);
    if (!matches || plan.source_index_by_stream[i].identity_for(stream.size())) {
      out.emplace_back(impl_ref_().keys_[i], stream);
      continue;
    }
    const auto& positions = plan.source_index_by_stream[i];
    auto absent = pluss::series::zeros({plan.target_len}, pluss::codem::ScalarType::Bool);
    auto* bits = reinterpret_cast<bool*>(absent.raw_data());
    for (std::int64_t entry = 0; entry < plan.target_len; ++entry) {
      bits[entry] = positions.locate(entry).state == pluss::mic::ObservationState::Absent;
    }
    // The gathered Shelf still carries its source labels. Selection here is
    // positional; the aligned label axis is attached to the resulting Stream.
    auto padded = build_aligned_shelf(stream, positions, policy).label().reset();
    const pluss::table::Shelf where_absent(absent);
    padded = fill_value.dispatch([&](const auto& v) -> pluss::table::Shelf {
      using V = std::decay_t<decltype(v)>;
      if constexpr (std::is_same_v<V, double> || std::is_same_v<V, std::string_view>) {
        return padded.put(where_absent, v);
      } else {
        return padded.put(where_absent, pluss::table::Shelf(v));
      }
    });
    out.emplace_back(impl_ref_().keys_[i], Stream::from_shelf(padded, plan.label_axis));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::notnull() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].notnull());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::invalid() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].invalid());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::cast(pluss::table::ShelfCastTarget target,
                      const pluss::table::ShelfCastOptions& options) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].cast(target, options));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::astype(pluss::codem::ScalarType dtype) const {
  return cast(pluss::table::ShelfCastTarget::Series,
              pluss::table::ShelfCastOptions{.series_dtype = dtype});
}

Catalog Catalog::distinct(DistinctOptions options) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].distinct(options));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::freq(FreqOptions options) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].freq(options));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::ndistinct(DistinctOptions options) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    out.emplace_back(impl_ref_().keys_[i], impl_ref_().streams_[i].ndistinct(options).stream());
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::map(const std::function<Stream(const Stream&)>& fn) const {
  return transform(fn);
}

Catalog& Catalog::map_(const std::function<Stream(const Stream&)>& fn) {
  *this = transform(fn);
  return *this;
}

Catalog Catalog::transform(const std::function<Stream(const Stream&)>& fn) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Catalog::transform: function is empty");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(static_cast<std::size_t>(nstreams()));
  for (std::size_t i = 0; i < impl_ref_().keys_.size(); ++i) {
    const auto& key = impl_ref_().keys_[i];
    const auto& src = impl_ref_().streams_[i];
    out.emplace_back(key, src.map(fn));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

std::string Catalog::info_string() const {
  std::ostringstream os;
  display::print(os, *this);
  return os.str();
}

namespace {
Stream catalog_key_strings(const Catalog& catalog, const std::function<std::string(const Stream&)>& text) {
  std::vector<std::string> values;
  values.reserve(catalog.keys().size());
  for (const auto& key : catalog.keys()) values.push_back(text(catalog.keys(key)));
  const auto n = static_cast<std::int64_t>(values.size());
  return Stream(pluss::make_note(values, {n})).with_label(pluss::table::Shelf(pluss::make_note(catalog.keys(), {n})));
}
} // namespace

Stream Catalog::ptypes() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  return catalog_key_strings(*this, [](const Stream& s) { return s.ptype(); });
}

Stream Catalog::dtypes() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  return catalog_key_strings(*this, [](const Stream& s) { return s.ptype() + "<" + s.to_shelf().dtype() + ">"; });
}

std::string Catalog::title() const {
  return defined() ? impl_ref_().title_ : std::string{};
}

Catalog Catalog::title(std::string title) const {
  auto out = *this;
  out.title_(std::move(title));
  return out;
}

Catalog& Catalog::title_(std::string title) {
  mut_impl_().title_ = std::move(title);
  return *this;
}

Catalog Catalog::kindelize() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  return *this;
}

// ---- DataFrame parity: per-key elementwise family (F2) and size words.
// Each key runs independently through Stream (and so Shelf); the entry domain
// of every key is preserved, and keys the operation does not apply to pass
// through unchanged, as DataFrame does with its columns.

std::int64_t Catalog::height() const { return maxentries(); }
std::int64_t Catalog::width() const { return nkeys(); }
std::int64_t Catalog::length() const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::int64_t total = 0;
  for (const auto& stream : impl_ref_().streams_) total += stream.size();
  return total;
}

Catalog Catalog::truediv(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.truediv(other); }));
}
Catalog Catalog::rtruediv(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.rtruediv(other); }));
}
Catalog Catalog::floordiv(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.floordiv(other); }));
}
Catalog Catalog::rfloordiv(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.rfloordiv(other); }));
}
Catalog Catalog::mod(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.mod(other); }));
}
Catalog Catalog::rmod(double other) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.rmod(other); }));
}

Catalog Catalog::ge(double other) const {
  return transform([=](const Stream& s) { return s.ge(other); });
}
Catalog Catalog::ge(std::string_view other) const {
  const std::string text(other);
  return transform([=](const Stream& s) { return s.ge(text); });
}
Catalog Catalog::le(double other) const {
  return transform([=](const Stream& s) { return s.le(other); });
}
Catalog Catalog::le(std::string_view other) const {
  const std::string text(other);
  return transform([=](const Stream& s) { return s.le(text); });
}
Catalog Catalog::compare(double other) const { return ne(other); }

namespace {
// Apply `fn` to the named keys (all keys when `names` is empty) whose stream
// satisfies `applies`; other keys pass through. A named key that does not
// exist, or that the operation cannot apply to, raises pluss::Error.
template <typename Applies, typename Fn>
Catalog catalog_apply_keys(const Catalog& catalog, pluss::msharp::RangeView::Of<std::string_view> names,
                           Applies&& applies, Fn&& fn, std::string_view where, std::string_view need) {
  std::unordered_set<std::string> chosen;
  for (const auto& name : names) {
    const std::string key(name);
    PLUSS_CHECK(catalog.contains(key), std::string(where) + ": unknown key '" + key + "'", key, catalog.keys());
    PLUSS_CHECK(applies(catalog.keys(key)), std::string(where) + ": key '" + key + "' " + std::string(need));
    chosen.insert(key);
  }
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(catalog.keys().size());
  for (const auto& key : catalog.keys()) {
    const auto stream = catalog.keys(key);
    const bool selected = chosen.empty() ? applies(stream) : chosen.count(key) > 0;
    out.emplace_back(key, selected ? fn(stream) : stream);
  }
  return Catalog(std::move(out));
}

bool catalog_numeric_key(const Stream& s) { return s.kind() == StreamKind::Series; }
} // namespace

Catalog Catalog::replace(double from, double to, pluss::msharp::RangeView::Of<std::string_view> keys) const {
  return catalog_apply_keys(*this, keys, catalog_numeric_key, [&](const Stream& s) { return s.replace(from, to); },
                            "Catalog::replace", "is not numeric");
}
Catalog Catalog::replace(double from, pluss::null_t to, pluss::msharp::RangeView::Of<std::string_view> keys) const {
  return catalog_apply_keys(*this, keys, catalog_numeric_key, [&](const Stream& s) { return s.replace(from, to); },
                            "Catalog::replace", "is not numeric");
}
Catalog Catalog::replace(pluss::null_t from, double to, pluss::msharp::RangeView::Of<std::string_view> keys) const {
  return catalog_apply_keys(*this, keys, catalog_numeric_key, [&](const Stream& s) { return s.replace(from, to); },
                            "Catalog::replace", "is not numeric");
}

Catalog Catalog::interp(pluss::msharp::RangeView::Of<std::string_view> keys, std::int64_t limit) const {
  PLUSS_CHECK(limit == -1 || limit >= 0, "Catalog::interp: limit must be -1 or >= 0");
  return catalog_apply_keys(*this, keys, catalog_numeric_key, [&](const Stream& s) { return s.interp(limit); },
                            "Catalog::interp", "is not numeric");
}

Catalog Catalog::shift(std::int64_t periods) const {
  return transform([=](const Stream& s) { return s.shift(periods); });
}

Catalog Catalog::rank(pluss::table::RankTieRule ties, pluss::table::RankNullRule nulls, bool ascending,
                      bool percentage) const {
  return transform(numeric_stream_operation(
      [=](const Stream& s) { return s.rank(ties, nulls, ascending, percentage); }));
}

Catalog Catalog::scan(pluss::table::ScanStatistic statistic, bool skip_nulls) const {
  return transform(numeric_stream_operation([=](const Stream& s) { return s.scan(statistic, skip_nulls); }));
}

Catalog& Catalog::fillnull_(double value) { return *this = fillnull(value); }
Catalog& Catalog::fillnull_(std::string_view value) { return *this = fillnull(value); }
Catalog& Catalog::fillnull_(const pluss::Timeline& value) { return *this = fillnull(value); }
Catalog& Catalog::fillnull_(const pluss::Duration& value) { return *this = fillnull(value); }
