namespace {

CatalogReduceOptions with_reduce_axis(CatalogReduceOptions options, Axis axis) {
  options.axis = axis;
  return options;
}

Stream reduce_recordwise(const Catalog& catalog,
                         const std::function<StreamValue(const Stream&)>& reducer) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  PLUSS_CHECK(static_cast<bool>(reducer), "Catalog reduction: reducer is empty");
  std::vector<double> values;
  std::vector<double> valid;
  values.reserve(static_cast<std::size_t>(catalog.nkeys()));
  valid.reserve(static_cast<std::size_t>(catalog.nkeys()));
  for (const auto& key : catalog.keys()) {
    const auto& input = catalog.keys(key);
    PLUSS_CHECK(input.kind() == StreamKind::Series,
                "Catalog reduction: key '" + key + "' must contain numeric values");
    const auto result = reducer(input);
    const auto& scalar = result.stream();
    const bool present = !detail::has_mask(scalar) ||
                         detail::validity_mask(scalar)->host<bool>()[0];
    values.push_back(present ? result.to_dbl() : 0.0);
    valid.push_back(present ? 1.0 : 0.0);
  }
  const auto size = static_cast<std::int64_t>(values.size());
  std::optional<pluss::Series> mask;
  if (std::find(valid.begin(), valid.end(), 0.0) != valid.end()) {
    mask = pluss::make_series(std::move(valid), {size}).to(pluss::codem::ScalarType::Bool);
  }
  return Stream(pluss::make_series(std::move(values), {size}), std::move(mask),
                pluss::table::Shelf(pluss::make_note(catalog.keys())));
}

// The options a cross-key reduction runs with: options.ragged when set, else
// the Catalog's carried policy when the options are the defaults, else the
// options as given. absent Error and loss Error are checked here.
CatalogReduceOptions effective_reduce_options(const Catalog& catalog, const CatalogReduceOptions& given) {
  const CatalogReduceOptions defaults{.axis = given.axis, .unbiased = given.unbiased};
  const bool untouched = given.align == defaults.align && given.align_by == defaults.align_by &&
                         given.skipnull == defaults.skipnull && !given.fill_scalar.has_value() &&
                         given.ended == defaults.ended && given.anchor == defaults.anchor &&
                         given.min_streams == defaults.min_streams;
  std::optional<RaggedPolicy> policy = given.ragged;
  if (!policy && untouched && given.axis == Axis::Key) policy = catalog.ragged();
  if (!policy) return given;
  if (policy->absent == RaggedAbsent::Error || (policy->loss == RaggedLoss::Error && policy->domain != RaggedDomain::Longest)) {
    std::optional<std::int64_t> length;
    for (const auto& key : catalog.keys()) {
      const auto n = catalog.keys(key).size();
      PLUSS_CHECK(!length || *length == n, "Catalog reduction: keys differ in length (" +
                                                std::string(policy->absent == RaggedAbsent::Error ? "absent" : "loss") +
                                                " Error)");
      length = n;
    }
  }
  return from_ragged(*policy, given);
}

TabelizePolicy reduce_tabelize_policy(const CatalogReduceOptions& options) {
  TabelizePolicy policy;
  policy.align = options.align;
  policy.align_by = options.align_by;
  policy.fill = options.fill_scalar.has_value() ? FillPolicy::Scalar : FillPolicy::Null;
  policy.fill_scalar = options.fill_scalar;
  return policy;
}

void require_series_streams(const Catalog& catalog, std::string_view where) {
  for (const auto& key : catalog.keys()) {
    PLUSS_CHECK(catalog.keys(key).kind() == StreamKind::Series,
                std::string(where) + ": key '" + key + "' must be a Series stream for cross-key reduction");
  }
}


// ---------------------------------------------------------------------------
// Jagged cross-key reduction: reduce position i over the streams that have a
// value there. One pass over each stream, no padded copy; positions are
// processed in cache-sized blocks (the accumulators for a block stay hot while
// every stream is swept) and blocks run in parallel for large inputs.
// ---------------------------------------------------------------------------

enum class JaggedOp { Sum, Mean, Min, Max, Var, Std, Count };

struct JaggedColumn {
  ColumnView<double> values;  // zero-copy when the stream already is contiguous Float64 on the CPU
  std::vector<std::uint8_t> valid;  // 1 = usable (in range, non-null, non-NaN)
  std::int64_t size{0};
};

