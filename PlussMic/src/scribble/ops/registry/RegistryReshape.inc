// Structure and reshape on Registry (R6): DataFrame's operations by what they do. See registry.h for the contract.

namespace {

using detail::RegistryAccess;
using detail::RegistryField;

// One dummy row whose column i holds i: DataFrame's own field-order operations run on it, so the order and the
// errors are DataFrame's (and Catalog's).
pluss::table::DataFrame field_order_frame(const Registry& registry) {
  std::vector<std::pair<std::string, pluss::table::Shelf>> columns;
  const auto& names = registry.fields();
  columns.reserve(names.size());
  for (std::size_t i = 0; i < names.size(); ++i)
    columns.emplace_back(names[i], pluss::table::Shelf(pluss::make_series(std::vector<std::int64_t>{static_cast<std::int64_t>(i)})));
  return pluss::table::DataFrame(std::move(columns));
}

pluss::table::Shelf new_field_marker() {
  return pluss::table::Shelf(pluss::make_series(std::vector<std::int64_t>{-1}));
}

Registry in_field_order(const Registry& self, const pluss::table::DataFrame& order, const std::string& new_field = {},
                        const Slot* new_value = nullptr) {
  auto all = RegistryAccess::fields(self);
  std::vector<RegistryField> out;
  out.reserve(order.features().size());
  for (const auto& name : order.features()) {
    if (new_value != nullptr && name == new_field) {
      out.push_back({name, *new_value, std::nullopt});
      continue;
    }
    const auto pos = order.features(name).as_series().items<std::int64_t>()[0];
    out.push_back(all[static_cast<std::size_t>(pos)]);
  }
  return RegistryAccess::make(std::move(out), self);
}

// A registry of one-kind fields through Catalog and back (Catalog raises, naming the field, on a mixed one).
template <typename Fn>
Registry via_catalog(const Registry& self, std::string_view where, Fn&& fn) {
  PLUSS_CHECK(self.defined(), std::string(where) + ": undefined handle");
  return RegistryAccess::registry(fn(RegistryAccess::catalog(self, where)), self);
}

}  // namespace

Registry Registry::insert(std::int64_t index, std::string field, const Slot& value) const {
  PLUSS_CHECK(defined(), "Registry::insert: undefined handle");
  PLUSS_CHECK(!field.empty(), "Registry::insert: field cannot be empty");
  PLUSS_CHECK(value.defined(), "Registry::insert: slot is undefined");
  PLUSS_CHECK(!contains(field), "Registry::insert: duplicate field '" + field + "'");
  return in_field_order(*this, field_order_frame(*this).insert(index, field, new_field_marker()), field, &value);
}

Registry Registry::place(std::string field, const Slot& value, std::string_view anchor, bool after) const {
  PLUSS_CHECK(defined(), "Registry::place: undefined handle");
  PLUSS_CHECK(value.defined(), "Registry::place: slot is undefined");
  return in_field_order(*this, field_order_frame(*this).place(field, new_field_marker(), anchor, after), field, &value);
}

Registry Registry::place(std::string_view field, std::string_view anchor, bool after) const {
  PLUSS_CHECK(defined(), "Registry::place: undefined handle");
  return in_field_order(*this, field_order_frame(*this).place(field, anchor, after));
}

Registry Registry::reorder(pluss::msharp::RangeView::Of<std::string_view> fields) const {
  PLUSS_CHECK(defined(), "Registry::reorder: undefined handle");
  return in_field_order(*this, field_order_frame(*this).reorder(fields));
}

Registry Registry::align(const Slot& new_labels) const { return labels().align(new_labels); }

Registry Registry::align(const Slot& new_labels, const pluss::mic::FillValue& fill) const {
  return labels().align(new_labels, fill);
}

