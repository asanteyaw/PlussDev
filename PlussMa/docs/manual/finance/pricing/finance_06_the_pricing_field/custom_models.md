<!-- generated from custom_models.md.in by PlussMa/docs/tools/render_guide.py; edit the template -->

# Your own model: custom Monte Carlo

[Back to The Pricing Field](../finance_06_the_pricing_field.md)

The six built-in models cover the usual dynamics, but a desk often has its own: a regime-switching volatility, a local-volatility surface fitted elsewhere, a model with a default jump, a factor model estimated from data. A `Field` prices any such model you can **simulate**. You give it a function that, asked for paths on a time grid, returns them; the `Field` does everything else that it does for its own models: it builds the grid from the instrument, prices a strip of strikes from one simulation, fits the exercise rule of an American or Bermudan option by regression, computes the Greeks by bumping the market with the same random numbers, and checks what your function returns.

## What you write

A custom model is a `module::CustomModel` placed in `field.custom`. When `field.custom` holds one, `price()`, `simulate()` and `simulate_paths()` use it instead of `field.model`.

| Member of `CustomModel` | Meaning |
|---|---|
| `name` | what `model_name()` returns and the error messages say (default `"Custom"`) |
| `simulate` | the simulator: a function from a `SimRequest` to `Paths`; required |
| `validate` | optional: checks the model's own parameters and throws `pluss::Error` if one is wrong; called before every price |
| `vol` | optional: a positive volatility level the simulator reads from the request; set it and the `Field` can compute vega |

Each call of the simulator receives one `module::SimRequest`:

| Member of `SimRequest` | Meaning |
|---|---|
| `spot`, `rate`, `dividend_yield` | the market of this run: {math}`S_0`, {math}`r`, {math}`q` |
| `times` | the time grid in years, strictly increasing, from `times[0] = 0` to the maturity |
| `paths` | how many paths to return (`controls.mc.paths`) |
| `seed` | the seed to draw the random numbers from |
| `config` | the dtype and platform to build the paths in: `float64` unless the price call chose a dtype |
| `vol` | the volatility level of this run (`custom.vol`, or a bumped value when vega is computed); empty when `custom.vol` is not set |

and returns a `module::Paths` with one or two members filled:

| Member of `Paths` | Shape | Contents |
|---|---|---|
| `asset` | `[paths, times]` | {math}`S_t` at every time of the grid; column 0 equals `spot`; required |
| `state` | `[paths, times, factors]` | optional: any other quantities that are known at each time and help decide whether to exercise (a variance, a regime, a short rate) |

The simulator must produce paths under the **pricing measure**: discounted at {math}`r`, the asset with its dividends is a martingale, so

```{math}
\mathbb{E}^{\mathbb{Q}}\big[S_t\big]=S_0\,e^{(r-q)t}\qquad\text{for every }t\text{ of the grid}.
```

Nothing else is assumed: the paths may jump, the volatility may depend on anything, the state may have any number of factors.

## What the Field does with the paths

**The grid.** For an option of maturity {math}`T` the grid has `controls.mc.steps` equal steps from 0 to {math}`T`, and a Bermudan option's exercise dates are inserted into it exactly. Options that share the spot, rate, dividend yield and maturity share one simulation, so a strip of strikes costs one call; each other combination gets its own call on its own grid.

**The price.** For a European option the price is the discounted average payoff, {math}`e^{-rT}\frac1N\sum_{i}g(S^{(i)}_T)`. For a Bermudan or American option it is the Longstaff-Schwartz estimate of the early-exercise page, fitted on your paths: going backwards over the exercise days (every time of the grid for an American, the dates and the maturity for a Bermudan), the discounted future cash flow of the in-the-money paths is regressed on powers of {math}`S_t/K` up to `controls.mc.basis_degree`, together with the same powers of each `state` factor (each scaled by its largest absolute value on that day), and a path exercises where the payoff beats the fitted continuation value. The steps between grid times may have any lengths; discounting uses the actual times.