JaggedColumn load_jagged_column(const Stream& stream) {
  JaggedColumn col;
  col.values = ColumnView<double>(stream.as_series(), pluss::codem::ScalarType::Float64);
  col.size = static_cast<std::int64_t>(col.values.size());
  col.valid.assign(col.values.size(), 1);
  if (pluss::kindle::detail::has_mask(stream)) {
    const auto mask = pluss::kindle::detail::validity_mask(stream)->host<bool>();
    for (std::size_t j = 0; j < mask.size() && j < col.valid.size(); ++j) col.valid[j] = mask[j] ? 1 : 0;
  }
  // Only the validity mask says a cell is missing; a NaN is a value and takes part in the reduction (it propagates).
  return col;
}

// Cross-key reductions are decided by a RaggedPolicy (OpClass::Reduce defaults).
// The jagged kernel handles every domain (Longest, Shortest, Exact) and both
// head and tail alignment without padding; label alignment and a fill value
// need the padding path (tabelize) and are routed there.
bool jagged_applicable(const CatalogReduceOptions& options) {
  const bool custom = options.ended != RaggedEnd::Skip || options.anchor != RaggedAnchor::Head ||
                      options.min_streams != 1;
  PLUSS_CHECK(options.min_streams >= 1, "Catalog reduction: min_streams must be >= 1");
  if (options.axis != Axis::Key) {
    PLUSS_CHECK(!custom, "Catalog reduction: ended, anchor and min_streams apply only to Axis::Key");
    return false;
  }
  const bool native = (options.align == Align::Outer || options.align == Align::Inner ||
                       options.align == Align::Strict) &&
                      options.align_by == AlignBy::Pos && !options.fill_scalar.has_value();
  PLUSS_CHECK(native || !custom,
              "Catalog reduction: ended, anchor and min_streams require Align::Outer/Inner/Strict, "
              "AlignBy::Pos and no fill_scalar");
  return native;
}

