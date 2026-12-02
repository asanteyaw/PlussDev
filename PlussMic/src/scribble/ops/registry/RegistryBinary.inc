// R4: operations between two registries (docs/REGISTRY_PARITY_PLAN.md), Catalog's decision D1 for fields. The block
// between the markers is generated from one table by tools/gen_registry_binary.py (edit the table, not the block);
// detail::RegistryAccess::binary does the matching and aligning, once.

using pluss::kindle::Catalog;
using Ragged = pluss::mic::Policy::Ragged;

// BEGIN generated: binary (tools/gen_registry_binary.py)
namespace {
Registry add_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::add",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.add(r, *p) : l.add(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.add(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::add(const Registry& other) const { return add_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::add(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return add_impl(*this, other, policy, std::nullopt); }
Registry Registry::add(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return add_impl(*this, other, policy, kinds); }

namespace {
Registry sub_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::sub",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.sub(r, *p) : l.sub(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.sub(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::sub(const Registry& other) const { return sub_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::sub(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return sub_impl(*this, other, policy, std::nullopt); }
Registry Registry::sub(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return sub_impl(*this, other, policy, kinds); }

namespace {
Registry mul_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::mul",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.mul(r, *p) : l.mul(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.mul(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::mul(const Registry& other) const { return mul_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::mul(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return mul_impl(*this, other, policy, std::nullopt); }
Registry Registry::mul(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return mul_impl(*this, other, policy, kinds); }

namespace {
Registry div_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::div",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.div(r, *p) : l.div(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.div(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::div(const Registry& other) const { return div_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::div(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return div_impl(*this, other, policy, std::nullopt); }
Registry Registry::div(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return div_impl(*this, other, policy, kinds); }

namespace {
Registry truediv_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::truediv",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.truediv(r, *p) : l.truediv(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.truediv(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::truediv(const Registry& other) const { return truediv_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::truediv(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return truediv_impl(*this, other, policy, std::nullopt); }
Registry Registry::truediv(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return truediv_impl(*this, other, policy, kinds); }

namespace {
Registry floordiv_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::floordiv",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.floordiv(r, *p) : l.floordiv(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.floordiv(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::floordiv(const Registry& other) const { return floordiv_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::floordiv(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return floordiv_impl(*this, other, policy, std::nullopt); }
Registry Registry::floordiv(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return floordiv_impl(*this, other, policy, kinds); }

namespace {
Registry mod_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::mod",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.mod(r, *p) : l.mod(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.mod(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::mod(const Registry& other) const { return mod_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::mod(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return mod_impl(*this, other, policy, std::nullopt); }
Registry Registry::mod(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return mod_impl(*this, other, policy, kinds); }

namespace {
Registry pow_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::pow",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.pow(r, *p) : l.pow(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.pow(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::pow(const Registry& other) const { return pow_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::pow(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return pow_impl(*this, other, policy, std::nullopt); }
Registry Registry::pow(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return pow_impl(*this, other, policy, kinds); }

namespace {
Registry le_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::le",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.le(r, *p) : l.le(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.le(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::le(const Registry& other) const { return le_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::le(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return le_impl(*this, other, policy, std::nullopt); }
Registry Registry::le(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return le_impl(*this, other, policy, kinds); }

namespace {
Registry ge_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::ge",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.ge(r, *p) : l.ge(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.ge(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::ge(const Registry& other) const { return ge_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::ge(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return ge_impl(*this, other, policy, std::nullopt); }
Registry Registry::ge(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return ge_impl(*this, other, policy, kinds); }

namespace {
Registry lt_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds, bool strict) {
  return detail::RegistryAccess::binary(self, other, {"Registry::lt",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.lt(r, *p, strict) : l.lt(r, strict); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return strict ? a.lt(b, kk) : a.le(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::lt(const Registry& other, bool strict) const { return lt_impl(*this, other, std::nullopt, std::nullopt, strict); }
Registry Registry::lt(const Registry& other, const pluss::mic::Policy::Ragged& policy, bool strict) const { return lt_impl(*this, other, policy, std::nullopt, strict); }
Registry Registry::lt(const Registry& other, const pluss::mic::Policy::Ragged& policy, bool strict, const Policy::Kinds& kinds) const { return lt_impl(*this, other, policy, kinds, strict); }

namespace {
Registry gt_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds, bool strict) {
  return detail::RegistryAccess::binary(self, other, {"Registry::gt",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.gt(r, *p, strict) : l.gt(r, strict); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return strict ? a.gt(b, kk) : a.ge(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::gt(const Registry& other, bool strict) const { return gt_impl(*this, other, std::nullopt, std::nullopt, strict); }
Registry Registry::gt(const Registry& other, const pluss::mic::Policy::Ragged& policy, bool strict) const { return gt_impl(*this, other, policy, std::nullopt, strict); }
Registry Registry::gt(const Registry& other, const pluss::mic::Policy::Ragged& policy, bool strict, const Policy::Kinds& kinds) const { return gt_impl(*this, other, policy, kinds, strict); }

namespace {
Registry eq_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::eq",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.eq(r, *p) : l.eq(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.eq(b); }, false},
      policy, kinds);
}
}  // namespace
Registry Registry::eq(const Registry& other) const { return eq_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::eq(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return eq_impl(*this, other, policy, std::nullopt); }

namespace {
Registry ne_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::ne",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.ne(r, *p) : l.ne(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.ne(b); }, false},
      policy, kinds);
}
}  // namespace
Registry Registry::ne(const Registry& other) const { return ne_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::ne(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return ne_impl(*this, other, policy, std::nullopt); }

namespace {
Registry land_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::land",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.land(r, *p) : l.land(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.land(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::land(const Registry& other) const { return land_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::land(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return land_impl(*this, other, policy, std::nullopt); }
Registry Registry::land(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return land_impl(*this, other, policy, kinds); }
Registry Registry::land(const Registry& other, const Policy::Kinds& kinds) const { return land_impl(*this, other, std::nullopt, kinds); }

namespace {
Registry rand_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::rand",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.rand(r, *p) : l.rand(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.rand(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::rand(const Registry& other) const { return rand_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::rand(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return rand_impl(*this, other, policy, std::nullopt); }
Registry Registry::rand(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return rand_impl(*this, other, policy, kinds); }
Registry Registry::rand(const Registry& other, const Policy::Kinds& kinds) const { return rand_impl(*this, other, std::nullopt, kinds); }

namespace {
Registry lor_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::lor",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.lor(r, *p) : l.lor(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.lor(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::lor(const Registry& other) const { return lor_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::lor(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return lor_impl(*this, other, policy, std::nullopt); }
Registry Registry::lor(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return lor_impl(*this, other, policy, kinds); }
Registry Registry::lor(const Registry& other, const Policy::Kinds& kinds) const { return lor_impl(*this, other, std::nullopt, kinds); }

namespace {
Registry ror_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::ror",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.ror(r, *p) : l.ror(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.ror(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::ror(const Registry& other) const { return ror_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::ror(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return ror_impl(*this, other, policy, std::nullopt); }
Registry Registry::ror(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return ror_impl(*this, other, policy, kinds); }
Registry Registry::ror(const Registry& other, const Policy::Kinds& kinds) const { return ror_impl(*this, other, std::nullopt, kinds); }

namespace {
Registry lxor_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::lxor",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.lxor(r, *p) : l.lxor(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.lxor(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::lxor(const Registry& other) const { return lxor_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::lxor(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return lxor_impl(*this, other, policy, std::nullopt); }
Registry Registry::lxor(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return lxor_impl(*this, other, policy, kinds); }
Registry Registry::lxor(const Registry& other, const Policy::Kinds& kinds) const { return lxor_impl(*this, other, std::nullopt, kinds); }

namespace {
Registry rxor_impl(const Registry& self, const Registry& other, const std::optional<pluss::mic::Policy::Ragged>& policy, const std::optional<Policy::Kinds>& kinds) {
  return detail::RegistryAccess::binary(self, other, {"Registry::rxor",
      [=](const Catalog& l, const Catalog& r, const std::optional<pluss::mic::Policy::Ragged>& p) { return p ? l.rxor(r, *p) : l.rxor(r); },
      [=](const Slot& a, const Slot& b, const Policy::Kinds& kk) { (void)kk; return a.rxor(b, kk); }, true},
      policy, kinds);
}
}  // namespace
Registry Registry::rxor(const Registry& other) const { return rxor_impl(*this, other, std::nullopt, std::nullopt); }
Registry Registry::rxor(const Registry& other, const pluss::mic::Policy::Ragged& policy) const { return rxor_impl(*this, other, policy, std::nullopt); }
Registry Registry::rxor(const Registry& other, const pluss::mic::Policy::Ragged& policy, const Policy::Kinds& kinds) const { return rxor_impl(*this, other, policy, kinds); }
Registry Registry::rxor(const Registry& other, const Policy::Kinds& kinds) const { return rxor_impl(*this, other, std::nullopt, kinds); }

// END generated: binary

// Same fields in the same order, and each field equal state for state: kind, cells (a missing cell equals a missing
// cell, another kind is not equal) and state labels. NaN is not equal to itself, as in eq.
namespace {
bool same_cells(const Slot& a, const Slot& b) {
  if (a.size() != b.size() || a.kind() != b.kind()) return false;
  if (a.size() == 0) return true;
  if (a.isnull().eq(b.isnull()).all(false).to_int() == 0) return false;  // the same cells are missing
  return a.eq(b).all(true).to_int() != 0;                                 // and the others are equal
}
}  // namespace

bool Registry::equals(const Registry& other) const {
  PLUSS_CHECK(defined() && other.defined(), "Registry::equals: undefined registry");
  if (fields() != other.fields()) return false;
  const auto mine = detail::RegistryAccess::fields(*this);
  const auto theirs = detail::RegistryAccess::fields(other);
  for (std::size_t i = 0; i < mine.size(); ++i) {
    if (!same_cells(mine[i].slot, theirs[i].slot)) return false;
    if (mine[i].label.has_value() != theirs[i].label.has_value()) return false;
    if (mine[i].label && !same_cells(Slot::from_shelf(*mine[i].label), Slot::from_shelf(*theirs[i].label))) return false;
  }
  return true;
}
