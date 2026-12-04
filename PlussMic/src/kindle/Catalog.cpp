#include "kindle/catalog.h"
#include "kindle/AlignPair.h"
#include "kindle/RowDrop.h"
#include "common/FanOut.h"
#include "kindle/Archive.h"
#include "table/sql/DataFrameSql.h"
#include "kindle/ColumnView.h"

#include <algorithm>
#include <filesystem>
#include "table/io/SnapshotCsv.h"

#include "MSharp/Parallel.h"
#include "relational/Match.h"
#include <array>
#include <list>
#include <memory>
#include <mutex>
#include <cstring>
#include <cctype>
#include <exception>
#include <limits>
#include <cmath>
#include <iostream>
#include <ostream>
#include <numeric>
#include <random>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>


#include "CodeM/core/Errors.h"
#include "common/AlignmentPolicy.h"
#include "scribble/registry.h"
#include "loader/Config.h"
#include "loader/Loader.h"
#include "pluss/codem/series_factory.h"
#include "pluss/coden/note_factory.h"
#include "kindle/display/Display.h"
#include "table/DataFrame.h"
#include "table/io/CsvSchemaConvert.h"
#include "table/plot/detail/Plot3DConfig.h"
#include <pluss/tils/kit/output.h>

namespace pluss::kindle {

namespace {

std::vector<std::string> normalize_names(std::initializer_list<std::string_view> names) {
  std::vector<std::string> out;
  out.reserve(names.size());
  std::unordered_set<std::string> seen;
  for (const auto nsv : names) {
    std::string n(nsv);
    PLUSS_CHECK(!n.empty(), "Catalog: key cannot be empty");
    PLUSS_CHECK(seen.insert(n).second, "Catalog: duplicate key '" + n + "'");
    out.push_back(std::move(n));
  }
  return out;
}

std::vector<std::string> normalize_names(std::span<const std::string_view> names) {
  std::vector<std::string> out;
  out.reserve(names.size());
  std::unordered_set<std::string> seen;
  for (const auto nsv : names) {
    std::string n(nsv);
    PLUSS_CHECK(!n.empty(), "Catalog: key cannot be empty");
    PLUSS_CHECK(seen.insert(n).second, "Catalog: duplicate key '" + n + "'");
    out.push_back(std::move(n));
  }
  return out;
}

std::vector<std::string> normalize_names(const std::vector<std::string>& names) {
  std::vector<std::string> out;
  out.reserve(names.size());
  std::unordered_set<std::string> seen;
  for (const auto& n : names) {
    PLUSS_CHECK(!n.empty(), "Catalog: key cannot be empty");
    PLUSS_CHECK(seen.insert(n).second, "Catalog: duplicate key '" + n + "'");
    out.push_back(n);
  }
  return out;
}

Catalog project_catalog(const Catalog& catalog,
                        const std::vector<std::string>& names,
                        std::string_view where) {
  PLUSS_CHECK(catalog.defined(), "Catalog: undefined handle");
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(names.size());
  for (const auto& name : names) {
    PLUSS_CHECK(catalog.contains(name), std::string(where) + ": unknown key '" + name + "'", name, catalog.keys());
    out.emplace_back(name, catalog.keys(name));
  }
  Catalog projected(std::move(out));
  if (auto policy = catalog.ragged()) return projected.ragged(*policy);  // a selection keeps the policy
  return projected;
}

std::unordered_set<std::string> normalize_name_set(std::initializer_list<std::string_view> names) {
  const auto list = normalize_names(names);
  return std::unordered_set<std::string>(list.begin(), list.end());
}

std::unordered_set<std::string> normalize_name_set(std::span<const std::string_view> names) {
  const auto list = normalize_names(names);
  return std::unordered_set<std::string>(list.begin(), list.end());
}

std::unordered_set<std::string> normalize_name_set(const std::vector<std::string>& names) {
  const auto list = normalize_names(names);
  return std::unordered_set<std::string>(list.begin(), list.end());
}

std::string trim_copy(std::string_view in) {
  std::size_t start = 0;
  std::size_t end = in.size();
  while (start < end && std::isspace(static_cast<unsigned char>(in[start]))) ++start;
  while (end > start && std::isspace(static_cast<unsigned char>(in[end - 1]))) --end;
  return std::string(in.substr(start, end - start));
}

std::string lowercase_copy(std::string_view in) {
  std::string out;
  out.reserve(in.size());
  for (char c : in) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
  }
  return out;
}

std::vector<std::string> tokenize_ascii_words(std::string_view text) {
  std::vector<std::string> tokens;
  std::string cur;
  for (char c : text) {
    const auto uc = static_cast<unsigned char>(c);
    if (std::isalnum(uc)) {
      cur.push_back(static_cast<char>(std::tolower(uc)));
    } else if (!cur.empty()) {
      tokens.push_back(cur);
      cur.clear();
    }
  }
  if (!cur.empty()) tokens.push_back(std::move(cur));
  return tokens;
}

pluss::Series bool_series_from_mask(const std::vector<bool>& keep) {
  const auto n = static_cast<std::int64_t>(keep.size());
  auto mask = pluss::series::zeros({n}, pluss::codem::ScalarType::Bool);
  auto* p = reinterpret_cast<bool*>(mask.raw_data());
  for (std::int64_t i = 0; i < n; ++i) p[i] = keep[static_cast<std::size_t>(i)];
  return mask;
}

std::int64_t find_anchor_idx(const std::vector<std::string>& keys,
                             std::string_view anchor,
                             const char* where) {
  for (std::size_t i = 0; i < keys.size(); ++i) {
    if (keys[i] == anchor) return static_cast<std::int64_t>(i);
  }
  pluss::codem::throw_error(pluss::tils::OutputEngine::format("{}: anchor key '{}' not found", where, anchor));
  return 0;
}

std::int64_t resolve_anchor_idx(const std::vector<std::string>& keys,
                                const TabelizePolicy& policy) {
  if (keys.empty()) return 0;
  if (policy.anchor.has_value()) {
    return find_anchor_idx(keys, *policy.anchor, "Catalog::tabelize");
  }
  if (policy.align == Align::Right) {
    return static_cast<std::int64_t>(keys.size() - 1);
  }
  return 0;
}

std::vector<bool> validity_or_all_true(const Stream& stream) {
  std::vector<bool> valid(static_cast<std::size_t>(stream.size()), true);
  if (!detail::has_mask(stream)) return valid;
  return detail::validity_mask(stream)->host<bool>();
}

std::optional<pluss::Series> optional_mask_from_valid(const std::vector<bool>& valid) {
  if (valid.empty()) return std::nullopt;
  bool all_valid = true;
  for (bool v : valid) {
    all_valid = all_valid && v;
  }
  if (all_valid) return std::nullopt;

  const auto n = static_cast<std::int64_t>(valid.size());
  auto mask = pluss::series::zeros({n}, pluss::codem::ScalarType::Bool);
  auto* p = reinterpret_cast<bool*>(mask.raw_data());
  for (std::int64_t i = 0; i < n; ++i) p[i] = valid[static_cast<std::size_t>(i)];
  return mask;
}

std::vector<std::string> labels_from_stream(const Stream& stream) {
  PLUSS_CHECK(stream.has_label(), "Catalog::tabelize(by_label): stream has no labels");
  auto as_note = stream.label()->cast().note().as_note();
  std::vector<std::string> labels;
  labels.reserve(static_cast<std::size_t>(stream.size()));
  for (std::int64_t i = 0; i < stream.size(); ++i) {
    labels.emplace_back(as_note.at(i));
  }
  return labels;
}

std::unordered_map<std::string, std::int64_t> make_unique_label_to_idx(const std::vector<std::string>& labels) {
  std::unordered_map<std::string, std::int64_t> out;
  out.reserve(labels.size() * 2);
  for (std::size_t i = 0; i < labels.size(); ++i) {
    const auto [it, inserted] = out.emplace(labels[i], static_cast<std::int64_t>(i));
    PLUSS_CHECK(inserted,
                "Catalog::tabelize(by_label): duplicate labels are not supported");
    (void)it;
  }
  return out;
}

std::int64_t positional_target_len(const std::vector<Stream>& streams,
                                   std::int64_t anchor_idx,
                                   Align align) {
  if (streams.empty()) return 0;
  std::int64_t min_len = std::numeric_limits<std::int64_t>::max();
  std::int64_t max_len = 0;
  for (const auto& s : streams) {
    min_len = std::min(min_len, s.size());
    max_len = std::max(max_len, s.size());
  }
  switch (align) {
    case Align::Strict:
      PLUSS_CHECK(min_len == max_len,
                  "Catalog::tabelize(strict): stream lengths differ; use inner/outer/left/right");
      return min_len;
    case Align::Inner:
      return min_len;
    case Align::Outer:
      return max_len;
    case Align::Left:
    case Align::Right:
      return streams[static_cast<std::size_t>(anchor_idx)].size();
  }
  return min_len;
}

// ---------------------------------------------------------------------------
// Padding: what an absent position becomes. Only absent positions are written;
// a null that is in the data stays null. One helper for tabelize, the row
// engine and grouping.
// ---------------------------------------------------------------------------

enum class PadMode { Null, Value, Forward, Backward, Interpolate };

bool fill_fits(const pluss::mic::FillValue& value, pluss::table::ShelfKind kind) {
  using K = pluss::mic::FillValue::Kind;
  switch (value.kind()) {
    case K::Number: return kind == pluss::table::ShelfKind::Series;
    case K::Text: return kind == pluss::table::ShelfKind::Note;
    case K::Timeline: return kind == pluss::table::ShelfKind::Timeline;
    case K::Duration: return kind == pluss::table::ShelfKind::Duration;
  }
  return false;
}

// The value a key pads with: its own entry in `fills`, else `fill` (when the
// kinds match). A key with neither, or a mismatched kind, is refused by name.
const pluss::mic::FillValue& fill_for(const std::unordered_map<std::string, pluss::mic::FillValue>& fills,
                                      const std::optional<pluss::mic::FillValue>& fill, std::string_view key,
                                      pluss::table::ShelfKind kind, std::string_view where) {
  if (const auto it = fills.find(std::string(key)); it != fills.end()) {
    PLUSS_CHECK(fill_fits(it->second, kind), std::string(where) + ": the fill given for key '" + std::string(key) +
                                                 "' is not of its kind (" + std::string(pluss::table::shelf_kind_name(kind)) + ")");
    return it->second;
  }
  PLUSS_CHECK(fill.has_value(), std::string(where) + ": key '" + std::string(key) + "' has no fill value; give it one in fills");
  PLUSS_CHECK(fill_fits(*fill, kind), std::string(where) + ": key '" + std::string(key) + "' holds " +
                                          std::string(pluss::table::shelf_kind_name(kind)) +
                                          " values and the fill is of another kind; give it its own value in fills");
  return *fill;
}

std::vector<double> axis_positions(const pluss::table::Shelf* axis, std::size_t n) {
  std::vector<double> x(n);
  if (axis != nullptr && axis->size() == static_cast<std::int64_t>(n)) {
    if (axis->kind() == pluss::table::ShelfKind::Timeline) {
      const auto& ticks = axis->as_timeline().ticks();
      for (std::size_t r = 0; r < n; ++r) x[r] = static_cast<double>(ticks[r]);
      return x;
    }
    if (axis->kind() == pluss::table::ShelfKind::Series) {
      const auto dt = axis->as_series().dtype();
      if (dt.scalar != pluss::codem::ScalarType::Bool && (dt.is_integral() || dt.is_floating()))
        return axis->as_series().to(pluss::codem::ScalarType::Float64).items<double>();
    }
  }
  for (std::size_t r = 0; r < n; ++r) x[r] = static_cast<double>(r);
  return x;
}

pluss::table::Shelf fill_absent(pluss::table::Shelf column, const std::vector<bool>& absent, PadMode mode,
                                const pluss::mic::FillValue* value, const pluss::table::Shelf* axis,
                                std::string_view key, std::string_view where) {
  const auto n = absent.size();
  if (mode == PadMode::Null || std::find(absent.begin(), absent.end(), true) == absent.end()) return column;
  switch (mode) {
    case PadMode::Null:
      return column;
    case PadMode::Value: {
      PLUSS_CHECK(value != nullptr && fill_fits(*value, column.kind()),
                  std::string(where) + ": the fill for key '" + std::string(key) + "' is not of its kind");
      const auto filled = column.fillnull(*value);  // every null, then only absent positions are taken from it
      std::vector<std::int64_t> at(n);
      for (std::size_t r = 0; r < n; ++r) at[r] = absent[r] ? static_cast<std::int64_t>(n + r) : static_cast<std::int64_t>(r);
      return column.append(filled).take(at);
    }
    case PadMode::Forward:
    case PadMode::Backward: {
      const bool forward = mode == PadMode::Forward;
      std::vector<std::int64_t> at(n);
      std::int64_t last = -1;
      for (std::size_t i = 0; i < n; ++i) {
        const std::size_t r = forward ? i : n - 1 - i;
        if (!absent[r]) last = static_cast<std::int64_t>(r);
        at[r] = absent[r] && last >= 0 ? last : static_cast<std::int64_t>(r);  // no neighbour: stays a null
      }
      return column.take(at);
    }
    case PadMode::Interpolate: {
      PLUSS_CHECK(column.kind() == pluss::table::ShelfKind::Series && column.as_series().dtype().scalar != pluss::codem::ScalarType::Bool,
                  std::string(where) + ": Interpolate needs a numeric key; '" + std::string(key) + "' is not");
      const auto v = column.as_series().to(pluss::codem::ScalarType::Float64).items<double>();
      auto valid = column.notnull().as_series().items<bool>();
      const auto x = axis_positions(axis, n);
      std::vector<double> out = v;
      std::vector<bool> out_valid = valid;
      const auto known = [&](std::size_t r) { return !absent[r] && valid[r]; };
      for (std::size_t r = 0; r < n; ++r) {
        if (!absent[r]) continue;
        std::int64_t lo = static_cast<std::int64_t>(r) - 1, hi = static_cast<std::int64_t>(r) + 1;
        while (lo >= 0 && !known(static_cast<std::size_t>(lo))) --lo;
        while (hi < static_cast<std::int64_t>(n) && !known(static_cast<std::size_t>(hi))) ++hi;
        if (lo < 0 || hi >= static_cast<std::int64_t>(n)) {  // no line to follow: no extrapolation
          out_valid[r] = false;
          continue;
        }
        const auto a = static_cast<std::size_t>(lo), b = static_cast<std::size_t>(hi);
        const double span = x[b] - x[a];
        out[r] = span == 0.0 ? v[a] : v[a] + (v[b] - v[a]) * (x[r] - x[a]) / span;
        out_valid[r] = true;
      }
      return pluss::table::Shelf(pluss::make_series(out), pluss::make_series(out_valid));
    }
  }
  return column;
}

// tabelize's padding of one key's aligned column (its absent positions).
pluss::table::Shelf apply_fill_policy(pluss::table::Shelf shelf, const std::vector<bool>& absent,
                                      const TabelizePolicy& policy, std::string_view key, const pluss::table::Shelf* axis) {
  constexpr std::string_view where = "Catalog::tabelize";
  if (std::find(absent.begin(), absent.end(), true) == absent.end()) return shelf;  // nothing to pad
  switch (policy.fill) {
    case FillPolicy::Null:
      return shelf;
    case FillPolicy::Scalar: {
      const auto& value = fill_for(policy.fills, policy.fill_scalar, key, shelf.kind(), where);
      return fill_absent(std::move(shelf), absent, PadMode::Value, &value, axis, key, where);
    }
    case FillPolicy::ForwardFill:
      return fill_absent(std::move(shelf), absent, PadMode::Forward, nullptr, axis, key, where);
    case FillPolicy::BackwardFill:
      return fill_absent(std::move(shelf), absent, PadMode::Backward, nullptr, axis, key, where);
    case FillPolicy::Interpolate:
      return fill_absent(std::move(shelf), absent, PadMode::Interpolate, nullptr, axis, key, where);
  }
  return shelf;
}

// `n` null cells of the stream's kind (and dtype).
pluss::table::Shelf aligned_null_shelf(const Stream& stream, std::int64_t n) {
  const auto null_mask = pluss::series::zeros({n}, pluss::codem::ScalarType::Bool);
  switch (stream.kind()) {
    case StreamKind::Series:
      return pluss::table::Shelf(pluss::series::zeros({n}, stream.as_series().scalar_type()), null_mask);
    case StreamKind::Note:
      return pluss::table::Shelf(pluss::make_note(std::vector<std::string>(static_cast<std::size_t>(n)), {n}),
                                 null_mask);
    case StreamKind::Timeline:
      return pluss::table::Shelf(pluss::timeline::epoch({n}), null_mask);
    case StreamKind::Duration:
      return pluss::table::Shelf(
          pluss::duration::nanos(std::vector<std::int64_t>(static_cast<std::size_t>(n), 0), {n}), null_mask);
  }
  PLUSS_FAIL("Catalog::tabelize: unsupported stream kind");
}

pluss::table::Shelf build_aligned_shelf(const Stream& stream,
                                          const pluss::mic::AlignmentMap& source_index,
                                          const TabelizePolicy& policy, std::string_view key = {},
                                          const pluss::table::Shelf* axis = nullptr) {
  const auto target_len = source_index.size();
  // Rectangular and exactly aligned inputs already have the desired typed
  // payload and validity mask, and nothing is absent: nothing to pad.
  if (source_index.identity_for(stream.size())) {
    return stream.to_shelf();
  }
  const auto source = stream.to_shelf();
  // A positional run (head- or tail-aligned stream shorter than the target):
  // the aligned column is nulls, the stream, nulls. Append whole blocks
  // instead of locating and gathering row by row.
  if (const auto* domain = source_index.positional_domain();
      domain != nullptr && domain->form() != pluss::mic::ObservationDomain::Form::Sparse &&
      stream.size() > 0 && domain->size() == stream.size()) {
    const auto begin = domain->logical_extent() - domain->size();
    const auto tail = target_len - domain->logical_extent();
    if (begin >= 0 && tail >= 0) {
      // The frame's case axis comes from the plan; drop the stream's own labels.
      auto out = pluss::table::detail::clear_labels(source);
      if (begin > 0) out = aligned_null_shelf(stream, begin).append(out);
      if (tail > 0) out = out.append(aligned_null_shelf(stream, tail));
      std::vector<bool> absent(static_cast<std::size_t>(target_len), false);
      for (std::int64_t r = 0; r < begin; ++r) absent[static_cast<std::size_t>(r)] = true;
      for (std::int64_t r = target_len - tail; r < target_len; ++r) absent[static_cast<std::size_t>(r)] = true;
      return apply_fill_policy(std::move(out), absent, policy, key, axis);
    }
  }
  // Gather the original typed payload directly. Text conversion loses exact
  // integer values and makes aligned rectangular delegation needlessly slow.
  // An absent position gathers a safe placeholder and is masked afterward.
  // A wholly empty source cannot supply that placeholder; handle it below.
  if (stream.size() > 0 || target_len == 0) {
    std::vector<std::int64_t> indices;
    std::vector<std::int64_t> absent_positions;
    indices.reserve(static_cast<std::size_t>(target_len));
    for (std::int64_t out_i = 0; out_i < target_len; ++out_i) {
      const auto location = source_index.locate(out_i);
      if (location.state == pluss::mic::ObservationState::Absent) {
        indices.push_back(0);
        absent_positions.push_back(out_i);
        continue;
      }
      const auto src_i = *location.physical_position;
      PLUSS_CHECK(src_i < stream.size(), "Catalog::tabelize: source index out of bounds");
      indices.push_back(src_i);
    }
    auto out = source.take(indices);
    if (!absent_positions.empty()) {
      // Shelf::take already gathered the source validity. Extend that mask
      // only where this Catalog has no source observation at all.
      std::vector<bool> valid(static_cast<std::size_t>(target_len), true);
      if (const auto& gathered = pluss::table::detail::validity_mask(out); gathered) {
        valid = gathered->host<bool>();
      }
      for (const auto entry : absent_positions) valid[static_cast<std::size_t>(entry)] = false;
      if (auto mask = optional_mask_from_valid(valid)) out = pluss::table::detail::with_mask(out, *mask);
    }
    std::vector<bool> absent(static_cast<std::size_t>(target_len), false);
    for (const auto entry : absent_positions) absent[static_cast<std::size_t>(entry)] = true;
    return apply_fill_policy(std::move(out), absent, policy, key, axis);
  }

  const auto null_mask = pluss::series::zeros({target_len}, pluss::codem::ScalarType::Bool);
  pluss::table::Shelf out;
  switch (stream.kind()) {
    case StreamKind::Series:
      out = pluss::table::Shelf(
          pluss::series::zeros({target_len}, stream.as_series().scalar_type()), null_mask);
      break;
    case StreamKind::Note:
      out = pluss::table::Shelf(pluss::make_note(std::vector<std::string>(
          static_cast<std::size_t>(target_len)), {target_len}), null_mask);
      break;
    case StreamKind::Timeline:
      out = pluss::table::Shelf(pluss::timeline::epoch({target_len}), null_mask);
      break;
    case StreamKind::Duration:
      out = pluss::table::Shelf(pluss::duration::nanos(
          std::vector<std::int64_t>(static_cast<std::size_t>(target_len), 0), {target_len}), null_mask);
      break;
  }
  return apply_fill_policy(std::move(out), std::vector<bool>(static_cast<std::size_t>(target_len), true), policy, key, axis);
}

struct AlignmentPlan {
  AlignBy effective_align_by{AlignBy::Pos};
  std::int64_t target_len{0};
  pluss::table::Shelf label_axis{};
  std::vector<pluss::mic::AlignmentMap> source_index_by_stream{};
};

// Label alignment over one label type (integers or text): the target labels
// for the alignment mode, one gather map per stream, and the label axis.
template <typename K, typename MakeAxis>
void finish_label_plan(const std::vector<std::vector<K>>& labels,
                       const std::vector<Stream>& streams,
                       std::size_t anchor,
                       Align align,
                       AlignmentPlan& plan,
                       MakeAxis&& make_axis) {
  const auto unique_index = [](const std::vector<K>& ls) {
    std::unordered_map<K, std::int64_t> out;
    out.reserve(ls.size() * 2);
    for (std::size_t i = 0; i < ls.size(); ++i) {
      const auto [it, inserted] = out.emplace(ls[i], static_cast<std::int64_t>(i));
      PLUSS_CHECK(inserted, "Catalog::tabelize(by_label): duplicate labels are not supported");
      (void)it;
    }
    return out;
  };
  // Common ragged case: every stream's labels are a contiguous run of the
  // anchor's (a head or tail slice of the same rows). Then the target is the
  // anchor's labels for every mode except Inner, and each stream maps by a
  // range: only the anchor is hashed, and no per-stream map is built.
  if (align != Align::Inner) {
    // Base: the anchor for Strict/Left/Right; for Outer the stream with the most
    // labels, which the outer union equals when every stream is a run of it
    // and the union, taken in stream order from the anchor, comes out in its
    // order (checked below on intervals, without hashing every stream).
    std::size_t base = anchor;
    if (align == Align::Outer)
      for (std::size_t i = 0; i < labels.size(); ++i)
        if (labels[i].size() > labels[base].size()) base = i;
    const auto base_index = unique_index(labels[base]);
    const auto& base_labels = labels[base];
    std::vector<std::int64_t> starts(labels.size(), -1);
    bool all_runs = true;
    for (std::size_t i = 0; i < labels.size() && all_runs; ++i) {
      const auto& ls = labels[i];
      if (ls.empty()) {
        starts[i] = 0;
        continue;
      }
      const auto found = base_index.find(ls.front());
      if (found == base_index.end()) {
        all_runs = false;
        break;
      }
      const auto p = static_cast<std::size_t>(found->second);
      all_runs = p + ls.size() <= base_labels.size() &&
                 std::equal(ls.begin(), ls.end(), base_labels.begin() + static_cast<std::ptrdiff_t>(p));
      starts[i] = static_cast<std::int64_t>(p);
    }
    if (all_runs && align == Align::Outer) {
      // Simulate the outer union on intervals of the base: anchor first, then
      // each stream's unseen labels in order. It equals the base when the
      // pieces come out ascending and contiguous from 0.
      std::int64_t covered_end = 0;  // the pieces so far are exactly [0, covered_end)
      const auto take = [&](std::size_t i) {
        const auto s = starts[i];
        const auto e = s + static_cast<std::int64_t>(labels[i].size());
        if (s > covered_end) return false;  // an unseen gap would come before earlier labels
        covered_end = std::max(covered_end, e);
        return true;
      };
      all_runs = take(anchor);
      for (std::size_t i = 0; i < labels.size() && all_runs; ++i) all_runs = take(i);
      all_runs = all_runs && covered_end == static_cast<std::int64_t>(base_labels.size());
    }
    if (all_runs && (align == Align::Outer || base == anchor)) {
      plan.target_len = static_cast<std::int64_t>(base_labels.size());
      for (std::size_t i = 0; i < labels.size(); ++i) {
        const auto count = static_cast<std::int64_t>(labels[i].size());
        if (align == Align::Strict)
          PLUSS_CHECK(starts[i] == 0 && count == plan.target_len,
                      "Catalog::tabelize(strict, label): label order mismatch");
        plan.source_index_by_stream.push_back(pluss::mic::AlignmentMap::positional(
            starts[i] == 0 && count == plan.target_len
                ? pluss::mic::ObservationDomain::dense(count)
                : pluss::mic::ObservationDomain::range(starts[i], count),
            plan.target_len));
      }
      plan.label_axis = *streams[base].label();
      return;
    }
  }

  std::vector<std::unordered_map<K, std::int64_t>> label_to_idx;
  label_to_idx.reserve(labels.size());
  for (const auto& ls : labels) label_to_idx.push_back(unique_index(ls));

  std::vector<K> target_labels;
  const auto& anchor_labels = labels[anchor];
  switch (align) {
    case Align::Strict:
      for (const auto& label_set : labels)
        PLUSS_CHECK(label_set == anchor_labels, "Catalog::tabelize(strict, label): label order mismatch");
      target_labels = anchor_labels;
      break;
    case Align::Inner:
      for (const auto& lbl : anchor_labels) {
        bool in_all = true;
        for (const auto& lut : label_to_idx) in_all = in_all && (lut.find(lbl) != lut.end());
        if (in_all) target_labels.push_back(lbl);
      }
      break;
    case Align::Left:
    case Align::Right:
      target_labels = anchor_labels;
      break;
    case Align::Outer: {
      std::unordered_set<K> seen;
      seen.reserve(anchor_labels.size() * 2);
      target_labels.reserve(anchor_labels.size() * 2);
      for (const auto& lbl : anchor_labels) {
        seen.insert(lbl);
        target_labels.push_back(lbl);
      }
      for (const auto& label_set : labels)
        for (const auto& lbl : label_set)
          if (seen.insert(lbl).second) target_labels.push_back(lbl);
      break;
    }
  }

  plan.target_len = static_cast<std::int64_t>(target_labels.size());
  for (std::size_t stream_i = 0; stream_i < labels.size(); ++stream_i) {
    if (labels[stream_i] == target_labels) {
      plan.source_index_by_stream.push_back(pluss::mic::AlignmentMap::positional(
          pluss::mic::ObservationDomain::dense(plan.target_len), plan.target_len));
      continue;
    }
    const auto& lut = label_to_idx[stream_i];
    std::vector<std::int64_t> map(static_cast<std::size_t>(plan.target_len), -1);
    for (std::int64_t i = 0; i < plan.target_len; ++i) {
      const auto it = lut.find(target_labels[static_cast<std::size_t>(i)]);
      if (it != lut.end()) map[static_cast<std::size_t>(i)] = it->second;
    }
    plan.source_index_by_stream.push_back(pluss::mic::AlignmentMap::gather(std::move(map)));
  }

  const auto& anchor_index = label_to_idx[anchor];
  std::vector<std::int64_t> anchor_label_indices;
  anchor_label_indices.reserve(target_labels.size());
  bool all_labels_in_anchor = true;
  for (const auto& label : target_labels) {
    const auto it = anchor_index.find(label);
    if (it == anchor_index.end()) {
      all_labels_in_anchor = false;
      break;
    }
    anchor_label_indices.push_back(it->second);
  }
  plan.label_axis = all_labels_in_anchor ? streams[anchor].label()->take(anchor_label_indices)
                                         : make_axis(target_labels);
}

AlignmentPlan build_alignment_plan(const std::vector<std::string>& keys,
                                   const std::vector<Stream>& streams,
                                   const TabelizePolicy& policy) {
  AlignmentPlan plan;
  if (streams.empty()) return plan;

  const auto anchor_idx = resolve_anchor_idx(keys, policy);
  plan.effective_align_by = policy.align_by;
  if (plan.effective_align_by == AlignBy::Label) {
    const bool all_have_labels =
        std::all_of(streams.begin(), streams.end(), [](const Stream& s) { return s.has_label(); });
    if (!all_have_labels) {
      plan.effective_align_by = AlignBy::Pos; // explicit fallback: unlabeled streams cannot label-align
    }
  }

  plan.source_index_by_stream.reserve(streams.size());
  std::vector<std::string> target_labels;

  if (plan.effective_align_by == AlignBy::Pos) {
    plan.target_len = positional_target_len(streams, anchor_idx, policy.align);
    for (const auto& s : streams) {
      plan.source_index_by_stream.push_back(pluss::mic::AlignmentMap::positional(
          pluss::mic::ObservationDomain::dense(s.size()), plan.target_len));
    }

    std::vector<std::int64_t> idx(static_cast<std::size_t>(plan.target_len));
    for (std::int64_t i = 0; i < plan.target_len; ++i) idx[static_cast<std::size_t>(i)] = i;
    plan.label_axis = pluss::table::Shelf(pluss::make_series(idx, {plan.target_len}));
    return plan;
  }

  // Fast path: every stream carries the anchor's labels (the same payload, or
  // equal values by one vectorized comparison). Every alignment mode then
  // keeps the anchor's rows in order, so the plan is the identity: no label is
  // turned into a string and nothing is gathered. Duplicate labels are fine
  // here (row i is row i in every key), as they are on a DataFrame; only the
  // general path, which matches labels across keys, needs them unique.
  {
    const auto& anchor_label = *streams[static_cast<std::size_t>(anchor_idx)].label();
    const auto same_labels = [&](const pluss::table::Shelf& other) {
      if (pluss::table::detail::same_payload(other, anchor_label)) return true;
      if (other.size() != anchor_label.size() || other.kind() != anchor_label.kind()) return false;
      if (pluss::table::detail::has_mask(other) || pluss::table::detail::has_mask(anchor_label)) return false;
      return other.eq(anchor_label).all().to_int() != 0;
    };
    const bool shared = std::all_of(streams.begin(), streams.end(),
                                    [&](const Stream& s) { return same_labels(*s.label()); });
    if (shared) {
      plan.target_len = anchor_label.size();
      for (std::size_t i = 0; i < streams.size(); ++i)
        plan.source_index_by_stream.push_back(pluss::mic::AlignmentMap::positional(
            pluss::mic::ObservationDomain::dense(plan.target_len), plan.target_len));
      plan.label_axis = anchor_label;
      return plan;
    }
  }

  // Integer labels (the default case labels) are matched as integers, other
  // labels as text; the plan is the same either way.
  const bool integer_labels = std::all_of(streams.begin(), streams.end(), [](const Stream& s) {
    const auto& l = *s.label();
    return l.kind() == pluss::table::ShelfKind::Series && !pluss::table::detail::has_mask(l) &&
           l.as_series().scalar_type() == pluss::codem::ScalarType::Int64;
  });
  if (integer_labels) {
    std::vector<std::vector<std::int64_t>> labels;
    labels.reserve(streams.size());
    for (const auto& s : streams)
      labels.push_back(s.label()->as_series().to(pluss::codem::Platform::CPU).contiguous().host<std::int64_t>());
    finish_label_plan(labels, streams, static_cast<std::size_t>(anchor_idx), policy.align, plan,
                      [](const std::vector<std::int64_t>& target) {
                        return pluss::table::Shelf(pluss::make_series(
                            target, {static_cast<std::int64_t>(target.size())}));
                      });
  } else {
    std::vector<std::vector<std::string>> labels;
    labels.reserve(streams.size());
    for (const auto& s : streams) labels.push_back(labels_from_stream(s));
    finish_label_plan(labels, streams, static_cast<std::size_t>(anchor_idx), policy.align, plan,
                      [](const std::vector<std::string>& target) {
                        return pluss::table::Shelf(pluss::make_note(
                            target, {static_cast<std::int64_t>(target.size())}));
                      });
  }
  return plan;
}

std::string unique_label_feature_name(std::string base, const std::unordered_set<std::string>& taken) {
  if (taken.find(base) == taken.end()) return base;
  std::string candidate = base + "_label";
  std::int64_t suffix = 1;
  while (taken.find(candidate) != taken.end()) {
    candidate = pluss::tils::OutputEngine::format("{}_{}", base, suffix++);
  }
  return candidate;
}

Catalog catalog_from_raw_batch(pluss::loader::CsvRawBatch raw,
                               const pluss::loader::ReadCsvOptions& infer_options,
                               const KindelizePolicy& policy = {}) {
  cut_absent_cells(raw, infer_options.ragged);
  std::optional<pluss::table::Shelf> case_axis = std::nullopt;
  if (raw.cases.has_value()) {
    case_axis = pluss::table::detail::infer_shelf_from_raw_csv_column(*raw.cases, infer_options);
  }

  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(raw.features.size() + (policy.materialize_label ? 1u : 0u));
  std::unordered_set<std::string> names;
  names.reserve(raw.features.size() * 2);

  for (const auto& col : raw.features) {
    auto feature = pluss::table::detail::infer_shelf_from_raw_csv_column(col, infer_options);

    std::optional<pluss::table::Shelf> stream_label = std::nullopt;
    if (policy.attach_labels && case_axis.has_value() && case_axis->size() == feature.size()) {
      stream_label = case_axis;
    }

    names.insert(col.name);
    out.emplace_back(col.name, Stream::from_shelf(feature, std::move(stream_label)));
  }

  if (policy.materialize_label && case_axis.has_value()) {
    PLUSS_CHECK(names.find(policy.label_key) == names.end(),
                "Catalog::kindelize: label key collides with existing feature '" + policy.label_key + "'");
    out.emplace_back(policy.label_key, Stream::from_shelf(*case_axis));
  }

  return Catalog(std::move(out));
}

Catalog catalog_from_batch(pluss::loader::CsvBatch batch, const KindelizePolicy& policy = {}) {
  std::vector<std::pair<std::string, Stream>> out;
  out.reserve(batch.features.size() + (policy.materialize_label ? 1u : 0u));

  const auto case_axis = batch.cases;
  std::unordered_set<std::string> names;
  names.reserve(batch.features.size() * 2);
  for (auto& [name, feature] : batch.features) {
    auto s = policy.attach_labels
        ? Stream::from_shelf(feature, case_axis)
        : Stream::from_shelf(feature);
    names.insert(name);
    out.emplace_back(std::move(name), std::move(s));
  }

  if (policy.materialize_label && case_axis.has_value()) {
    PLUSS_CHECK(names.find(policy.label_key) == names.end(),
                "Catalog::kindelize: label key collides with existing feature '" + policy.label_key + "'");
    out.emplace_back(policy.label_key, Stream::from_shelf(*case_axis));
  }

  return Catalog(std::move(out));
}

} // namespace

