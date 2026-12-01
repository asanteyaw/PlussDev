// The integral of sin(x) from 0 to pi.
#include <pluss/ma.h>
#include <cmath>
#include <iomanip>
#include <iostream>

namespace integ = pluss::subsp::math::integ;

int main() {
  const auto r = integ::quadra_scalar([](double t) { return std::sin(t); }, 0.0, 3.14159265358979323846);
  std::cout << std::setprecision(10) << "integral: " << r.value << "\n";
}