**The Greeks.** With `controls.risk = Risk::All` the `Field` reprices with the market moved and takes central differences:

| Greek | Bump | Runs |
|---|---|---|
| delta, gamma | spot {math}`\pm 1\%` | 2 (shared) |
| rho | rate {math}`\pm 10^{-4}` | 2 |
| theta | maturity {math}`\pm 1` day (shorter only, when an exercise date falls on the maturity) | 2 |
| vega | `vol` {math}`\pm 1\%` of its level, through `request.vol` | 2, only when `custom.vol` is set |

so a price with Greeks costs 9 simulations (7 without vega), each shared by the whole strike strip, and an American option's exercise rule is refitted in every bumped run. Every run receives **the same seed**. A simulator that draws its random numbers from `request.seed` therefore uses the same random numbers in every run, so the difference between two runs is the effect of the bump, not of new noise (common random numbers). When `controls.mc.seed` is 0, one seed is drawn for the pricing call and shared by its runs.

**The checks.** Before pricing, the `Field` validates the instrument and market as always, calls `validate` if you gave one, requires the `MonteCarlo` engine, and refuses Monte Carlo settings that belong to its own simulators (the scheme, quasi-random numbers, antithetic sampling, control variates, importance sampling): sampling choices for your model are made inside your simulator. After each simulation it checks that `asset` is floating, shaped `[paths, times]`, finite, nonnegative and starts at the spot, and that `state`, if given, is floating, finite and shaped `[paths, times, factors]`.

**What stays with the built-in models.** `price(candidate)`, `simulate_paths(candidate)` and the calibration objectives take a built-in `Model` and use it, ignoring `field.custom` for that call. `exercise_boundary()` is for Black-Scholes only. In a `Chord` a custom asset is priced on its own and cannot be simulated jointly with the others (see [Custom models in a Chord](../finance_11_several_assets/custom_models.md)).

## Program 1: geometric Brownian motion by hand

The first model is one whose prices are known, written as a custom simulator, so every number can be checked. Under Black-Scholes {math}`S_t=S_0\exp\big((r-q-\tfrac12\sigma^2)t+\sigma W_t\big)`, so between two grid times {math}`t_{j-1}<t_j`

```{math}
\ln S_{t_j}=\ln S_{t_{j-1}}+\big(r-q-\tfrac12\sigma^2\big)\Delta_j+\sigma\sqrt{\Delta_j}\,Z_j,\qquad \Delta_j=t_j-t_{j-1},\ Z_j\sim N(0,1)
```

exactly, whatever the step lengths. The simulator draws all the {math}`Z_j` at once from `req.seed`, adds up the log steps along each path, and puts the spot in front. It reads {math}`\sigma` from `req.vol`, so the `Field` can move it for vega. The program prices a strip of three calls against the closed form, an American put against the lattice, and then checks the martingale condition on the paths that `simulate()` keeps.

