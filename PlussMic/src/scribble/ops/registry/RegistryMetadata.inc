// R1: metadata and the state labels (docs/REGISTRY_PARITY_PLAN.md). Every method goes through the bookkeeping in
// RegistryRouter.inc: label queries read the router's view, label edits run as row operations on it.

namespace {

// A field's ptype is its Slot's: nulls are missing values inside the field's one kind, and only cells of differing
// kinds are "Mixed". The dtype is the one dtype its non-null cells share ("mixed" when they differ).
std::string field_ptype(const Slot& slot) { return slot.ptype(); }

std::string field_dtype(const Slot& slot) {
  const auto dtype = detail::RegistryAccess::typed(slot) && detail::slot_state(slot) != CellKind::Null && detail::slot_state(slot) != CellKind::Empty
                         ? slot.tabelize().dtype()
                         : std::string("mixed");
  return slot.ptype() + "<" + dtype + ">";
}

}  // namespace

std::int64_t Registry::height() const { return maxstate(); }
std::int64_t Registry::width() const { return nfields(); }
std::int64_t Registry::length() const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  std::int64_t total = 0;
  for (const auto& slot : impl_ref_().slots_) total += slot.size();
  return total;
}

Slot Registry::ptypes() const { return detail::RegistryAccess::per_field(*this, field_ptype); }
Slot Registry::dtypes() const { return detail::RegistryAccess::per_field(*this, field_dtype); }

std::string Registry::title() const { return defined() ? impl_ref_().title_ : std::string{}; }

Registry Registry::title(std::string title) const {
  auto out = *this;
  out.title_(std::move(title));
  return out;
}

Registry& Registry::title_(std::string title) {
  mut_impl_().title_ = std::move(title);
  return *this;
}

std::string Registry::info_string() const {
  std::ostringstream os;
  show(os);
  return os.str();
}

void Registry::info() const { show(std::cout); }

Registry Registry::count_kinds() const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  std::vector<pluss::table::detail::KindCounts> counts;
  counts.reserve(impl_ref_().slots_.size());
  for (const auto& s : impl_ref_().slots_) counts.push_back({s.nnull(), s.nnan(), s.nposinf(), s.nneginf(), s.size()});
  return pluss::table::detail::kind_counts_frame(keys(), counts).kindelize().scribbelize();
}

// The fields as a Catalog of their payloads (any kind; a mixed field through the kinds policy), then Catalog's payloads.
namespace {
pluss::kindle::Catalog payload_catalog(const Registry& registry, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::numeric_catalog(registry, "Registry::payloads", kinds, std::nullopt, false, false);
}
}  // namespace
pluss::kindle::PayloadValues Registry::payloads() const { return payload_catalog(*this, std::nullopt).payloads(); }
pluss::kindle::PayloadValues Registry::payloads(const Policy::Kinds& kinds) const {
  return payload_catalog(*this, kinds).payloads();
}

Registry Registry::scribbelize() const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  return *this;
}

// -- labels() ---------------------------------------------------------------------------------------------------

namespace {

using LabelQuery = std::function<pluss::kindle::Stream(const pluss::kindle::CatalogLabelAccessor&)>;
using LabelEdit = std::function<pluss::kindle::Catalog(const pluss::kindle::CatalogLabelAccessor&,
                                                       const detail::RowView&)>;

Slot label_query(const Registry& registry, std::string_view where, const LabelQuery& query) {
  return detail::RegistryAccess::slot(query(detail::RegistryAccess::view(registry, where).catalog.labels()));
}

Registry label_edit(const Registry& registry, std::string_view where, const LabelEdit& edit,
                    const detail::RowsOptions& options = {}) {
  return detail::RegistryAccess::rows(
      registry, [&](const detail::RowView& v) { return edit(v.catalog.labels(), v); }, where, options);
}

pluss::kindle::Stream label_stream(const Registry& registry, const Slot& labels, std::string_view where) {
  return detail::RegistryAccess::stream(labels, detail::RegistryAccess::kinds(registry, std::nullopt), where);
}

// A field used as labels and dropped: Catalog drops its key; on positions the field itself is dropped here.
Registry drop_used(Registry out, const std::vector<std::string>& used, bool drop) {
  if (!drop) return out;
  std::vector<std::string> present;
  for (const auto& name : used)
    if (out.contains(name)) present.push_back(name);
  return present.empty() ? out : out.drop(present);
}

}  // namespace

RegistryLabelAccessor Registry::labels() const {
  PLUSS_CHECK(defined(), "Registry: undefined handle");
  return RegistryLabelAccessor(*this);
}

RegistryLabelAccessor::RegistryLabelAccessor(Registry base) : base_(std::move(base)) {}

Slot RegistryLabelAccessor::values() const {
  return label_query(base_, "Registry::labels().values", [](const auto& l) { return l.values(); });
}

bool RegistryLabelAccessor::has() const {
  if (base_.empty()) return false;
  for (std::size_t i = 0; i < static_cast<std::size_t>(base_.nfields()); ++i)
    if (!detail::RegistryAccess::label(base_, i)) return false;
  return true;
}

bool RegistryLabelAccessor::monotonic(bool ascending, bool strict, bool nulls_last) const {
  return detail::RegistryAccess::view(base_, "Registry::labels().monotonic")
      .catalog.labels()
      .monotonic(ascending, strict, nulls_last);
}

Registry RegistryLabelAccessor::set(const Slot& labels) const {
  const auto stream = label_stream(base_, labels, "Registry::labels().set");
  return label_edit(base_, "Registry::labels().set", [&](const auto& l, const auto&) { return l.set(stream); });
}

