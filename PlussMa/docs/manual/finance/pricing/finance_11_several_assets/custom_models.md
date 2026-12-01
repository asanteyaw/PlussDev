<!-- generated from custom_models.md.in by PlussMa/docs/tools/render_guide.py; edit the template -->

# Custom models in a Chord

[Back to Several assets](../finance_11_several_assets.md)

An asset of a `Chord` is a `Field`, so an asset can carry its own simulator exactly as a `Field` does (see [Your own model: custom Monte Carlo](../finance_06_the_pricing_field/custom_models.md)). A book can then mix assets on the built-in models, priced by their closed forms and transforms, with assets on models that exist only as simulators, and price, differentiate and take the smile of all of them in one call.

## What changes for a custom asset

| Operation | A custom asset |
|---|---|
| `price()` | priced on its own, never merged with another asset into one call; the calls still run on several threads |
| `implied_vol()` | the implied volatilities of its own Monte Carlo prices, like any other asset |
| `batches()` | counts one call for it |
| `validate()` | validates it as its `Field` would, with its own `validate` |
| `simulate_paths()` | refused: joint simulation draws correlated shocks inside the built-in simulators, and a custom simulator draws its own |

Two assets merge only when one call can price both, which needs the same built-in model family and engine; a custom simulator is a function the `Chord` cannot look inside, so it is always its own call. Its result is the result of pricing its `Field` alone.

Because the calls run on several threads, **a simulator may be called concurrently** with another asset's, or with itself when the same callable serves two assets. A simulator that only reads its request and its own parameters is safe; one that writes to shared memory (a counter, a log, a cache) must synchronise it.

## Program 1: a book with built-in and custom assets

Four assets: an index option on Black-Scholes in closed form, a strip of calls on Heston by the COS engine, a strip of American puts on the two-regime model of the `Field` page, and a strip of calls on the constant-elasticity-of-variance diffusion. The two custom models are written once as simulators and handed to `Field`s by a small helper. The program prices the book, prints each asset with its model and engine, counts the calls, and checks that each asset's prices equal those of its `Field` priced alone and those of the book priced on one thread.

