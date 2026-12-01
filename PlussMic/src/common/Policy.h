#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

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
enum class Absent : std::uint8_t {
  Skip, Null, Fill, ForwardFill, BackwardFill, Error,
};
enum class Nulls : std::uint8_t { Skip, Propagate };
enum class Materialize : std::uint8_t { Preserve, Pad };
enum class Loss : std::uint8_t { Report, Error };

struct Ragged {
  Domain domain{Domain::Longest};
  Matching alignment{Matching::Head};
  Absent absent{Absent::Skip};
  Nulls nulls{Nulls::Skip};
  Materialize materialize{Materialize::Preserve};
  Loss loss{Loss::Report};
  std::int64_t min_support{1};
  std::optional<double> fill{};
  std::optional<std::string> anchor_stream{};

  static Ragged defaults(Operation op);
  void validate(std::string_view where) const;
  bool operator==(const Ragged& other) const = default;
};

} // namespace pluss::mic::Policy
