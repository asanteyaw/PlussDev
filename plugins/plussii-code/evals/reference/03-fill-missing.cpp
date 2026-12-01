// Count the missing (NaN) values of a table, replace them with 0, and total what is left.
#include <pluss/pluss.h>
#include <cmath>
#include <iostream>

int main() {
  using namespace pluss::table;
  const double nan = std::nan("");
  const auto df = DataFrame({{"x", Shelf(pluss::make_series({1.0, nan, 3.0, nan}))},
                             {"y", Shelf(pluss::make_series({nan, 2.0, 3.0, 4.0}))}});
  const auto missing = df.isnan().sum().sum().to_dbl();
  const auto filled = df.fillnan(0.0);
  const auto total = filled.sum().sum().to_dbl();
  std::cout << "missing: " << missing << "\n";
  std::cout << "total after filling: " << total << "\n";
}
