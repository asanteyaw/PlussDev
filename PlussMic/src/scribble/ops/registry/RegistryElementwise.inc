// R2: per-field operations (docs/REGISTRY_PARITY_PLAN.md). The block between the markers is generated from one table by
// tools/gen_registry_fieldwise.py (edit the table, not the block); every operation is a Catalog call for the typed fields and a Slot call (under the resolved
// kinds policy) for fields of mixed kinds, joined by detail::RegistryAccess::fieldwise.

using pluss::kindle::Catalog;

// BEGIN generated: fieldwise (tools/gen_registry_fieldwise.py)
namespace {
Registry add_0(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::add",
       [=](const Catalog& c) { return c.add(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.add(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::add(double other) const { return add_0(*this, other, std::nullopt); }
Registry Registry::add(double other, const Policy::Kinds& kinds) const { return add_0(*this, other, kinds); }

namespace {
Registry radd_1(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::radd",
       [=](const Catalog& c) { return c.radd(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.radd(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::radd(double other) const { return radd_1(*this, other, std::nullopt); }
Registry Registry::radd(double other, const Policy::Kinds& kinds) const { return radd_1(*this, other, kinds); }

namespace {
Registry sub_2(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::sub",
       [=](const Catalog& c) { return c.sub(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.sub(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::sub(double other) const { return sub_2(*this, other, std::nullopt); }
Registry Registry::sub(double other, const Policy::Kinds& kinds) const { return sub_2(*this, other, kinds); }

namespace {
Registry rsub_3(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::rsub",
       [=](const Catalog& c) { return c.rsub(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.rsub(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::rsub(double other) const { return rsub_3(*this, other, std::nullopt); }
Registry Registry::rsub(double other, const Policy::Kinds& kinds) const { return rsub_3(*this, other, kinds); }

namespace {
Registry mul_4(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::mul",
       [=](const Catalog& c) { return c.mul(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.mul(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::mul(double other) const { return mul_4(*this, other, std::nullopt); }
Registry Registry::mul(double other, const Policy::Kinds& kinds) const { return mul_4(*this, other, kinds); }

namespace {
Registry rmul_5(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::rmul",
       [=](const Catalog& c) { return c.rmul(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.rmul(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::rmul(double other) const { return rmul_5(*this, other, std::nullopt); }
Registry Registry::rmul(double other, const Policy::Kinds& kinds) const { return rmul_5(*this, other, kinds); }

namespace {
Registry div_6(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::div",
       [=](const Catalog& c) { return c.div(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.div(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::div(double other) const { return div_6(*this, other, std::nullopt); }
Registry Registry::div(double other, const Policy::Kinds& kinds) const { return div_6(*this, other, kinds); }

namespace {
Registry rdiv_7(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::rdiv",
       [=](const Catalog& c) { return c.rdiv(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.rdiv(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::rdiv(double other) const { return rdiv_7(*this, other, std::nullopt); }
Registry Registry::rdiv(double other, const Policy::Kinds& kinds) const { return rdiv_7(*this, other, kinds); }

namespace {
Registry truediv_8(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::truediv",
       [=](const Catalog& c) { return c.truediv(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.truediv(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::truediv(double other) const { return truediv_8(*this, other, std::nullopt); }
Registry Registry::truediv(double other, const Policy::Kinds& kinds) const { return truediv_8(*this, other, kinds); }

namespace {
Registry rtruediv_9(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::rtruediv",
       [=](const Catalog& c) { return c.rtruediv(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.rtruediv(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::rtruediv(double other) const { return rtruediv_9(*this, other, std::nullopt); }
Registry Registry::rtruediv(double other, const Policy::Kinds& kinds) const { return rtruediv_9(*this, other, kinds); }

namespace {
Registry floordiv_10(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::floordiv",
       [=](const Catalog& c) { return c.floordiv(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.floordiv(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::floordiv(double other) const { return floordiv_10(*this, other, std::nullopt); }
Registry Registry::floordiv(double other, const Policy::Kinds& kinds) const { return floordiv_10(*this, other, kinds); }

namespace {
Registry rfloordiv_11(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::rfloordiv",
       [=](const Catalog& c) { return c.rfloordiv(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.rfloordiv(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::rfloordiv(double other) const { return rfloordiv_11(*this, other, std::nullopt); }
Registry Registry::rfloordiv(double other, const Policy::Kinds& kinds) const { return rfloordiv_11(*this, other, kinds); }

namespace {
Registry mod_12(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::mod",
       [=](const Catalog& c) { return c.mod(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.mod(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::mod(double other) const { return mod_12(*this, other, std::nullopt); }
Registry Registry::mod(double other, const Policy::Kinds& kinds) const { return mod_12(*this, other, kinds); }

namespace {
Registry rmod_13(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::rmod",
       [=](const Catalog& c) { return c.rmod(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.rmod(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::rmod(double other) const { return rmod_13(*this, other, std::nullopt); }
Registry Registry::rmod(double other, const Policy::Kinds& kinds) const { return rmod_13(*this, other, kinds); }

namespace {
Registry pow_14(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::pow",
       [=](const Catalog& c) { return c.pow(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.pow(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::pow(double other) const { return pow_14(*this, other, std::nullopt); }
Registry Registry::pow(double other, const Policy::Kinds& kinds) const { return pow_14(*this, other, kinds); }

namespace {
Registry rpow_15(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::rpow",
       [=](const Catalog& c) { return c.rpow(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.rpow(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::rpow(double other) const { return rpow_15(*this, other, std::nullopt); }
Registry Registry::rpow(double other, const Policy::Kinds& kinds) const { return rpow_15(*this, other, kinds); }

namespace {
Registry round_16(const Registry& self, std::int64_t decimals, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::round",
       [=](const Catalog& c) { return c.round(decimals); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.round(decimals, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::round(std::int64_t decimals) const { return round_16(*this, decimals, std::nullopt); }
Registry Registry::round(std::int64_t decimals, const Policy::Kinds& kinds) const { return round_16(*this, decimals, kinds); }

namespace {
Registry abs_17(const Registry& self, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::abs",
       [=](const Catalog& c) { return c.abs(); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.abs(kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::abs() const { return abs_17(*this, std::nullopt); }
Registry Registry::abs(const Policy::Kinds& kinds) const { return abs_17(*this, kinds); }

namespace {
Registry log_18(const Registry& self, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::log",
       [=](const Catalog& c) { return c.log(); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.log(kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::log() const { return log_18(*this, std::nullopt); }
Registry Registry::log(const Policy::Kinds& kinds) const { return log_18(*this, kinds); }

namespace {
Registry exp_19(const Registry& self, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::exp",
       [=](const Catalog& c) { return c.exp(); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.exp(kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::exp() const { return exp_19(*this, std::nullopt); }
Registry Registry::exp(const Policy::Kinds& kinds) const { return exp_19(*this, kinds); }

namespace {
Registry clip_20(const Registry& self, double min_value, double max_value, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::clip",
       [=](const Catalog& c) { return c.clip(min_value, max_value); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.clip(min_value, max_value, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::clip(double min_value, double max_value) const { return clip_20(*this, min_value, max_value, std::nullopt); }
Registry Registry::clip(double min_value, double max_value, const Policy::Kinds& kinds) const { return clip_20(*this, min_value, max_value, kinds); }

namespace {
Registry cumsum_21(const Registry& self, bool skip_nulls, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::cumsum",
       [=](const Catalog& c) { return c.cumsum(skip_nulls); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.cumsum(skip_nulls, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::cumsum(bool skip_nulls) const { return cumsum_21(*this, skip_nulls, std::nullopt); }
Registry Registry::cumsum(bool skip_nulls, const Policy::Kinds& kinds) const { return cumsum_21(*this, skip_nulls, kinds); }

namespace {
Registry cumprod_22(const Registry& self, bool skip_nulls, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::cumprod",
       [=](const Catalog& c) { return c.cumprod(skip_nulls); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.cumprod(skip_nulls, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::cumprod(bool skip_nulls) const { return cumprod_22(*this, skip_nulls, std::nullopt); }
Registry Registry::cumprod(bool skip_nulls, const Policy::Kinds& kinds) const { return cumprod_22(*this, skip_nulls, kinds); }

namespace {
Registry cummin_23(const Registry& self, bool skip_nulls, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::cummin",
       [=](const Catalog& c) { return c.cummin(skip_nulls); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.cummin(skip_nulls, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::cummin(bool skip_nulls) const { return cummin_23(*this, skip_nulls, std::nullopt); }
Registry Registry::cummin(bool skip_nulls, const Policy::Kinds& kinds) const { return cummin_23(*this, skip_nulls, kinds); }

namespace {
Registry cummax_24(const Registry& self, bool skip_nulls, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::cummax",
       [=](const Catalog& c) { return c.cummax(skip_nulls); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.cummax(skip_nulls, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::cummax(bool skip_nulls) const { return cummax_24(*this, skip_nulls, std::nullopt); }
Registry Registry::cummax(bool skip_nulls, const Policy::Kinds& kinds) const { return cummax_24(*this, skip_nulls, kinds); }

namespace {
Registry scan_25(const Registry& self, pluss::table::ScanStatistic statistic, bool skip_nulls, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::scan",
       [=](const Catalog& c) { return c.scan(statistic, skip_nulls); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.scan(statistic, skip_nulls, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::scan(pluss::table::ScanStatistic statistic, bool skip_nulls) const { return scan_25(*this, statistic, skip_nulls, std::nullopt); }
Registry Registry::scan(pluss::table::ScanStatistic statistic, bool skip_nulls, const Policy::Kinds& kinds) const { return scan_25(*this, statistic, skip_nulls, kinds); }

namespace {
Registry rank_26(const Registry& self, pluss::table::RankTieRule ties, pluss::table::RankNullRule nulls, bool ascending, bool percentage, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::rank",
       [=](const Catalog& c) { return c.rank(ties, nulls, ascending, percentage); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.rank(ties, nulls, ascending, percentage, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::rank(pluss::table::RankTieRule ties, pluss::table::RankNullRule nulls, bool ascending, bool percentage) const { return rank_26(*this, ties, nulls, ascending, percentage, std::nullopt); }
Registry Registry::rank(pluss::table::RankTieRule ties, pluss::table::RankNullRule nulls, bool ascending, bool percentage, const Policy::Kinds& kinds) const { return rank_26(*this, ties, nulls, ascending, percentage, kinds); }

namespace {
Registry eq_27(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::eq",
       [=](const Catalog& c) { return c.eq(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.eq(other); },
       false, {}},
      kinds);
}
}  // namespace

Registry Registry::eq(double other) const { return eq_27(*this, other, std::nullopt); }

namespace {
Registry eq_28(const Registry& self, std::string_view other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::eq",
       [=](const Catalog& c) { return c.eq(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.eq(other); },
       false, {}},
      kinds);
}
}  // namespace

Registry Registry::eq(std::string_view other) const { return eq_28(*this, other, std::nullopt); }

namespace {
Registry ne_29(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::ne",
       [=](const Catalog& c) { return c.ne(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.ne(other); },
       false, {}},
      kinds);
}
}  // namespace

Registry Registry::ne(double other) const { return ne_29(*this, other, std::nullopt); }

namespace {
Registry ne_30(const Registry& self, std::string_view other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::ne",
       [=](const Catalog& c) { return c.ne(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.ne(other); },
       false, {}},
      kinds);
}
}  // namespace

Registry Registry::ne(std::string_view other) const { return ne_30(*this, other, std::nullopt); }

namespace {
Registry ge_31(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::ge",
       [=](const Catalog& c) { return c.ge(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.ge(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::ge(double other) const { return ge_31(*this, other, std::nullopt); }
Registry Registry::ge(double other, const Policy::Kinds& kinds) const { return ge_31(*this, other, kinds); }

namespace {
Registry ge_32(const Registry& self, std::string_view other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::ge",
       [=](const Catalog& c) { return c.ge(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.ge(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::ge(std::string_view other) const { return ge_32(*this, other, std::nullopt); }
Registry Registry::ge(std::string_view other, const Policy::Kinds& kinds) const { return ge_32(*this, other, kinds); }

namespace {
Registry le_33(const Registry& self, double other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::le",
       [=](const Catalog& c) { return c.le(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.le(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::le(double other) const { return le_33(*this, other, std::nullopt); }
Registry Registry::le(double other, const Policy::Kinds& kinds) const { return le_33(*this, other, kinds); }

namespace {
Registry le_34(const Registry& self, std::string_view other, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::le",
       [=](const Catalog& c) { return c.le(other); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.le(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::le(std::string_view other) const { return le_34(*this, other, std::nullopt); }
Registry Registry::le(std::string_view other, const Policy::Kinds& kinds) const { return le_34(*this, other, kinds); }

namespace {
Registry lt_35(const Registry& self, double other, bool strict, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::lt",
       [=](const Catalog& c) { return c.lt(other, strict); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return strict ? s.lt(other, kk) : s.le(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::lt(double other, bool strict) const { return lt_35(*this, other, strict, std::nullopt); }
Registry Registry::lt(double other, bool strict, const Policy::Kinds& kinds) const { return lt_35(*this, other, strict, kinds); }

namespace {
Registry lt_36(const Registry& self, std::string_view other, bool strict, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::lt",
       [=](const Catalog& c) { return c.lt(other, strict); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return strict ? s.lt(other, kk) : s.le(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::lt(std::string_view other, bool strict) const { return lt_36(*this, other, strict, std::nullopt); }
Registry Registry::lt(std::string_view other, bool strict, const Policy::Kinds& kinds) const { return lt_36(*this, other, strict, kinds); }

namespace {
Registry gt_37(const Registry& self, double other, bool strict, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::gt",
       [=](const Catalog& c) { return c.gt(other, strict); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return strict ? s.gt(other, kk) : s.ge(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::gt(double other, bool strict) const { return gt_37(*this, other, strict, std::nullopt); }
Registry Registry::gt(double other, bool strict, const Policy::Kinds& kinds) const { return gt_37(*this, other, strict, kinds); }

namespace {
Registry gt_38(const Registry& self, std::string_view other, bool strict, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::gt",
       [=](const Catalog& c) { return c.gt(other, strict); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return strict ? s.gt(other, kk) : s.ge(other, kk); },
       true, {}},
      kinds);
}
}  // namespace

Registry Registry::gt(std::string_view other, bool strict) const { return gt_38(*this, other, strict, std::nullopt); }
Registry Registry::gt(std::string_view other, bool strict, const Policy::Kinds& kinds) const { return gt_38(*this, other, strict, kinds); }

namespace {
Registry shift_39(const Registry& self, std::int64_t periods, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::shift",
       [=](const Catalog& c) { return c.shift(periods); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.shift(periods); },
       false, {}},
      kinds);
}
}  // namespace

Registry Registry::shift(std::int64_t periods) const { return shift_39(*this, periods, std::nullopt); }

namespace {
Registry ffill_40(const Registry& self, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::ffill",
       [=](const Catalog& c) { return c.ffill(); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.ffill(); },
       false, {}},
      kinds);
}
}  // namespace

Registry Registry::ffill() const { return ffill_40(*this, std::nullopt); }

namespace {
Registry bfill_41(const Registry& self, const std::optional<Policy::Kinds>& kinds) {
  
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::bfill",
       [=](const Catalog& c) { return c.bfill(); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.bfill(); },
       false, {}},
      kinds);
}
}  // namespace

Registry Registry::bfill() const { return bfill_41(*this, std::nullopt); }

namespace {
Registry interp_42(const Registry& self, pluss::msharp::RangeView::Of<std::string_view> fields, std::int64_t limit, const std::optional<Policy::Kinds>& kinds) {
  std::vector<std::string> only; for (const auto name : fields) only.emplace_back(name);
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::interp",
       [=](const Catalog& c) { return c.interp({}, limit); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.interp(limit, kk); },
       true, std::move(only)},
      kinds);
}
}  // namespace

Registry Registry::interp(pluss::msharp::RangeView::Of<std::string_view> fields, std::int64_t limit) const { return interp_42(*this, fields, limit, std::nullopt); }
Registry Registry::interp(pluss::msharp::RangeView::Of<std::string_view> fields, std::int64_t limit, const Policy::Kinds& kinds) const { return interp_42(*this, fields, limit, kinds); }

namespace {
Registry replace_43(const Registry& self, double from, double to, pluss::msharp::RangeView::Of<std::string_view> fields, const std::optional<Policy::Kinds>& kinds) {
  std::vector<std::string> only; for (const auto name : fields) only.emplace_back(name);
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::replace",
       [=](const Catalog& c) { return c.replace(from, to); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.replace(from, to, kk); },
       true, std::move(only)},
      kinds);
}
}  // namespace

Registry Registry::replace(double from, double to, pluss::msharp::RangeView::Of<std::string_view> fields) const { return replace_43(*this, from, to, fields, std::nullopt); }
Registry Registry::replace(double from, double to, pluss::msharp::RangeView::Of<std::string_view> fields, const Policy::Kinds& kinds) const { return replace_43(*this, from, to, fields, kinds); }

namespace {
Registry replace_44(const Registry& self, double from, pluss::null_t to, pluss::msharp::RangeView::Of<std::string_view> fields, const std::optional<Policy::Kinds>& kinds) {
  std::vector<std::string> only; for (const auto name : fields) only.emplace_back(name);
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::replace",
       [=](const Catalog& c) { return c.replace(from, to); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.replace(from, to, kk); },
       true, std::move(only)},
      kinds);
}
}  // namespace

Registry Registry::replace(double from, pluss::null_t to, pluss::msharp::RangeView::Of<std::string_view> fields) const { return replace_44(*this, from, to, fields, std::nullopt); }
Registry Registry::replace(double from, pluss::null_t to, pluss::msharp::RangeView::Of<std::string_view> fields, const Policy::Kinds& kinds) const { return replace_44(*this, from, to, fields, kinds); }

namespace {
Registry replace_45(const Registry& self, pluss::null_t from, double to, pluss::msharp::RangeView::Of<std::string_view> fields, const std::optional<Policy::Kinds>& kinds) {
  std::vector<std::string> only; for (const auto name : fields) only.emplace_back(name);
  return detail::RegistryAccess::fieldwise(
      self,
      {"Registry::replace",
       [=](const Catalog& c) { return c.replace(from, to); },
       [=](const Slot& s, const Policy::Kinds& kk) { (void)kk; return s.replace(from, to, kk); },
       true, std::move(only)},
      kinds);
}
}  // namespace

Registry Registry::replace(pluss::null_t from, double to, pluss::msharp::RangeView::Of<std::string_view> fields) const { return replace_45(*this, from, to, fields, std::nullopt); }
Registry Registry::replace(pluss::null_t from, double to, pluss::msharp::RangeView::Of<std::string_view> fields, const Policy::Kinds& kinds) const { return replace_45(*this, from, to, fields, kinds); }

// END generated: fieldwise

// -- fillnull: Catalog's rule for typed fields (a value fills the nulls of fields of its own kind, the others pass
// through); a field of mixed kinds takes it into every missing cell, whatever the other cells are.
namespace {
pluss::table::Shelf missing_mask(const Slot& s) { return s.isnull().tabelize(); }

Registry fill_missing(const Registry& self, std::string where, std::function<Catalog(const Catalog&)> typed,
                      std::function<Slot(const Slot&)> mixed) {
  return detail::RegistryAccess::fieldwise(
      self, {std::move(where), std::move(typed), [mixed](const Slot& s, const Policy::Kinds&) { return mixed(s); }, false, {}},
      std::nullopt);
}

// A slot of `n` copies of one cell, for the whole-cell put.
template <typename Value>
Slot copies(std::int64_t n, const Value& value) {
  return Slot(std::vector<SlotValue>(static_cast<std::size_t>(n), SlotValue(value)));
}
}  // namespace

Registry Registry::fillnull(double value) const {
  return fill_missing(*this, "Registry::fillnull", [=](const Catalog& c) { return c.fillnull(value); },
                      [=](const Slot& s) { return s.put(missing_mask(s), value); });
}
Registry Registry::fillnull(std::string_view value) const {
  const std::string text(value);
  return fill_missing(*this, "Registry::fillnull", [=](const Catalog& c) { return c.fillnull(std::string_view{text}); },
                      [=](const Slot& s) { return s.put(missing_mask(s), std::string_view{text}); });
}
Registry Registry::fillnull(const pluss::Timeline& value) const {
  return fill_missing(*this, "Registry::fillnull", [=](const Catalog& c) { return c.fillnull(value); },
                      [=](const Slot& s) { return s.put(missing_mask(s), copies(s.size(), value)); });
}
Registry Registry::fillnull(const pluss::Duration& value) const {
  return fill_missing(*this, "Registry::fillnull", [=](const Catalog& c) { return c.fillnull(value); },
                      [=](const Slot& s) { return s.put(missing_mask(s), copies(s.size(), value)); });
}