namespace detail {
struct CatalogKeyHash {
  using is_transparent = void;
  std::size_t operator()(std::string_view key) const noexcept {
    return std::hash<std::string_view>{}(key);
  }
};

class CatalogImpl final : public pluss::msharp::RefCounted {
public:
  CatalogImpl() = default;

  explicit CatalogImpl(std::vector<std::pair<std::string, Stream>> streams) {
    keys_.reserve(streams.size());
    streams_.reserve(streams.size());
    for (auto& [k, s] : streams) {
      PLUSS_CHECK(!k.empty(), "Catalog: key cannot be empty");
      PLUSS_CHECK(s.defined(), "Catalog: stream is undefined");
      PLUSS_CHECK(key_to_pos_.find(k) == key_to_pos_.end(), "Catalog: duplicate key '" + k + "'");
      const auto idx = static_cast<std::int64_t>(keys_.size());
      key_to_pos_.emplace(k, idx);
      keys_.push_back(std::move(k));
      streams_.push_back(std::move(s));
    }
  }

  std::vector<std::string> keys_{};
  std::vector<Stream> streams_{};
  std::unordered_map<std::string, std::int64_t, CatalogKeyHash, std::equal_to<>> key_to_pos_{};
  std::string title_{};
  std::optional<RaggedPolicy> policy_{};  // the ragged policy the Catalog carries
  std::optional<LabelLevels> levels_{};   // the named levels of the entry labels (see CatalogLabels.inc)
};

std::optional<LabelLevels> CatalogLevels::get(const Catalog& catalog) { return catalog.impl_ref_().levels_; }

Catalog CatalogLevels::with(Catalog catalog, std::optional<LabelLevels> levels) {
  catalog.mut_impl_().levels_ = std::move(levels);
  return catalog;
}
} // namespace detail