Registry RegistryLabelAccessor::set(const pluss::Note& labels) const {
  return label_edit(base_, "Registry::labels().set", [&](const auto& l, const auto&) { return l.set(labels); });
}

Registry RegistryLabelAccessor::set(std::string_view field, bool drop_field) const {
  const std::vector<std::string> used{std::string(field)};
  return drop_used(label_edit(
                       base_, "Registry::labels().set",
                       [&](const auto& l, const detail::RowView& v) { return l.set(v.key(field), drop_field); },
                       {.reads = used}),
                   used, drop_field);
}

Registry RegistryLabelAccessor::set(pluss::msharp::RangeView::Of<std::string_view> fields, bool drop_fields,
                                    std::string_view separator) const {
  const std::vector<std::string> used(fields.begin(), fields.end());
  return drop_used(label_edit(
                       base_, "Registry::labels().set",
                       [&](const auto& l, const detail::RowView& v) {
                         std::vector<std::string> keys;
                         for (const auto& name : used) keys.push_back(v.key(name));
                         const std::vector<std::string_view> views(keys.begin(), keys.end());
                         return l.set(views, drop_fields, separator);
                       },
                       {.reads = used}),
                   used, drop_fields);
}

// The fields lose their state labels; with a state_field name, the labels become a field of that name.
Registry RegistryLabelAccessor::reset(std::string state_field) const {
  return label_edit(base_, "Registry::labels().reset", [&](const auto& l, const auto&) { return l.reset(state_field); });
}

Registry RegistryLabelAccessor::sort(bool ascending, bool nulls_last) const {
  return label_edit(base_, "Registry::labels().sort",
                    [&](const auto& l, const auto&) { return l.sort(ascending, nulls_last); });
}

Registry RegistryLabelAccessor::align(const Slot& new_labels) const {
  const auto stream = label_stream(base_, new_labels, "Registry::labels().align");
  return label_edit(base_, "Registry::labels().align", [&](const auto& l, const auto&) { return l.align(stream); });
}

// The new states are made on positions (kAbsent marks them) and the registry writes the fill cell itself, so the
// fill can be any kind of value in any field.
Registry RegistryLabelAccessor::align(const Slot& new_labels, const pluss::mic::FillValue& fill) const {
  const auto stream = label_stream(base_, new_labels, "Registry::labels().align");
  return label_edit(
      base_, "Registry::labels().align",
      [&](const auto& l, const auto&) { return l.align(stream, detail::RowView::kAbsent); },
      {.fill = fill, .positions = true});
}

Slot RegistryLabelAccessor::codes() const {
  return label_query(base_, "Registry::labels().codes", [](const auto& l) { return l.codes(); });
}

#define PLUSS_REGISTRY_LABEL_QUERY(method, params, args)                                                       \
  Slot RegistryLabelAccessor::method params const {                                                            \
    return label_query(base_, "Registry::labels()." #method, [&](const auto& l) { return l.method args; });     \
  }
#define PLUSS_REGISTRY_LABEL_SLOT_QUERY(method, param)                                                         \
  Slot RegistryLabelAccessor::method(const Slot& param) const {                                                \
    const auto stream = label_stream(base_, param, "Registry::labels()." #method);                            \
    return label_query(base_, "Registry::labels()." #method, [&](const auto& l) { return l.method(stream); }); \
  }
PLUSS_REGISTRY_LABEL_SLOT_QUERY(unite, other)
PLUSS_REGISTRY_LABEL_SLOT_QUERY(intersect, other)
PLUSS_REGISTRY_LABEL_SLOT_QUERY(diff, other)
PLUSS_REGISTRY_LABEL_SLOT_QUERY(symdiff, other)
PLUSS_REGISTRY_LABEL_SLOT_QUERY(find, targets)
PLUSS_REGISTRY_LABEL_SLOT_QUERY(has, values)
PLUSS_REGISTRY_LABEL_QUERY(pos, (double value), (value))
PLUSS_REGISTRY_LABEL_QUERY(pos, (std::string_view value), (value))
PLUSS_REGISTRY_LABEL_QUERY(slice, (std::string_view start, std::string_view stop), (start, stop))
PLUSS_REGISTRY_LABEL_QUERY(slice, (std::int64_t start, std::int64_t stop), (start, stop))
PLUSS_REGISTRY_LABEL_QUERY(take, (pluss::msharp::RangeView::Int indices), (indices))
PLUSS_REGISTRY_LABEL_QUERY(duplicated, (bool keep_first, bool keep_last), (keep_first, keep_last))
PLUSS_REGISTRY_LABEL_QUERY(repeated, (), ())
PLUSS_REGISTRY_LABEL_QUERY(distinct, (bool dropnull), (dropnull))
PLUSS_REGISTRY_LABEL_QUERY(freq, (std::int64_t top_n, bool dropnull), (top_n, dropnull))
PLUSS_REGISTRY_LABEL_QUERY(has, (double value), (value))
PLUSS_REGISTRY_LABEL_QUERY(has, (std::string_view value), (value))
PLUSS_REGISTRY_LABEL_QUERY(fillnull, (const pluss::mic::FillValue& value), (value))
PLUSS_REGISTRY_LABEL_QUERY(isnull, (), ())
PLUSS_REGISTRY_LABEL_QUERY(notnull, (), ())
#undef PLUSS_REGISTRY_LABEL_SLOT_QUERY
#undef PLUSS_REGISTRY_LABEL_QUERY