Registry Registry::extend(const Registry& other, pluss::table::FrameMatchRule fields, bool fresh_labels,
                          bool reject_repeated_labels) const {
  PLUSS_CHECK(defined() && other.defined(), "Registry::extend: undefined handle");
  const auto right = RegistryAccess::catalog(other, "Registry::extend");
  return via_catalog(*this, "Registry::extend",
                     [&](const auto& c) { return c.extend(right, fields, fresh_labels, reject_repeated_labels); });
}

Registry Registry::unify(std::string_view left_on, const Registry& right, std::string_view right_on, std::string_view how,
                         std::string right_suffix, std::string_view validate) const {
  PLUSS_CHECK(defined() && right.defined(), "Registry::unify: undefined handle");
  const auto other = RegistryAccess::catalog(right, "Registry::unify");
  return via_catalog(*this, "Registry::unify", [&](const auto& c) {
    return c.unify(left_on, other, right_on, how, std::move(right_suffix), validate);
  });
}

Registry Registry::unify(pluss::msharp::RangeView::Of<std::string_view> left_on, const Registry& right,
                         pluss::msharp::RangeView::Of<std::string_view> right_on, std::string_view how,
                         std::string right_suffix, std::string_view validate) const {
  PLUSS_CHECK(defined() && right.defined(), "Registry::unify: undefined handle");
  const auto other = RegistryAccess::catalog(right, "Registry::unify");
  return via_catalog(*this, "Registry::unify", [&](const auto& c) {
    return c.unify(left_on, other, right_on, how, std::move(right_suffix), validate);
  });
}

Registry Registry::update(const Registry& other, bool overwrite) const {
  PLUSS_CHECK(defined() && other.defined(), "Registry::update: undefined handle");
  const auto right = RegistryAccess::catalog(other, "Registry::update");
  return via_catalog(*this, "Registry::update", [&](const auto& c) { return c.update(right, overwrite); });
}

Registry Registry::conform(const Registry& other) const {
  PLUSS_CHECK(defined() && other.defined(), "Registry::conform: undefined handle");
  const auto right = RegistryAccess::catalog(other, "Registry::conform");
  return via_catalog(*this, "Registry::conform", [&](const auto& c) { return c.conform(right); });
}

Registry Registry::matmul(const Registry& other) const {
  PLUSS_CHECK(defined() && other.defined(), "Registry::matmul: undefined handle");
  const auto right = RegistryAccess::catalog(other, "Registry::matmul");
  return via_catalog(*this, "Registry::matmul", [&](const auto& c) { return c.matmul(right); });
}

// Native: states become fields, so a new field may hold cells of several kinds. Catalog's transpose runs on each
// field's positions (its row identity, labels and absent entries are Catalog's); each position then reads the cell
// of the field its label names.
Registry Registry::transpose() const {
  PLUSS_CHECK(defined(), "Registry::transpose: undefined handle");
  if (empty()) return *this;
  detail::RowsOptions options;
  options.positions = true;
  const auto moved = RegistryAccess::view(*this, "Registry::transpose", options).catalog.transpose();
  const auto all = RegistryAccess::fields(*this);
  std::unordered_map<std::string, std::size_t> owner;
  for (std::size_t i = 0; i < all.size(); ++i) owner.emplace(all[i].name, i);
  std::vector<RegistryField> out;
  out.reserve(static_cast<std::size_t>(moved.nkeys()));
  for (const auto& key : moved.keys()) {
    const auto stream = moved.keys(key);
    const auto at = detail::host_positions(stream.clear_label().to_shelf());
    PLUSS_CHECK(stream.has_label(), "Registry::transpose: a transposed field lost its labels");
    const auto names = stream.label()->cast().note().as_note();
    std::vector<detail::SlotCell> cells;
    cells.reserve(at.size());
    for (std::size_t i = 0; i < at.size(); ++i) {
      cells.push_back(detail::slot_at(all[owner.at(std::string(names.at(static_cast<std::int64_t>(i))))].slot, at[i]));
    }
    out.push_back({key, detail::make_slot(std::move(cells)), stream.label()});
  }
  return RegistryAccess::make(std::move(out), *this);
}