```cpp
#include <pluss/ma.h>
#include <pluss/tils/kit/output.h>

#include <cmath>
#include <cstdio>

namespace fin = pluss::subsp::math::finance;
namespace mod = fin::module;
using namespace pluss::tils;

// Geometric Brownian motion, sampled exactly on the grid the Field asks for.
mod::Paths gbm(const mod::SimRequest &req) {
  const double sigma = req.vol.value_or(0.2);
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
  mod::Field field{.instrument = fin::instrument::make(fin::pricing::Call, 100.0, 1.0),
                   .market = fin::market::make(100.0, 0.03, 0.01),
                   .controls = {.engine = mod::Engine::MonteCarlo, .risk = mod::Risk::PriceOnly}};
  field.controls.mc.paths = 200000;
  field.controls.mc.steps = 50;
  field.controls.mc.seed = 7;
  field.custom = mod::CustomModel{.name = "GBM by hand", .simulate = gbm, .vol = 0.2};
  field.instrument.strike = pluss::make_series({90.0, 100.0, 110.0});

  // The same option under the built-in Black-Scholes model, priced in closed form.
  auto reference = field;
  reference.custom.reset();
  reference.model = fin::model::BlackScholes{.volatility = pluss::make_series({0.2})};
  reference.controls.engine = mod::Engine::Analytic;

  out.writeln("model:", field.model_name(), " engine:", field.engine_name());
  const auto mc = field.price().price.items<double>();
  const auto exact = reference.price().price.items<double>();
  out.writeln("strike   custom MC   closed form   difference");
  for (std::size_t i = 0; i < mc.size(); ++i) {
    char line[96];
    std::snprintf(line, sizeof line, "%6.0f   %9.4f   %11.4f   %10.4f", 90.0 + 10.0 * i, mc[i], exact[i], mc[i] - exact[i]);
    out.writeln(line);
  }

  // Early exercise comes for free: the Field fits the exercise rule on the paths.
  field.instrument = fin::instrument::american(fin::pricing::Put, 100.0, 1.0);
  reference.instrument = field.instrument;
  reference.controls.engine = mod::Engine::Lattice;
  char line[96];
  std::snprintf(line, sizeof line, "American put: custom MC %.4f, lattice %.4f", field.price().price.items<double>()[0],
                reference.price().price.items<double>()[0]);
  out.writeln(line);

  // The paths themselves: a risk-neutral simulator grows the asset at r - q on average.
  field.simulate();
  const auto &grid = field.paths.times;
  const double mean_end = field.paths.asset.select(1, field.paths.asset.size(1) - 1).to(pluss::codem::ScalarType::Float64).mean().item<double>();
  std::snprintf(line, sizeof line, "grid: %zu times from %.2f to %.2f; mean S_T %.4f vs S_0 e^{(r-q)T} %.4f", grid.size(), grid.front(), grid.back(),
                mean_end, 100.0 * std::exp(0.02));
  out.writeln(line);
}
```

Output

```text
model: GBM by hand  engine: MonteCarlo
strike   custom MC   closed form   difference
    90     14.6181       14.6592      -0.0411
   100      8.7962        8.8273      -0.0311
   110      4.8766        4.8947      -0.0181
American put: custom MC 7.0605, lattice 7.0629
grid: 51 times from 0.00 to 1.00; mean S_T 101.9705 vs S_0 e^{(r-q)T} 102.0201
```

The three differences are about one standard error of a 200,000-path estimate of these payoffs (about 0.03), and they have the same sign because the three strikes are read off the same paths: they share one simulation, whose average terminal price came out slightly low, as the last line shows. The American put needs no extra code: the same simulator feeds the regression. The grid has `steps + 1 = 51` times, which `simulate()` stores in `field.paths.times`.

The simulator builds every `Series` with `req.config`. A price call that does not choose a dtype (here `field.price()`) asks for `float64`, the precision of the rest of the finance library, so a `Series` made from a `std::vector<double>` already matches the random numbers drawn with `req.config`.

## Program 2: a model the library does not have

Volatility often comes in regimes: long calm stretches and shorter stressed ones. In a two-state regime-switching model the volatility is {math}`\sigma_{\text{calm}}` or {math}`\sigma_{\text{stressed}}`, the regime switches as a Markov chain with intensities {math}`\lambda_{c\to s}` and {math}`\lambda_{s\to c}` (per year), and between switches the asset follows geometric Brownian motion with the current volatility:

```{math}
\frac{dS_t}{S_t}=(r-q)\,dt+\sigma_{R_t}\,dW_t,\qquad \Pr\big(R_{t+\Delta}\ne R_t\mid R_t=c\big)=1-e^{-\lambda_{c\to s}\Delta}.
```

