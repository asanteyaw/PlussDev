// Catalog with Catalog (F4, decision D1).
//
// Keys match by name; a key on one side only is kept unchanged (left keys in
// order, then right-only keys). Within a matched pair, entries match by label
// when both streams are labelled, otherwise by position from the head. The
// default keeps absence: the result key holds the entries both sides have (an
// entry on one side only is absent from the result, not a null). A
// RaggedPolicy overrides this: absent = Null or Fill materializes the outer
// domain, domain = Shortest/Exact narrow or require it, alignment = Tail lines
// the streams up from their ends, alignment = Label requires labels.
// Each pair is aligned once (through the same plans as tabelize) and then runs
// the Shelf kernel, the one DataFrame uses per column.

namespace {

RaggedPolicy catalog_binary_default() {
  auto policy = RaggedPolicy::defaults(OpClass::Elementwise);
  policy.absent = RaggedAbsent::Skip;
  return policy;
}


struct AlignedPair {
  pluss::table::Shelf left;
  pluss::table::Shelf right;
  std::optional<pluss::table::Shelf> labels;
};

AlignedPair align_pair(const Stream& a, const Stream& b, const RaggedPolicy& policy, bool automatic,
                       std::string_view where) {
  policy.validate(where);
  PLUSS_CHECK(policy.domain != RaggedDomain::Anchor,
              std::string(where) + ": a pair of streams has no named stream to anchor on");
  PLUSS_CHECK(policy.absent == RaggedAbsent::Skip || policy.absent == RaggedAbsent::Null ||
                  policy.absent == RaggedAbsent::Fill || policy.absent == RaggedAbsent::Error,
              std::string(where) + ": absent must be Skip, Null, Fill or Error for Catalog-with-Catalog");
  const bool by_label = policy.alignment == RaggedAlignment::Label ||
                        (automatic && a.has_label() && b.has_label());
  if (policy.alignment == RaggedAlignment::Label)
    PLUSS_CHECK(a.has_label() && b.has_label(), std::string(where) + ": label alignment needs labelled streams");
  const bool keep_absent = policy.absent == RaggedAbsent::Skip || policy.domain == RaggedDomain::Shortest;
  if (policy.absent == RaggedAbsent::Error || policy.domain == RaggedDomain::Exact)
    PLUSS_CHECK(a.size() == b.size(), std::string(where) + ": the streams have different lengths (" +
                                          std::to_string(a.size()) + " and " + std::to_string(b.size()) + ")");

  if (by_label && keep_absent) {
    // Common ragged case: one stream's labels are the head or the tail of the
    // other's (the same rows, one stream shorter). The shared labels are then
    // that run: slice both, no label hashing.
    const auto& la = *a.label();
    const auto& lb = *b.label();
    // Compare the label payloads themselves (not label-aware Shelf ops).
    const auto run_of = [](const pluss::table::Shelf& longer, const pluss::table::Shelf& shorter, bool at_head) {
      if (shorter.size() > longer.size() || shorter.kind() != longer.kind()) return false;
      if (pluss::table::detail::has_mask(longer) || pluss::table::detail::has_mask(shorter)) return false;
      const auto n = shorter.size();
      if (n == 0) return true;
      if (at_head && n == longer.size() && pluss::table::detail::same_payload(longer, shorter)) return true;
      const auto start = at_head ? 0 : longer.size() - n;
      if (longer.kind() == pluss::table::ShelfKind::Series) {
        const auto piece = longer.as_series().slice(0, start, start + n);
        return piece.eq(shorter.as_series()).all().item<bool>();
      }
      const auto piece = pluss::table::detail::clear_labels(longer).slice(start, start + n);
      return piece.eq(pluss::table::detail::clear_labels(shorter)).all().to_int() != 0;
    };
    const bool a_longer = a.size() >= b.size();
    const auto& longer_labels = a_longer ? la : lb;
    const auto& shorter_labels = a_longer ? lb : la;
    for (const bool at_head : {true, false}) {
      if (!run_of(longer_labels, shorter_labels, at_head)) continue;
      const auto w = std::min(a.size(), b.size());
      const auto left = w == a.size() ? a : at_head ? a.head(w) : a.tail(w);
      const auto right = w == b.size() ? b : at_head ? b.head(w) : b.tail(w);
      return {left.clear_label().to_shelf(), right.clear_label().to_shelf(), *left.label()};
    }
  }

  if (by_label) {
    TabelizePolicy tp;
    tp.align = policy.domain == RaggedDomain::Exact ? Align::Strict : keep_absent ? Align::Inner : Align::Outer;
    tp.align_by = AlignBy::Label;
    if (policy.absent == RaggedAbsent::Fill && !keep_absent) {
      tp.fill = FillPolicy::Scalar;
      tp.fill_scalar = policy.fill;
    }
    const auto frame = Catalog(std::vector<std::pair<std::string, Stream>>{{"l", a}, {"r", b}}).tabelize(tp);
    return {frame.features("l"), frame.features("r"), frame.labels().values()};
  }

  const auto n = a.size(), m = b.size();
  const bool tail = policy.alignment == RaggedAlignment::Tail;
  if (keep_absent || n == m) {
    const auto w = std::min(n, m);
    const auto left = w == n ? a : tail ? a.tail(w) : a.head(w);
    const auto right = w == m ? b : tail ? b.tail(w) : b.head(w);
    std::optional<pluss::table::Shelf> labels;
    if (left.has_label()) labels = *left.label();
    return {left.clear_label().to_shelf(), right.clear_label().to_shelf(), labels};
  }
  PLUSS_CHECK(!tail, std::string(where) + ": tail alignment with absent = Null or Fill is not supported yet; "
                                          "use absent = Skip or head alignment");
  TabelizePolicy tp;
  tp.align = Align::Outer;
  tp.align_by = AlignBy::Pos;
  if (policy.absent == RaggedAbsent::Fill) {
    tp.fill = FillPolicy::Scalar;
    tp.fill_scalar = policy.fill;
  }
  const auto frame = Catalog(std::vector<std::pair<std::string, Stream>>{{"l", a.clear_label()}, {"r", b.clear_label()}})
                         .tabelize(tp);
  return {frame.features("l"), frame.features("r"), std::nullopt};
}

}  // namespace