```cpp
#include <pluss/ma.h>
#include <pluss/tils/kit/output.h>

#include <cmath>
#include <cstdio>
#include <random>

namespace fin = pluss::subsp::math::finance;
namespace mod = fin::module;
using namespace pluss::tils;

// Two volatility regimes switching as a Markov chain; the regime is returned as state.
struct Regimes {
  double calm = 0.15, stressed = 0.45, to_stressed = 0.8, to_calm = 2.0;
  mod::Paths operator()(const mod::SimRequest &req) const {
    const auto n = static_cast<std::int64_t>(req.times.size());
    std::vector<double> asset(static_cast<std::size_t>(req.paths * n)), regime(asset.size());
    std::mt19937_64 rng(req.seed);
    std::normal_distribution<double> normal;
    std::uniform_real_distribution<double> uniform;
    for (std::int64_t p = 0; p < req.paths; ++p) {
      double s = req.spot;
      bool stress = false;
      for (std::int64_t j = 0; j < n; ++j) {
        if (j > 0) {
          const double dt = req.times[j] - req.times[j - 1], sigma = stress ? stressed : calm;
          s *= std::exp((req.rate - req.dividend_yield - 0.5 * sigma * sigma) * dt + sigma * std::sqrt(dt) * normal(rng));
          if (uniform(rng) < 1.0 - std::exp(-(stress ? to_calm : to_stressed) * dt)) stress = !stress;
        }
        asset[static_cast<std::size_t>(p * n + j)] = s;
        regime[static_cast<std::size_t>(p * n + j)] = stress ? 1.0 : 0.0;
      }
    }
    return mod::Paths{.asset = pluss::make_series(asset, {req.paths, n}, req.config),
                      .state = pluss::make_series(regime, {req.paths, n, 1}, req.config)};
  }
};

// Constant elasticity of variance, dS = (r - q) S dt + sigma S^beta dW, Euler steps absorbed at zero; req.vol scales sigma.
struct Cev {
  double sigma = 2.0, beta = 0.5;
  mod::Paths operator()(const mod::SimRequest &req) const {
    const double scale = req.vol ? *req.vol / 0.2 : 1.0;
    const auto n = static_cast<std::int64_t>(req.times.size());
    const auto z = pluss::series::randn({req.paths, n - 1}, req.config, req.seed);
    std::vector<pluss::Series> columns{pluss::series::full({req.paths, 1}, req.spot, req.config)};
    for (std::int64_t j = 1; j < n; ++j) {
      const double dt = req.times[j] - req.times[j - 1];
      const auto s = columns.back();
      columns.push_back(s.add(s.mul((req.rate - req.dividend_yield) * dt))
                            .add(s.pow(beta).mul(z.slice(1, j - 1, j)).mul(scale * sigma * std::sqrt(dt)))
                            .clamp_min(0.0));
    }
    const auto first = columns.front();
    columns.erase(columns.begin());
    return mod::Paths{.asset = first.unite(columns, 1)};
  }
};

mod::Field custom_field(mod::CustomModel model, std::vector<double> strikes, bool american = false) {
  mod::Field f{.instrument = american ? fin::instrument::american(fin::pricing::Put, 100.0, 1.0) : fin::instrument::make(fin::pricing::Call, 100.0, 1.0),
               .market = fin::market::make(100.0, 0.03, 0.0),
               .controls = {.engine = mod::Engine::MonteCarlo, .risk = mod::Risk::PriceOnly}};
  f.instrument.strike = pluss::make_series(strikes);
  f.controls.mc.paths = 40000;
  f.controls.mc.steps = 50;
  f.controls.mc.seed = 17;
  f.custom = std::move(model);
  return f;
}

int main() {
  OutputEngine out;
  mod::Field index{.instrument = fin::instrument::make(fin::pricing::Call, 5000.0, 1.0), .market = fin::market::make(5000.0, 0.03, 0.01),
                   .model = fin::model::BlackScholes{.volatility = pluss::make_series({0.15})}, .controls = {.engine = mod::Engine::Analytic}};
  mod::Field tech{.instrument = {.type = fin::pricing::Call, .strike = pluss::make_series({90.0, 100.0, 110.0}), .maturity = pluss::make_series({1.0})},
                  .market = fin::market::make(100.0, 0.03, 0.0), .model = fin::model::make(fin::model::Kind::Heston, {1.5, 0.04, 0.3, -0.7, 0.04}),
                  .controls = {.engine = mod::Engine::Cos, .risk = mod::Risk::PriceOnly}};
  mod::Chord book{{"index", index},
                  {"tech", tech},
                  {"regimes", custom_field({.name = "Two regimes", .simulate = Regimes{}}, {90.0, 100.0, 110.0}, true)},
                  {"cev", custom_field({.name = "CEV", .simulate = Cev{}}, {90.0, 100.0, 110.0})}};

  const auto result = book.price();
  for (const auto &name : result.names) {
    std::string prices;
    for (const double p : result[name].price.items<double>()) {
      char cell[32];
      std::snprintf(cell, sizeof cell, " %9.4f", p);
      prices += cell;
    }
    char head[64];
    std::snprintf(head, sizeof head, "%-8s %-12s %-11s", name.c_str(), book.at(name).model_name().c_str(), book.at(name).engine_name().c_str());
    out.writeln(std::string(head) + prices);
  }
  out.writeln("calls made by price():", book.batches());

  // Each asset's result is the result of pricing its Field alone, and threads change nothing.
  double largest = 0.0;
  auto serial = book;
  serial.parallel = false;
  const auto again = serial.price();
  for (const auto &name : result.names) {
    const auto chord_prices = result[name].price.items<double>();
    const auto alone = book.at(name).price().price.items<double>();
    const auto one_thread = again[name].price.items<double>();
    for (std::size_t i = 0; i < alone.size(); ++i)
      largest = std::max({largest, std::abs(chord_prices[i] - alone[i]), std::abs(chord_prices[i] - one_thread[i])});
  }
  out.writeln("largest difference from pricing alone or on one thread:", largest);
}
```

Output

