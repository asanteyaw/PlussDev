#include "common/ObservationDomain.h"

#include <algorithm>
#include <limits>
#include <utility>

#include "CodeM/core/Errors.h"

namespace pluss::mic {

ObservationDomain ObservationDomain::dense(std::int64_t count) {
  PLUSS_CHECK(count >= 0, "ObservationDomain: dense count must be nonnegative");
  ObservationDomain out;
  out.count_ = count;
  return out;
}

ObservationDomain ObservationDomain::range(std::int64_t begin, std::int64_t count) {
  PLUSS_CHECK(begin >= 0 && count >= 0 &&
                  begin <= std::numeric_limits<std::int64_t>::max() - count,
              "ObservationDomain: invalid range");
  ObservationDomain out;
  out.form_ = Form::Range;
  out.begin_ = begin;
  out.count_ = count;
  return out;
}

ObservationDomain ObservationDomain::sparse(std::vector<std::int64_t> positions) {
  PLUSS_CHECK(positions.size() <= static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()),
              "ObservationDomain: too many positions");
  PLUSS_CHECK(positions.empty() || positions.front() >= 0,
              "ObservationDomain: positions must be nonnegative");
  PLUSS_CHECK(positions.empty() || positions.back() < std::numeric_limits<std::int64_t>::max(),
              "ObservationDomain: final position is too large");
  PLUSS_CHECK(std::adjacent_find(positions.begin(), positions.end(),
                                [](auto left, auto right) { return left >= right; }) == positions.end(),
              "ObservationDomain: positions must be strictly increasing");
  ObservationDomain out;
  out.form_ = Form::Sparse;
  out.count_ = static_cast<std::int64_t>(positions.size());
  out.positions_ = std::move(positions);
  return out;
}

std::int64_t ObservationDomain::logical_extent() const noexcept {
  if (form_ == Form::Sparse) return positions_.empty() ? 0 : positions_.back() + 1;
  return begin_ + count_;
}

ObservationLocation ObservationDomain::locate(std::int64_t logical_row) const noexcept {
  if (logical_row < 0) return {};
  if (form_ == Form::Sparse) {
    const auto found = std::lower_bound(positions_.begin(), positions_.end(), logical_row);
    if (found == positions_.end() || *found != logical_row) return {};
    return {ObservationState::Value, static_cast<std::int64_t>(found - positions_.begin())};
  }
  if (logical_row < begin_ || logical_row >= begin_ + count_) return {};
  return {ObservationState::Value, logical_row - begin_};
}

} // namespace pluss::mic
