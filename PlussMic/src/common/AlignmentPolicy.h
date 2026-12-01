#pragma once

#include <cstdint>
#include <vector>

#include "common/ObservationDomain.h"

namespace pluss::mic {

// One input's mapping into an aligned 2D output. Positional identity/range
// mapping is implicit; label matching uses an explicit gather map. A -1 gather
// entry means absence, not a null cell in the input.
class AlignmentMap {
public:
  static AlignmentMap positional(ObservationDomain domain, std::int64_t output_size);
  static AlignmentMap gather(std::vector<std::int64_t> physical_rows);

  std::int64_t size() const noexcept { return size_; }
  bool implicit() const noexcept { return !gathered_; }
  bool identity_for(std::int64_t source_size) const noexcept;
  ObservationLocation locate(std::int64_t output_row) const noexcept;
  // The positional domain of an implicit map (nullptr for a gather map).
  const ObservationDomain* positional_domain() const noexcept { return gathered_ ? nullptr : &domain_; }

private:
  ObservationDomain domain_{};
  std::vector<std::int64_t> gather_{};
  std::int64_t size_{0};
  bool gathered_{false};
};

} // namespace pluss::mic
