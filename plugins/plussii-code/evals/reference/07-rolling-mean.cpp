// A 3-value trailing rolling mean of 1, 2, 3, 4, 5, 6.
#include <pluss/pluss.h>
#include <iostream>

int main() {
  using namespace pluss::table;
  const auto values = Shelf(pluss::make_series({1.0, 2.0, 3.0, 4.0, 5.0, 6.0}));
  std::cout << values.ts().rolling(3);
}