```text
index    BlackScholes Analytic     344.6285
tech     Heston       Cos           15.7737    9.1933    4.4587
regimes  Two regimes  MonteCarlo     3.7014    7.5603   13.3459
cev      CEV          MonteCarlo    15.4591    9.3190    5.0530
calls made by price(): 4
largest difference from pricing alone or on one thread: 0
```

Four calls: the index and the Heston strip use different models and engines, so they cannot share a call, and each custom asset is its own. Every price in the book is identical, to the last digit, to the price of the same `Field` on its own and to the single-threaded book: each custom asset's simulator gets the same seed and the same grid however the book is priced.

## Program 2: the smile of a model you wrote

A model is often judged by the implied-volatility smile it produces. `Chord::implied_vol()` prices every asset and inverts each price with the Black-Scholes formula, so a book of custom assets gives their smiles side by side. The program compares three: geometric Brownian motion at 20% (whose implied volatility must be flat at 20%), the CEV diffusion with {math}`\beta=0.5`, and the two-regime model. Each strike is read from its **out-of-the-money** option, a put below the spot and a call at and above it: a deep in-the-money option is mostly intrinsic value, and a small Monte Carlo error in its price is a large error in its volatility.

```cpp
#include <pluss/ma.h>
#include <pluss/tils/kit/output.h>

#include <cmath>
#include <cstdio>
#include <random>

namespace fin = pluss::subsp::math::finance;
namespace mod = fin::module;
using namespace pluss::tils;

// Two volatility regimes switching as a Markov chain; the regime is returned as state.
struct Regimes {
  double calm = 0.15, stressed = 0.45, to_stressed = 0.8, to_calm = 2.0;
  mod::Paths operator()(const mod::SimRequest &req) const {
    const auto n = static_cast<std::int64_t>(req.times.size());
    std::vector<double> asset(static_cast<std::size_t>(req.paths * n)), regime(asset.size());
    std::mt19937_64 rng(req.seed);
    std::normal_distribution<double> normal;
    std::uniform_real_distribution<double> uniform;
    for (std::int64_t p = 0; p < req.paths; ++p) {
      double s = req.spot;
      bool stress = false;
      for (std::int64_t j = 0; j < n; ++j) {
        if (j > 0) {
          const double dt = req.times[j] - req.times[j - 1], sigma = stress ? stressed : calm;
          s *= std::exp((req.rate - req.dividend_yield - 0.5 * sigma * sigma) * dt + sigma * std::sqrt(dt) * normal(rng));
          if (uniform(rng) < 1.0 - std::exp(-(stress ? to_calm : to_stressed) * dt)) stress = !stress;
        }
        asset[static_cast<std::size_t>(p * n + j)] = s;
        regime[static_cast<std::size_t>(p * n + j)] = stress ? 1.0 : 0.0;
      }
    }
    return mod::Paths{.asset = pluss::make_series(asset, {req.paths, n}, req.config),
                      .state = pluss::make_series(regime, {req.paths, n, 1}, req.config)};
  }
};

// Constant elasticity of variance, dS = (r - q) S dt + sigma S^beta dW, Euler steps absorbed at zero; req.vol scales sigma.
struct Cev {
  double sigma = 2.0, beta = 0.5;
  mod::Paths operator()(const mod::SimRequest &req) const {
    const double scale = req.vol ? *req.vol / 0.2 : 1.0;
    const auto n = static_cast<std::int64_t>(req.times.size());
    const auto z = pluss::series::randn({req.paths, n - 1}, req.config, req.seed);
    std::vector<pluss::Series> columns{pluss::series::full({req.paths, 1}, req.spot, req.config)};
    for (std::int64_t j = 1; j < n; ++j) {
      const double dt = req.times[j] - req.times[j - 1];
      const auto s = columns.back();
      columns.push_back(s.add(s.mul((req.rate - req.dividend_yield) * dt))
                            .add(s.pow(beta).mul(z.slice(1, j - 1, j)).mul(scale * sigma * std::sqrt(dt)))
                            .clamp_min(0.0));
    }
    const auto first = columns.front();
    columns.erase(columns.begin());
    return mod::Paths{.asset = first.unite(columns, 1)};
  }
};

mod::Field custom_field(mod::CustomModel model, std::vector<double> strikes, bool american = false) {
  mod::Field f{.instrument = american ? fin::instrument::american(fin::pricing::Put, 100.0, 1.0) : fin::instrument::make(fin::pricing::Call, 100.0, 1.0),
               .market = fin::market::make(100.0, 0.03, 0.0),
               .controls = {.engine = mod::Engine::MonteCarlo, .risk = mod::Risk::PriceOnly}};
  f.instrument.strike = pluss::make_series(strikes);
  f.controls.mc.paths = 40000;
  f.controls.mc.steps = 50;
  f.controls.mc.seed = 17;
  f.custom = std::move(model);
  return f;
}

// Geometric Brownian motion at 20% volatility: the flat reference.
mod::Paths gbm(const mod::SimRequest &req) {
  const double sigma = 0.2;
  std::vector<double> dt;
  for (std::size_t j = 1; j < req.times.size(); ++j) dt.push_back(req.times[j] - req.times[j - 1]);
  const auto widths = pluss::make_series(dt, {static_cast<std::int64_t>(dt.size())}, req.config);
  const auto z = pluss::series::randn({req.paths, widths.numel()}, req.config, req.seed);
  const auto log_steps = z.mul(widths.sqrt()).mul(sigma).add(widths.mul(req.rate - req.dividend_yield - 0.5 * sigma * sigma));
  const auto start = pluss::series::full({req.paths, 1}, req.spot, req.config);
  return mod::Paths{.asset = start.unite({log_steps.cumsum(1).exp().mul(req.spot)}, 1)};
}

int main() {
  OutputEngine out;
  const std::vector<double> strikes{70.0, 80.0, 90.0, 100.0, 110.0, 120.0, 130.0};
  auto smile = [&](mod::CustomModel model) {
    auto f = custom_field(std::move(model), strikes);
    f.controls.mc.paths = 200000;
    // Out of the money on both sides: puts below the spot, calls at and above it.
    f.instrument.type = fin::pricing::OptionType::Auto;
    f.instrument.is_call = pluss::make_series({0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 1.0});
    return f;
  };
  mod::Chord book{{"gbm", smile({.name = "GBM", .simulate = gbm})},
                  {"cev", smile({.name = "CEV", .simulate = Cev{}})},
                  {"regimes", smile({.name = "Two regimes", .simulate = Regimes{}})}};
  const auto vols = book.implied_vol();
  out.writeln("strike     gbm      cev   regimes");
  for (std::size_t k = 0; k < strikes.size(); ++k) {
    char line[64];
    std::snprintf(line, sizeof line, "%6.0f  %6.2f%%  %6.2f%%  %6.2f%%", strikes[k], 100.0 * vols[0].items<double>()[k],
                  100.0 * vols[1].items<double>()[k], 100.0 * vols[2].items<double>()[k]);
    out.writeln(line);
  }
}
```

