// Mean and sample standard deviation of eight numbers.
#include <pluss/pluss.h>
#include <iostream>

int main() {
  const auto values = pluss::make_series({2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0});
  std::cout << "mean: " << values.mean().item<double>() << "\n";
  std::cout << "std: " << values.std().item<double>() << "\n";
}
