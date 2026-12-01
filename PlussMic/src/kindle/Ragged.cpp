#include "kindle/Ragged.h"

#include <algorithm>


#include "CodeM/core/Errors.h"
#include "common/ObservationDomain.h"
#include "kindle/catalog.h"
#include <pluss/tils/kit/output.h>

namespace pluss::kindle {

std::vector<std::int64_t> RaggedLayout::presence() const {
  std::vector<std::int64_t> diff(static_cast<std::size_t>(longest) + 1, 0);
  for (std::size_t s = 0; s < extent.size(); ++s) {
    diff[static_cast<std::size_t>(offset[s])] += 1;
    diff[static_cast<std::size_t>(offset[s] + extent[s])] -= 1;
  }
  std::vector<std::int64_t> out(static_cast<std::size_t>(domain()), 0);
  std::int64_t running = 0;
  for (std::int64_t i = 0; i < window_end; ++i) {
    running += diff[static_cast<std::size_t>(i)];
    if (i >= window_begin) out[static_cast<std::size_t>(i - window_begin)] = running;
  }
  return out;
}

pluss::mic::ObservationLocation RaggedLayout::locate_positional(
    std::size_t stream_index, std::int64_t row) const {
  PLUSS_CHECK(stream_index < extent.size(), "RaggedLayout: stream index out of bounds");
  PLUSS_CHECK(row >= 0 && row < domain(), "RaggedLayout: row out of bounds");
  return pluss::mic::ObservationDomain::range(offset[stream_index], extent[stream_index])
      .locate(window_begin + row);
}

std::int64_t RaggedLayout::shift_of(std::string_view key) const {
  const auto it = std::find(keys.begin(), keys.end(), key);
  PLUSS_CHECK(it != keys.end(), pluss::tils::OutputEngine::format("RaggedLayout: no stream '{}'", key));
  return window_begin - offset[static_cast<std::size_t>(it - keys.begin())];
}

RaggedLayout RaggedLayout::of(const Catalog& catalog, const RaggedPolicy& policy, std::string_view where) {
  policy.validate(where);
  PLUSS_CHECK(catalog.defined(), pluss::tils::OutputEngine::format("{}: undefined catalog", where));
  RaggedLayout out;
  const auto& names = catalog.keys();
  out.keys = names;
  out.extent.reserve(names.size());
  for (const auto& name : names) out.extent.push_back(catalog.keys(name).size());
  if (out.extent.empty()) return out;

  out.longest = *std::max_element(out.extent.begin(), out.extent.end());
  out.shortest = *std::min_element(out.extent.begin(), out.extent.end());
  out.offset.assign(out.extent.size(), 0);
  if (policy.alignment == RaggedAlignment::Tail) {
    for (std::size_t s = 0; s < out.extent.size(); ++s) out.offset[s] = out.longest - out.extent[s];
  }

  switch (policy.domain) {
    case RaggedDomain::Longest:
      out.window_begin = 0;
      out.window_end = out.longest;
      break;
    case RaggedDomain::Shortest:
      out.window_begin = policy.alignment == RaggedAlignment::Tail ? out.longest - out.shortest : 0;
      out.window_end = out.window_begin + out.shortest;
      break;
    case RaggedDomain::Exact: {
      if (out.ragged()) {
        const auto lo = std::min_element(out.extent.begin(), out.extent.end()) - out.extent.begin();
        const auto hi = std::max_element(out.extent.begin(), out.extent.end()) - out.extent.begin();
        PLUSS_FAIL(pluss::tils::OutputEngine::format("{}: streams must have equal length but '{}' has {} records and '{}' has {}",
                               where, out.keys[static_cast<std::size_t>(lo)], out.shortest,
                               out.keys[static_cast<std::size_t>(hi)], out.longest));
      }
      out.window_begin = 0;
      out.window_end = out.longest;
      break;
    }
    case RaggedDomain::Anchor: {
      const auto it = std::find(out.keys.begin(), out.keys.end(), *policy.anchor_stream);
      PLUSS_CHECK(it != out.keys.end(),
                  pluss::tils::OutputEngine::format("{}: anchor stream '{}' is not in the catalog", where, *policy.anchor_stream));
      const auto s = static_cast<std::size_t>(it - out.keys.begin());
      out.window_begin = out.offset[s];
      out.window_end = out.offset[s] + out.extent[s];
      break;
    }
  }
  PLUSS_CHECK(policy.loss != RaggedLoss::Error || out.trimmed() == 0,
              pluss::tils::OutputEngine::format("{}: the policy would cut {} of {} index(es) and loss is set to Error", where,
                          out.trimmed(), out.longest));
  return out;
}

// -- conversions -----------------------------------------------------------------

RaggedPolicy to_ragged(const CatalogReduceOptions& options) {
  RaggedPolicy p = RaggedPolicy::defaults(OpClass::Reduce);
  switch (options.align) {
    case Align::Strict:
      p.domain = RaggedDomain::Exact;
      break;
    case Align::Inner:
      p.domain = RaggedDomain::Shortest;
      break;
    case Align::Outer:
      p.domain = RaggedDomain::Longest;
      break;
    case Align::Left:
    case Align::Right:
      PLUSS_FAIL("to_ragged: Align::Left/Right need a named anchor stream; use RaggedDomain::Anchor");
  }
  p.alignment = options.anchor == RaggedAnchor::Tail ? RaggedAlignment::Tail : RaggedAlignment::Head;
  if (options.align_by == AlignBy::Label) p.alignment = RaggedAlignment::Label;
  p.absent = options.ended == RaggedEnd::Null ? RaggedAbsent::Null : RaggedAbsent::Skip;
  p.nulls = options.skipnull ? RaggedNulls::Skip : RaggedNulls::Propagate;
  p.min_support = options.min_streams;
  if (options.fill_scalar.has_value()) {
    p.absent = RaggedAbsent::Fill;
    p.fill = options.fill_scalar;
  }
  return p;
}

RaggedPolicy to_ragged(const TabelizePolicy& policy) {
  RaggedPolicy p = RaggedPolicy::defaults(OpClass::Rectangular);
  switch (policy.align) {
    case Align::Strict:
      p.domain = RaggedDomain::Exact;
      break;
    case Align::Inner:
      p.domain = RaggedDomain::Shortest;
      break;
    case Align::Outer:
      p.domain = RaggedDomain::Longest;
      break;
    case Align::Left:
    case Align::Right:
      PLUSS_CHECK(policy.anchor.has_value(), "to_ragged: Align::Left/Right need TabelizePolicy::anchor");
      p.domain = RaggedDomain::Anchor;
      p.anchor_stream = policy.anchor;
      break;
  }
  p.alignment = policy.align_by == AlignBy::Label ? RaggedAlignment::Label : RaggedAlignment::Head;
  switch (policy.fill) {
    case FillPolicy::Null:
      p.absent = RaggedAbsent::Null;
      break;
    case FillPolicy::Scalar:
      PLUSS_CHECK(policy.fill_scalar.has_value() || !policy.fills.empty(),
                  "to_ragged: FillPolicy::Scalar needs fill_scalar or fills");
      p.absent = RaggedAbsent::Fill;
      p.fill = policy.fill_scalar;
      p.fills = policy.fills;
      break;
    case FillPolicy::ForwardFill:
      p.absent = RaggedAbsent::ForwardFill;
      break;
    case FillPolicy::BackwardFill:
      p.absent = RaggedAbsent::BackwardFill;
      break;
    case FillPolicy::Interpolate:
      p.absent = RaggedAbsent::Interpolate;
      break;
  }
  return p;
}

TabelizePolicy to_tabelize(const RaggedPolicy& policy, std::string_view where) {
  policy.validate(where);
  PLUSS_CHECK(policy.alignment != RaggedAlignment::Tail,
              pluss::tils::OutputEngine::format("{}: tabelize cannot align by Tail; use Head or Label", where));
  TabelizePolicy out;
  switch (policy.domain) {
    case RaggedDomain::Longest:
      out.align = Align::Outer;
      break;
    case RaggedDomain::Shortest:
      out.align = Align::Inner;
      break;
    case RaggedDomain::Exact:
      out.align = Align::Strict;
      break;
    case RaggedDomain::Anchor:
      out.align = Align::Left;
      out.anchor = policy.anchor_stream;
      break;
  }
  if (policy.absent == RaggedAbsent::Error) out.align = Align::Strict;
  out.align_by = policy.alignment == RaggedAlignment::Label ? AlignBy::Label : AlignBy::Pos;
  switch (policy.absent) {
    case RaggedAbsent::Fill:
      out.fill = FillPolicy::Scalar;
      out.fill_scalar = policy.fill;
      out.fills = policy.fills;
      break;
    case RaggedAbsent::Interpolate:
      out.fill = FillPolicy::Interpolate;
      break;
    case RaggedAbsent::ForwardFill:
      out.fill = FillPolicy::ForwardFill;
      break;
    case RaggedAbsent::BackwardFill:
      out.fill = FillPolicy::BackwardFill;
      break;
    default:
      out.fill = FillPolicy::Null;
      break;
  }
  return out;
}

// The inverse of to_ragged: the reduction options a ragged policy amounts to.
CatalogReduceOptions from_ragged(const RaggedPolicy& p, const CatalogReduceOptions& base) {
  constexpr const char* where = "Catalog reduction";
  p.validate(where);
  CatalogReduceOptions o = base;
  o.ragged.reset();
  switch (p.domain) {
    case RaggedDomain::Exact: o.align = Align::Strict; break;
    case RaggedDomain::Shortest: o.align = Align::Inner; break;
    case RaggedDomain::Longest: o.align = Align::Outer; break;
    case RaggedDomain::Anchor:
      PLUSS_FAIL(std::string(where) + ": domain Anchor is not a reduction across keys; select the rows first (loc, filter)");
  }
  o.align_by = p.alignment == RaggedAlignment::Label ? AlignBy::Label : AlignBy::Pos;
  o.anchor = p.alignment == RaggedAlignment::Tail ? RaggedAnchor::Tail : RaggedAnchor::Head;
  o.skipnull = p.nulls == RaggedNulls::Skip;
  o.min_streams = p.min_support;
  o.fill_scalar.reset();
  o.ended = RaggedEnd::Skip;
  switch (p.absent) {
    case RaggedAbsent::Skip: break;
    case RaggedAbsent::Null: o.ended = RaggedEnd::Null; break;
    case RaggedAbsent::Fill:
      PLUSS_CHECK(p.fills.empty() && p.fill && p.fill->is_number(),
                  std::string(where) + ": a reduction across keys fills with one number (fill), not per key");
      o.fill_scalar = p.fill->number(where);
      break;
    case RaggedAbsent::Error: break;  // checked against the Catalog by the caller
    case RaggedAbsent::ForwardFill:
    case RaggedAbsent::BackwardFill:
    case RaggedAbsent::Interpolate:
      PLUSS_FAIL(std::string(where) + ": absent ForwardFill, BackwardFill and Interpolate read along a key; a reduction across keys has no such neighbours");
  }
  return o;
}

} // namespace pluss::kindle