Output

```text
strike     gbm      cev   regimes
    70   19.99%   21.87%   25.87%
    80   19.99%   21.16%   24.00%
    90   20.00%   20.54%   22.77%
   100   19.92%   19.93%   22.15%
   110   19.94%   19.47%   22.27%
   120   19.96%   19.05%   22.84%
   130   19.97%   18.67%   23.70%
```

The flat column is the check: Black-Scholes paths give back their own volatility at every strike, to within the Monte Carlo error. The CEV column is a **skew**: the local volatility of the CEV diffusion is {math}`\sigma S^{\beta-1}`, which for {math}`\beta<1` is larger when the price is lower, so options on the downside are priced with more volatility; with {math}`\sigma=2` and {math}`\beta=0.5` it equals {math}`2/\sqrt{100}=20\%` at the spot, and the at-the-money implied volatility is just that. The regime column is a **smile**: the return over a year is a mixture of calm and stressed outcomes, whose tails are fatter on both sides than a single normal's, so both wings are priced above the middle, and the whole level sits above the calm 15% because part of the year is spent stressed.

## Program 3: Greeks across a book, and what is refused

With `Risk::All` every asset returns its Greeks: the custom assets by repricing under the bumps of the `Field` page, the Heston asset from its COS engine. The CEV simulator reads `req.vol` as the at-the-money volatility level and scales {math}`\sigma` by `vol / 0.2`, so setting `custom.vol = 0.2` gives it a vega; the regime simulator has no single volatility to move, so its vega is undefined. The simulators are wrapped in a counter, an atomic because the book prices on several threads. Then the program asks for joint paths, which the `Chord` refuses, and simulates one custom asset on its own.

