// R3: reductions (docs/REGISTRY_PARITY_PLAN.md). The block between the markers is generated from one table by
// tools/gen_registry_reduce.py (edit the table, not the block). Axis::State gives each field's own value from its
// Slot method, run side by side when that pays; Axis::Field is Catalog's cross-key reduction over the fields' numbers.

using pluss::kindle::Catalog;

// BEGIN generated: reduce (tools/gen_registry_reduce.py)
namespace {
Slot sum_impl(const Registry& self, const RegistryReduceOptions& options) {
  const bool unbiased = options.unbiased;
  pluss::kindle::CatalogReduceOptions across;
  across.axis = pluss::kindle::Axis::Key;
  across.skipnull = options.skipnull;
  across.unbiased = options.unbiased;
  return detail::RegistryAccess::reduce(self, {"Registry::sum", options.axis, options.skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { return s.sum(kk); },
      [=](const Catalog& c) { return c.sum(across); }, true, options.ragged, options.kinds});
}
}  // namespace
Slot Registry::sum(const RegistryReduceOptions& options) const { return sum_impl(*this, options); }
Slot Registry::sum() const { return sum_impl(*this, {}); }
Slot Registry::sum(Axis axis) const { RegistryReduceOptions o; o.axis = axis; return sum_impl(*this, o); }

namespace {
Slot mean_impl(const Registry& self, const RegistryReduceOptions& options) {
  const bool unbiased = options.unbiased;
  pluss::kindle::CatalogReduceOptions across;
  across.axis = pluss::kindle::Axis::Key;
  across.skipnull = options.skipnull;
  across.unbiased = options.unbiased;
  return detail::RegistryAccess::reduce(self, {"Registry::mean", options.axis, options.skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { return s.mean(kk); },
      [=](const Catalog& c) { return c.mean(across); }, true, options.ragged, options.kinds});
}
}  // namespace
Slot Registry::mean(const RegistryReduceOptions& options) const { return mean_impl(*this, options); }
Slot Registry::mean() const { return mean_impl(*this, {}); }
Slot Registry::mean(Axis axis) const { RegistryReduceOptions o; o.axis = axis; return mean_impl(*this, o); }

namespace {
Slot min_impl(const Registry& self, const RegistryReduceOptions& options) {
  const bool unbiased = options.unbiased;
  pluss::kindle::CatalogReduceOptions across;
  across.axis = pluss::kindle::Axis::Key;
  across.skipnull = options.skipnull;
  across.unbiased = options.unbiased;
  return detail::RegistryAccess::reduce(self, {"Registry::min", options.axis, options.skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { return s.min(kk); },
      [=](const Catalog& c) { return c.min(across); }, true, options.ragged, options.kinds});
}
}  // namespace
Slot Registry::min(const RegistryReduceOptions& options) const { return min_impl(*this, options); }
Slot Registry::min() const { return min_impl(*this, {}); }
Slot Registry::min(Axis axis) const { RegistryReduceOptions o; o.axis = axis; return min_impl(*this, o); }

namespace {
Slot max_impl(const Registry& self, const RegistryReduceOptions& options) {
  const bool unbiased = options.unbiased;
  pluss::kindle::CatalogReduceOptions across;
  across.axis = pluss::kindle::Axis::Key;
  across.skipnull = options.skipnull;
  across.unbiased = options.unbiased;
  return detail::RegistryAccess::reduce(self, {"Registry::max", options.axis, options.skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { return s.max(kk); },
      [=](const Catalog& c) { return c.max(across); }, true, options.ragged, options.kinds});
}
}  // namespace
Slot Registry::max(const RegistryReduceOptions& options) const { return max_impl(*this, options); }
Slot Registry::max() const { return max_impl(*this, {}); }
Slot Registry::max(Axis axis) const { RegistryReduceOptions o; o.axis = axis; return max_impl(*this, o); }

namespace {
Slot var_impl(const Registry& self, const RegistryReduceOptions& options) {
  const bool unbiased = options.unbiased;
  pluss::kindle::CatalogReduceOptions across;
  across.axis = pluss::kindle::Axis::Key;
  across.skipnull = options.skipnull;
  across.unbiased = options.unbiased;
  return detail::RegistryAccess::reduce(self, {"Registry::var", options.axis, options.skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { return s.var(unbiased, kk); },
      [=](const Catalog& c) { return c.var(across); }, true, options.ragged, options.kinds});
}
}  // namespace
Slot Registry::var(const RegistryReduceOptions& options) const { return var_impl(*this, options); }
Slot Registry::var() const { return var_impl(*this, {}); }
Slot Registry::var(Axis axis) const { RegistryReduceOptions o; o.axis = axis; return var_impl(*this, o); }

