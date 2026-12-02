// DataFrame's drop rule (dropnull, dropnan, dropinf, ...) for the ragged tiers, driven by flags. Catalog builds the flags
// from its own streams, Registry from its slots (so a mixed field works too); both run this one function.
#pragma once

#include "kindle/catalog.h"

#include <cstdint>
#include <string>
#include <vector>

namespace pluss::kindle::detail {

// `bad` holds one Bool entry per entry of the target `name` (true: the entry is what the operation drops).
struct DropFlags {
  std::string name;
  Stream bad;
};

// By rows (by_key = false): the rows kept are those DataFrame keeps, where a target's entry counts as valid unless it
// is flagged: with `all` a row goes only when every target is flagged, with `threshold` >= 0 a row stays when at
// least that many targets are not flagged, else a row goes when any target is flagged. An entry a key does not have
// (absent) is never flagged. By key (by_key = true) the targets that fail the same rule over their own entries leave.
Catalog drop_flagged(const Catalog& data, const std::vector<DropFlags>& flags, bool all, std::int64_t threshold,
                     bool by_key);

}  // namespace pluss::kindle::detail
