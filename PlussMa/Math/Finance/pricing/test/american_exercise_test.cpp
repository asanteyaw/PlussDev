// American and Bermudan exercise on the Field: a binomial lattice (Black-Scholes) and Longstaff-Schwartz regression (every model).
#include <pluss/ma.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using pluss::Config;
using pluss::ScalarType;
namespace fin = pluss::subsp::math::finance;
namespace mod = pluss::subsp::math::finance::module;
using fin::pricing::ExerciseStyle;
using fin::pricing::OptionType;

void expect(bool cond, const std::string& msg) {
  if (!cond) throw std::runtime_error(msg);
}

Config f64_cpu() { return Config{}.with_dtype(ScalarType::Float64).with_platform(pluss::pCPU); }

// An independent plain-loop CRR tree (no Series): the oracle for the vectorised lattice.
double reference_tree(bool call, bool american, double s0, double k, double r, double q, double t, double sigma, int n,
                      const std::vector<int>& bermudan_steps = {}) {
  const double dt = t / n, u = std::exp(sigma * std::sqrt(dt)), d = 1.0 / u;
  const double p = (std::exp((r - q) * dt) - d) / (u - d), disc = std::exp(-r * dt);
  auto pay = [&](double s) { return call ? std::max(s - k, 0.0) : std::max(k - s, 0.0); };
  std::vector<double> v(static_cast<std::size_t>(n) + 1);
  for (int i = 0; i <= n; ++i) v[static_cast<std::size_t>(i)] = pay(s0 * std::pow(u, 2 * i - n));
  for (int j = n - 1; j >= 0; --j) {
    const bool ok = american || std::find(bermudan_steps.begin(), bermudan_steps.end(), j) != bermudan_steps.end();
    for (int i = 0; i <= j; ++i) {
      double x = disc * (p * v[static_cast<std::size_t>(i) + 1] + (1.0 - p) * v[static_cast<std::size_t>(i)]);
      if (ok) x = std::max(x, pay(s0 * std::pow(u, 2 * i - j)));
      v[static_cast<std::size_t>(i)] = x;
    }
  }
  return v[0];
}

double bs_price(bool call, double s, double k, double r, double q, double t, double sigma) {
  const auto cdf = [](double x) { return 0.5 * std::erfc(-x / std::sqrt(2.0)); };
  const double d1 = (std::log(s / k) + (r - q + 0.5 * sigma * sigma) * t) / (sigma * std::sqrt(t)), d2 = d1 - sigma * std::sqrt(t);
  return call ? s * std::exp(-q * t) * cdf(d1) - k * std::exp(-r * t) * cdf(d2) : k * std::exp(-r * t) * cdf(-d2) - s * std::exp(-q * t) * cdf(-d1);
}

mod::Field bs_field(fin::instrument::Vanilla inst, double spot, double r, double q, double sigma, mod::Engine engine, mod::Risk risk = mod::Risk::PriceOnly) {
  const Config cfg = f64_cpu();
  mod::Field f;
  f.instrument = std::move(inst);
  f.market = fin::market::make(spot, r, q, cfg);
  f.model = fin::model::BlackScholes{.volatility = pluss::series::full({1}, sigma, cfg)};
  f.controls.engine = engine;
  f.controls.risk = risk;
  return f;
}

double px(const mod::Field& f) { return f.price(f64_cpu()).price.items<double>()[0]; }

void test_lattice_matches_independent_tree() {
  const Config cfg = f64_cpu();
  for (const bool call : {false, true}) {
    for (const double q : {0.0, 0.06}) {
      auto f = bs_field(fin::instrument::american(call ? OptionType::Call : OptionType::Put, 100.0, 1.0, cfg), 100.0, 0.05, q, 0.2, mod::Engine::Lattice);
      f.controls.lattice.steps = 400;
      const double want = reference_tree(call, true, 100.0, 100.0, 0.05, q, 1.0, 0.2, 400);
      expect(std::abs(px(f) - want) < 1e-10, "lattice american must equal the independent tree");
    }
  }
}