// Several reductions over the same catalog in ONE pass: the columns are loaded
// once, the layout is computed once, and every index is visited once while the
// accumulators it needs (sum, count, min, max, squared deviations) stay hot.
// `ops` may repeat nothing and must be non-empty; results come back in order.
std::vector<Stream> jagged_reduce_many(const Catalog& catalog, const std::vector<JaggedOp>& ops,
                                       const CatalogReduceOptions& options) {
  constexpr std::int64_t kBlock = 8192;  // positions per block: acc arrays stay in L1/L2
  PLUSS_CHECK(!ops.empty(), "Catalog::reduce: no reductions requested");
  const auto policy = to_ragged(options);
  const auto layout = RaggedLayout::of(catalog, policy, "Catalog reduction");

  bool need_sum = false, need_min = false, need_max = false, need_ss = false;
  for (const auto op : ops) {
    need_sum = need_sum || op == JaggedOp::Sum || op == JaggedOp::Mean || op == JaggedOp::Var ||
               op == JaggedOp::Std;
    need_min = need_min || op == JaggedOp::Min;
    need_max = need_max || op == JaggedOp::Max;
    need_ss = need_ss || op == JaggedOp::Var || op == JaggedOp::Std;
  }

  // Columns are independent: load them in parallel (conversion + mask scan).
  std::vector<Stream> inputs;
  inputs.reserve(static_cast<std::size_t>(catalog.nkeys()));
  for (const auto& key : catalog.keys()) inputs.push_back(catalog.keys(key));
  std::vector<JaggedColumn> cols(inputs.size());
  pluss::msharp::parallel_for(0, static_cast<std::int64_t>(inputs.size()), 1,
                              [&](std::int64_t a, std::int64_t b) {
    for (std::int64_t c = a; c < b; ++c) cols[static_cast<std::size_t>(c)] = load_jagged_column(inputs[static_cast<std::size_t>(c)]);
  });
  const std::int64_t width = layout.domain();
  const auto n = static_cast<std::size_t>(width);
  const auto nstreams = static_cast<std::int64_t>(cols.size());

  // Stream c covers result indices [rel[c], rel[c] + size): its first record
  // sits `rel[c]` past the start of the window (negative when the window starts
  // inside the stream).
  std::vector<std::int64_t> rel(cols.size());
  for (std::size_t c = 0; c < cols.size(); ++c) rel[c] = layout.offset[c] - layout.window_begin;

  std::vector<double> sum, mn, mx, ss, cnt(n, 0.0);
  if (need_sum) sum.assign(n, 0.0);
  if (need_min) mn.assign(n, std::numeric_limits<double>::infinity());
  if (need_max) mx.assign(n, -std::numeric_limits<double>::infinity());
  if (need_ss) ss.assign(n, 0.0);
  std::vector<std::uint8_t> poison;
  const bool propagate_nulls = policy.nulls == RaggedNulls::Propagate;
  if (propagate_nulls) poison.assign(n, 0);

  const std::int64_t work = width * nstreams;
  const std::int64_t grain = work >= (1 << 18) ? kBlock : width + 1;  // serial when small

  // One sweep of a stream's slice [lo, hi); the flags are compile-time so each
  // combination is a tight loop the compiler can vectorize.
  auto sweep = [&](auto sum_tag, auto min_tag, auto max_tag, const JaggedColumn& col, std::int64_t off,
                   std::int64_t lo, std::int64_t hi) {
    constexpr bool S = decltype(sum_tag)::value, Mn = decltype(min_tag)::value, Mx = decltype(max_tag)::value;
    const double* x = col.values.data();
    const std::uint8_t* ok = col.valid.data();
    double* C = cnt.data();
    double* Sm = need_sum ? sum.data() : nullptr;
    double* Lo = need_min ? mn.data() : nullptr;
    double* Hi = need_max ? mx.data() : nullptr;
    for (std::int64_t j = lo; j < hi; ++j) {
      const std::int64_t i = j - off;
      if constexpr (S) Sm[j] += ok[i] ? x[i] : 0.0;
      if constexpr (Mn) Lo[j] = ok[i] ? std::min(Lo[j], x[i]) : Lo[j];
      if constexpr (Mx) Hi[j] = ok[i] ? std::max(Hi[j], x[i]) : Hi[j];
      C[j] += ok[i];
    }
  };
  using T = std::true_type;
  using F = std::false_type;
  auto pick = [](bool v, auto&& f) {
    if (v) f(T{});
    else f(F{});
  };

  pluss::msharp::parallel_for(0, width, grain, [&](std::int64_t a, std::int64_t b) {
    for (std::size_t c = 0; c < cols.size(); ++c) {
      const auto& col = cols[c];
      const std::int64_t off = rel[c];
      const std::int64_t lo = std::max(a, off);
      const std::int64_t hi = std::min(b, off + col.size);
      if (lo >= hi) continue;
      pick(need_sum, [&](auto st) {
        pick(need_min, [&](auto mt) {
          pick(need_max, [&](auto xt) { sweep(st, mt, xt, col, off, lo, hi); });
        });
      });
      if (propagate_nulls) {
        for (std::int64_t j = lo; j < hi; ++j) {
          poison[static_cast<std::size_t>(j)] |= static_cast<std::uint8_t>(!col.valid[static_cast<std::size_t>(j - off)]);
        }
      }
    }
  });

  if (need_ss) {
    pluss::msharp::parallel_for(0, width, grain, [&](std::int64_t a, std::int64_t b) {
      for (std::size_t c = 0; c < cols.size(); ++c) {
        const auto& col = cols[c];
        const std::int64_t off = rel[c];
        const std::int64_t lo = std::max(a, off);
        const std::int64_t hi = std::min(b, off + col.size);
        const double* x = col.values.data();
        const std::uint8_t* ok = col.valid.data();
        for (std::int64_t j = lo; j < hi; ++j) {
          const std::int64_t i = j - off;
          const auto u = static_cast<std::size_t>(j);
          const double mean = cnt[u] > 0.0 ? sum[u] / cnt[u] : 0.0;
          const double d = ok[i] ? x[i] - mean : 0.0;
          ss[u] += d * d;
        }
      }
    });
  }

  // How many streams reach each index (finished streams don't).
  std::vector<std::int64_t> present;
  const bool absent_nulls = policy.absent == RaggedAbsent::Null;
  if (absent_nulls) present = layout.presence();

  const double ddof = options.unbiased ? 1.0 : 0.0;
  const auto need = static_cast<double>(policy.min_support);

  // Positions that fail the policy (too few contributors, a null under
  // Propagate, a finished stream under absent=Null) are shared by all ops.
  std::vector<std::uint8_t> base_ok(n, 1);
  for (std::size_t j = 0; j < n; ++j) {
    bool ok = cnt[j] >= need;
    if (propagate_nulls && poison[j]) ok = false;
    if (absent_nulls && present[j] != nstreams) ok = false;
    base_ok[j] = ok ? 1 : 0;
  }

  std::vector<Stream> results;
  results.reserve(ops.size());
  for (const auto op : ops) {
    std::vector<double> out(n, 0.0);
    std::vector<double> valid_out(n, 1.0);
    bool any_invalid = false;
    for (std::size_t j = 0; j < n; ++j) {
      bool ok = base_ok[j] != 0;
      double v = 0.0;
      switch (op) {
        case JaggedOp::Sum: v = sum[j]; break;
        case JaggedOp::Mean: v = ok ? sum[j] / cnt[j] : 0.0; break;
        case JaggedOp::Min: v = mn[j]; break;
        case JaggedOp::Max: v = mx[j]; break;
        case JaggedOp::Count: v = cnt[j]; break;
        case JaggedOp::Var:
        case JaggedOp::Std: {
          ok = ok && cnt[j] - ddof > 0.0;
          const double var = ok ? ss[j] / (cnt[j] - ddof) : 0.0;
          v = op == JaggedOp::Std ? std::sqrt(var) : var;
          break;
        }
      }
      // Count is a fact about the data, not a statistic: it is defined everywhere.
      if (op == JaggedOp::Count) ok = true;
      out[j] = ok ? v : 0.0;
      valid_out[j] = ok ? 1.0 : 0.0;
      any_invalid = any_invalid || !ok;
    }
    Stream result(pluss::make_series(out, {width}));
    if (any_invalid) {
      result = pluss::kindle::detail::with_mask(
          result, pluss::make_series(valid_out, {width}).to(pluss::codem::ScalarType::Bool));
    }
    results.push_back(std::move(result));
  }
  return results;
}

