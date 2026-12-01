#include "common/Policy.h"

#include "CodeM/core/Errors.h"
#include <pluss/tils/kit/output.h>

namespace pluss::mic::Policy {

Ragged Ragged::defaults(Operation op) {
  Ragged p;
  switch (op) {
    case Operation::Reduce:
    case Operation::Plot:
    case Operation::Rows:
      break;
    case Operation::Elementwise:
    case Operation::Relational:
      break;  // absence stays absence: padding is the user's choice (absent Null, Fill, ...)
    case Operation::Pairwise:
      p.domain = Domain::Shortest;
      break;
    case Operation::Rectangular:
      // The user asked for one table (tabelize): the one kind that pads by default.
      p.absent = Absent::Null;
      p.materialize = Materialize::Pad;
      break;
    case Operation::Persist:
      p.loss = Loss::Error;
      break;
  }
  return p;
}

void Ragged::validate(std::string_view where) const {
  PLUSS_CHECK(min_support >= 1,
              pluss::tils::OutputEngine::format("{}: min_support must be >= 1", where));
  PLUSS_CHECK((absent == Absent::Fill) == (fill.has_value() || !fills.empty()),
              pluss::tils::OutputEngine::format("{}: a fill value (fill, or fills per key) is required exactly when absent == Fill", where));
  PLUSS_CHECK((domain == Domain::Anchor) == anchor_stream.has_value(),
              pluss::tils::OutputEngine::format("{}: an anchor stream is required exactly when domain == Anchor", where));
}

} // namespace pluss::mic::Policy