namespace {
// A result keeps the ragged policy its source carries.
Catalog carry_policy(Catalog out, const Catalog& from) {
  // The label levels go with the policy; they only apply where the labels still join that many levels (see
  // CatalogLabels.inc), so a result whose labels changed simply has none.
  if (auto levels = detail::CatalogLevels::get(from)) out = detail::CatalogLevels::with(std::move(out), std::move(levels));
  if (auto policy = from.ragged()) return out.ragged(*policy);
  return out;
}
} // namespace

#include "kindle/ops/catalog/CatalogLifecycleAndIO.inc"
#include "kindle/ops/catalog/CatalogCoreOps.inc"
#include "kindle/ops/catalog/CatalogReduce.inc"
#include "kindle/ops/catalog/CatalogJoin.inc"
#include "kindle/ops/catalog/CatalogPersist.inc"
#include "kindle/ops/catalog/CatalogAccessors.inc"
#include "kindle/ops/catalog/CatalogTextAndMutation.inc"
#include "kindle/ops/catalog/CatalogTabelizeAndInternals.inc"
#include "kindle/ops/catalog/CatalogBinary.inc"
#include "kindle/ops/catalog/CatalogRows.inc"
#include "kindle/ops/catalog/CatalogPlotRows.inc"
#include "kindle/ops/catalog/CatalogLabels.inc"
#include "kindle/ops/catalog/CatalogSearch.inc"
#include "kindle/ops/catalog/CatalogReshape.inc"
#include "kindle/ops/catalog/CatalogSql.inc"
#include "kindle/ops/catalog/CatalogGroup.inc"
#include "kindle/ops/catalog/CatalogSort.inc"
#include "kindle/ops/catalog/CatalogTs.inc"

} // namespace pluss::kindle