No closed form prices an American option on it, and none of the built-in models has a volatility that jumps between two levels. The simulator below steps each path with the current regime's volatility and then lets the regime switch, using a generator seeded from `req.seed`. It also returns the regime itself as a one-factor `state`, 0 for calm and 1 for stressed.

Why return the regime? A put should be exercised sooner when the market is calm: with little volatility left, the chance that waiting pays is small. The holder of a real option knows the regime, and the exercise rule should be allowed to use it. The program prices the American put twice on the same paths, once with the regime hidden from the rule and once with it visible, and also prices the European put and starts the chain in the stressed regime.

```cpp
#include <pluss/ma.h>
#include <pluss/tils/kit/output.h>

#include <cmath>
#include <cstdio>
#include <random>

namespace fin = pluss::subsp::math::finance;
namespace mod = fin::module;
using namespace pluss::tils;

// Two volatility regimes, calm and stressed, switching as a Markov chain.
struct Regimes {
  double calm = 0.15, stressed = 0.45;     // volatility in each regime
  double to_stressed = 0.8, to_calm = 2.0; // switching intensities, per year
  bool start_stressed = false;

  mod::Paths operator()(const mod::SimRequest &req) const {
    const auto n = static_cast<std::int64_t>(req.times.size());
    std::vector<double> asset(static_cast<std::size_t>(req.paths * n)), regime(asset.size());
    std::mt19937_64 rng(req.seed);
    std::normal_distribution<double> normal;
    std::uniform_real_distribution<double> uniform;
    for (std::int64_t p = 0; p < req.paths; ++p) {
      double s = req.spot;
      bool stress = start_stressed;
      for (std::int64_t j = 0; j < n; ++j) {
        if (j > 0) {
          const double dt = req.times[j] - req.times[j - 1];
          const double sigma = stress ? stressed : calm;
          s *= std::exp((req.rate - req.dividend_yield - 0.5 * sigma * sigma) * dt + sigma * std::sqrt(dt) * normal(rng));
          const double leave = stress ? to_calm : to_stressed;
          if (uniform(rng) < 1.0 - std::exp(-leave * dt)) stress = !stress;
        }
        asset[static_cast<std::size_t>(p * n + j)] = s;
        regime[static_cast<std::size_t>(p * n + j)] = stress ? 1.0 : 0.0;
      }
    }
    return mod::Paths{.asset = pluss::make_series(asset, {req.paths, n}, req.config),
                      .state = pluss::make_series(regime, {req.paths, n, 1}, req.config)};
  }
};

int main() {
  OutputEngine out;
  mod::Field field{.instrument = fin::instrument::american(fin::pricing::Put, 100.0, 1.0),
                   .market = fin::market::make(100.0, 0.05, 0.0),
                   .controls = {.engine = mod::Engine::MonteCarlo, .risk = mod::Risk::PriceOnly}};
  field.controls.mc.paths = 40000;
  field.controls.mc.steps = 50;
  field.controls.mc.seed = 21;
  field.custom = mod::CustomModel{.name = "Two regimes", .simulate = Regimes{}};

  // The same paths with the regime hidden from the exercise rule.
  auto blind = field;
  blind.custom->simulate = [](const mod::SimRequest &req) {
    auto paths = Regimes{}(req);
    paths.state = pluss::series::undefined();
    return paths;
  };
  auto european = field;
  european.instrument.exercise = fin::pricing::ExerciseStyle::European;

  char line[128];
  const auto row = [&](const char *name, const mod::Field &f) {
    std::snprintf(line, sizeof line, "%-40s %.4f", name, f.price().price.items<double>()[0]);
    out.writeln(line);
  };
  out.writeln("starting calm:");
  row("  European put", european);
  row("  American put, rule sees S only", blind);
  row("  American put, rule sees S and regime", field);

  const auto stressed = [](mod::Field f) {
    f.custom->simulate = Regimes{.start_stressed = true};
    return f;
  };
  out.writeln("starting stressed:");
  row("  European put", stressed(european));
  row("  American put, rule sees S and regime", stressed(field));
}
```

