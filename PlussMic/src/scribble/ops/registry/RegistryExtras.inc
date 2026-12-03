// Catalog's own methods on Registry: absence, cross-field reductions, text helpers, identity, and more ways to load and
// save. Each runs Catalog's, over the registry's typed fields (a field of mixed kinds takes no part unless noted).

namespace {

using detail::RegistryAccess;
using detail::RegistryField;

// Runs a Catalog text helper over the typed fields and, when it extends the catalog, merges its result back: a field it rewrites or adds takes its place
// (or goes last), every other field, a mixed one included, stays as it was. A named field of mixed kinds raises.
Registry run_text(const Registry& base, std::initializer_list<std::string_view> names, std::string_view where,
                  const std::function<pluss::kindle::Catalog(const pluss::kindle::Catalog&)>& fn) {
  PLUSS_CHECK(base.defined(), std::string(where) + ": undefined handle");
  for (const auto name : names) {
    PLUSS_CHECK(base.contains(name), std::string(where) + ": unknown field '" + std::string(name) + "'", name, base.fields());
    (void)RegistryAccess::catalog(base.fields({std::string(name)}), where);  // raises for a mixed field
  }
  const auto input = sql_catalog(base, std::nullopt, nullptr, where);
  const auto result = fn(input);
  // A helper that answers with only its own fields (clean, keywords) is returned as it is.
  for (const auto& key : input.keys())
    if (!result.contains(key)) return RegistryAccess::registry(result, base);
  auto fields = RegistryAccess::fields(base);
  const auto from_result = RegistryAccess::fields(RegistryAccess::registry(result, base));
  for (const auto& r : from_result) {
    const auto it = std::find_if(fields.begin(), fields.end(), [&](const RegistryField& f) { return f.name == r.name; });
    if (it != fields.end()) *it = r;
    else fields.push_back(r);
  }
  return RegistryAccess::make(std::move(fields), base);
}

}  // namespace

// ---- absence ------------------------------------------------------------------------------------------------------------

// Absence is about which states exist, not their values, so this runs on each field's positions and takes any kinds.
Registry Registry::isabsent(const pluss::kindle::TabelizePolicy& policy) const {
  PLUSS_CHECK(defined(), "Registry::isabsent: undefined handle");
  detail::RowsOptions options;
  options.positions = true;
  const auto flags = RegistryAccess::view(*this, "Registry::isabsent", options).catalog.isabsent(policy);
  return RegistryAccess::registry(flags, *this);
}

Registry Registry::isabsent() const { return isabsent(pluss::kindle::TabelizePolicy{.align = pluss::kindle::Align::Outer}); }

Registry Registry::fillabsent(const pluss::mic::FillValue& value, const pluss::kindle::TabelizePolicy& policy) const {
  PLUSS_CHECK(defined(), "Registry::fillabsent: undefined handle");
  const auto padded = sql_catalog(*this, std::nullopt, nullptr, "Registry::fillabsent").fillabsent(value, policy);
  return RegistryAccess::each(*this, [&](RegistryField f) -> std::optional<RegistryField> {
    if (!padded.contains(f.name)) return f;  // a field of mixed kinds is left as it is
    const auto stream = padded.keys(f.name);
    f.slot = RegistryAccess::slot(stream);
    f.label = stream.label();
    return f;
  });
}

Registry Registry::fillabsent(const pluss::mic::FillValue& value) const {
  return fillabsent(value, pluss::kindle::TabelizePolicy{.align = pluss::kindle::Align::Outer});
}

// ---- cross-field reductions ---------------------------------------------------------------------------------------------

Registry Registry::reduce(const std::vector<std::string>& ops, const pluss::kindle::CatalogReduceOptions& options) const {
  PLUSS_CHECK(defined(), "Registry::reduce: undefined handle");
  return RegistryAccess::registry(sql_catalog(*this, std::nullopt, nullptr, "Registry::reduce").reduce(ops, options), *this);
}

Registry Registry::reduce(const std::vector<std::string>& ops) const { return reduce(ops, pluss::kindle::CatalogReduceOptions{}); }

Registry Registry::reduce(std::initializer_list<std::string_view> ops, const pluss::kindle::CatalogReduceOptions& options) const {
  return reduce(std::vector<std::string>(ops.begin(), ops.end()), options);
}

Registry Registry::reduce(std::initializer_list<std::string_view> ops) const {
  return reduce(std::vector<std::string>(ops.begin(), ops.end()), pluss::kindle::CatalogReduceOptions{});
}

