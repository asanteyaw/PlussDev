#pragma once

// The one place that decides what a missing record means.
//
// A Catalog's streams may have different lengths. Three different things can
// be "missing", and operations treat them differently:
//   absent      the stream has no record at that index (it ended, or skips it)
//   null        the record exists but its value is invalid
//   no partner  a relational output row has no counterpart on one side
//               (it materializes as null, but is reported separately)
//
// A RaggedPolicy answers the questions an operation has about them; every
// operation class has a documented default (RaggedPolicy::defaults) and every
// departure from it is an explicit field. Older option structs
// (TabelizePolicy, CatalogReduceOptions, ...) remain as sugar and convert to
// and from this one. Design notes: docs/RAGGED_POLICY_DESIGN.md.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common/ObservationState.h"
#include "common/Policy.h"

namespace pluss::kindle {

// What a file written from a ragged catalog holds in the cells a shorter stream does not have, so that reading the file back
// gives the streams their own lengths again. It is not a null (a null is a record whose value is missing) and not an empty
// cell: a cell holding exactly this text, at the end of a column, is a record the stream never had.
inline constexpr std::string_view kAbsentCell = "<pluss:absent>";

}  // namespace pluss::kindle

namespace pluss::loader {
struct CsvRawBatch;
}
namespace pluss::table {
class DataFrame;
}

namespace pluss::kindle {

// File I/O of ragged data, shared by Catalog and (through a Catalog) Registry, so the two cannot differ.
//
// io_frame_of: the rectangle a catalog is written as. Equal-length streams are written as they are; a ragged catalog has each
// shorter stream written as text with the absent-cell tag after its last record (a null stays an empty cell).
pluss::table::DataFrame io_frame_of(const class Catalog& catalog);
// cut_absent_cells: the readers' half. Cuts the absent-cell tag off the end of every column of what a file held (with
// ragged = true, the empty cells too; with ragged = false, nothing), so each stream has its own length again. A column that does
// not end in the tag costs one comparison.
void cut_absent_cells(pluss::loader::CsvRawBatch& raw, std::optional<bool> ragged);

class Catalog;
struct TabelizePolicy;
struct CatalogReduceOptions;

using OpClass = pluss::mic::Policy::Operation;
using RaggedDomain = pluss::mic::Policy::Domain;
using RaggedAlignment = pluss::mic::Policy::Matching;
using RaggedAbsent = pluss::mic::Policy::Absent;
using RaggedNulls = pluss::mic::Policy::Nulls;
using RaggedMaterialize = pluss::mic::Policy::Materialize;
using RaggedLoss = pluss::mic::Policy::Loss;
using RaggedPolicy = pluss::mic::Policy::Ragged;

// How a catalog's streams sit in one shared index space under a policy.
// Index space: [0, longest). Head alignment starts every stream at 0; Tail
// alignment ends every stream at `longest`. The policy keeps the window
// [window_begin, window_end) of it.
struct RaggedLayout {
  std::vector<std::string> keys{};
  std::vector<std::int64_t> extent{};  // records per stream
  std::vector<std::int64_t> offset{};  // where each stream starts in the index space
  std::int64_t longest{0};
  std::int64_t shortest{0};
  std::int64_t window_begin{0};
  std::int64_t window_end{0};

  std::int64_t domain() const { return window_end - window_begin; }
  bool ragged() const { return longest != shortest; }
  // Indices of the longest extent the policy cuts away (0 unless Shortest/Anchor).
  std::int64_t trimmed() const { return longest - domain(); }
  std::int64_t streams() const { return static_cast<std::int64_t>(extent.size()); }

  // For each index of [window_begin, window_end): how many streams have a
  // record there (O(streams + longest), no per-stream sweep).
  std::vector<std::int64_t> presence() const;

  // Resolve one positional observation in the selected window. The caller can
  // then apply the input stream's validity bit at `physical_position` through
  // ObservationLocation::with_validity(). Label alignment is resolved by the
  // calling operation and does not use this positional mapping.
  pluss::mic::ObservationLocation locate_positional(std::size_t stream_index,
                                                    std::int64_t row) const;

  // Stream position of window record r is r + shift_of(stream key).
  std::int64_t shift_of(std::string_view key) const;

  // Resolve the layout. Throws for RaggedDomain::Exact on a ragged catalog,
  // for a missing anchor stream, and (RaggedLoss::Error) when the policy would
  // cut records. A Label alignment is resolved by the operation itself, since
  // it needs the labels; the layout then describes positions.
  static RaggedLayout of(const Catalog& catalog, const RaggedPolicy& policy, std::string_view where);
};

// -- conversions between the policy and the older option structs --------------

// Reductions: align -> domain, ended -> absent, anchor, min_streams -> min_support,
// skipnull -> nulls. fill_scalar / label alignment have no jagged equivalent and
// stay on the padding path (see CatalogReduceOptions).
RaggedPolicy to_ragged(const CatalogReduceOptions& options);
CatalogReduceOptions from_ragged(const RaggedPolicy& policy, const CatalogReduceOptions& base);

// Tabelize: Strict/Inner/Outer (+ Left with an anchor stream) and the fill modes.
RaggedPolicy to_ragged(const TabelizePolicy& policy);

// The tabelize executor's vocabulary for a policy. Tabelize always returns a
// rectangle, so materialize is not consulted; Tail alignment is not supported
// by it and is rejected rather than approximated.
TabelizePolicy to_tabelize(const RaggedPolicy& policy, std::string_view where);

} // namespace pluss::kindle