Output

```text
starting calm:
  European put                           6.4657
  American put, rule sees S only         6.5926
  American put, rule sees S and regime   6.7247
starting stressed:
  European put                           10.5811
  American put, rule sees S and regime   11.1690
```

The regime-aware put is worth more than the one whose rule sees only the price, on identical paths. That comparison is meaningful because the regression estimate is **biased low**: any fitted rule is at most as good as the optimal one, so a higher value on the same paths means a better rule. The difference is information the asset price alone does not carry. Starting in the stressed regime raises both prices and the early-exercise premium, since the volatility then begins high and decays towards the calm level as the chain switches back.

## Program 3: Greeks and common random numbers

The Greeks of a custom model come from repricing with the market moved. For delta, with {math}`h=0.01\,S_0`,

```{math}
\Delta\approx\frac{V(S_0+h)-V(S_0-h)}{2h},\qquad \Gamma\approx\frac{V(S_0+h)-2V(S_0)+V(S_0-h)}{h^2},
```

and each {math}`V` is a Monte Carlo estimate. If the three estimates used independent random numbers, each would carry its own error of size {math}`\varepsilon`, and the gamma formula would divide an error of size {math}`\varepsilon` by {math}`h^2`. With the **same** random numbers the errors of the three estimates are almost the same and cancel in the differences. That is why every run receives the same `req.seed`, and why a simulator should draw from it. The program prices a call with all Greeks three ways: with the seed honoured and `vol` set, without `vol`, and with a simulator that draws fresh numbers for every run. It counts the simulations.

```cpp
#include <pluss/ma.h>
#include <pluss/tils/kit/output.h>

#include <atomic>
#include <cstdio>

namespace fin = pluss::subsp::math::finance;
namespace mod = fin::module;
using namespace pluss::tils;

mod::Paths gbm(const mod::SimRequest &req, std::uint64_t seed) {
  const double sigma = req.vol.value_or(0.2);
  std::vector<double> dt;
  for (std::size_t j = 1; j < req.times.size(); ++j) dt.push_back(req.times[j] - req.times[j - 1]);
  const auto widths = pluss::make_series(dt, {static_cast<std::int64_t>(dt.size())}, req.config);
  const auto z = pluss::series::randn({req.paths, widths.numel()}, req.config, seed);
  const auto log_steps = z.mul(widths.sqrt()).mul(sigma).add(widths.mul(req.rate - req.dividend_yield - 0.5 * sigma * sigma));
  const auto start = pluss::series::full({req.paths, 1}, req.spot, req.config);
  return mod::Paths{.asset = start.unite({log_steps.cumsum(1).exp().mul(req.spot)}, 1)};
}

int main() {
  OutputEngine out;
  mod::Field field{.instrument = fin::instrument::make(fin::pricing::Call, 100.0, 1.0),
                   .market = fin::market::make(100.0, 0.03, 0.01),
                   .controls = {.engine = mod::Engine::MonteCarlo, .risk = mod::Risk::All}};
  field.controls.mc.paths = 100000;
  field.controls.mc.steps = 1;
  field.controls.mc.seed = 5;
  int runs = 0;
  field.custom = mod::CustomModel{.name = "GBM", .simulate = [&](const mod::SimRequest &req) {
    ++runs;
    return gbm(req, req.seed);
  }, .vol = 0.2};

  auto reference = field;
  reference.custom.reset();
  reference.model = fin::model::BlackScholes{.volatility = pluss::make_series({0.2})};
  reference.controls.engine = mod::Engine::Analytic;

  const auto show = [&](const char *title, const mod::Field &f) {
    runs = 0;
    const auto r = f.price();
    const auto at = [](const pluss::Series &x) { return x.defined() ? x.items<double>()[0] : 0.0 / 0.0; };
    char line[160];
    std::snprintf(line, sizeof line, "%-26s price %8.4f  delta %7.4f  gamma %7.4f  vega %8.4f  theta %8.4f  rho %8.4f  (%d runs)", title,
                  at(r.price), at(r.greeks.delta), at(r.greeks.gamma), at(r.greeks.vega), at(r.greeks.theta), at(r.greeks.rho), runs);
    out.writeln(line);
  };
  show("closed form", reference);
  show("custom, seeded, vol set", field);

  auto no_vega = field;
  no_vega.custom->vol.reset();
  show("custom, seeded, no vol", no_vega);

  // A simulator that ignores req.seed draws new noise for every bumped run.
  auto careless = field;
  std::uint64_t fresh = 1000;
  careless.custom->simulate = [&](const mod::SimRequest &req) {
    ++runs;
    return gbm(req, ++fresh);
  };
  show("custom, ignores the seed", careless);
}
```