namespace pluss::kindle {

// A column that ends in cells holding the absent-cell tag (what a ragged catalog is written with) is a stream shorter than the
// others: those cells are cut off, so the stream has its own length again and no null stands in for a record it never had.
// With ragged = true the empty cells at the end are cut off too (a file made by hand with columns of different lengths);
// with ragged = false nothing is cut. A file without the tag, read without ragged = true, is a rectangle as ever.
void cut_absent_cells(pluss::loader::CsvRawBatch& raw, std::optional<bool> ragged) {
  if (ragged.has_value() && !*ragged) return;
  const bool trim_empty = ragged.value_or(false);
  const auto absent = [trim_empty](std::string_view cell) {
    if (cell == kAbsentCell) return true;
    return trim_empty && cell.find_first_not_of(" \t\r\n") == std::string_view::npos;
  };
  for (auto& column : raw.features) {
    const bool noted = column.note_values.has_value();
    const std::size_t total = noted ? static_cast<std::size_t>(column.note_values->numel()) : column.values.size();
    if (total == 0) continue;
    const auto cell_at = [&](std::size_t i) -> std::string_view {
      return noted ? column.note_values->at(static_cast<std::int64_t>(i)) : std::string_view(column.values[i]);
    };
    if (!absent(cell_at(total - 1))) continue;  // the usual case: one comparison and on to the next column
    std::size_t keep = total - 1;
    while (keep > 0 && absent(cell_at(keep - 1))) --keep;
    if (noted) {
      column.values.clear();
      column.values.reserve(keep);
      for (std::size_t i = 0; i < keep; ++i) column.values.emplace_back(cell_at(i));
      column.note_values.reset();
    } else {
      column.values.resize(keep);
    }
  }
}

}  // namespace pluss::kindle