namespace {
Slot std_impl(const Registry& self, const RegistryReduceOptions& options) {
  const bool unbiased = options.unbiased;
  pluss::kindle::CatalogReduceOptions across;
  across.axis = pluss::kindle::Axis::Key;
  across.skipnull = options.skipnull;
  across.unbiased = options.unbiased;
  return detail::RegistryAccess::reduce(self, {"Registry::std", options.axis, options.skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { return s.std(unbiased, kk); },
      [=](const Catalog& c) { return c.std(across); }, true, options.ragged, options.kinds});
}
}  // namespace
Slot Registry::std(const RegistryReduceOptions& options) const { return std_impl(*this, options); }
Slot Registry::std() const { return std_impl(*this, {}); }
Slot Registry::std(Axis axis) const { RegistryReduceOptions o; o.axis = axis; return std_impl(*this, o); }

namespace {
Slot count_impl(const Registry& self, Axis axis, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::reduce(self, {"Registry::count", axis, true,
      [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.count(true, kk); },
      [=](const Catalog& c) { return c.count(pluss::kindle::Axis::Key); }, false, std::nullopt, kinds});
}
}  // namespace
Slot Registry::count(Axis axis) const { return count_impl(*this, axis, std::nullopt); }
Slot Registry::count(Axis axis, const Policy::Kinds& kinds) const { return count_impl(*this, axis, kinds); }

namespace {
Slot median_impl(const Registry& self, Axis axis, bool skipnull, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::reduce(self, {"Registry::median", axis, skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.median(kk); },
      [=](const Catalog& c) { return c.median(pluss::kindle::Axis::Key, skipnull); }, true, std::nullopt, kinds});
}
}  // namespace
Slot Registry::median(Axis axis, bool skipnull) const { return median_impl(*this, axis, skipnull, std::nullopt); }
Slot Registry::median(Axis axis, bool skipnull, const Policy::Kinds& kinds) const { return median_impl(*this, axis, skipnull, kinds); }

namespace {
Slot prod_impl(const Registry& self, Axis axis, bool skipnull, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::reduce(self, {"Registry::prod", axis, skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.prod(kk); },
      [=](const Catalog& c) { return c.prod(pluss::kindle::Axis::Key, skipnull); }, true, std::nullopt, kinds});
}
}  // namespace
Slot Registry::prod(Axis axis, bool skipnull) const { return prod_impl(*this, axis, skipnull, std::nullopt); }
Slot Registry::prod(Axis axis, bool skipnull, const Policy::Kinds& kinds) const { return prod_impl(*this, axis, skipnull, kinds); }

namespace {
Slot csmin_impl(const Registry& self, Axis axis, bool skipnull, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::reduce(self, {"Registry::csmin", axis, skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.csmin(kk); },
      [=](const Catalog& c) { return c.csmin(pluss::kindle::Axis::Key, skipnull); }, true, std::nullopt, kinds});
}
}  // namespace
Slot Registry::csmin(Axis axis, bool skipnull) const { return csmin_impl(*this, axis, skipnull, std::nullopt); }
Slot Registry::csmin(Axis axis, bool skipnull, const Policy::Kinds& kinds) const { return csmin_impl(*this, axis, skipnull, kinds); }

namespace {
Slot csmax_impl(const Registry& self, Axis axis, bool skipnull, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::reduce(self, {"Registry::csmax", axis, skipnull,
      [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.csmax(kk); },
      [=](const Catalog& c) { return c.csmax(pluss::kindle::Axis::Key, skipnull); }, true, std::nullopt, kinds});
}
}  // namespace
Slot Registry::csmax(Axis axis, bool skipnull) const { return csmax_impl(*this, axis, skipnull, std::nullopt); }
Slot Registry::csmax(Axis axis, bool skipnull, const Policy::Kinds& kinds) const { return csmax_impl(*this, axis, skipnull, kinds); }

namespace {
Slot skew_impl(const Registry& self, Axis axis, std::int64_t min_count, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::reduce(self, {"Registry::skew", axis, true,
      [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.skew(min_count, kk); },
      [=](const Catalog& c) { return c.skew(pluss::kindle::Axis::Key, min_count); }, true, std::nullopt, kinds});
}
}  // namespace
Slot Registry::skew(Axis axis, std::int64_t min_count) const { return skew_impl(*this, axis, min_count, std::nullopt); }
Slot Registry::skew(Axis axis, std::int64_t min_count, const Policy::Kinds& kinds) const { return skew_impl(*this, axis, min_count, kinds); }

namespace {
Slot kurtosis_impl(const Registry& self, Axis axis, std::int64_t min_count, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::reduce(self, {"Registry::kurtosis", axis, true,
      [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.kurtosis(min_count, kk); },
      [=](const Catalog& c) { return c.kurtosis(pluss::kindle::Axis::Key, min_count); }, true, std::nullopt, kinds});
}
}  // namespace
Slot Registry::kurtosis(Axis axis, std::int64_t min_count) const { return kurtosis_impl(*this, axis, min_count, std::nullopt); }
Slot Registry::kurtosis(Axis axis, std::int64_t min_count, const Policy::Kinds& kinds) const { return kurtosis_impl(*this, axis, min_count, kinds); }