Registry Registry::stack(std::string field_name, std::string value_name) const {
  return via_catalog(*this, "Registry::stack",
                     [&](const auto& c) { return c.stack(std::move(field_name), std::move(value_name)); });
}

Registry Registry::lengthen(pluss::msharp::RangeView::Of<std::string_view> id_fields,
                            pluss::msharp::RangeView::Of<std::string_view> value_fields, std::string field_name,
                            std::string value_name, bool fresh_labels) const {
  return via_catalog(*this, "Registry::lengthen", [&](const auto& c) {
    return c.lengthen(id_fields, value_fields, std::move(field_name), std::move(value_name), fresh_labels);
  });
}

Registry Registry::pivot(std::string_view label_field, std::string_view field_field, std::string_view value_field,
                         bool dropnull_fields) const {
  return via_catalog(*this, "Registry::pivot",
                     [&](const auto& c) { return c.pivot(label_field, field_field, value_field, dropnull_fields); });
}

Registry Registry::pivot_table(std::string_view label_field, std::string_view field_field, std::string_view value_field,
                               pluss::table::DataFrame::GroupOp op, bool dropnull_fields) const {
  return via_catalog(*this, "Registry::pivot_table", [&](const auto& c) {
    return c.pivot_table(label_field, field_field, value_field, op, dropnull_fields);
  });
}

Registry Registry::contingency(std::string_view row_field, std::string_view column_field) const {
  return via_catalog(*this, "Registry::contingency", [&](const auto& c) { return c.contingency(row_field, column_field); });
}

Registry Registry::contingency(pluss::msharp::RangeView::Of<std::string_view> row_fields,
                               pluss::msharp::RangeView::Of<std::string_view> column_fields) const {
  return via_catalog(*this, "Registry::contingency",
                     [&](const auto& c) { return c.contingency(row_fields, column_fields); });
}

Registry Registry::tally(std::int64_t top_n, bool dropnull) const {
  return via_catalog(*this, "Registry::tally", [&](const auto& c) { return c.tally(top_n, dropnull); });
}

Registry Registry::tally(pluss::msharp::RangeView::Of<std::string_view> fields, std::int64_t top_n, bool dropnull) const {
  return via_catalog(*this, "Registry::tally", [&](const auto& c) { return c.tally(fields, top_n, dropnull); });
}

Registry Registry::aggregate(pluss::msharp::RangeView::Of<pluss::table::DataFrame::SummarySpec> specs) const {
  return via_catalog(*this, "Registry::aggregate", [&](const auto& c) { return c.aggregate(specs); });
}

Registry Registry::factor(std::string_view field, bool ordered, bool sort_levels) const {
  return via_catalog(*this, "Registry::factor", [&](const auto& c) { return c.factor(field, ordered, sort_levels); });
}

Registry Registry::flow(const std::function<Registry(const Registry&)>& fn) const {
  PLUSS_CHECK(defined(), "Registry::flow: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Registry::flow: callback is empty");
  auto result = fn(*this);
  PLUSS_CHECK(result.defined(), "Registry::flow: callback returned undefined");
  return result;
}

Slot Registry::fold(const std::function<Slot(const Registry&)>& fn, pluss::table::ResultShape shape) const {
  PLUSS_CHECK(defined(), "Registry::fold: undefined handle");
  PLUSS_CHECK(static_cast<bool>(fn), "Registry::fold: callback is empty");
  auto result = fn(*this);
  PLUSS_CHECK(result.defined(), "Registry::fold: callback returned undefined");
  if (shape == pluss::table::ResultShape::Reduce) {
    PLUSS_CHECK(result.size() == 1, "Registry::fold: Reduce requires one value");
  } else if (shape == pluss::table::ResultShape::Preserve) {
    PLUSS_CHECK(result.size() == maxstate(), "Registry::fold: Preserve requires one value per state");
  }
  return result;
}

// ---- DataFrame's astype, transform, select, corr_with ----------------------------------------------------------------