Stream jagged_reduce(const Catalog& catalog, JaggedOp op, const CatalogReduceOptions& options) {
  return jagged_reduce_many(catalog, {op}, options).front();
}

Stream reduce_jagged(const Catalog& catalog, std::string_view out_key, JaggedOp op,
                      const CatalogReduceOptions& options, std::string_view where) {
  PLUSS_CHECK(catalog.defined(), std::string(where) + ": undefined handle");
  if (catalog.empty()) return Stream(pluss::make_series(std::vector<double>{}, {0}));
  require_series_streams(catalog, where);
  return jagged_reduce(catalog, op, options);
}

// Identically labelled keys have the same row identity at every position.
// Route them through the typed positional reduction, then retain that shared
// identity. This avoids rebuilding a labelled DataFrame for every statistic.
std::optional<Stream> reduce_shared_labels(const Catalog& catalog, JaggedOp op,
                                           const CatalogReduceOptions& options) {
  if (options.axis != Axis::Key || options.align_by != AlignBy::Label ||
      (options.align != Align::Outer && options.align != Align::Inner && options.align != Align::Strict) ||
      options.fill_scalar || options.ragged || options.ended != RaggedEnd::Skip ||
      options.anchor != RaggedAnchor::Head || options.min_streams != 1 || catalog.empty()) return std::nullopt;
  const auto names = catalog.keys();
  const auto first = catalog.keys(names.front());
  if (!first.has_label()) return std::nullopt;
  const auto& labels = *first.label();
  if (pluss::table::detail::has_mask(labels)) return std::nullopt;
  for (std::size_t i = 1; i < names.size(); ++i) {
    const auto stream = catalog.keys(names[i]);
    if (!stream.has_label() || stream.size() != first.size()) return std::nullopt;
    const auto& other = *stream.label();
    if (other.kind() != labels.kind() || pluss::table::detail::has_mask(other)) return std::nullopt;
    if (!pluss::table::detail::same_payload(other, labels) &&
        !other.eq(labels).all().to_int()) return std::nullopt;
  }
  auto positional = options;
  positional.align_by = AlignBy::Pos;
  return jagged_reduce(catalog, op, positional).with_label(labels);
}

Stream reduce_keywise(const Catalog& catalog,
                       std::string_view out_key,
                       const CatalogReduceOptions& options,
                       const std::function<pluss::table::Shelf(const pluss::table::DataFrame&,
                                                                const CatalogReduceOptions&)>& reducer,
                       std::string_view where) {
  PLUSS_CHECK(catalog.defined(), std::string(where) + ": undefined handle");
  PLUSS_CHECK(static_cast<bool>(reducer), std::string(where) + ": reducer is empty");
  if (catalog.empty()) return Stream(pluss::make_series(std::vector<double>{}, {0}));

  require_series_streams(catalog, where);
  const auto frame = catalog.tabelize(reduce_tabelize_policy(options));
  const auto reduced = reducer(frame, options);
  if (options.align_by == AlignBy::Label && reduced.size() == frame.ncases()) {
    const auto names = catalog.keys();
    const bool labeled = std::all_of(names.begin(), names.end(),
        [&](const std::string& key) { return catalog.keys(key).has_label(); });
    if (labeled) return Stream::from_shelf(reduced, frame.labels().values());
  }
  return Stream::from_shelf(reduced);
}

