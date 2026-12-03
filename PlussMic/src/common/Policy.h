#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

#include "common/FillValue.h"

namespace pluss::mic::Policy {

// Shared observation policy. Table's dense domain is the fast case; Kindle
// and Scribble can also use shorter, anchored, or sparse domains.
// Rows: selecting or reordering rows (an entry position across keys), whose
// defaults keep absence as absence and pad nothing.
enum class Operation : std::uint8_t {
  Reduce, Elementwise, Relational, Pairwise, Plot, Rectangular, Persist, Rows,
};
enum class Domain : std::uint8_t { Longest, Shortest, Exact, Anchor };
enum class Matching : std::uint8_t { Head, Tail, Label };
// What an absent entry becomes. Skip keeps it absent; the others pad it
// (opt-in): Null with a null, Fill with a value (fill, or fills per key),
// ForwardFill/BackwardFill with the nearest present entry, Interpolate with
// the straight line between the nearest present entries on each side (by
// position, or by the labels when they are numbers or times; numeric keys).
enum class Absent : std::uint8_t {
  Skip, Null, Fill, ForwardFill, BackwardFill, Error, Interpolate,
};
enum class Nulls : std::uint8_t { Skip, Propagate };
enum class Materialize : std::uint8_t { Preserve, Pad };
enum class Loss : std::uint8_t { Report, Error };

// A depth plot that draws one grid from several 2D slices needs an entry
// domain across slices, independently of the alignment within each slice.
enum class PlotDepthMatching : std::uint8_t { Auto, Label, Position };
enum class PlotDepthDomain : std::uint8_t { Outer, Inner, Left, Right, Strict };
enum class PlotMissingKey : std::uint8_t { Error, Gap };

struct PlotDepthAlignment {
  PlotDepthMatching matching{PlotDepthMatching::Auto};
  PlotDepthDomain domain{PlotDepthDomain::Outer};
  // Gap preserves a Catalog's depth position and leaves the absent key's
  // plotted values empty. A key absent from every Catalog is still an error.
  PlotMissingKey missing_key{PlotMissingKey::Error};
};

struct Ragged {
  Domain domain{Domain::Longest};
  Matching alignment{Matching::Head};
  Absent absent{Absent::Skip};
  Nulls nulls{Nulls::Skip};
  Materialize materialize{Materialize::Preserve};
  Loss loss{Loss::Report};
  std::int64_t min_support{1};
  // absent Fill: one value of any kind (number, text, time, duration) for the
  // whole Catalog, and/or values for given keys, which take precedence.
  std::optional<FillValue> fill{};
  std::unordered_map<std::string, FillValue> fills{};
  std::optional<std::string> anchor_stream{};

  static Ragged defaults(Operation op);
  void validate(std::string_view where) const;
  bool operator==(const Ragged& other) const = default;
};

} // namespace pluss::mic::Policy
