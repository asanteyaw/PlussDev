#pragma once

#include <cstdint>
#include <vector>

#include "common/ObservationState.h"

namespace pluss::mic {

// Maps a logical frame row to a physical position in one 1D payload. Dense
// and range domains need no per-row mapping; sparse positions support interior
// absence without storing placeholder nulls in the payload.
class ObservationDomain {
public:
  enum class Form : std::uint8_t { Dense, Range, Sparse };

  static ObservationDomain dense(std::int64_t count);
  static ObservationDomain range(std::int64_t begin, std::int64_t count);
  static ObservationDomain sparse(std::vector<std::int64_t> positions);

  Form form() const noexcept { return form_; }
  std::int64_t size() const noexcept { return count_; }
  std::int64_t logical_extent() const noexcept;
  ObservationLocation locate(std::int64_t logical_row) const noexcept;
  const std::vector<std::int64_t>& positions() const noexcept { return positions_; }

private:
  Form form_{Form::Dense};
  std::int64_t begin_{0};
  std::int64_t count_{0};
  std::vector<std::int64_t> positions_{};
};

} // namespace pluss::mic