template <class RecordFn, class KeyFn>
Stream reduce_catalog(const Catalog& catalog,
                       std::string_view out_key,
                       const CatalogReduceOptions& options,
                       RecordFn&& record_fn,
                       KeyFn&& key_fn,
                       std::string_view where) {
  switch (options.axis) {
    case Axis::Entry:
      return reduce_recordwise(
          catalog,
          std::function<StreamValue(const Stream&)>(std::forward<RecordFn>(record_fn)));
    case Axis::Key:
      return reduce_keywise(
          catalog,
          out_key,
          options,
          std::function<pluss::table::Shelf(const pluss::table::DataFrame&, const CatalogReduceOptions&)>(
              std::forward<KeyFn>(key_fn)),
          where);
  }
  PLUSS_FAIL(std::string(where) + ": unsupported reduction axis");
}

} // namespace

#define PLUSS_CATALOG_REDUCE_OVERLOADS(method) \
  Stream Catalog::method() const { \
    return method(CatalogReduceOptions{}); \
  } \
  Stream Catalog::method(Axis axis) const { \
    return method(with_reduce_axis(CatalogReduceOptions{}, axis)); \
  }

Catalog Catalog::reduce(std::initializer_list<std::string_view> ops, const CatalogReduceOptions& options_in) const {
  const auto options = effective_reduce_options(*this, options_in);
  return reduce(std::vector<std::string>(ops.begin(), ops.end()), options);
}

