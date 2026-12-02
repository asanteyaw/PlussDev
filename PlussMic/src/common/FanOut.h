#pragma once

// Whether independent pieces of work (the fields of a registry, the keys of a catalog) are worth running side by side
// with pluss::tils::parfor. One rule for every PlussMic caller, from measurements (10 threads, best of seven; a
// reduction, a binary operation and a plain loop over the pieces compared). Callers must also make sure no two
// pieces share state that threads would race on (Registry: a Slot's caches).

#include <algorithm>
#include <cstdint>

#include <pluss/tils/kit/parallel.h>

namespace pluss::mic {

// A Series operation spreads its own work over the cores from about this many elements (the threshold CodeM's kernels
// use, 2^20); below it, pieces are worth running side by side.
inline constexpr std::int64_t kSeriesParallelCells = std::int64_t{1} << 20;
// Handing a piece to another thread costs about what reducing this many cells costs (measured: 400 pieces of 1,000 to
// 4,000 cells ran slower side by side, of 16,000 or more faster), so a piece must average more than this to pay.
inline constexpr std::int64_t kFanOutMinPieceCells = std::int64_t{1} << 13;
// Waking the pool has a fixed cost that about this many cells in all repay (2 to 4 pieces of 100,000 ran slower side by
// side, 8 or more faster).
inline constexpr std::int64_t kFanOutMinCells = std::int64_t{1} << 19;

// `count` independent pieces holding `total` cells, the biggest `biggest`: run them side by side?
inline bool fan_out_worth(std::int64_t count, std::int64_t total, std::int64_t biggest) {
  if (count < 2 || total < kFanOutMinCells || total / count < kFanOutMinPieceCells) return false;
  // Pieces too small for a Series operation to spread by itself gain from running side by side; so do any pieces when
  // there are enough to keep every core busy (each then runs on its own thread).
  return biggest < kSeriesParallelCells || count >= pluss::tils::threads();
}

}  // namespace pluss::mic