namespace detail {
RaggedPolicy binary_default_policy() { return catalog_binary_default(); }
AlignedStreams align_streams(const Stream& a, const Stream& b, const RaggedPolicy& policy, bool automatic,
                             std::string_view where) {
  auto pair = align_pair(a, b, policy, automatic, where);
  return {std::move(pair.left), std::move(pair.right), std::move(pair.labels)};
}
}  // namespace detail

namespace {

template <typename Op>
Catalog catalog_binary(const Catalog& lhs, const Catalog& rhs, const RaggedPolicy& passed, bool automatic,
                       std::string_view where, Op&& op) {
  PLUSS_CHECK(lhs.defined() && rhs.defined(), std::string(where) + ": undefined catalog");
  // No policy passed: the left Catalog's carried policy, applied literally.
  const auto carried = automatic ? lhs.ragged() : std::nullopt;
  const RaggedPolicy& policy = carried ? *carried : passed;
  if (carried) automatic = false;
  // Each matched pair of keys is independent work: run side by side when that pays (common/FanOut.h). An error is
  // collected, not thrown inside the loop, so the first key's, in key order, is raised the same either way.
  const auto& names = lhs.keys();
  struct Outcome {
    std::optional<Stream> stream;
    std::string error;
  };
  std::vector<Outcome> outcomes(names.size());
  std::int64_t total = 0, biggest = 0, shared = 0;
  for (const auto& key : names) {
    if (!rhs.contains(key)) continue;
    const auto cells = lhs.keys(key).size();
    ++shared;
    total += cells;
    biggest = std::max(biggest, cells);
  }
  const auto run = [&](std::int64_t i) {
    const auto& key = names[static_cast<std::size_t>(i)];
    auto& outcome = outcomes[static_cast<std::size_t>(i)];
    try {
      const auto left = lhs.keys(key);
      if (!rhs.contains(key)) {
        outcome.stream = left;
        return;
      }
      // A fill per key: this key's own value, else the one value for every key.
      RaggedPolicy keyed = policy;
      if (keyed.absent == RaggedAbsent::Fill) {
        if (const auto it = keyed.fills.find(key); it != keyed.fills.end()) keyed.fill = it->second;
        PLUSS_CHECK(keyed.fill.has_value(), std::string(where) + ": key '" + key + "' has no fill value; give it one in fills");
        keyed.fills.clear();
      }
      const auto pair = align_pair(left, rhs.keys(key), keyed, automatic, where);
      auto result = Stream::from_shelf(pluss::table::detail::has_labels(pair.left)
                                           ? pluss::table::detail::clear_labels(op(pair.left, pair.right))
                                           : op(pair.left, pair.right));
      if (pair.labels.has_value()) result = result.with_label(*pair.labels);
      outcome.stream = std::move(result);
    } catch (const pluss::Error& e) {
      outcome.error = e.message();
    }
  };
  const auto n = static_cast<std::int64_t>(names.size());
  if (pluss::mic::fan_out_worth(shared, total, biggest)) pluss::tils::parfor(n, run);
  else for (std::int64_t i = 0; i < n; ++i) run(i);
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(lhs.keys().size() + rhs.keys().size());
  for (std::size_t i = 0; i < names.size(); ++i) {
    if (!outcomes[i].error.empty()) PLUSS_FAIL(outcomes[i].error);
    out.emplace_back(names[i], std::move(*outcomes[i].stream));
  }
  for (const auto& key : rhs.keys())
    if (!lhs.contains(key)) out.emplace_back(key, rhs.keys(key));
  return carry_policy(Catalog(std::move(out)), lhs);
}

} // namespace