Catalog Catalog::reduce(const std::vector<std::string>& ops, const CatalogReduceOptions& requested) const {
  // Fused reductions are always across keys, whatever `axis` says.
  auto options = requested;
  options.axis = Axis::Key;
  PLUSS_CHECK(defined(), "Catalog::reduce: undefined handle");
  PLUSS_CHECK(!ops.empty(), "Catalog::reduce: no reductions requested");
  std::vector<JaggedOp> kinds;
  for (std::size_t i = 0; i < ops.size(); ++i) {
    const auto& name = ops[i];
    for (std::size_t j = 0; j < i; ++j) {
      PLUSS_CHECK(ops[j] != name, "Catalog::reduce: '" + name + "' requested twice");
    }
    if (name == "sum") kinds.push_back(JaggedOp::Sum);
    else if (name == "mean") kinds.push_back(JaggedOp::Mean);
    else if (name == "min") kinds.push_back(JaggedOp::Min);
    else if (name == "max") kinds.push_back(JaggedOp::Max);
    else if (name == "var") kinds.push_back(JaggedOp::Var);
    else if (name == "std") kinds.push_back(JaggedOp::Std);
    else if (name == "count") kinds.push_back(JaggedOp::Count);
    else PLUSS_FAIL("Catalog::reduce: unknown reduction '" + name + "' (use sum, mean, min, max, var, std, count)");
  }
  PLUSS_CHECK(jagged_applicable(options),
              "Catalog::reduce: label alignment and fill_scalar need the padding path; call the single reductions");
  if (empty()) return Catalog{};
  require_series_streams(*this, "Catalog::reduce");
  auto streams = jagged_reduce_many(*this, kinds, options);
  std::vector<std::pair<std::string, Stream>> out;
  for (std::size_t i = 0; i < ops.size(); ++i) out.emplace_back(ops[i], std::move(streams[i]));
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::derive(std::string_view lhs, std::string_view rhs, std::string_view op,
                         std::string_view out_key, const RaggedPolicy& policy) const {
  PLUSS_CHECK(defined(), "Catalog::derive: undefined handle");
  const auto a = get(lhs), b = get(rhs);
  PLUSS_CHECK(a.has_value(), "Catalog::derive: unknown key '" + std::string(lhs) + "'");
  PLUSS_CHECK(b.has_value(), "Catalog::derive: unknown key '" + std::string(rhs) + "'");
  const std::string name = out_key.empty() ? std::string(lhs) + std::string(op) + std::string(rhs) : std::string(out_key);
  return assign(name, ragged_binary(*a, *b, op, policy));
}

PLUSS_CATALOG_REDUCE_OVERLOADS(sum)
Stream Catalog::sum(const CatalogReduceOptions& options_in) const {
  const auto options = effective_reduce_options(*this, options_in);
  if (auto shared = reduce_shared_labels(*this, JaggedOp::Sum, options)) return *shared;
  if (jagged_applicable(options)) {
    return reduce_jagged(*this, "sum", JaggedOp::Sum, options, "Catalog::sum");
  }
  return reduce_catalog(
      *this,
      "sum",
      options,
      [](const Stream& stream) { return stream.sum(); },
      [](const pluss::table::DataFrame& frame, const CatalogReduceOptions& reduce) {
        return frame.sum(pluss::table::Axis::Feature, reduce.skipnull);
      },
      "Catalog::sum");
}

PLUSS_CATALOG_REDUCE_OVERLOADS(mean)
Stream Catalog::mean(const CatalogReduceOptions& options_in) const {
  const auto options = effective_reduce_options(*this, options_in);
  if (auto shared = reduce_shared_labels(*this, JaggedOp::Mean, options)) return *shared;
  if (jagged_applicable(options)) {
    return reduce_jagged(*this, "mean", JaggedOp::Mean, options, "Catalog::mean");
  }
  return reduce_catalog(
      *this,
      "mean",
      options,
      [](const Stream& stream) { return stream.mean(); },
      [](const pluss::table::DataFrame& frame, const CatalogReduceOptions& reduce) {
        return frame.mean(pluss::table::Axis::Feature, reduce.skipnull);
      },
      "Catalog::mean");
}

PLUSS_CATALOG_REDUCE_OVERLOADS(min)
Stream Catalog::min(const CatalogReduceOptions& options_in) const {
  const auto options = effective_reduce_options(*this, options_in);
  if (auto shared = reduce_shared_labels(*this, JaggedOp::Min, options)) return *shared;
  if (jagged_applicable(options)) {
    return reduce_jagged(*this, "min", JaggedOp::Min, options, "Catalog::min");
  }
  return reduce_catalog(
      *this,
      "min",
      options,
      [](const Stream& stream) { return stream.min(); },
      [](const pluss::table::DataFrame& frame, const CatalogReduceOptions& reduce) {
        return frame.min(pluss::table::Axis::Feature, reduce.skipnull);
      },
      "Catalog::min");
}

PLUSS_CATALOG_REDUCE_OVERLOADS(max)
Stream Catalog::max(const CatalogReduceOptions& options_in) const {
  const auto options = effective_reduce_options(*this, options_in);
  if (auto shared = reduce_shared_labels(*this, JaggedOp::Max, options)) return *shared;
  if (jagged_applicable(options)) {
    return reduce_jagged(*this, "max", JaggedOp::Max, options, "Catalog::max");
  }
  return reduce_catalog(
      *this,
      "max",
      options,
      [](const Stream& stream) { return stream.max(); },
      [](const pluss::table::DataFrame& frame, const CatalogReduceOptions& reduce) {
        return frame.max(pluss::table::Axis::Feature, reduce.skipnull);
      },
      "Catalog::max");
}

PLUSS_CATALOG_REDUCE_OVERLOADS(var)
Stream Catalog::var(const CatalogReduceOptions& options_in) const {
  const auto options = effective_reduce_options(*this, options_in);
  if (auto shared = reduce_shared_labels(*this, JaggedOp::Var, options)) return *shared;
  if (jagged_applicable(options)) {
    return reduce_jagged(*this, "var", JaggedOp::Var, options, "Catalog::var");
  }
  return reduce_catalog(
      *this,
      "var",
      options,
      [&](const Stream& stream) { return stream.var(options.unbiased); },
      [](const pluss::table::DataFrame& frame, const CatalogReduceOptions& reduce) {
        return frame.var(
            pluss::table::Axis::Feature,
            pluss::table::StatisticOptions{
                .ddof = reduce.unbiased ? 1 : 0,
                .min_count = 1,
            });
      },
      "Catalog::var");
}

PLUSS_CATALOG_REDUCE_OVERLOADS(std)
Stream Catalog::std(const CatalogReduceOptions& options_in) const {
  const auto options = effective_reduce_options(*this, options_in);
  if (auto shared = reduce_shared_labels(*this, JaggedOp::Std, options)) return *shared;
  if (jagged_applicable(options)) {
    return reduce_jagged(*this, "std", JaggedOp::Std, options, "Catalog::std");
  }
  return reduce_catalog(
      *this,
      "std",
      options,
      [&](const Stream& stream) { return stream.std(options.unbiased); },
      [](const pluss::table::DataFrame& frame, const CatalogReduceOptions& reduce) {
        return frame.std(
            pluss::table::Axis::Feature,
            pluss::table::StatisticOptions{
                .ddof = reduce.unbiased ? 1 : 0,
                .min_count = 1,
            });
      },
      "Catalog::std");
}

#undef PLUSS_CATALOG_REDUCE_OVERLOADS

// ---- DataFrame parity: more reductions and per-key statistics (F3).
// These run as the same DataFrame operation on the tabelized catalog, so a
// rectangular catalog gets DataFrame's exact result. On a ragged catalog the
// padding is outer nulls, which every reduction skips, so each key (Axis::Entry)
// or each position (Axis::Key, head-aligned) reduces only the entries that
// exist. skipnull = false is applied to existing nulls only: a padded position
// is absent, not null.
namespace {

bool catalog_frame_padded(const Catalog& catalog, const pluss::table::DataFrame& frame) {
  for (const auto& key : catalog.keys())
    if (catalog.keys(key).size() != frame.ncases()) return true;
  return false;
}

// A reduced Shelf as a Stream, keeping its labels (keys for Axis::Entry,
// entry labels for Axis::Key) as the stream's labels.
Stream stream_from_reduced(const pluss::table::Shelf& shelf) {
  if (!pluss::table::detail::has_labels(shelf)) return Stream::from_shelf(shelf);
  const auto labels = pluss::table::detail::display_labels(shelf);
  return Stream::from_shelf(pluss::table::detail::clear_labels(shelf)).with_label(labels);
}

std::vector<std::string> shelf_label_strings(const pluss::table::Shelf& shelf) {
  std::vector<std::string> out;
  if (!pluss::table::detail::has_labels(shelf)) return out;
  const auto note = pluss::table::detail::display_labels(shelf).cast().note().as_note();
  for (std::int64_t i = 0; i < note.numel(); ++i) out.emplace_back(note.at(i));
  return out;
}

pluss::table::Shelf shelf_null_at(const pluss::table::Shelf& shelf, const std::vector<bool>& blank) {
  std::vector<bool> valid(static_cast<std::size_t>(shelf.size()), true);
  if (const auto& mask = pluss::table::detail::validity_mask(shelf); mask) valid = mask->host<bool>();
  bool changed = false;
  for (std::size_t i = 0; i < valid.size() && i < blank.size(); ++i)
    if (blank[i] && valid[i]) {
      valid[i] = false;
      changed = true;
    }
  if (!changed) return shelf;
  return pluss::table::detail::with_mask(shelf, pluss::make_series(std::vector<bool>(valid)));
}

// Null the results that an existing null took part in (skipnull = false on a
// padded frame, where the DataFrame reduction itself had to skip nulls).
pluss::table::Shelf null_where_existing_null(const Catalog& catalog, Axis axis, const pluss::table::Shelf& shelf) {
  if (axis == Axis::Entry) {
    std::unordered_set<std::string> with_null;
    for (const auto& key : catalog.keys())
      if (catalog.keys(key).nnull() > 0) with_null.insert(key);
    const auto labels = shelf_label_strings(shelf);
    std::vector<bool> blank(labels.size(), false);
    for (std::size_t i = 0; i < labels.size(); ++i) blank[i] = with_null.count(labels[i]) > 0;
    return shelf_null_at(shelf, blank);
  }
  std::vector<bool> blank(static_cast<std::size_t>(shelf.size()), false);
  for (const auto& key : catalog.keys()) {
    const auto stream = catalog.keys(key);
    if (!detail::has_mask(stream)) continue;
    const auto valid = detail::validity_mask(stream)->host<bool>();
    for (std::size_t r = 0; r < valid.size() && r < blank.size(); ++r)
      if (!valid[r]) blank[r] = true;
  }
  return shelf_null_at(shelf, blank);
}

// `op(frame, table_axis, skipnull)` is the DataFrame reduction.
template <typename FrameOp>
Stream catalog_frame_reduce(const Catalog& catalog, Axis axis, bool skipnull, FrameOp&& op) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  TabelizePolicy policy;
  policy.align = Align::Outer;
  policy.align_by = axis == Axis::Entry ? AlignBy::Label : AlignBy::Pos;
  const auto frame = catalog.tabelize(policy);
  const auto table_axis = axis == Axis::Entry ? pluss::table::Axis::Case : pluss::table::Axis::Feature;
  if (skipnull || !catalog_frame_padded(catalog, frame)) return stream_from_reduced(op(frame, table_axis, skipnull));
  return stream_from_reduced(null_where_existing_null(catalog, axis, op(frame, table_axis, true)));
}

// The rows the cross-key statistics read: the row engine's frame (absent
// entries are nulls there and the statistics skip them), so a carried policy
// applies. Nothing padded reaches a result.
pluss::table::DataFrame catalog_frame(const Catalog& catalog);

pluss::table::DataFrame::CorrMethod frame_corr_method(pluss::table::ShelfCorrMethod method) {
  switch (method) {
    case pluss::table::ShelfCorrMethod::Pearson: return pluss::table::DataFrame::CorrMethod::Pearson;
    case pluss::table::ShelfCorrMethod::Spearman: return pluss::table::DataFrame::CorrMethod::Spearman;
    case pluss::table::ShelfCorrMethod::KendallTau: return pluss::table::DataFrame::CorrMethod::KendallTau;
  }
  return pluss::table::DataFrame::CorrMethod::Pearson;
}

} // namespace

