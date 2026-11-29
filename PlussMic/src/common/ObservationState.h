#pragma once

#include <cstdint>
#include <optional>

namespace pluss::mic {

// Validity applies only to an observation that exists. NaN and infinities are
// values; they do not change this state.
enum class ObservationState : std::uint8_t {
  Value,
  Null,
  Absent,
};

struct ObservationLocation {
  ObservationState state{ObservationState::Absent};
  std::optional<std::int64_t> physical_position{};

  // Apply a validity bit after the domain has located the observation.
  // An absent position cannot become a null merely because `valid` is false.
  constexpr ObservationLocation with_validity(bool valid) const noexcept {
    if (state == ObservationState::Absent) return *this;
    return {valid ? ObservationState::Value : ObservationState::Null,
            physical_position};
  }
};

} // namespace pluss::mic