Output

```text
closed form                price   8.8273  delta  0.5735  gamma  0.0194  vega  38.7152  theta  -4.7537  rho  48.5223  (0 runs)
custom, seeded, vol set    price   8.8163  delta  0.5721  gamma  0.0192  vega  38.7061  theta  -4.7503  rho  48.3863  (9 runs)
custom, seeded, no vol     price   8.8163  delta  0.5721  gamma  0.0192  vega      nan  theta  -4.7503  rho  48.3863  (7 runs)
custom, ignores the seed   price   8.7757  delta  0.5802  gamma  0.0802  vega  28.1847  theta  -3.3148  rho 161.4708  (9 runs)
```

With the seed honoured, every Greek of the custom simulator agrees with the closed form to Monte Carlo accuracy, from 9 simulations. Without `custom.vol` the `Field` cannot move the volatility, so vega is undefined (shown as `nan` here) and two simulations are saved. The careless simulator gives the same price to within noise but nonsense Greeks: gamma four times too large and rho three times too large, because the noise between runs, not the bump, dominates each difference.

## Program 4: the grid and what is shared

The simulator never decides the grid; it is asked for one. This program logs every request a `Field` makes. A Bermudan put with exercise dates 0.3 and 0.6 and `steps = 4` is simulated on the four equal steps with the two dates inserted; three strikes of it share that one simulation; and three European puts with different spots or maturities need three simulations, each on its own grid.

```cpp
#include <pluss/ma.h>
#include <pluss/tils/kit/output.h>

#include <cstdio>
#include <string>

namespace fin = pluss::subsp::math::finance;
namespace mod = fin::module;
using namespace pluss::tils;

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
  std::vector<std::string> log;
  const auto logged = [&](const mod::SimRequest &req) {
    std::string times;
    for (const double t : req.times) times += (times.empty() ? "" : " ") + std::to_string(t).substr(0, 5);
    log.push_back("  spot " + std::to_string(req.spot).substr(0, 6) + ", times [" + times + "]");
    return gbm(req);
  };
  mod::Field field{.instrument = fin::instrument::bermudan(fin::pricing::Put, 100.0, 1.0, std::vector<double>{0.3, 0.6}),
                   .market = fin::market::make(100.0, 0.05, 0.0),
                   .controls = {.engine = mod::Engine::MonteCarlo, .risk = mod::Risk::PriceOnly}};
  field.controls.mc.paths = 20000;
  field.controls.mc.steps = 4;
  field.controls.mc.seed = 3;
  field.custom = mod::CustomModel{.name = "GBM", .simulate = logged};

  out.writeln("one Bermudan put, dates 0.3 and 0.6, steps = 4:");
  field.price();
  for (const auto &l : log) out.writeln(l);

  log.clear();
  field.instrument.strike = pluss::make_series({90.0, 100.0, 110.0});
  out.writeln("three strikes, one maturity:");
  const auto strip = field.price().price.items<double>();
  for (const auto &l : log) out.writeln(l);
  char line[96];
  std::snprintf(line, sizeof line, "  prices %.4f %.4f %.4f", strip[0], strip[1], strip[2]);
  out.writeln(line);

  log.clear();
  field.instrument.exercise = fin::pricing::ExerciseStyle::European;
  field.instrument.strike = pluss::make_series({100.0, 100.0, 100.0});
  field.instrument.maturity = pluss::make_series({0.5, 1.0, 1.0});
  field.market.spot = pluss::make_series({100.0, 100.0, 110.0});
  out.writeln("European puts at (spot, maturity) = (100, 0.5), (100, 1), (110, 1):");
  field.price();
  for (const auto &l : log) out.writeln(l);
}
```