#define PLUSS_CATALOG_BINARY(method)                                                                 \
  Catalog Catalog::method(const Catalog& other) const {                                              \
    return catalog_binary(*this, other, catalog_binary_default(), true, "Catalog::" #method,         \
                          [](const pluss::table::Shelf& a, const pluss::table::Shelf& b) { return a.method(b); }); \
  }                                                                                                  \
  Catalog Catalog::method(const Catalog& other, const RaggedPolicy& policy) const {                  \
    return catalog_binary(*this, other, policy, false, "Catalog::" #method,                          \
                          [](const pluss::table::Shelf& a, const pluss::table::Shelf& b) { return a.method(b); }); \
  }
PLUSS_CATALOG_BINARY(add)
PLUSS_CATALOG_BINARY(sub)
PLUSS_CATALOG_BINARY(mul)
PLUSS_CATALOG_BINARY(div)
PLUSS_CATALOG_BINARY(truediv)
PLUSS_CATALOG_BINARY(floordiv)
PLUSS_CATALOG_BINARY(mod)
PLUSS_CATALOG_BINARY(pow)
PLUSS_CATALOG_BINARY(eq)
PLUSS_CATALOG_BINARY(ne)
PLUSS_CATALOG_BINARY(le)
PLUSS_CATALOG_BINARY(ge)
#undef PLUSS_CATALOG_BINARY

Catalog Catalog::lt(const Catalog& other, bool strict) const {
  return strict ? catalog_binary(*this, other, catalog_binary_default(), true, "Catalog::lt",
                                 [](const pluss::table::Shelf& a, const pluss::table::Shelf& b) { return a.lt(b); })
                : le(other);
}
Catalog Catalog::lt(const Catalog& other, const RaggedPolicy& policy, bool strict) const {
  return strict ? catalog_binary(*this, other, policy, false, "Catalog::lt",
                                 [](const pluss::table::Shelf& a, const pluss::table::Shelf& b) { return a.lt(b); })
                : le(other, policy);
}
Catalog Catalog::gt(const Catalog& other, bool strict) const {
  return strict ? catalog_binary(*this, other, catalog_binary_default(), true, "Catalog::gt",
                                 [](const pluss::table::Shelf& a, const pluss::table::Shelf& b) { return a.gt(b); })
                : ge(other);
}
Catalog Catalog::gt(const Catalog& other, const RaggedPolicy& policy, bool strict) const {
  return strict ? catalog_binary(*this, other, policy, false, "Catalog::gt",
                                 [](const pluss::table::Shelf& a, const pluss::table::Shelf& b) { return a.gt(b); })
                : ge(other, policy);
}

Catalog Catalog::compare(const Catalog& other) const { return ne(other); }
Catalog Catalog::compare(const Catalog& other, const RaggedPolicy& policy) const { return ne(other, policy); }

#define PLUSS_CATALOG_LOGIC(method)                                                                  \
  Catalog Catalog::method(const Catalog& other) const {                                              \
    return catalog_binary(*this, other, catalog_binary_default(), true, "Catalog::" #method,         \
                          [](const pluss::table::Shelf& a, const pluss::table::Shelf& b) { return a.method(b); }); \
  }                                                                                                  \
  Catalog Catalog::method(const Catalog& other, const RaggedPolicy& policy) const {                  \
    return catalog_binary(*this, other, policy, false, "Catalog::" #method,                          \
                          [](const pluss::table::Shelf& a, const pluss::table::Shelf& b) { return a.method(b); }); \
  }