```cpp
#include <pluss/ma.h>
#include <pluss/tils/kit/output.h>

#include <atomic>
#include <cmath>
#include <cstdio>
#include <random>

namespace fin = pluss::subsp::math::finance;
namespace mod = fin::module;
using namespace pluss::tils;

// Two volatility regimes switching as a Markov chain; the regime is returned as state.
struct Regimes {
  double calm = 0.15, stressed = 0.45, to_stressed = 0.8, to_calm = 2.0;
  mod::Paths operator()(const mod::SimRequest &req) const {
    const auto n = static_cast<std::int64_t>(req.times.size());
    std::vector<double> asset(static_cast<std::size_t>(req.paths * n)), regime(asset.size());
    std::mt19937_64 rng(req.seed);
    std::normal_distribution<double> normal;
    std::uniform_real_distribution<double> uniform;
    for (std::int64_t p = 0; p < req.paths; ++p) {
      double s = req.spot;
      bool stress = false;
      for (std::int64_t j = 0; j < n; ++j) {
        if (j > 0) {
          const double dt = req.times[j] - req.times[j - 1], sigma = stress ? stressed : calm;
          s *= std::exp((req.rate - req.dividend_yield - 0.5 * sigma * sigma) * dt + sigma * std::sqrt(dt) * normal(rng));
          if (uniform(rng) < 1.0 - std::exp(-(stress ? to_calm : to_stressed) * dt)) stress = !stress;
        }
        asset[static_cast<std::size_t>(p * n + j)] = s;
        regime[static_cast<std::size_t>(p * n + j)] = stress ? 1.0 : 0.0;
      }
    }
    return mod::Paths{.asset = pluss::make_series(asset, {req.paths, n}, req.config),
                      .state = pluss::make_series(regime, {req.paths, n, 1}, req.config)};
  }
};

// Constant elasticity of variance, dS = (r - q) S dt + sigma S^beta dW, Euler steps absorbed at zero; req.vol scales sigma.
struct Cev {
  double sigma = 2.0, beta = 0.5;
  mod::Paths operator()(const mod::SimRequest &req) const {
    const double scale = req.vol ? *req.vol / 0.2 : 1.0;
    const auto n = static_cast<std::int64_t>(req.times.size());
    const auto z = pluss::series::randn({req.paths, n - 1}, req.config, req.seed);
    std::vector<pluss::Series> columns{pluss::series::full({req.paths, 1}, req.spot, req.config)};
    for (std::int64_t j = 1; j < n; ++j) {
      const double dt = req.times[j] - req.times[j - 1];
      const auto s = columns.back();
      columns.push_back(s.add(s.mul((req.rate - req.dividend_yield) * dt))
                            .add(s.pow(beta).mul(z.slice(1, j - 1, j)).mul(scale * sigma * std::sqrt(dt)))
                            .clamp_min(0.0));
    }
    const auto first = columns.front();
    columns.erase(columns.begin());
    return mod::Paths{.asset = first.unite(columns, 1)};
  }
};

mod::Field custom_field(mod::CustomModel model, std::vector<double> strikes, bool american = false) {
  mod::Field f{.instrument = american ? fin::instrument::american(fin::pricing::Put, 100.0, 1.0) : fin::instrument::make(fin::pricing::Call, 100.0, 1.0),
               .market = fin::market::make(100.0, 0.03, 0.0),
               .controls = {.engine = mod::Engine::MonteCarlo, .risk = mod::Risk::PriceOnly}};
  f.instrument.strike = pluss::make_series(strikes);
  f.controls.mc.paths = 40000;
  f.controls.mc.steps = 50;
  f.controls.mc.seed = 17;
  f.custom = std::move(model);
  return f;
}

int main() {
  OutputEngine out;
  // The Chord prices assets on several threads, so a simulator may run concurrently: count with an atomic.
  std::atomic<int> runs{0};
  const auto counted = [&runs](auto model) {
    return [&runs, model](const mod::SimRequest &req) {
      ++runs;
      return model(req);
    };
  };
  auto regimes = custom_field({.name = "Two regimes", .simulate = counted(Regimes{})}, {100.0}, true);
  auto cev = custom_field({.name = "CEV", .simulate = counted(Cev{}), .vol = 0.2}, {100.0});
  mod::Field tech{.instrument = fin::instrument::make(fin::pricing::Call, 100.0, 1.0), .market = fin::market::make(100.0, 0.03, 0.0),
                  .model = fin::model::make(fin::model::Kind::Heston, {1.5, 0.04, 0.3, -0.7, 0.04}), .controls = {.engine = mod::Engine::Cos}};
  for (auto *f : {&regimes, &cev, &tech}) f->controls.risk = mod::Risk::All;
  mod::Chord book{{"regimes", regimes}, {"cev", cev}, {"tech", tech}};

  const auto result = book.price();
  out.writeln("asset       price     delta     gamma      vega     theta       rho");
  for (const auto &name : result.names) {
    const auto &g = result[name].greeks;
    const auto at = [](const pluss::Series &x) { return x.defined() ? x.items<double>()[0] : std::nan(""); };
    char line[128];
    std::snprintf(line, sizeof line, "%-8s %8.4f  %8.4f  %8.4f  %8.4f  %8.4f  %8.4f", name.c_str(), at(result[name].price), at(g.delta), at(g.gamma), at(g.vega),
                  at(g.theta), at(g.rho));
    out.writeln(line);
  }
  out.writeln("simulations run by the custom assets:", runs.load());

  // Joint simulation correlates assets inside one simulator, so it needs the built-in models.
  try {
    (void)book.simulate_paths();
  } catch (const pluss::Error &e) {
    out.writeln("Chord::simulate_paths:\n  ", e.message());
  }
  // Each custom asset can still be simulated on its own.
  const auto paths = book.at("cev").simulate_paths();
  char line[96];
  std::snprintf(line, sizeof line, "cev alone: asset [%lld, %lld], mean S_T %.3f", static_cast<long long>(paths.asset.size(0)),
                static_cast<long long>(paths.asset.size(1)),
                paths.asset.select(1, paths.asset.size(1) - 1).to(pluss::codem::ScalarType::Float64).mean().item<double>());
  out.writeln(line);
}
```