void test_known_values() {
  const Config cfg = f64_cpu();
  auto put = bs_field(fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::Lattice);
  put.controls.lattice.steps = 2000;
  expect(std::abs(px(put) - 6.0903) < 5e-3, "american put 100/100/1y 5% 20%: about 6.090");
  auto euro = bs_field(fin::instrument::make(OptionType::Put, 100.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::Lattice);
  euro.controls.lattice.steps = 2000;
  expect(std::abs(px(euro) - bs_price(false, 100.0, 100.0, 0.05, 0.0, 1.0, 0.2)) < 5e-3, "european lattice converges to the closed form");
  expect(px(put) > px(euro) + 0.3, "early exercise premium of the put is material at 5% rates");
}

void test_call_without_dividends_is_never_exercised_early() {
  const Config cfg = f64_cpu();
  auto a = bs_field(fin::instrument::american(OptionType::Call, 100.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.25, mod::Engine::Lattice);
  auto e = bs_field(fin::instrument::make(OptionType::Call, 100.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.25, mod::Engine::Lattice);
  expect(std::abs(px(a) - px(e)) < 1e-10, "american call without dividends equals the european call");
  a.market = fin::market::make(100.0, 0.05, 0.08, cfg);
  e.market = a.market;
  expect(px(a) > px(e) + 0.05, "with a high dividend yield the american call is worth more");
}

void test_european_is_bermudan_is_american() {
  const Config cfg = f64_cpu();
  constexpr int n = 120;
  auto base = [&](fin::instrument::Vanilla inst) {
    auto f = bs_field(std::move(inst), 100.0, 0.05, 0.0, 0.2, mod::Engine::Lattice);
    f.controls.lattice.steps = n;
    return px(f);
  };
  const double european = base(fin::instrument::make(OptionType::Put, 100.0, 1.0, cfg));
  const double american = base(fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg));
  std::vector<double> quarterly{0.25, 0.5, 0.75}, monthly, every;
  for (int m = 1; m < 12; ++m) monthly.push_back(m / 12.0);
  for (int j = 1; j < n; ++j) every.push_back(j / static_cast<double>(n));
  const double b4 = base(fin::instrument::bermudan(OptionType::Put, 100.0, 1.0, quarterly, cfg));
  const double b12 = base(fin::instrument::bermudan(OptionType::Put, 100.0, 1.0, monthly, cfg));
  const double all = base(fin::instrument::bermudan(OptionType::Put, 100.0, 1.0, every, cfg));
  expect(european < b4 && b4 < b12 && b12 < american, "european < quarterly < monthly < american");
  expect(std::abs(all - american) < 1e-12, "a bermudan exercisable on every step is the american");
  expect(std::abs(b4 - reference_tree(false, false, 100.0, 100.0, 0.05, 0.0, 1.0, 0.2, n, {30, 60, 90})) < 1e-10, "bermudan matches the independent tree");
}

void test_bermudan_dates_beyond_maturity_and_at_maturity() {
  const Config cfg = f64_cpu();
  std::vector<double> dates{0.5, 1.0, 2.0};  // 1.0 is the maturity itself, 2.0 falls outside this option's life
  auto a = bs_field(fin::instrument::bermudan(OptionType::Put, 100.0, 1.0, dates, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::Lattice);
  std::vector<double> just{0.5};
  auto b = bs_field(fin::instrument::bermudan(OptionType::Put, 100.0, 1.0, just, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::Lattice);
  expect(std::abs(px(a) - px(b)) < 1e-12, "dates at or beyond the maturity add nothing");
}

void test_deep_in_the_money_put_exercises_immediately() {
  const Config cfg = f64_cpu();
  auto f = bs_field(fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg), 50.0, 0.05, 0.0, 0.2, mod::Engine::Lattice, mod::Risk::All);
  const auto out = f.price(cfg);
  expect(std::abs(out.price.items<double>()[0] - 50.0) < 1e-9, "deep in-the-money american put is worth its intrinsic value");
  expect(std::abs(out.greeks.delta.items<double>()[0] + 1.0) < 1e-6, "its delta is -1");
  expect(std::abs(out.greeks.gamma.items<double>()[0]) < 1e-3, "its gamma is 0");
}

void test_lattice_greeks_are_consistent() {
  const Config cfg = f64_cpu();
  auto f = bs_field(fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::Lattice, mod::Risk::All);
  f.controls.lattice.steps = 600;
  const auto g = f.price(cfg).greeks;
  const double delta = g.delta.items<double>()[0], gamma = g.gamma.items<double>()[0], vega = g.vega.items<double>()[0], rho = g.rho.items<double>()[0];
  expect(delta < -0.3 && delta > -0.6, "american put delta near -0.41");
  expect(gamma > 0.0 && gamma < 0.05, "gamma positive");
  expect(vega > 20.0 && vega < 50.0, "vega positive");
  expect(rho < 0.0, "put rho negative");
  auto up = f;
  up.market = fin::market::make(101.0, 0.05, 0.0, cfg);
  auto dn = f;
  dn.market = fin::market::make(99.0, 0.05, 0.0, cfg);
  expect(std::abs((px(up) - px(dn)) / 2.0 - delta) < 5e-3, "delta agrees with a wide central difference");
}

void test_vector_of_strikes() {
  const Config cfg = f64_cpu();
  auto inst = fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg);
  inst.strike = pluss::make_series({90.0, 100.0, 110.0}, {3}, cfg);
  auto f = bs_field(inst, 100.0, 0.05, 0.0, 0.2, mod::Engine::Lattice);
  f.controls.lattice.steps = 200;
  const auto p = f.price(cfg).price.items<double>();
  expect(p.size() == 3 && p[0] < p[1] && p[1] < p[2], "put prices rise with the strike");
  expect(std::abs(p[1] - reference_tree(false, true, 100.0, 100.0, 0.05, 0.0, 1.0, 0.2, 200)) < 1e-10, "vector entry matches the scalar tree");
}

void test_monte_carlo_regression_matches_the_lattice() {
  const Config cfg = f64_cpu();
  auto f = bs_field(fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::MonteCarlo);
  f.controls.mc.paths = 60000;
  f.controls.mc.steps = 50;
  f.controls.mc.antithetic = true;
  f.controls.mc.seed = 11;
  const double lsm = px(f);
  const double tree = reference_tree(false, true, 100.0, 100.0, 0.05, 0.0, 1.0, 0.2, 2000);
  expect(std::abs(lsm - tree) < 0.06, "regression price is within Monte Carlo error of the lattice (tree " + std::to_string(tree) + ", got " + std::to_string(lsm) + ")");
  expect(lsm > bs_price(false, 100.0, 100.0, 0.05, 0.0, 1.0, 0.2) + 0.2, "and clearly above the european price");

  std::vector<double> quarterly{0.25, 0.5, 0.75};
  auto b = bs_field(fin::instrument::bermudan(OptionType::Put, 100.0, 1.0, quarterly, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::MonteCarlo);
  b.controls.mc = f.controls.mc;
  const double lsm_b = px(b);
  const double tree_b = reference_tree(false, false, 100.0, 100.0, 0.05, 0.0, 1.0, 0.2, 2000, {500, 1000, 1500});
  expect(std::abs(lsm_b - tree_b) < 0.06, "bermudan regression price matches the bermudan lattice (tree " + std::to_string(tree_b) + ", got " + std::to_string(lsm_b) + ")");
  expect(lsm_b < lsm + 0.03, "a bermudan is not worth more than the american");
}

void test_monte_carlo_greeks_follow_the_lattice() {
  const Config cfg = f64_cpu();
  auto lat = bs_field(fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::Lattice, mod::Risk::All);
  auto mc = lat;
  mc.controls.engine = mod::Engine::MonteCarlo;
  mc.controls.mc.paths = 60000;
  mc.controls.mc.steps = 50;
  mc.controls.mc.antithetic = true;
  mc.controls.mc.seed = 11;
  const auto a = lat.price(cfg).greeks, b = mc.price(cfg).greeks;
  expect(std::abs(a.delta.items<double>()[0] - b.delta.items<double>()[0]) < 0.03, "regression delta matches the lattice delta");
  expect(std::abs(a.vega.items<double>()[0] - b.vega.items<double>()[0]) < 4.0, "regression vega matches the lattice vega");
}

void test_every_model_prices_an_american_put() {
  const Config cfg = f64_cpu();
  const auto series = [&](double v) { return pluss::series::full({1}, v, cfg); };
  const std::vector<mod::Model> models{
      fin::model::Heston{.kappa = series(1.5), .theta = series(0.04), .sigma = series(0.3), .rho = series(-0.7), .v0 = series(0.04)},
      fin::model::Bates{.kappa = series(1.5), .theta = series(0.04), .sigma = series(0.3), .rho = series(-0.7), .v0 = series(0.04),
                        .jump_intensity = series(0.3), .jump_mean = series(-0.1), .jump_vol = series(0.15)},
      fin::model::Sabr{.alpha0 = series(0.2), .beta = series(1.0), .nu = series(0.3), .rho = series(-0.3)},
      fin::model::RoughHeston{.kappa = series(1.5), .theta = series(0.04), .sigma = series(0.3), .alpha = series(-0.2), .rho = series(-0.6), .v0 = series(0.04)},
      fin::model::RoughBergomi{.xi = series(0.04), .eta = series(0.8), .alpha = series(-0.2), .rho = series(-0.7)},
  };
  for (const auto& m : models) {
    auto f = bs_field(fin::instrument::american(OptionType::Put, 105.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::MonteCarlo);
    f.model = m;
    f.controls.mc.paths = 4000;
    f.controls.mc.steps = 25;
    f.controls.mc.seed = 3;
    const double v = px(f);
    expect(std::isfinite(v) && v >= 5.0 - 1e-9 && v < 25.0, f.model_name() + ": american put must be finite and at least its intrinsic value");
  }
}

void test_stochastic_volatility_collapses_to_the_lattice() {
  const Config cfg = f64_cpu();
  const auto series = [&](double v) { return pluss::series::full({1}, v, cfg); };
  mod::Field f = bs_field(fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::MonteCarlo);
  f.model = fin::model::Heston{.kappa = series(2.0), .theta = series(0.04), .sigma = series(0.01), .rho = series(0.0), .v0 = series(0.04)};
  f.controls.mc.paths = 60000;
  f.controls.mc.steps = 50;
  f.controls.mc.antithetic = true;
  f.controls.mc.seed = 5;
  const double tree = reference_tree(false, true, 100.0, 100.0, 0.05, 0.0, 1.0, 0.2, 2000);
  expect(std::abs(px(f) - tree) < 0.08, "Heston with vanishing vol-of-vol prices like Black-Scholes");
}

void test_closed_form_engines_refuse_early_exercise() {
  const Config cfg = f64_cpu();
  auto f = bs_field(fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg), 100.0, 0.05, 0.0, 0.2, mod::Engine::Analytic);
  bool threw = false;
  try {
    f.price(cfg);
  } catch (const std::exception& e) {
    threw = std::string(e.what()).find("European exercise only") != std::string::npos;
  }
  expect(threw, "Analytic must refuse american exercise with a message that says why");
  const auto series = [&](double v) { return pluss::series::full({1}, v, cfg); };
  f.model = fin::model::Heston{.kappa = series(1.5), .theta = series(0.04), .sigma = series(0.3), .rho = series(-0.7), .v0 = series(0.04)};
  for (const auto engine : {mod::Engine::Fft}) {  // Cos now prices early exercise for Heston (american_heston_cos_test); the Fourier-inversion engine does not
    f.controls.engine = engine;
    threw = false;
    try {
      f.price(cfg);
    } catch (const std::exception& e) {
      threw = std::string(e.what()).find("European exercise only") != std::string::npos;
    }
    expect(threw, "Fft must refuse american exercise");
  }
  f.model = fin::model::Heston{.kappa = series(1.5), .theta = series(0.04), .sigma = series(0.3), .rho = series(-0.7), .v0 = series(0.04)};
  f.controls.engine = mod::Engine::Lattice;
  threw = false;
  try {
    f.price(cfg);
  } catch (const std::exception& e) {
    threw = std::string(e.what()).find("Supported engines") != std::string::npos;
  }
  expect(threw, "the lattice is Black-Scholes only and says which engines the model supports");
}

void test_calibrating_to_american_quotes() {
  const Config cfg = f64_cpu();
  auto inst = fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg);
  inst.strike = pluss::make_series({90.0, 100.0, 110.0}, {3}, cfg);
  auto f = bs_field(inst, 100.0, 0.05, 0.0, 0.27, mod::Engine::Lattice);
  f.controls.lattice.steps = 300;
  const auto quotes = f.price(cfg).price;
  f.model = fin::model::BlackScholes{.volatility = pluss::series::full({1}, 0.2, cfg)};
  const auto objective = f.bind_objective_typed<fin::model::BlackScholes>(quotes, cfg);
  double lo = 0.05, hi = 0.6;
  for (int i = 0; i < 60; ++i) {  // bisection on the sum of squared price errors' derivative sign: the objective is unimodal in sigma
    const double a = lo + (hi - lo) / 3.0, b = hi - (hi - lo) / 3.0;
    const auto at = [&](double sigma) { return objective(fin::model::BlackScholes{.volatility = pluss::series::full({1}, sigma, cfg)}); };
    (at(a) < at(b)) ? hi = b : lo = a;
  }
  expect(std::abs(0.5 * (lo + hi) - 0.27) < 1e-6, "the implied volatility of american quotes is recovered");
}

void test_custom_continuation_state() {
  constexpr double rate = 0.1;
  const double dates[] = {0.3};
  auto field = bs_field(fin::instrument::bermudan(OptionType::Put, 100.0, 1.0, dates, f64_cpu()),
                        90.0, rate, rate, 0.2, mod::Engine::MonteCarlo);
  field.controls.mc.paths = 8;
  field.controls.mc.steps = 1;
  field.controls.mc.basis_degree = 1;
  field.custom = mod::CustomModel{
      .name = "Regime",
      .simulate = [](const mod::SimRequest& req) {
        expect(req.times.size() == 3 && req.times[1] == 0.3, "off-grid Bermudan date must be simulated exactly");
        std::vector<double> spots, states;
        for (int p = 0; p < req.paths; ++p) {
          const bool wide = p >= 4;
          spots.insert(spots.end(), {req.spot, req.spot, wide ? (p % 2 ? 50.0 : 130.0) : 90.0});
          states.insert(states.end(), {0.0, static_cast<double>(wide), static_cast<double>(wide)});
        }
        return mod::Paths{.asset = pluss::make_series(spots, {req.paths, 3}, req.config),
                          .state = pluss::make_series(states, {req.paths, 3, 1}, req.config)};
      }};
  const double expected = 5.0 * std::exp(-rate * 0.3) + 12.5 * std::exp(-rate);
  expect(std::abs(px(field) - expected) < 1e-10, "state-dependent exercise and unequal-step discounting");
  expect(field.model_name() == "Regime", "custom model name");
  field.simulate(f64_cpu());
  expect(field.paths.times[1] == 0.3 && field.paths.state.size(2) == 1, "custom path inspection");

  auto spot_only = field;
  const auto simulate = field.custom->simulate;
  spot_only.custom->simulate = [simulate](const mod::SimRequest& req) {
    auto out = simulate(req);
    out.state = pluss::series::undefined();
    return out;
  };
  expect(std::abs(px(spot_only) - 17.5 * std::exp(-rate)) < 1e-10, "without regime, both groups wait");
  mod::Chord chord;
  chord.add("state", field).add("spot", spot_only);
  chord.parallel = true;
  expect(std::abs(chord.price(f64_cpu())["state"].price.items<double>()[0] - expected) < 1e-10,
         "Chord must price custom fields independently");

  const auto rejects = [](const auto& operation, std::string_view message) {
    try {
      operation();
    } catch (const std::exception& e) {
      expect(std::string_view(e.what()).find(message) != std::string_view::npos, "unexpected rejection");
      return;
    }
    throw std::runtime_error("expected custom model rejection");
  };
  rejects([&] { (void)chord.simulate_paths(); }, "joint simulation requires built-in models");
  auto bad = field;
  bad.custom->vol = -1.0;
  rejects([&] { (void)px(bad); }, "the vega parameter must be finite and positive");
  bad = field;
  bad.custom->simulate = [](const mod::SimRequest&) { return mod::Paths{}; };
  rejects([&] { (void)px(bad); }, "asset must be floating and shaped");
  bad.custom->simulate = [simulate](const mod::SimRequest& req) {
    auto out = simulate(req);
    out.state = out.state.squeeze(-1);
    return out;
  };
  rejects([&] { (void)px(bad); }, "state must be floating and shaped");

  int simulations = 0;
  field.instrument.strike = pluss::make_series({100.0, 105.0}, f64_cpu());
  field.custom->simulate = [&](const mod::SimRequest& req) {
    ++simulations;
    return simulate(req);
  };
  const auto strip = field.price(f64_cpu()).price.items<double>();
  expect(simulations == 1 && strip.size() == 2 && strip[1] > strip[0],
         "strikes with identical dynamics should share one simulation");
  field.controls.risk = mod::Risk::All;
  field.instrument.exercise_times = pluss::make_series({0.3, 1.0}, f64_cpu());
  simulations = 0;
  const auto risk = field.price(f64_cpu()).greeks;
  expect(simulations == 7, "Bermudan Greeks must share the strip and exact exercise grid");
  expect(std::abs(risk.theta.items<double>()[0] - 12.5 * rate * std::exp(-rate)) < 1e-6,
         "Bermudan theta at a maturity exercise date uses shorter horizons with the interim date fixed");
}

void test_custom_request_is_float64_by_default() {
  auto field = bs_field(fin::instrument::make(OptionType::Call, 100.0, 1.0, f64_cpu()), 100.0, 0.05, 0.0, 0.2,
                        mod::Engine::MonteCarlo);
  field.controls.mc.paths = 4;
  field.controls.mc.steps = 2;
  std::vector<pluss::ScalarType> seen;
  field.custom = mod::CustomModel{.simulate = [&](const mod::SimRequest& req) {
    seen.push_back(req.config.dtype);
    return mod::Paths{.asset = pluss::series::full({req.paths, 3}, req.spot, req.config)};
  }};
  (void)field.price();
  (void)field.price(pluss::codem::Config(pluss::ScalarType::Float32));
  expect(seen.size() == 2 && seen[0] == pluss::ScalarType::Float64, "a price call without a dtype simulates in float64");
  expect(seen[1] == pluss::ScalarType::Float32, "an explicit dtype is passed to the simulator");
}

void test_custom_gbm_matches_builtin() {
  const auto cfg = f64_cpu();
  auto field = bs_field(fin::instrument::american(OptionType::Put, 100.0, 1.0, cfg),
                        100.0, 0.05, 0.0, 0.2, mod::Engine::MonteCarlo);
  field.controls.mc.paths = 24000;
  field.controls.mc.steps = 40;
  field.controls.mc.seed = 113;
  field.custom = mod::CustomModel{.name = "GBM", .simulate = [](const mod::SimRequest& req) {
    const double sigma = req.vol.value_or(0.2);
    std::vector<double> dt;
    for (std::size_t j = 1; j < req.times.size(); ++j) dt.push_back(req.times[j] - req.times[j - 1]);
    const auto widths = pluss::make_series(dt, {static_cast<std::int64_t>(dt.size())}, req.config);
    const auto noise = pluss::series::randn({req.paths, widths.numel()}, req.config, req.seed);
    const auto log_returns = noise.mul(widths.sqrt()).mul(sigma)
        .add(widths.mul(req.rate - req.dividend_yield - 0.5 * sigma * sigma));
    const auto start = pluss::series::full({req.paths, 1}, req.spot, req.config);
    return mod::Paths{.asset = start.unite({log_returns.cumsum(1).exp().mul(req.spot)}, 1)};
  }};
  const double american = px(field);
  auto reference = field;
  reference.custom.reset();
  reference.controls.engine = mod::Engine::Lattice;
  expect(std::abs(american - px(reference)) < 0.18, "custom American GBM must agree with the lattice");
  field.controls.risk = mod::Risk::All;
  field.custom->vol = 0.2;
  reference.controls.risk = mod::Risk::All;
  const auto american_risk = field.price(cfg);
  const auto lattice_risk = reference.price(cfg);
  const auto scalar = [](const pluss::Series& x) { return x.items<double>()[0]; };
  expect(scalar(american_risk.price) == american, "Greek requests must preserve the base estimate");
  expect(std::abs(scalar(american_risk.greeks.delta) - scalar(lattice_risk.greeks.delta)) < 0.08,
         "custom American delta must agree with the lattice");
  expect(std::abs(scalar(american_risk.greeks.vega) - scalar(lattice_risk.greeks.vega)) < 5.0,
         "custom American vega must agree with the lattice");
  field.controls.risk = mod::Risk::PriceOnly;
  field.instrument.exercise = ExerciseStyle::European;
  reference.instrument.exercise = ExerciseStyle::European;
  reference.controls.engine = mod::Engine::Analytic;
  const double european = px(field);
  expect(std::abs(european - px(reference)) < 0.18, "custom European GBM must agree with the analytic price");
  expect(american > european && px(field) == european, "early exercise premium and seed reproducibility");
  field.controls.engine = mod::Engine::Analytic;
  expect(std::abs(field.price(field.model, cfg).price.items<double>()[0] - px(reference)) < 1e-12,
         "explicit built-in candidate overrides the custom model");
}

void test_custom_greeks_reuse_seed_and_strike_strip() {
  const auto cfg = f64_cpu();
  auto field = bs_field(fin::instrument::make(OptionType::Call, 100.0, 1.0, cfg),
                        100.0, 0.05, 0.02, 0.2, mod::Engine::MonteCarlo, mod::Risk::All);
  field.instrument.strike = pluss::make_series({100.0, 102.0}, cfg);
  field.controls.mc.steps = 1;
  field.controls.mc.paths = 2;
  field.controls.mc.seed = 314;
  int simulations = 0;
  std::uint64_t expected_seed = 314;
  field.custom = mod::CustomModel{.simulate = [&](const mod::SimRequest& req) {
    if (simulations == 0 && expected_seed == 0) expected_seed = req.seed;
    ++simulations;
    expect(req.seed != 0 && req.seed == expected_seed, "Greek requests must share a concrete seed");
    const double forward = req.spot * std::exp((req.rate - req.dividend_yield) * req.times.back());
    const double vol = req.vol.value_or(0.2);
    return mod::Paths{.asset = pluss::make_series(
        {req.spot, forward * (1.0 - vol), req.spot, forward * (1.0 + vol)}, {2, 2}, req.config)};
  }, .vol = 0.2};
  const auto result = field.price(cfg);
  expect(simulations == 9, "all strikes must share the base and eight bumped simulations");
  for (std::size_t i = 0; i < 2; ++i) {
    const double k = 100.0 + 2.0 * i;
    const double disc = std::exp(-0.05), yield = std::exp(-0.02);
    const auto at = [&](const pluss::Series& value) { return value.items<double>()[i]; };
    expect(std::abs(at(result.greeks.delta) - 0.6 * yield) < 1e-10, "custom delta oracle");
    expect(std::abs(at(result.greeks.gamma)) < 1e-10, "custom gamma oracle");
    expect(std::abs(at(result.greeks.rho) - 0.5 * k * disc) < 1e-6, "custom rho oracle");
    expect(std::abs(at(result.greeks.theta) - (1.2 * yield - 0.025 * k * disc)) < 1e-6, "custom theta oracle");
    expect(std::abs(at(result.greeks.vega) - 50.0 * yield) < 1e-10, "custom vega oracle");
  }
  simulations = 0;
  field.controls.mc.seed = 0;
  expected_seed = 0;
  field.custom->vol.reset();
  expect(!field.price(cfg).greeks.vega.defined() && simulations == 7, "market Greeks need no vega parameter");
}

}  // namespace

int main() {
  try {
    test_lattice_matches_independent_tree();
    test_known_values();
    test_call_without_dividends_is_never_exercised_early();
    test_european_is_bermudan_is_american();
    test_bermudan_dates_beyond_maturity_and_at_maturity();
    test_deep_in_the_money_put_exercises_immediately();
    test_lattice_greeks_are_consistent();
    test_vector_of_strikes();
    test_monte_carlo_regression_matches_the_lattice();
    test_monte_carlo_greeks_follow_the_lattice();
    test_every_model_prices_an_american_put();
    test_stochastic_volatility_collapses_to_the_lattice();
    test_closed_form_engines_refuse_early_exercise();
    test_calibrating_to_american_quotes();
    test_custom_continuation_state();
    test_custom_request_is_float64_by_default();
    test_custom_gbm_matches_builtin();
    test_custom_greeks_reuse_seed_and_strike_strip();
    std::cout << "american_exercise_test passed\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << "american_exercise_test failed: " << e.what() << '\n';
    return 1;
  }
}