Stream Catalog::count(Axis axis) const {
  return catalog_frame_reduce(*this, axis, true, [](const pluss::table::DataFrame& f, pluss::table::Axis a, bool) {
    return f.count(a);
  });
}

#define PLUSS_CATALOG_FRAME_REDUCE(method)                                                       \
  Stream Catalog::method(Axis axis, bool skipnull) const {                                         \
    return catalog_frame_reduce(*this, axis, skipnull,                                             \
                                [](const pluss::table::DataFrame& f, pluss::table::Axis a, bool s) { \
                                  return f.method(a, s);                                            \
                                });                                                                \
  }
PLUSS_CATALOG_FRAME_REDUCE(median)
PLUSS_CATALOG_FRAME_REDUCE(prod)
PLUSS_CATALOG_FRAME_REDUCE(any)
PLUSS_CATALOG_FRAME_REDUCE(all)
PLUSS_CATALOG_FRAME_REDUCE(csmin)
PLUSS_CATALOG_FRAME_REDUCE(csmax)
#undef PLUSS_CATALOG_FRAME_REDUCE

Stream Catalog::any(bool skipnull) const { return any(Axis::Entry, skipnull); }
Stream Catalog::all(bool skipnull) const { return all(Axis::Entry, skipnull); }

Stream Catalog::skew(Axis axis, std::int64_t min_count) const {
  return catalog_frame_reduce(*this, axis, true, [=](const pluss::table::DataFrame& f, pluss::table::Axis a, bool) {
    return f.skew(a, min_count);
  });
}