Registry Registry::astype(pluss::codem::ScalarType dtype) const {
  PLUSS_CHECK(defined(), "Registry::astype: undefined handle");
  return RegistryAccess::values(*this, [&](const Slot& s) { return s.astype(dtype); }, "Registry::astype");
}

Registry Registry::astype(
    std::initializer_list<std::pair<std::string_view, pluss::codem::ScalarType>> field_dtypes) const {
  return astype(pluss::msharp::RangeView::Of<std::pair<std::string_view, pluss::codem::ScalarType>>(field_dtypes));
}

// Each named field to its dtype, the others untouched.
Registry Registry::astype(
    pluss::msharp::RangeView::Of<std::pair<std::string_view, pluss::codem::ScalarType>> field_dtypes) const {
  PLUSS_CHECK(defined(), "Registry::astype: undefined handle");
  std::unordered_map<std::string, pluss::codem::ScalarType> wanted;
  for (const auto& [name, dtype] : field_dtypes) {
    PLUSS_CHECK(contains(name), "Registry::astype: unknown field '" + std::string(name) + "'", name, fields());
    wanted.emplace(std::string(name), dtype);
  }
  return RegistryAccess::each(*this, [&](RegistryField f) -> std::optional<RegistryField> {
    if (const auto it = wanted.find(f.name); it != wanted.end()) f.slot = f.slot.astype(it->second);
    return f;
  });
}

Registry Registry::transform(const std::function<Slot(const Slot&)>& fn) const { return map(fn); }

// Slot's own select on each field: the choices and the default must have the same fields in the same order.
Registry Registry::select(pluss::msharp::RangeView::Of<pluss::table::Shelf> conditions,
                          pluss::msharp::RangeView::Of<Registry> choices, const Registry& default_value) {
  PLUSS_CHECK(!choices.empty(), "Registry::select: at least one choice is required");
  PLUSS_CHECK(default_value.defined(), "Registry::select: default value is undefined");
  PLUSS_CHECK(conditions.size() == choices.size(), "Registry::select: condition/choice count mismatch");
  for (const auto& choice : choices) {
    PLUSS_CHECK(choice.defined(), "Registry::select: choice is undefined");
    PLUSS_CHECK(choice.fields() == default_value.fields(), "Registry::select: all choices must have the same fields and order");
  }
  std::vector<RegistryField> out;
  for (auto& f : RegistryAccess::fields(default_value)) {
    std::vector<Slot> slots;
    for (const auto& choice : choices) slots.push_back(choice.fields(f.name));
    f.slot = Slot::select(conditions, pluss::msharp::RangeView::Of<Slot>(slots), f.slot);
    out.push_back(std::move(f));
  }
  return RegistryAccess::make(std::move(out), default_value);
}

namespace {
Slot corr_values(const Registry& self, const Registry& other, std::string_view where,
                 const std::function<SlotValue(const Slot&, const Slot&)>& corr) {
  PLUSS_CHECK(self.defined() && other.defined(), std::string(where) + ": undefined handle");
  std::vector<SlotValue> values;
  for (const auto& name : self.fields()) {
    if (!other.contains(name)) continue;
    values.push_back(corr(self.fields(name), other.fields(name)));
  }
  PLUSS_CHECK(!values.empty(), std::string(where) + ": the registries share no field");
  return Slot(std::move(values));
}
}  // namespace

Slot Registry::corr_with(const Registry& other, pluss::table::ShelfCorrMethod method, std::int64_t min_count) const {
  return corr_values(*this, other, "Registry::corr_with",
                     [&](const Slot& a, const Slot& b) { return a.corr_with(b, method, min_count); });
}

Slot Registry::corr_with(const Registry& other, pluss::table::ShelfCorrMethod method, std::int64_t min_count,
                         const Policy::Kinds& kinds) const {
  return corr_values(*this, other, "Registry::corr_with",
                     [&](const Slot& a, const Slot& b) { return a.corr_with(b, method, min_count, kinds); });
}