// ---- text helpers --------------------------------------------------------------------------------------------------------

#define PLUSS_REGISTRY_TEXT(method, params, args, fields)                                                                 \
  Registry Registry::method params const {                                                                                \
    return run_text(*this, fields, "Registry::" #method, [&](const pluss::kindle::Catalog& c) { return c.method args; }); \
  }
PLUSS_REGISTRY_TEXT(stats, (std::string_view field, std::string_view stat_type), (field, stat_type), {field})
PLUSS_REGISTRY_TEXT(clean, (std::string_view field), (field), {field})
PLUSS_REGISTRY_TEXT(keywords, (std::string_view field, int top_n), (field, top_n), {field})
PLUSS_REGISTRY_TEXT(featurize, (std::string_view field), (field), {field})
PLUSS_REGISTRY_TEXT(tfidf, (std::string_view field), (field), {field})
#undef PLUSS_REGISTRY_TEXT

Registry Registry::similarity(std::string_view field1, std::string_view field2, std::string_view method) const {
  return run_text(*this, {field1, field2}, "Registry::similarity",
                  [&](const pluss::kindle::Catalog& c) { return c.similarity(field1, field2, method); });
}

// Keeps the states whose text has the pattern, every field with them (any kinds).
Registry Registry::grep(std::string_view field, std::string_view pattern) const {
  PLUSS_CHECK(contains(field), "Registry::grep: unknown field '" + std::string(field) + "'", field, fields());
  detail::RowsOptions options;
  options.reads = {std::string(field)};
  return RegistryAccess::rows(
      *this, [&](const detail::RowView& v) { return v.catalog.grep(v.key(field), pattern); }, "Registry::grep", options);
}

// ---- identity and content -------------------------------------------------------------------------------------------------

const void* Registry::identity() const noexcept { return impl_.get(); }

std::uint64_t Registry::stamp() const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  std::uint64_t h = 0xcbf29ce484222325ULL;
  const auto mix = [&](std::uint64_t v) {
    h = (h ^ v) * 0x100000001b3ULL;
    h ^= h >> 29;
  };
  for (const auto& f : RegistryAccess::fields(*this)) {
    mix(std::hash<std::string>{}(f.name));
    mix(f.slot.stamp());
  }
  return h;
}

std::uint64_t Registry::fingerprint() const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  std::uint64_t h = 0xcbf29ce484222325ULL;
  const auto mix = [&](std::uint64_t v) {
    h = (h ^ v) * 0x100000001b3ULL;
    h ^= h >> 29;
  };
  const auto text = [&](const std::string& s) { mix(std::hash<std::string>{}(s)); };
  for (const auto& f : RegistryAccess::fields(*this)) {
    text(f.name);
    mix(static_cast<std::uint64_t>(f.slot.size()));
    for (std::int64_t i = 0; i < f.slot.size(); ++i) {
      const SlotValue cell(detail::slot_at(f.slot, i));
      if (cell.is_null()) {
        mix(0x9e3779b97f4a7c15ULL);
        continue;
      }
      text(detail::payload_name(cell.kind()));
      text(cell.to_str());
    }
    mix(f.label ? 1 : 0);
    if (f.label) {
      const auto labels = f.label->cast().note().as_note();
      for (std::int64_t i = 0; i < labels.numel(); ++i) text(std::string(labels.at(i)));
    }
  }
  return h;
}

std::pair<std::int64_t, std::int64_t> Registry::cache_stats() { return pluss::kindle::Catalog::cache_stats(); }
void Registry::clear_cache() { pluss::kindle::Catalog::clear_cache(); }

// ---- more ways to load and save ---------------------------------------------------------------------------------------------

Registry Registry::from_json(std::string_view json_text) {
  const pluss::loader::Config config{};
  const auto infer_options = pluss::loader::csv_options_from_config(config);
  return registry_from_raw_batch(pluss::loader::read_json_raw_text(json_text, config), infer_options);
}

Registry Registry::load_labeled(std::string_view filepath, std::string_view label_field,
                                const pluss::loader::ReadCsvOptions& options) {
  return load_csv(filepath, options).labels().set(label_field);
}

void Registry::save_streams(std::string_view directory, std::string_view store_kind) const {
  RegistryAccess::catalog(*this, "Registry::save_streams").save_streams(directory, store_kind);
}

Registry Registry::load_streams(std::string_view directory) {
  return RegistryAccess::registry(pluss::kindle::Catalog::load_streams(directory), Registry());
}