Stream Catalog::kurtosis(Axis axis, std::int64_t min_count) const {
  return catalog_frame_reduce(*this, axis, true, [=](const pluss::table::DataFrame& f, pluss::table::Axis a, bool) {
    return f.kurtosis(a, min_count);
  });
}

Stream Catalog::se(Axis axis, pluss::table::ErrorTarget target, const pluss::table::StatisticOptions& options) const {
  return catalog_frame_reduce(*this, axis, true, [&](const pluss::table::DataFrame& f, pluss::table::Axis a, bool) {
    return f.se(a, target, options);
  });
}

Catalog Catalog::percentiles(pluss::msharp::RangeView::Double points, std::int64_t min_count) const {
  return catalog_frame(*this).percentiles(points, min_count).kindelize();
}

Catalog Catalog::mode(bool drop_nulls) const {
  PLUSS_CHECK(defined(), "Catalog: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(keys().size());
  for (const auto& key : keys()) out.emplace_back(key, this->keys(key).mode(drop_nulls));
  return carry_policy(Catalog(std::move(out)), *this);
}

Catalog Catalog::describe() const {
  return pluss::table::DataFrame(catalog_frame(*this).describe()).kindelize();
}

Catalog Catalog::corr(pluss::table::ShelfCorrMethod method) const {
  return pluss::table::DataFrame(catalog_frame(*this).corr(frame_corr_method(method))).kindelize();
}

Catalog Catalog::covar(const pluss::table::StatisticOptions& options) const {
  return pluss::table::DataFrame(catalog_frame(*this).covar(options)).kindelize();
}

Stream Catalog::corr_with(const Catalog& other, pluss::table::ShelfCorrMethod method, std::int64_t min_count) const {
  PLUSS_CHECK(defined() && other.defined(), "Catalog: undefined handle");
  std::vector<std::string> names;
  std::optional<Stream> values;
  for (const auto& key : keys()) {
    if (!other.contains(key)) continue;
    const auto v = this->keys(key).corr_with(other.keys(key), method, min_count).stream().clear_label();
    values = values ? values->append(v) : v;
    names.push_back(key);
  }
  PLUSS_CHECK(values.has_value(), "Catalog::corr_with: the catalogs share no key");
  const auto n = static_cast<std::int64_t>(names.size());
  return values->with_label(pluss::table::Shelf(pluss::make_note(names, {n})));
}

Catalog Catalog::corr_with(pluss::msharp::RangeView::Of<Catalog> others, pluss::table::ShelfCorrMethod method,
                           std::int64_t min_count) const {
  PLUSS_CHECK(others.size() > 0, "Catalog::corr_with: expected at least one comparison catalog");
  std::vector<std::pair<std::string, Stream>> out;
  for (std::size_t i = 0; i < others.size(); ++i)
    out.emplace_back("frame_" + std::to_string(i), corr_with(others[i], method, min_count));
  return Catalog(std::move(out));
}