Output

```text
one Bermudan put, dates 0.3 and 0.6, steps = 4:
  spot 100.00, times [0.000 0.250 0.300 0.500 0.600 0.750 1.000]
three strikes, one maturity:
  spot 100.00, times [0.000 0.250 0.300 0.500 0.600 0.750 1.000]
  prices 2.4097 5.9646 11.7757
European puts at (spot, maturity) = (100, 0.5), (100, 1), (110, 1):
  spot 100.00, times [0.000 0.125 0.250 0.375 0.500]
  spot 100.00, times [0.000 0.250 0.500 0.750 1.000]
  spot 110.00, times [0.000 0.250 0.500 0.750 1.000]
```

The Bermudan grid contains 0.25, 0.5 and 0.75 because of `steps`, and 0.3 and 0.6 because they are exercise dates; the option can be exercised only on 0.3, 0.6 and the maturity, and the other times are where the paths are observed. Strikes never change a simulation, so a strip of any length costs one call. A different spot or maturity changes the request, so it gets its own call: with `Risk::All`, each of them is also repriced under every bump.

## Program 5: what the Field checks

A custom simulator is your code, so the `Field` checks what comes back and what goes in, and says what is wrong. The model here is the constant-elasticity-of-variance diffusion

```{math}
dS_t=(r-q)S_t\,dt+\sigma S_t^{\beta}\,dW_t,\qquad 0\le\beta\le1,
```

stepped by Euler's method and absorbed at zero; its `validate` refuses a {math}`\beta` outside {math}`[0,1]`. The program prices a call, then makes six mistakes one at a time and prints what the `Field` says.

