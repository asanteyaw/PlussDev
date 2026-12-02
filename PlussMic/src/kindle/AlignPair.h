#pragma once

// Internal: how Catalog lines two streams up for a binary operation (one policy-aware rule, defined once in
// ops/catalog/CatalogBinary.inc). Registry reuses it, on each field's positions, for the pairs of fields it cannot
// hand to Catalog (a field of mixed kinds).

#include <optional>
#include <string_view>

#include "kindle/Ragged.h"
#include "kindle/Stream.h"
#include "table/Shelf.h"

namespace pluss::kindle::detail {

struct AlignedStreams {
  pluss::table::Shelf left;
  pluss::table::Shelf right;
  std::optional<pluss::table::Shelf> labels;  // the labels of the aligned entries, when entries were matched by label
};

// Catalog's default for a binary operation: Elementwise with absent Skip (a result holds the entries both sides have).
RaggedPolicy binary_default_policy();

// The two streams aligned under `policy`. `automatic`: no policy was given, so entries match by label when both
// streams are labelled, else by position from the head.
AlignedStreams align_streams(const Stream& a, const Stream& b, const RaggedPolicy& policy, bool automatic,
                             std::string_view where);

}  // namespace pluss::kindle::detail