Output

```text
asset       price     delta     gamma      vega     theta       rho
regimes    7.5603   -0.4057    0.0218       nan   -5.2534  -56.2530
cev        9.3190    0.5751    0.0199   38.2801   -5.3275   49.9876
tech       9.1933    0.6638    0.0187   48.8512   -5.2445   57.1861
simulations run by the custom assets: 16
Chord::simulate_paths:
   subsp::math::finance::module::Chord::simulate_paths: asset 'regimes' uses a custom simulator; joint simulation requires built-in models
cev alone: asset [40000, 51], mean S_T 102.890
```

The custom assets ran 16 simulations: 9 for CEV (price, two spot, two rate, two maturity and two volatility bumps) and 7 for the regime model, which has no vega. The American put of the regime model has a negative delta and rho, as a put should, and the CEV and Heston calls, both set to about 20% volatility at the money, have similar Greeks. Joint simulation names the custom asset it cannot include. Simulating a custom asset on its own still works, and its paths grow at the rate: the average terminal price is close to {math}`100\,e^{0.03}\approx103.05` (its standard error here is about 0.1).

## Checklist

1. Write each custom model once, as a simulator, and give it to as many `Field`s as there are assets that use it.
2. Expect a custom asset to be its own call in `batches()`; the calls still run in parallel.
3. Make simulators safe to call concurrently: read the request, and synchronise anything shared.
4. Read smiles from out-of-the-money options when the prices are Monte Carlo estimates.
5. Simulate custom assets one at a time; correlated joint paths need the built-in models.