namespace {
Slot se_impl(const Registry& self, Axis axis, pluss::table::ErrorTarget target, const pluss::table::StatisticOptions& options, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::reduce(self, {"Registry::se", axis, true,
      [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.se(target, options, kk); },
      [=](const Catalog& c) { return c.se(pluss::kindle::Axis::Key, target, options); }, true, std::nullopt, kinds});
}
}  // namespace
Slot Registry::se(Axis axis, pluss::table::ErrorTarget target, const pluss::table::StatisticOptions& options) const { return se_impl(*this, axis, target, options, std::nullopt); }
Slot Registry::se(Axis axis, pluss::table::ErrorTarget target, const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds) const { return se_impl(*this, axis, target, options, kinds); }

namespace {
Slot any_impl(const Registry& self, Axis axis, bool skipnull) {
  return detail::RegistryAccess::reduce(self, {"Registry::any", axis, skipnull,
      [=](const Slot& s, const Policy::Kinds&) { return s.any(skipnull); },
      [=](const Catalog& c) { return c.any(pluss::kindle::Axis::Key, skipnull); }, true, std::nullopt, std::nullopt});
}
}  // namespace
Slot Registry::any(bool skipnull) const { return any_impl(*this, Axis::State, skipnull); }
Slot Registry::any(Axis axis, bool skipnull) const { return any_impl(*this, axis, skipnull); }

namespace {
Slot all_impl(const Registry& self, Axis axis, bool skipnull) {
  return detail::RegistryAccess::reduce(self, {"Registry::all", axis, skipnull,
      [=](const Slot& s, const Policy::Kinds&) { return s.all(skipnull); },
      [=](const Catalog& c) { return c.all(pluss::kindle::Axis::Key, skipnull); }, true, std::nullopt, std::nullopt});
}
}  // namespace
Slot Registry::all(bool skipnull) const { return all_impl(*this, Axis::State, skipnull); }
Slot Registry::all(Axis axis, bool skipnull) const { return all_impl(*this, axis, skipnull); }

// END generated: reduce

// -- per-field shapes: a Registry result ---------------------------------------------------------------------------

namespace {
Registry catalog_shape(const Registry& self, std::string_view where, const std::optional<Policy::Kinds>& kinds,
                       const std::function<Catalog(const Catalog&)>& fn) {
  const auto numbers = detail::RegistryAccess::numeric_catalog(self, where, kinds, std::nullopt, true, /*skip_text=*/true);
  return detail::RegistryAccess::registry(fn(numbers), self);
}
}  // namespace

Registry Registry::percentiles(pluss::msharp::RangeView::Double points, std::int64_t min_count) const {
  const std::vector<double> at(points.begin(), points.end());
  return catalog_shape(*this, "Registry::percentiles", std::nullopt, [&](const Catalog& c) {
    return c.percentiles(pluss::msharp::RangeView::Double(at), min_count);
  });
}
Registry Registry::percentiles(pluss::msharp::RangeView::Double points, std::int64_t min_count,
                               const Policy::Kinds& kinds) const {
  const std::vector<double> at(points.begin(), points.end());
  return catalog_shape(*this, "Registry::percentiles", kinds, [&](const Catalog& c) {
    return c.percentiles(pluss::msharp::RangeView::Double(at), min_count);
  });
}
Registry Registry::describe() const {
  return catalog_shape(*this, "Registry::describe", std::nullopt, [](const Catalog& c) { return c.describe(); });
}
Registry Registry::describe(const Policy::Kinds& kinds) const {
  return catalog_shape(*this, "Registry::describe", kinds, [](const Catalog& c) { return c.describe(); });
}
Registry Registry::corr(pluss::table::ShelfCorrMethod method) const {
  return catalog_shape(*this, "Registry::corr", std::nullopt, [&](const Catalog& c) { return c.corr(method); });
}
Registry Registry::corr(pluss::table::ShelfCorrMethod method, const Policy::Kinds& kinds) const {
  return catalog_shape(*this, "Registry::corr", kinds, [&](const Catalog& c) { return c.corr(method); });
}
Registry Registry::covar(const pluss::table::StatisticOptions& options) const {
  return catalog_shape(*this, "Registry::covar", std::nullopt, [&](const Catalog& c) { return c.covar(options); });
}
Registry Registry::covar(const pluss::table::StatisticOptions& options, const Policy::Kinds& kinds) const {
  return catalog_shape(*this, "Registry::covar", kinds, [&](const Catalog& c) { return c.covar(options); });
}

// mode keeps every kind of field: each field's own modes (a field may have several), by its own Slot method.
Registry Registry::mode(bool drop_nulls) const {
  return detail::RegistryAccess::per_slot(
      *this, "Registry::mode", [=](const Slot& s, const Policy::Kinds& kk) { return s.mode(drop_nulls, kk); }, std::nullopt, true);
}
Registry Registry::mode(bool drop_nulls, const Policy::Kinds& kinds) const {
  return detail::RegistryAccess::per_slot(
      *this, "Registry::mode", [=](const Slot& s, const Policy::Kinds& kk) { return s.mode(drop_nulls, kk); }, kinds, true);
}
