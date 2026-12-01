// The real root of x^3 - 2x - 5 = 0.
#include <pluss/ma.h>
#include <iomanip>
#include <iostream>

namespace roots = pluss::subsp::math::roots;
using pluss::Series;

int main() {
  const auto f64 = pluss::ScalarType::Float64;
  const roots::Fn f = [](const Series& x) { return x.pow(3.0) - x * 2.0 - 5.0; };
  const auto r = roots::bisect(f, pluss::make_series({2.0}).to(f64), pluss::make_series({3.0}).to(f64));
  std::cout << std::setprecision(12) << "root: " << r.root.items<double>()[0] << "\n";
}
