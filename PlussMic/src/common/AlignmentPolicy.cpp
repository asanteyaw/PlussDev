#include "common/AlignmentPolicy.h"

#include <limits>
#include <utility>

#include "CodeM/core/Errors.h"

namespace pluss::mic {

AlignmentMap AlignmentMap::positional(ObservationDomain domain, std::int64_t output_size) {
  PLUSS_CHECK(output_size >= 0, "AlignmentMap: output size must be nonnegative");
  AlignmentMap out;
  out.domain_ = std::move(domain);
  out.size_ = output_size;
  return out;
}

AlignmentMap AlignmentMap::gather(std::vector<std::int64_t> physical_rows) {
  PLUSS_CHECK(physical_rows.size() <= static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()),
              "AlignmentMap: too many rows");
  for (const auto row : physical_rows) {
    PLUSS_CHECK(row >= -1, "AlignmentMap: physical row must be nonnegative or -1 for absence");
  }
  bool identity = true;
  for (std::size_t i = 0; i < physical_rows.size(); ++i) {
    if (physical_rows[i] != static_cast<std::int64_t>(i)) {
      identity = false;
      break;
    }
  }
  if (identity) {
    const auto size = static_cast<std::int64_t>(physical_rows.size());
    return positional(ObservationDomain::dense(size), size);
  }
  AlignmentMap out;
  out.size_ = static_cast<std::int64_t>(physical_rows.size());
  out.gather_ = std::move(physical_rows);
  out.gathered_ = true;
  return out;
}

bool AlignmentMap::identity_for(std::int64_t source_size) const noexcept {
  return !gathered_ && source_size == size_ &&
         domain_.form() == ObservationDomain::Form::Dense &&
         domain_.size() == size_;
}

ObservationLocation AlignmentMap::locate(std::int64_t output_row) const noexcept {
  if (output_row < 0 || output_row >= size_) return {};
  if (!gathered_) return domain_.locate(output_row);
  const auto physical = gather_[static_cast<std::size_t>(output_row)];
  if (physical < 0) return {};
  return {ObservationState::Value, physical};
}

} // namespace pluss::mic