```cpp
#include <pluss/ma.h>
#include <pluss/tils/kit/output.h>

#include <cstdio>
#include <functional>

namespace fin = pluss::subsp::math::finance;
namespace mod = fin::module;
using namespace pluss::tils;

// Constant-elasticity-of-variance diffusion, dS = (r - q) S dt + sigma S^beta dW, by Euler steps (absorbed at zero).
struct Cev {
  double sigma = 2.0, beta = 0.5;

  void check() const {
    PLUSS_CHECK(sigma > 0.0, "Cev: sigma must be positive");
    PLUSS_CHECK(beta >= 0.0 && beta <= 1.0, "Cev: beta must lie in [0, 1]");
  }
  mod::Paths operator()(const mod::SimRequest &req) const {
    const auto n = static_cast<std::int64_t>(req.times.size());
    const auto z = pluss::series::randn({req.paths, n - 1}, req.config, req.seed);
    std::vector<pluss::Series> columns{pluss::series::full({req.paths, 1}, req.spot, req.config)};
    for (std::int64_t j = 1; j < n; ++j) {
      const double dt = req.times[j] - req.times[j - 1];
      const auto s = columns.back();
      const auto next = s.add(s.mul((req.rate - req.dividend_yield) * dt))
                            .add(s.pow(beta).mul(z.slice(1, j - 1, j)).mul(sigma * std::sqrt(dt)))
                            .clamp_min(0.0);
      columns.push_back(next);
    }
    const auto first = columns.front();
    columns.erase(columns.begin());
    return mod::Paths{.asset = first.unite(columns, 1)};
  }
};

int main() {
  OutputEngine out;
  mod::Field field{.instrument = fin::instrument::make(fin::pricing::Call, 100.0, 1.0),
                   .market = fin::market::make(100.0, 0.03, 0.0),
                   .controls = {.engine = mod::Engine::MonteCarlo, .risk = mod::Risk::PriceOnly}};
  field.controls.mc.paths = 20000;
  field.controls.mc.steps = 50;
  field.controls.mc.seed = 9;
  const Cev cev;
  field.custom = mod::CustomModel{.name = "CEV", .simulate = cev, .validate = [cev] { cev.check(); }};
  char line[64];
  std::snprintf(line, sizeof line, "CEV call: %.4f", field.price().price.items<double>()[0]);
  out.writeln(line);

  const auto attempt = [&](const char *what, const std::function<void(mod::Field &)> &change) {
    auto f = field;
    change(f);
    try {
      (void)f.price();
      out.writeln(what, ": priced");
    } catch (const pluss::Error &e) {
      out.writeln(what, ":\n  ", e.message());
    }
  };
  attempt("a parameter the model rejects", [](mod::Field &f) {
    const Cev bad{.beta = 1.5};
    f.custom->simulate = bad;
    f.custom->validate = [bad] { bad.check(); };
  });
  attempt("an engine other than MonteCarlo", [](mod::Field &f) { f.controls.engine = mod::Engine::Analytic; });
  attempt("antithetic sampling requested from the Field", [](mod::Field &f) { f.controls.mc.antithetic = true; });
  attempt("a vega level that is not positive", [](mod::Field &f) { f.custom->vol = 0.0; });
  attempt("paths that do not start at the spot", [&](mod::Field &f) {
    f.custom->simulate = [cev](const mod::SimRequest &req) {
      auto shifted = req;
      shifted.spot = 1.01 * req.spot;
      return cev(shifted);
    };
  });
  attempt("asset paths of the wrong shape", [&](mod::Field &f) {
    f.custom->simulate = [cev](const mod::SimRequest &req) {
      auto paths = cev(req);
      paths.asset = paths.asset.slice(1, 0, 3);
      return paths;
    };
  });
}
```

Output

```text
CEV call: 9.4526
a parameter the model rejects :
   Cev: beta must lie in [0, 1]
an engine other than MonteCarlo :
   subsp::math::finance::module::Field: controls.engine Analytic is not supported for model CEV. Supported engines: MonteCarlo
antithetic sampling requested from the Field :
   subsp::math::finance::module::Field: controls.mc configure simulation algorithms and sampling inside the custom simulator
a vega level that is not positive :
   subsp::math::finance::module::Field: custom.vol the vega parameter must be finite and positive
paths that do not start at the spot :
   finance::module::Field custom Monte Carlo: every asset path must start at the requested spot
asset paths of the wrong shape :
   finance::module::Field custom Monte Carlo: asset must be floating and shaped [paths, times]
```

The first refusal comes from the model's own `validate`, the next three from the `Field`'s validation before any simulation, and the last two from the checks after the simulator returns. A path that does not start at the spot would price a different option; a grid of the wrong length could not be lined up with the exercise dates.

## Checklist

1. Simulate under the pricing measure, and check {math}`\mathbb{E}[S_t]=S_0e^{(r-q)t}` on the paths from `simulate()`.
2. Use the grid in `req.times` as given; the steps may have different lengths.
3. Draw every random number from `req.seed`, so the Greeks use common random numbers.
4. Build every `Series` with `req.config` (`float64` unless the price call chose otherwise).
5. Set `custom.vol` and read `req.vol` when you need vega.
6. Return in `state` what the holder would know and the price alone does not tell: it improves the exercise rule of American and Bermudan options.
7. Put the model's parameter checks in `validate`, and keep sampling choices (antithetic draws, quasi-random numbers) inside the simulator.
