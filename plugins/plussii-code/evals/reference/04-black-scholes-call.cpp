// The Black-Scholes price of a European call: spot 100, strike 100, rate 5%, no dividends, volatility 20%, one year.
#include <pluss/ma.h>
#include <iostream>

namespace fin = pluss::subsp::math::finance;
namespace prc = fin::pricing;
namespace mod = fin::module;

int main() {
  const mod::Field field{.instrument = fin::instrument::make(prc::Call, 100.0, 1.0),
                         .market = fin::market::make(100.0, 0.05, 0.0),
                         .model = fin::model::BlackScholes{.volatility = pluss::make_series({0.2})},
                         .controls = {.engine = mod::Engine::Analytic}};
  std::cout << "call price: " << field.price().price.items<double>()[0] << "\n";
}