PLUSS_CATALOG_LOGIC(land)
PLUSS_CATALOG_LOGIC(rand)
PLUSS_CATALOG_LOGIC(lor)
PLUSS_CATALOG_LOGIC(ror)
PLUSS_CATALOG_LOGIC(lxor)
PLUSS_CATALOG_LOGIC(rxor)
#undef PLUSS_CATALOG_LOGIC

// A matrix product needs rectangles: both catalogs must tabelize strictly.
Catalog Catalog::matmul(const Catalog& other) const {
  TabelizePolicy strict;
  strict.align = Align::Strict;
  return tabelize(strict).matmul(other.tabelize(strict)).kindelize();
}

// Each key of this catalog keeps its entries; where the other catalog has the
// same key and a matching entry (label, else position from the head), its
// value replaces this one (overwrite) or fills this one's null (no overwrite),
// exactly as DataFrame::update decides per column.
Catalog Catalog::update(const Catalog& other, bool overwrite) const {
  PLUSS_CHECK(defined() && other.defined(), "Catalog::update: undefined catalog");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(keys().size());
  for (const auto& key : keys()) {
    const auto mine = this->keys(key);
    if (!other.contains(key)) {
      out.emplace_back(key, mine);
      continue;
    }
    const auto theirs = other.keys(key);
    TabelizePolicy tp;
    tp.align = Align::Left;
    tp.anchor = std::string("s");
    tp.align_by = (mine.has_label() && theirs.has_label()) ? AlignBy::Label : AlignBy::Pos;
    const auto frame = Catalog(std::vector<std::pair<std::string, Stream>>{
                                   {"s", tp.align_by == AlignBy::Pos ? mine.clear_label() : mine},
                                   {"o", tp.align_by == AlignBy::Pos ? theirs.clear_label() : theirs}})
                           .tabelize(tp);
    const auto labels = frame.labels().values();
    const auto base = pluss::table::DataFrame({{key, frame.features("s")}}, labels);
    const auto incoming = pluss::table::DataFrame({{key, frame.features("o")}}, labels);
    auto updated = Stream::from_shelf(pluss::table::detail::clear_labels(base.update(incoming, overwrite).features(key)));
    if (mine.has_label()) updated = updated.with_label(*mine.label());
    out.emplace_back(key, std::move(updated));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}

namespace {
pluss::table::DataFrame catalog_key_frame(const std::string& key, const Stream& stream) {
  return Catalog(std::vector<std::pair<std::string, Stream>>{{key, stream}}).tabelize();
}
} // namespace

// Same keys in the same order, and each key's stream equal (values, nulls,
// labels), compared as DataFrame::equals compares a column.
bool Catalog::equals(const Catalog& other) const {
  PLUSS_CHECK(defined() && other.defined(), "Catalog::equals: undefined catalog");
  if (keys() != other.keys()) return false;
  for (const auto& key : keys())
    if (!catalog_key_frame(key, this->keys(key)).equals(catalog_key_frame(key, other.keys(key)))) return false;
  return true;
}

bool Catalog::equals(const Catalog& other, double atol, double rtol) const {
  PLUSS_CHECK(defined() && other.defined(), "Catalog::equals: undefined catalog");
  if (keys() != other.keys()) return false;
  for (const auto& key : keys())
    if (!catalog_key_frame(key, this->keys(key)).equals(catalog_key_frame(key, other.keys(key)), atol, rtol))
      return false;
  return true;
}

// This catalog's keys in the other catalog's key order (the same set of keys
// is required); a key whose streams are both labelled is aligned to the other
// key's labels, as DataFrame::conform aligns its case labels.
Catalog Catalog::conform(const Catalog& other) const {
  PLUSS_CHECK(defined() && other.defined(), "Catalog::conform: undefined catalog");
  PLUSS_CHECK(other.keys().size() == keys().size(), "Catalog::conform: both catalogs must have the same number of keys");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(keys().size());
  for (const auto& key : other.keys()) {
    PLUSS_CHECK(contains(key), "Catalog::conform: missing key '" + key + "'");
    auto stream = this->keys(key);
    const auto target = other.keys(key);
    if (stream.has_label() && target.has_label()) stream = stream.lbl().align(*target.label());
    out.emplace_back(key, std::move(stream));
  }
  return carry_policy(Catalog(std::move(out)), *this);
}
