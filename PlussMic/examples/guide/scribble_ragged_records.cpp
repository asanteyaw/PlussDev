// A Registry can have fields of unequal length. Every Slot cell is one scalar
// Pluss value; a shorter field means that later states have no entry.
#include <pluss/pluss.h>

#include <iostream>

using pluss::scribble::Registry;
using pluss::scribble::Slot;

int main() {
  Registry patients({
      {"patient", Slot({pluss::make_note("P-01"), pluss::make_note("P-02"),
                        pluss::make_note("P-03"), pluss::make_note("P-04")})},
      {"glucose", Slot({pluss::make_series(5.1), pluss::make_series(7.8),
                        pluss::make_series(8.2)})},
  });

  const auto names = *patients.get("patient");
  const auto glucose = *patients.get("glucose");
  std::cout << "patients " << names.size() << ", glucose entries " << glucose.size() << "\n";
  for (std::int64_t i = 0; i < names.size(); ++i) {
    std::cout << names.value(i).to_str() << ": ";
    if (i < glucose.size()) {
      std::cout << glucose.value(i).to_dbl();
    } else {
      std::cout << "no reading";
    }
    std::cout << '\n';
  }
}
