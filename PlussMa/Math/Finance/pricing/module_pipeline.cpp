#include "pluss/subsp/math/finance/module.h"
#include "exercise_internal.h"
#include "validation_internal.h"

#include "CodeM/core/Errors.h"
#include "pluss/codem/losses.h"
#include "pluss/codem/series_factory.h"
#include "pluss/tils/kit/rng_seed.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <tuple>
#include <vector>
#include <cstdlib>
#include <string>
#include <type_traits>

namespace pluss::subsp::math::finance::module {
namespace {

using pluss::Config;
using pluss::ScalarType;
using pluss::Series;
using volatility::BatesParams;
using volatility::GbmParams;
using volatility::HestonParams;
using volatility::RoughBergomiParams;
using volatility::RoughHestonParams;
using volatility::SabrParams;
using volatility::SimOptions;

pricer::RiskSpec to_risk_(Risk risk) {
  return (risk == Risk::All) ? pricer::RiskSpec::All : pricer::RiskSpec::PriceOnly;
}

Config f64_cfg_(Config cfg, Platform platform) {
  return Config{}.with_dtype(ScalarType::Float64).with_platform(platform).with_pinned(cfg.pinned);
}

Series as_series_vec_(const Series& x, const char* op, const char* name) {
  PLUSS_CHECK(x.defined(), std::string("subsp::math::finance::module::") + op + ": " + name + " must be defined");
  const auto sz = x.sizes();
  if (sz.empty()) return x.reshape({1});
  if (sz.size() == 1) return x;
  PLUSS_CHECK(sz.size() == 2 && (sz[0] == 1 || sz[1] == 1),
              std::string("subsp::math::finance::module::") + op + ": " + name + " must be vector-like");
  return x.reshape({x.numel()});
}

double scalar_from_series_(const Series& x, const char* op, const char* name, Config cfg) {
  const Series v = as_series_vec_(x, op, name).to(cfg.platform, cfg.dtype);
  PLUSS_CHECK(v.numel() == 1,
              std::string("subsp::math::finance::module::") + op + ": " + name + " must have exactly one element");
  return v.select(0, 0).item<double>();
}

double first_from_series_(const Series& x, const char* op, const char* name, Config cfg) {
  const Series v = as_series_vec_(x, op, name).to(cfg.platform, cfg.dtype).reshape({x.numel()});
  PLUSS_CHECK(v.numel() > 0, std::string("subsp::math::finance::module::") + op + ": " + name + " must be non-empty");
  return v.select(0, 0).item<double>();
}

double scalar_or_default_(const Series& x, double fallback, const char* op, const char* name, Config cfg) {
  if (!x.defined()) return fallback;
  return scalar_from_series_(x, op, name, cfg);
}

HestonParams heston_params_from_model_(const model::Heston& mdl, Config cfg) {
  return HestonParams{
      .kappa = scalar_from_series_(mdl.kappa, "simulate_paths", "model.heston.kappa", cfg),
      .theta = scalar_from_series_(mdl.theta, "simulate_paths", "model.heston.theta", cfg),
      .sigma = scalar_from_series_(mdl.sigma, "simulate_paths", "model.heston.sigma", cfg),
      .rho = scalar_from_series_(mdl.rho, "simulate_paths", "model.heston.rho", cfg),
      .v0 = scalar_from_series_(mdl.v0, "simulate_paths", "model.heston.v0", cfg),
      .mu = scalar_or_default_(mdl.mu, 0.0, "simulate_paths", "model.heston.mu", cfg),
      .variance_floor = scalar_or_default_(mdl.variance_floor, 1.0e-12, "simulate_paths", "model.heston.variance_floor", cfg),
  };
}

BatesParams bates_params_from_model_(const model::Bates& mdl, Config cfg) {
  return BatesParams{
      .kappa = scalar_from_series_(mdl.kappa, "simulate_paths", "model.bates.kappa", cfg),
      .theta = scalar_from_series_(mdl.theta, "simulate_paths", "model.bates.theta", cfg),
      .sigma = scalar_from_series_(mdl.sigma, "simulate_paths", "model.bates.sigma", cfg),
      .rho = scalar_from_series_(mdl.rho, "simulate_paths", "model.bates.rho", cfg),
      .v0 = scalar_from_series_(mdl.v0, "simulate_paths", "model.bates.v0", cfg),
      .mu = scalar_or_default_(mdl.mu, 0.0, "simulate_paths", "model.bates.mu", cfg),
      .variance_floor = scalar_or_default_(mdl.variance_floor, 1.0e-12, "simulate_paths", "model.bates.variance_floor", cfg),
      .jump_intensity = scalar_or_default_(mdl.jump_intensity, 0.15, "simulate_paths", "model.bates.jump_intensity", cfg),
      .jump_mean = scalar_or_default_(mdl.jump_mean, -0.08, "simulate_paths", "model.bates.jump_mean", cfg),
      .jump_vol = scalar_or_default_(mdl.jump_vol, 0.20, "simulate_paths", "model.bates.jump_vol", cfg),
  };
}

SabrParams sabr_params_from_model_(const model::Sabr& mdl, Config cfg) {
  return SabrParams{
      .alpha0 = scalar_from_series_(mdl.alpha0, "simulate_paths", "model.sabr.alpha0", cfg),
      .beta = scalar_from_series_(mdl.beta, "simulate_paths", "model.sabr.beta", cfg),
      .nu = scalar_from_series_(mdl.nu, "simulate_paths", "model.sabr.nu", cfg),
      .rho = scalar_from_series_(mdl.rho, "simulate_paths", "model.sabr.rho", cfg),
      .mu = scalar_or_default_(mdl.mu, 0.0, "simulate_paths", "model.sabr.mu", cfg),
      .alpha_floor = scalar_or_default_(mdl.alpha_floor, 1.0e-12, "simulate_paths", "model.sabr.alpha_floor", cfg),
  };
}

RoughHestonParams rough_heston_params_from_model_(const model::RoughHeston& mdl, Config cfg) {
  return RoughHestonParams{
      .mu = scalar_or_default_(mdl.mu, 0.0, "simulate_paths", "model.rough_heston.mu", cfg),
      .v0 = scalar_from_series_(mdl.v0, "simulate_paths", "model.rough_heston.v0", cfg),
      .theta = scalar_from_series_(mdl.theta, "simulate_paths", "model.rough_heston.theta", cfg),
      .kappa = scalar_from_series_(mdl.kappa, "simulate_paths", "model.rough_heston.kappa", cfg),
      .sigma = scalar_from_series_(mdl.sigma, "simulate_paths", "model.rough_heston.sigma", cfg),
      .alpha = scalar_from_series_(mdl.alpha, "simulate_paths", "model.rough_heston.alpha", cfg),
      .rho = scalar_from_series_(mdl.rho, "simulate_paths", "model.rough_heston.rho", cfg),
      .variance_floor =
          scalar_or_default_(mdl.variance_floor, 1.0e-12, "simulate_paths", "model.rough_heston.variance_floor", cfg),
  };
}

RoughBergomiParams rough_bergomi_params_from_model_(const model::RoughBergomi& mdl, Config cfg) {
  return RoughBergomiParams{
      .mu = scalar_or_default_(mdl.mu, 0.0, "simulate_paths", "model.rough_bergomi.mu", cfg),
      .xi = scalar_from_series_(mdl.xi, "simulate_paths", "model.rough_bergomi.xi", cfg),
      .eta = scalar_from_series_(mdl.eta, "simulate_paths", "model.rough_bergomi.eta", cfg),
      .alpha = scalar_from_series_(mdl.alpha, "simulate_paths", "model.rough_bergomi.alpha", cfg),
      .rho = scalar_from_series_(mdl.rho, "simulate_paths", "model.rough_bergomi.rho", cfg),
      .variance_floor =
          scalar_or_default_(mdl.variance_floor, 1.0e-12, "simulate_paths", "model.rough_bergomi.variance_floor", cfg),
  };
}

double max_maturity_(const instrument::Vanilla& inst, Config cfg) {
  const Series tau = as_series_vec_(inst.maturity, "simulate_paths", "instrument.maturity").to(cfg.platform, cfg.dtype);
  PLUSS_CHECK(tau.numel() > 0, "subsp::math::finance::module::simulate_paths: instrument.maturity must be non-empty");
  const double tmax = tau.max().item<double>();
  PLUSS_CHECK(std::isfinite(tmax) && tmax > 0.0,
              "subsp::math::finance::module::simulate_paths: max maturity must be finite and > 0");
  return tmax;
}

SimOptions to_sim_options_(const Controls& controls) {
  SimOptions sim;
  sim.scheme = controls.mc.scheme;
  sim.method = controls.mc.rand_method;
  sim.randomized_quasi = controls.mc.randomized_quasi;
  sim.sobol_scrambling = controls.mc.sobol_scrambling;
  sim.antithetic = controls.mc.antithetic;
  sim.normal_shift = controls.mc.importance_sampling ? controls.mc.importance_shift : 0.0;
  sim.paths_first = true;
  sim.seed = controls.mc.seed;
  sim.offset = controls.mc.offset;
  return sim;
}

Paths to_paths_(const volatility::StochVolPaths& raw) {
  return Paths{
      .asset = raw.spot,
      .vol = raw.variance.clamp_min(0.0).sqrt(),
      .variance = raw.variance,
      .asset_shocks = raw.innovation_spot,
      .vol_shocks = raw.innovation_var,
  };
}

pluss::codem::Series evaluate_loss_(Loss loss,
                                    const pluss::codem::Series& prediction,
                                    const pluss::codem::Series& target,
                                    double huber_delta) {
  switch (loss) {
    case Loss::MSE:
      return pluss::losses::mse(prediction, target);
    case Loss::RelativeMSE:
      return pluss::losses::rel_mse(prediction, target);
    case Loss::MAE:
      return pluss::losses::mae(prediction, target);
    case Loss::Huber:
      PLUSS_CHECK(std::isfinite(huber_delta) && huber_delta > 0.0,
                  "subsp::math::finance::module::Field: huber_delta must be finite and > 0");
      return pluss::losses::huber(prediction, target, huber_delta);
  }
  return pluss::losses::mse(prediction, target);
}

template <typename ModelT>
const char* model_name_() {
  if constexpr (std::is_same_v<ModelT, model::Heston>) return "Heston";
  if constexpr (std::is_same_v<ModelT, model::Bates>) return "Bates";
  if constexpr (std::is_same_v<ModelT, model::BlackScholes>) return "BlackScholes";
  if constexpr (std::is_same_v<ModelT, model::Sabr>) return "Sabr";
  if constexpr (std::is_same_v<ModelT, model::RoughHeston>) return "RoughHeston";
  if constexpr (std::is_same_v<ModelT, model::RoughBergomi>) return "RoughBergomi";
  return "UnknownModel";
}

const char* engine_name_(Engine engine) {
  switch (engine) {
    case Engine::Fft:
      return "Fft";
    case Engine::Cos:
      return "Cos";
    case Engine::MonteCarlo:
      return "MonteCarlo";
    case Engine::Analytic:
      return "Analytic";
    case Engine::Lattice:
      return "Lattice";
    case Engine::Spectral:
      return "Spectral";
    case Engine::Pde:
      return "Pde";
  }
  return "UnknownEngine";
}

template <typename ModelT>
[[noreturn]] void unsupported_engine_(Engine engine) {
  Model m{ModelT{}};
  internal::validation::check(Controls{.engine = engine}, m, instrument::Vanilla{}).raise("subsp::math::finance::module::Field");
  PLUSS_CHECK(false, "subsp::math::finance::module::Field: unsupported engine");
}

pricer::Result price_one_(const instrument::Vanilla& inst,
                          const market::State& mkt,
                          const model::Heston& mdl,
                          const Controls& controls,
                          pluss::codem::Config cfg) {
  if (controls.engine == Engine::Fft) {
    return controls.fft.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::Cos) {
    return controls.cos.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::Pde) {
    return controls.pde.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::MonteCarlo) {
    return controls.mc.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  unsupported_engine_<model::Heston>(controls.engine);
}

pricer::Result price_one_(const instrument::Vanilla& inst,
                          const market::State& mkt,
                          const model::Bates& mdl,
                          const Controls& controls,
                          pluss::codem::Config cfg) {
  if (controls.engine == Engine::Fft) {
    return controls.fft.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::Cos) {
    return controls.cos.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::MonteCarlo) {
    return controls.mc.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  unsupported_engine_<model::Bates>(controls.engine);
}

pricer::Result price_one_(const instrument::Vanilla& inst,
                          const market::State& mkt,
                          const model::BlackScholes& mdl,
                          const Controls& controls,
                          pluss::codem::Config cfg) {
  if (controls.engine == Engine::Analytic) {
    return controls.analytic.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::MonteCarlo) {
    return controls.mc.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::Cos) {
    return controls.cos.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::Lattice) {
    return controls.lattice.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::Spectral) {
    return controls.spectral.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  unsupported_engine_<model::BlackScholes>(controls.engine);
}

pricer::Result price_one_(const instrument::Vanilla& inst,
                          const market::State& mkt,
                          const model::Sabr& mdl,
                          const Controls& controls,
                          pluss::codem::Config cfg) {
  if (controls.engine == Engine::Analytic) {
    return controls.analytic.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  if (controls.engine == Engine::MonteCarlo) {
    return controls.mc.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  unsupported_engine_<model::Sabr>(controls.engine);
}

pricer::Result price_one_(const instrument::Vanilla& inst,
                          const market::State& mkt,
                          const model::RoughHeston& mdl,
                          const Controls& controls,
                          pluss::codem::Config cfg) {
  if (controls.engine == Engine::MonteCarlo) {
    return controls.mc.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  unsupported_engine_<model::RoughHeston>(controls.engine);
}

pricer::Result price_one_(const instrument::Vanilla& inst,
                          const market::State& mkt,
                          const model::RoughBergomi& mdl,
                          const Controls& controls,
                          pluss::codem::Config cfg) {
  if (controls.engine == Engine::MonteCarlo) {
    return controls.mc.price(inst, mdl, mkt, to_risk_(controls.risk), cfg);
  }
  unsupported_engine_<model::RoughBergomi>(controls.engine);
}

template <typename ModelT>
Paths simulate_one_(const instrument::Vanilla&,
                    const market::State&,
                    const ModelT&,
                    const Controls&,
                    Config) {
  PLUSS_CHECK(false, "subsp::math::finance::module::simulate_paths: unsupported model type");
}

Paths simulate_one_(const instrument::Vanilla& inst,
                    const market::State& mkt,
                    const model::BlackScholes& mdl,
                    const Controls& controls,
                    Config cfg) {
  const std::int64_t steps = controls.mc.steps;
  const std::int64_t paths = controls.mc.paths;
  PLUSS_CHECK(steps > 0, "subsp::math::finance::module::simulate_paths: controls.mc.steps must be > 0");
  PLUSS_CHECK(paths > 0, "subsp::math::finance::module::simulate_paths: controls.mc.paths must be > 0");
  const double tmax = max_maturity_(inst, cfg);
  const double dt = tmax / static_cast<double>(steps);
  const double spot0 = first_from_series_(mkt.spot, "simulate_paths", "market.spot", cfg);
  GbmParams p{
      .mu = first_from_series_(mkt.rate, "simulate_paths", "market.rate", cfg) -
            first_from_series_(mkt.dividend_yield, "simulate_paths", "market.dividend_yield", cfg),
      .sigma = scalar_from_series_(mdl.volatility, "simulate_paths", "model.black_scholes.volatility", cfg),
  };
  return to_paths_(volatility::detail::gbm_paths(steps, paths, spot0, dt, p, to_sim_options_(controls), cfg, controls.mc.seed));
}

Paths simulate_one_(const instrument::Vanilla& inst,
                    const market::State& mkt,
                    const model::Heston& mdl,
                    const Controls& controls,
                    Config cfg) {
  const std::int64_t steps = controls.mc.steps;
  const std::int64_t paths = controls.mc.paths;
  PLUSS_CHECK(steps > 0, "subsp::math::finance::module::simulate_paths: controls.mc.steps must be > 0");
  PLUSS_CHECK(paths > 0, "subsp::math::finance::module::simulate_paths: controls.mc.paths must be > 0");
  const double tmax = max_maturity_(inst, cfg);
  const double dt = tmax / static_cast<double>(steps);
  const double spot0 = first_from_series_(mkt.spot, "simulate_paths", "market.spot", cfg);
  auto p = heston_params_from_model_(mdl, cfg);
  p.mu = first_from_series_(mkt.rate, "simulate_paths", "market.rate", cfg) -
         first_from_series_(mkt.dividend_yield, "simulate_paths", "market.dividend_yield", cfg);
  return to_paths_(volatility::detail::heston_paths(steps, paths, spot0, dt, p, to_sim_options_(controls), cfg, controls.mc.seed));
}

Paths simulate_one_(const instrument::Vanilla& inst,
                    const market::State& mkt,
                    const model::Bates& mdl,
                    const Controls& controls,
                    Config cfg) {
  const std::int64_t steps = controls.mc.steps;
  const std::int64_t paths = controls.mc.paths;
  PLUSS_CHECK(steps > 0, "subsp::math::finance::module::simulate_paths: controls.mc.steps must be > 0");
  PLUSS_CHECK(paths > 0, "subsp::math::finance::module::simulate_paths: controls.mc.paths must be > 0");
  const double tmax = max_maturity_(inst, cfg);
  const double dt = tmax / static_cast<double>(steps);
  const double spot0 = first_from_series_(mkt.spot, "simulate_paths", "market.spot", cfg);
  auto p = bates_params_from_model_(mdl, cfg);
  p.mu = first_from_series_(mkt.rate, "simulate_paths", "market.rate", cfg) -
         first_from_series_(mkt.dividend_yield, "simulate_paths", "market.dividend_yield", cfg);
  return to_paths_(volatility::detail::bates_paths(steps, paths, spot0, dt, p, to_sim_options_(controls), cfg, controls.mc.seed));
}

Paths simulate_one_(const instrument::Vanilla& inst,
                    const market::State& mkt,
                    const model::Sabr& mdl,
                    const Controls& controls,
                    Config cfg) {
  const std::int64_t steps = controls.mc.steps;
  const std::int64_t paths = controls.mc.paths;
  PLUSS_CHECK(steps > 0, "subsp::math::finance::module::simulate_paths: controls.mc.steps must be > 0");
  PLUSS_CHECK(paths > 0, "subsp::math::finance::module::simulate_paths: controls.mc.paths must be > 0");
  const double tmax = max_maturity_(inst, cfg);
  const double dt = tmax / static_cast<double>(steps);
  const double forward0 = first_from_series_(mkt.spot, "simulate_paths", "market.spot", cfg);
  auto p = sabr_params_from_model_(mdl, cfg);
  p.mu = first_from_series_(mkt.rate, "simulate_paths", "market.rate", cfg) -
         first_from_series_(mkt.dividend_yield, "simulate_paths", "market.dividend_yield", cfg);
  return to_paths_(volatility::detail::sabr_paths(steps, paths, forward0, dt, p, to_sim_options_(controls), cfg, controls.mc.seed));
}

Paths simulate_one_(const instrument::Vanilla& inst,
                    const market::State& mkt,
                    const model::RoughHeston& mdl,
                    const Controls& controls,
                    Config cfg) {
  const std::int64_t steps = controls.mc.steps;
  const std::int64_t paths = controls.mc.paths;
  PLUSS_CHECK(steps > 0, "subsp::math::finance::module::simulate_paths: controls.mc.steps must be > 0");
  PLUSS_CHECK(paths > 0, "subsp::math::finance::module::simulate_paths: controls.mc.paths must be > 0");
  const double tmax = max_maturity_(inst, cfg);
  const double dt = tmax / static_cast<double>(steps);
  const double spot0 = first_from_series_(mkt.spot, "simulate_paths", "market.spot", cfg);
  auto p = rough_heston_params_from_model_(mdl, cfg);
  p.mu = first_from_series_(mkt.rate, "simulate_paths", "market.rate", cfg) -
         first_from_series_(mkt.dividend_yield, "simulate_paths", "market.dividend_yield", cfg);
  return to_paths_(
      volatility::detail::rough_heston_paths(steps, paths, spot0, dt, p, to_sim_options_(controls), cfg, controls.mc.seed));
}

Paths simulate_one_(const instrument::Vanilla& inst,
                    const market::State& mkt,
                    const model::RoughBergomi& mdl,
                    const Controls& controls,
                    Config cfg) {
  const std::int64_t steps = controls.mc.steps;
  const std::int64_t paths = controls.mc.paths;
  PLUSS_CHECK(steps > 0, "subsp::math::finance::module::simulate_paths: controls.mc.steps must be > 0");
  PLUSS_CHECK(paths > 0, "subsp::math::finance::module::simulate_paths: controls.mc.paths must be > 0");
  const double tmax = max_maturity_(inst, cfg);
  const double dt = tmax / static_cast<double>(steps);
  const double spot0 = first_from_series_(mkt.spot, "simulate_paths", "market.spot", cfg);
  auto p = rough_bergomi_params_from_model_(mdl, cfg);
  p.mu = first_from_series_(mkt.rate, "simulate_paths", "market.rate", cfg) -
         first_from_series_(mkt.dividend_yield, "simulate_paths", "market.dividend_yield", cfg);
  return to_paths_(
      volatility::detail::rough_bergomi_paths(steps, paths, spot0, dt, p, to_sim_options_(controls), cfg, controls.mc.seed));
}

Config model_param_cfg_(std::initializer_list<const Series*> refs, Config cfg) {
  for (const Series* ref : refs) {
    if (ref != nullptr && ref->defined()) {
      return Config{}.with_dtype(ref->scalar_type()).with_platform(ref->platform()).with_pinned(cfg.pinned);
    }
  }
  return f64_cfg_(cfg, cfg.platform);
}

Series make_param_series_(std::span<const double> params, Config cfg) {
  const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(params.size())};
  return pluss::codem::make_series<double>(params, std::span<const std::int64_t>(shape.data(), shape.size()), cfg);
}

Series scalar_series_from_(const Series& x, const char* name, Config cfg) {
  const Series v = as_series_vec_(x, "model.parameters", name).to(cfg.platform, cfg.dtype);
  PLUSS_CHECK(v.numel() == 1,
              std::string("subsp::math::finance::module::Model::parameters: ") + name + " must have exactly one element");
  return v.reshape({1});
}

Series heston_parameters_(const model::Heston& mdl, Config cfg) {
  const Config out_cfg = model_param_cfg_({&mdl.kappa, &mdl.theta, &mdl.sigma, &mdl.rho, &mdl.v0}, cfg);
  const Series kappa = scalar_series_from_(mdl.kappa, "model.heston.kappa", out_cfg);
  const Series theta = scalar_series_from_(mdl.theta, "model.heston.theta", out_cfg);
  const Series sigma = scalar_series_from_(mdl.sigma, "model.heston.sigma", out_cfg);
  const Series rho = scalar_series_from_(mdl.rho, "model.heston.rho", out_cfg);
  const Series v0 = scalar_series_from_(mdl.v0, "model.heston.v0", out_cfg);
  return kappa.unite({theta, sigma, rho, v0}, 0).reshape({5});
}

Series bates_parameters_(const model::Bates& mdl, Config cfg) {
  const Config out_cfg = model_param_cfg_({&mdl.kappa,
                                           &mdl.theta,
                                           &mdl.sigma,
                                           &mdl.rho,
                                           &mdl.v0,
                                           &mdl.jump_intensity,
                                           &mdl.jump_mean,
                                           &mdl.jump_vol},
                                          cfg);
  const Series kappa = scalar_series_from_(mdl.kappa, "model.bates.kappa", out_cfg);
  const Series theta = scalar_series_from_(mdl.theta, "model.bates.theta", out_cfg);
  const Series sigma = scalar_series_from_(mdl.sigma, "model.bates.sigma", out_cfg);
  const Series rho = scalar_series_from_(mdl.rho, "model.bates.rho", out_cfg);
  const Series v0 = scalar_series_from_(mdl.v0, "model.bates.v0", out_cfg);
  const Series lambda = scalar_series_from_(mdl.jump_intensity, "model.bates.jump_intensity", out_cfg);
  const Series mu_j = scalar_series_from_(mdl.jump_mean, "model.bates.jump_mean", out_cfg);
  const Series sigma_j = scalar_series_from_(mdl.jump_vol, "model.bates.jump_vol", out_cfg);
  return kappa.unite({theta, sigma, rho, v0, lambda, mu_j, sigma_j}, 0).reshape({8});
}

Series black_scholes_parameters_(const model::BlackScholes& mdl, Config cfg) {
  const Config out_cfg = model_param_cfg_({&mdl.volatility}, cfg);
  return scalar_series_from_(mdl.volatility, "model.black_scholes.volatility", out_cfg);
}

Series sabr_parameters_(const model::Sabr& mdl, Config cfg) {
  const Config out_cfg = model_param_cfg_({&mdl.alpha0, &mdl.beta, &mdl.nu, &mdl.rho}, cfg);
  const Series alpha0 = scalar_series_from_(mdl.alpha0, "model.sabr.alpha0", out_cfg);
  const Series beta = scalar_series_from_(mdl.beta, "model.sabr.beta", out_cfg);
  const Series nu = scalar_series_from_(mdl.nu, "model.sabr.nu", out_cfg);
  const Series rho = scalar_series_from_(mdl.rho, "model.sabr.rho", out_cfg);
  return alpha0.unite({beta, nu, rho}, 0).reshape({4});
}

Series rough_heston_parameters_(const model::RoughHeston& mdl, Config cfg) {
  const Config out_cfg = model_param_cfg_({&mdl.kappa, &mdl.theta, &mdl.sigma, &mdl.alpha, &mdl.rho, &mdl.v0}, cfg);
  const Series kappa = scalar_series_from_(mdl.kappa, "model.rough_heston.kappa", out_cfg);
  const Series theta = scalar_series_from_(mdl.theta, "model.rough_heston.theta", out_cfg);
  const Series sigma = scalar_series_from_(mdl.sigma, "model.rough_heston.sigma", out_cfg);
  const Series alpha = scalar_series_from_(mdl.alpha, "model.rough_heston.alpha", out_cfg);
  const Series rho = scalar_series_from_(mdl.rho, "model.rough_heston.rho", out_cfg);
  const Series v0 = scalar_series_from_(mdl.v0, "model.rough_heston.v0", out_cfg);
  return kappa.unite({theta, sigma, alpha, rho, v0}, 0).reshape({6});
}

Series rough_bergomi_parameters_(const model::RoughBergomi& mdl, Config cfg) {
  const Config out_cfg = model_param_cfg_({&mdl.xi, &mdl.eta, &mdl.alpha, &mdl.rho}, cfg);
  const Series xi = scalar_series_from_(mdl.xi, "model.rough_bergomi.xi", out_cfg);
  const Series eta = scalar_series_from_(mdl.eta, "model.rough_bergomi.eta", out_cfg);
  const Series alpha = scalar_series_from_(mdl.alpha, "model.rough_bergomi.alpha", out_cfg);
  const Series rho = scalar_series_from_(mdl.rho, "model.rough_bergomi.rho", out_cfg);
  return xi.unite({eta, alpha, rho}, 0).reshape({4});
}

Series param_slot_(const Series& p, std::int64_t idx, Config cfg) {
  return p.select(0, idx).reshape({1}).to(cfg.platform, cfg.dtype);
}

const char* param_order_(const char* model_name) {
  const std::string n = model_name;
  if (n == "Heston") return "kappa, theta, sigma, rho, v0";
  if (n == "Bates") return "kappa, theta, sigma, rho, v0, jump_intensity, jump_mean, jump_vol";
  if (n == "BlackScholes") return "volatility";
  if (n == "Sabr") return "alpha0, beta, nu, rho";
  if (n == "RoughHeston") return "kappa, theta, sigma, alpha, rho, v0";
  return "xi, eta, alpha, rho";
}

void require_param_count_(const Series& p, std::int64_t expected, const char* model_name) {
  PLUSS_CHECK(p.numel() == expected,
              std::string("subsp::math::finance::module::Model::parameters: ") + model_name + " expects " +
                  std::to_string(expected) + " parameters (" + param_order_(model_name) + ")");
}

void set_heston_parameters_series_(model::Heston& mdl, const Series& params, Config cfg) {
  const Series p = as_series_vec_(params, "model.parameters", "params").to(cfg.platform, cfg.dtype).reshape({params.numel()});
  require_param_count_(p, 5, "Heston");
  mdl.kappa = param_slot_(p, 0, cfg);
  mdl.theta = param_slot_(p, 1, cfg);
  mdl.sigma = param_slot_(p, 2, cfg);
  mdl.rho = param_slot_(p, 3, cfg);
  mdl.v0 = param_slot_(p, 4, cfg);
}

void set_bates_parameters_series_(model::Bates& mdl, const Series& params, Config cfg) {
  const Series p = as_series_vec_(params, "model.parameters", "params").to(cfg.platform, cfg.dtype).reshape({params.numel()});
  require_param_count_(p, 8, "Bates");
  mdl.kappa = param_slot_(p, 0, cfg);
  mdl.theta = param_slot_(p, 1, cfg);
  mdl.sigma = param_slot_(p, 2, cfg);
  mdl.rho = param_slot_(p, 3, cfg);
  mdl.v0 = param_slot_(p, 4, cfg);
  mdl.jump_intensity = param_slot_(p, 5, cfg);
  mdl.jump_mean = param_slot_(p, 6, cfg);
  mdl.jump_vol = param_slot_(p, 7, cfg);
}

void set_black_scholes_parameters_series_(model::BlackScholes& mdl, const Series& params, Config cfg) {
  const Series p = as_series_vec_(params, "model.parameters", "params").to(cfg.platform, cfg.dtype).reshape({params.numel()});
  require_param_count_(p, 1, "BlackScholes");
  mdl.volatility = param_slot_(p, 0, cfg);
}

void set_sabr_parameters_series_(model::Sabr& mdl, const Series& params, Config cfg) {
  const Series p = as_series_vec_(params, "model.parameters", "params").to(cfg.platform, cfg.dtype).reshape({params.numel()});
  require_param_count_(p, 4, "Sabr");
  mdl.alpha0 = param_slot_(p, 0, cfg);
  mdl.beta = param_slot_(p, 1, cfg);
  mdl.nu = param_slot_(p, 2, cfg);
  mdl.rho = param_slot_(p, 3, cfg);
}

void set_rough_heston_parameters_series_(model::RoughHeston& mdl, const Series& params, Config cfg) {
  const Series p = as_series_vec_(params, "model.parameters", "params").to(cfg.platform, cfg.dtype).reshape({params.numel()});
  require_param_count_(p, 6, "RoughHeston");
  mdl.kappa = param_slot_(p, 0, cfg);
  mdl.theta = param_slot_(p, 1, cfg);
  mdl.sigma = param_slot_(p, 2, cfg);
  mdl.alpha = param_slot_(p, 3, cfg);
  mdl.rho = param_slot_(p, 4, cfg);
  mdl.v0 = param_slot_(p, 5, cfg);
}

void set_rough_bergomi_parameters_series_(model::RoughBergomi& mdl, const Series& params, Config cfg) {
  const Series p = as_series_vec_(params, "model.parameters", "params").to(cfg.platform, cfg.dtype).reshape({params.numel()});
  require_param_count_(p, 4, "RoughBergomi");
  mdl.xi = param_slot_(p, 0, cfg);
  mdl.eta = param_slot_(p, 1, cfg);
  mdl.alpha = param_slot_(p, 2, cfg);
  mdl.rho = param_slot_(p, 3, cfg);
}

void set_heston_parameters_(model::Heston& mdl, std::span<const double> params, Config cfg) {
  PLUSS_CHECK(params.size() == 5, "subsp::math::finance::module::Model::parameters: Heston expects 5 parameters");
  const Config out_cfg = model_param_cfg_({&mdl.kappa, &mdl.theta, &mdl.sigma, &mdl.rho, &mdl.v0}, cfg);
  mdl.kappa = pluss::series::full({1}, params[0], out_cfg);
  mdl.theta = pluss::series::full({1}, params[1], out_cfg);
  mdl.sigma = pluss::series::full({1}, params[2], out_cfg);
  mdl.rho = pluss::series::full({1}, params[3], out_cfg);
  mdl.v0 = pluss::series::full({1}, params[4], out_cfg);
}

void set_bates_parameters_(model::Bates& mdl, std::span<const double> params, Config cfg) {
  PLUSS_CHECK(params.size() == 8, "subsp::math::finance::module::Model::parameters: Bates expects 8 parameters");
  const Config out_cfg = model_param_cfg_({&mdl.kappa,
                                           &mdl.theta,
                                           &mdl.sigma,
                                           &mdl.rho,
                                           &mdl.v0,
                                           &mdl.jump_intensity,
                                           &mdl.jump_mean,
                                           &mdl.jump_vol},
                                          cfg);
  mdl.kappa = pluss::series::full({1}, params[0], out_cfg);
  mdl.theta = pluss::series::full({1}, params[1], out_cfg);
  mdl.sigma = pluss::series::full({1}, params[2], out_cfg);
  mdl.rho = pluss::series::full({1}, params[3], out_cfg);
  mdl.v0 = pluss::series::full({1}, params[4], out_cfg);
  mdl.jump_intensity = pluss::series::full({1}, params[5], out_cfg);
  mdl.jump_mean = pluss::series::full({1}, params[6], out_cfg);
  mdl.jump_vol = pluss::series::full({1}, params[7], out_cfg);
}

void set_black_scholes_parameters_(model::BlackScholes& mdl, std::span<const double> params, Config cfg) {
  PLUSS_CHECK(params.size() == 1, "subsp::math::finance::module::Model::parameters: BlackScholes expects 1 parameter");
  const Config out_cfg = model_param_cfg_({&mdl.volatility}, cfg);
  mdl.volatility = pluss::series::full({1}, params[0], out_cfg);
}

void set_sabr_parameters_(model::Sabr& mdl, std::span<const double> params, Config cfg) {
  PLUSS_CHECK(params.size() == 4, "subsp::math::finance::module::Model::parameters: Sabr expects 4 parameters");
  const Config out_cfg = model_param_cfg_({&mdl.alpha0, &mdl.beta, &mdl.nu, &mdl.rho}, cfg);
  mdl.alpha0 = pluss::series::full({1}, params[0], out_cfg);
  mdl.beta = pluss::series::full({1}, params[1], out_cfg);
  mdl.nu = pluss::series::full({1}, params[2], out_cfg);
  mdl.rho = pluss::series::full({1}, params[3], out_cfg);
}

void set_rough_heston_parameters_(model::RoughHeston& mdl, std::span<const double> params, Config cfg) {
  PLUSS_CHECK(params.size() == 6, "subsp::math::finance::module::Model::parameters: RoughHeston expects 6 parameters");
  const Config out_cfg = model_param_cfg_({&mdl.kappa, &mdl.theta, &mdl.sigma, &mdl.alpha, &mdl.rho, &mdl.v0}, cfg);
  mdl.kappa = pluss::series::full({1}, params[0], out_cfg);
  mdl.theta = pluss::series::full({1}, params[1], out_cfg);
  mdl.sigma = pluss::series::full({1}, params[2], out_cfg);
  mdl.alpha = pluss::series::full({1}, params[3], out_cfg);
  mdl.rho = pluss::series::full({1}, params[4], out_cfg);
  mdl.v0 = pluss::series::full({1}, params[5], out_cfg);
}

void set_rough_bergomi_parameters_(model::RoughBergomi& mdl, std::span<const double> params, Config cfg) {
  PLUSS_CHECK(params.size() == 4, "subsp::math::finance::module::Model::parameters: RoughBergomi expects 4 parameters");
  const Config out_cfg = model_param_cfg_({&mdl.xi, &mdl.eta, &mdl.alpha, &mdl.rho}, cfg);
  mdl.xi = pluss::series::full({1}, params[0], out_cfg);
  mdl.eta = pluss::series::full({1}, params[1], out_cfg);
  mdl.alpha = pluss::series::full({1}, params[2], out_cfg);
  mdl.rho = pluss::series::full({1}, params[3], out_cfg);
}

} // namespace

pluss::codem::Series Model::parameters(pluss::codem::Config cfg) const {
  return visit([&](const auto& m) -> Series {
    using M = std::decay_t<decltype(m)>;
    if constexpr (std::is_same_v<M, model::Heston>) {
      return heston_parameters_(m, cfg);
    } else if constexpr (std::is_same_v<M, model::Bates>) {
      return bates_parameters_(m, cfg);
    } else if constexpr (std::is_same_v<M, model::BlackScholes>) {
      return black_scholes_parameters_(m, cfg);
    } else if constexpr (std::is_same_v<M, model::Sabr>) {
      return sabr_parameters_(m, cfg);
    } else if constexpr (std::is_same_v<M, model::RoughHeston>) {
      return rough_heston_parameters_(m, cfg);
    } else {
      return rough_bergomi_parameters_(m, cfg);
    }
  });
}

void Model::parameters(const pluss::codem::Series& params, pluss::codem::Config cfg) {
  const Series pvec = as_series_vec_(params, "model.parameters", "params");
  const Config out_cfg =
      Config{}.with_dtype(params.scalar_type()).with_platform(params.platform()).with_pinned(cfg.pinned);
  visit([&](auto& m) {
    using M = std::decay_t<decltype(m)>;
    if constexpr (std::is_same_v<M, model::Heston>) {
      set_heston_parameters_series_(m, pvec, out_cfg);
    } else if constexpr (std::is_same_v<M, model::Bates>) {
      set_bates_parameters_series_(m, pvec, out_cfg);
    } else if constexpr (std::is_same_v<M, model::BlackScholes>) {
      set_black_scholes_parameters_series_(m, pvec, out_cfg);
    } else if constexpr (std::is_same_v<M, model::Sabr>) {
      set_sabr_parameters_series_(m, pvec, out_cfg);
    } else if constexpr (std::is_same_v<M, model::RoughHeston>) {
      set_rough_heston_parameters_series_(m, pvec, out_cfg);
    } else {
      set_rough_bergomi_parameters_series_(m, pvec, out_cfg);
    }
  });
}

void Model::parameters(std::span<const double> params, pluss::codem::Config cfg) {
  parameters(make_param_series_(params, f64_cfg_(cfg, cfg.platform)), cfg);
}

Model Model::make(model::Kind kind, std::span<const double> params, pluss::codem::Config cfg) {
  Model out;
  switch (kind) {
    case model::Kind::BlackScholes: out.value = model::BlackScholes{}; break;
    case model::Kind::Sabr: out.value = model::Sabr{}; break;
    case model::Kind::Heston: out.value = model::Heston{}; break;
    case model::Kind::Bates: out.value = model::Bates{}; break;
    case model::Kind::RoughHeston: out.value = model::RoughHeston{}; break;
    case model::Kind::RoughBergomi: out.value = model::RoughBergomi{}; break;
  }
  out.parameters(params, cfg);
  out.validate();
  return out;
}

void Model::validate() const {
  internal::validation::require(*this);
}

model::Kind Model::kind() const {
  return std::visit(
      [](const auto& m) {
        using M = std::decay_t<decltype(m)>;
        if constexpr (std::is_same_v<M, model::BlackScholes>) return model::Kind::BlackScholes;
        else if constexpr (std::is_same_v<M, model::Sabr>) return model::Kind::Sabr;
        else if constexpr (std::is_same_v<M, model::Heston>) return model::Kind::Heston;
        else if constexpr (std::is_same_v<M, model::Bates>) return model::Kind::Bates;
        else if constexpr (std::is_same_v<M, model::RoughHeston>) return model::Kind::RoughHeston;
        else return model::Kind::RoughBergomi;
      },
      value);
}

void Model::wrong_model(const char* requested) const {
  PLUSS_CHECK(false, std::string("subsp::math::finance::module::Model::as: the model holds ") + name() + ", not " + requested);
  std::abort();
}

namespace {

using MarketSlice = std::tuple<double, double, double, double>; // spot, rate, dividend yield, maturity
constexpr const char* custom_context = "finance::module::Field custom Monte Carlo: ";

std::vector<double> host_values_(const Series& values) {
  return values.to(pluss::pCPU, ScalarType::Float64).reshape({values.numel()}).contiguous().host<double>();
}

std::vector<double> custom_dates_(const instrument::Vanilla& inst) {
  if (inst.exercise != pricing::ExerciseStyle::Bermudan) return {};
  return host_values_(inst.exercise_times);
}

std::vector<double> custom_grid_(double maturity, std::int64_t steps, std::span<const double> dates) {
  std::vector<double> times{0.0};
  if (maturity > 0.0) {
    for (std::int64_t j = 1; j < steps; ++j)
      times.push_back(maturity * (static_cast<double>(j) / static_cast<double>(steps)));
    times.push_back(maturity);
    for (const double date : dates)
      if (date < maturity) times.push_back(date);
    std::sort(times.begin(), times.end());
    times.erase(std::unique(times.begin(), times.end()), times.end());
  }
  return times;
}

Paths run_custom_(const Field& field, const MarketSlice& market, std::span<const double> times, Config cfg,
                  std::uint64_t seed, std::optional<double> vol) {
  const auto [spot, rate, yield, maturity] = market;
  const auto& mc = field.controls.mc;
  // Like the rest of finance, a simulator works in float64 unless the call chose a dtype (or the platform has no float64).
  const Config request_cfg = cfg.has_dtype() || cfg.platform == pluss::pMPS ? cfg : cfg.with_dtype(ScalarType::Float64);
  Paths out = field.custom->simulate({spot, rate, yield, times, mc.paths, seed, request_cfg, vol});
  const auto count = static_cast<std::int64_t>(times.size());
  PLUSS_CHECK(out.asset.defined() && out.asset.dim() == 2 && out.asset.size(0) == mc.paths &&
                  out.asset.size(1) == count && out.asset.dtype().is_floating(),
              std::string(custom_context) + "asset must be floating and shaped [paths, times]");
  PLUSS_CHECK(out.asset.isfinite().all().item<bool>() && out.asset.ge(0.0).all().item<bool>(),
              std::string(custom_context) + "asset values must be finite and nonnegative");
  const Series initial = out.asset.select(1, 0).to(pluss::pCPU, ScalarType::Float64);
  PLUSS_CHECK(initial.sub(spot).abs().le(1e-6 * spot).all().item<bool>(),
              std::string(custom_context) + "every asset path must start at the requested spot");
  if (out.state.defined()) {
    PLUSS_CHECK(out.state.dim() == 3 && out.state.size(0) == mc.paths && out.state.size(1) == count &&
                    out.state.size(2) > 0 && out.state.dtype().is_floating(),
                std::string(custom_context) + "state must be floating and shaped [paths, times, factors]");
    PLUSS_CHECK(out.state.isfinite().all().item<bool>(), std::string(custom_context) + "state values must be finite");
  }
  return out;
}

std::uint64_t custom_seed_(std::uint64_t configured) {
  const auto seed = pluss::tils::seed_or_next(configured);
  return seed == 0 ? 1 : seed;
}

Paths inspect_custom_paths_(const Field& field, Config cfg) {
  const auto shared = [](const Series& x) {
    const auto v = host_values_(x);
    PLUSS_CHECK(std::all_of(v.begin(), v.end(), [&](double a) { return a == v.front(); }),
                std::string(custom_context) + "simulate_paths requires one shared spot, rate, dividend yield, and maturity");
    return v.front();
  };
  const double maturity = shared(field.instrument.maturity);
  auto times = custom_grid_(maturity, field.controls.mc.steps, custom_dates_(field.instrument));
  auto out = run_custom_(field, {shared(field.market.spot), shared(field.market.rate),
                                  shared(field.market.dividend_yield), maturity},
                         times, cfg, custom_seed_(field.controls.mc.seed), field.custom->vol);
  out.times = std::move(times);
  return out;
}

pricer::Result price_custom_(const Field& field, Config cfg) {
  using pricing::OptionType;
  const auto& inst = field.instrument;
  const auto spot = host_values_(field.market.spot);
  const auto rate = host_values_(field.market.rate);
  const auto yield = host_values_(field.market.dividend_yield);
  const auto maturity = host_values_(inst.maturity);
  const auto strike = host_values_(inst.strike);
  const auto calls = inst.type == OptionType::Auto ? host_values_(inst.is_call) : std::vector<double>{};
  const auto dates = custom_dates_(inst);
  const auto count = std::max({spot.size(), rate.size(), yield.size(), maturity.size(), strike.size()});
  const auto lane = [](const std::vector<double>& values, std::size_t i) { return values[values.size() == 1 ? 0 : i]; };
  const auto option_type = [&](std::size_t i) {
    if (inst.type != OptionType::Auto) return inst.type;
    return lane(calls, i) > 0.5 ? OptionType::Call : OptionType::Put;
  };
  std::vector<double> prices(count);
  const bool greeks = field.controls.risk == Risk::All;
  const auto vol = field.custom->vol;
  std::vector<double> delta, gamma, rho, theta, vega;
  if (greeks) {
    delta.resize(count);
    gamma.resize(count);
    rho.resize(count);
    theta.resize(count);
    if (vol) vega.resize(count);
  }
  std::map<MarketSlice, std::vector<std::size_t>> groups;
  for (std::size_t i = 0; i < count; ++i) {
    if (lane(maturity, i) == 0.0) {
      const double difference = lane(spot, i) - lane(strike, i);
      const double sign = option_type(i) == OptionType::Call ? 1.0 : -1.0;
      prices[i] = std::max(sign * difference, 0.0);
      if (greeks) {
        const double undefined = std::numeric_limits<double>::quiet_NaN();
        delta[i] = sign * difference > 0.0 ? sign : (difference == 0.0 ? undefined : 0.0);
        gamma[i] = difference == 0.0 ? undefined : 0.0;
        theta[i] = undefined;
      }
    } else {
      groups[{lane(spot, i), lane(rate, i), lane(yield, i), lane(maturity, i)}].push_back(i);
    }
  }
  const auto seed = groups.empty() ? 0 : custom_seed_(field.controls.mc.seed);
  for (const auto& [market, indices] : groups) {
    const auto [s, r, q, t] = market;
    const auto times = custom_grid_(t, field.controls.mc.steps, dates);
    double last_exercise = 0.0;
    double next_exercise = std::numeric_limits<double>::infinity();
    bool expires_on_exercise = false;
    for (const double date : dates) {
      if (date < t) last_exercise = std::max(last_exercise, date);
      else if (date > t) next_exercise = std::min(next_exercise, date);
      else expires_on_exercise = true;
    }
    const auto evaluate = [&](const MarketSlice& input, std::optional<double> level, const auto& consume) {
      std::vector<double> moved_times;
      const double horizon = std::get<3>(input);
      if (horizon != t) {
        // Keep exercise knots and random-draw indices aligned. Only the
        // interval after the last fixed exercise date changes length.
        moved_times = times;
        for (double& time : moved_times)
          if (time > last_exercise)
            time = std::lerp(last_exercise, horizon, (time - last_exercise) / (t - last_exercise));
        PLUSS_CHECK(std::adjacent_find(moved_times.begin(), moved_times.end(), std::greater_equal<double>{}) == moved_times.end(),
                    std::string(custom_context) + "the theta bump cannot preserve a strictly increasing grid");
      }
      const auto& grid = moved_times.empty() ? times : moved_times;
      const auto paths = run_custom_(field, input, grid, cfg, seed, level);
      const bool early = inst.exercise != pricing::ExerciseStyle::European;
      const auto asset = paths.asset.to(early ? pluss::pCPU : paths.asset.platform(), ScalarType::Float64);
      const auto state = early && paths.state.defined() ? paths.state.to(pluss::pCPU, ScalarType::Float64) : Series{};
      for (const auto i : indices) {
        const double value = pricing::detail::lsm_grid_price(option_type(i), inst.exercise, std::get<0>(input),
            lane(strike, i), std::get<1>(input), asset, state, grid, dates, field.controls.mc.basis_degree);
        consume(i, value);
      }
    };
    evaluate(market, vol, [&](std::size_t i, double value) { prices[i] = value; });
    if (!greeks) continue;

    // Refit early exercise under each bump. Each run supplies the entire
    // strike strip, and the two spot bumps serve both delta and gamma.
    const double ds = s * 0.01, dr = 1e-4;
    const double dt = std::min({1.0 / 365.0, (t - last_exercise) * 0.25, (next_exercise - t) * 0.25});
    const auto check_bump = [](double x, double step) {
      PLUSS_CHECK(x - step < x && x + step > x && std::isfinite(x + step) && std::isfinite(x - step),
                  std::string(custom_context) + "Greek perturbation is outside the representable range");
    };
    check_bump(s, ds);
    check_bump(r, dr);
    check_bump(t, dt);
    evaluate({s + ds, r, q, t}, vol, [&](std::size_t i, double value) { delta[i] = value; });
    evaluate({s - ds, r, q, t}, vol, [&](std::size_t i, double value) {
      gamma[i] = ((delta[i] - prices[i]) - (prices[i] - value)) / ds / ds;
      delta[i] = (delta[i] - value) / (2.0 * ds);
    });
    const auto difference = [&](std::vector<double>& out, const MarketSlice& up, const MarketSlice& down,
                                std::optional<double> vol_up, std::optional<double> vol_down, double divisor) {
      evaluate(up, vol_up, [&](std::size_t i, double value) { out[i] = value; });
      evaluate(down, vol_down, [&](std::size_t i, double value) { out[i] = (out[i] - value) / divisor; });
    };
    difference(rho, {s, r + dr, q, t}, {s, r - dr, q, t}, vol, vol, 2.0 * dr);
    if (expires_on_exercise) {
      // Use shorter maturities so a date coincident with expiry does not
      // become a new interim exercise opportunity in a bumped run.
      evaluate({s, r, q, t - dt}, vol, [&](std::size_t i, double value) { theta[i] = value; });
      evaluate({s, r, q, t - 2.0 * dt}, vol, [&](std::size_t i, double value) {
        theta[i] = (4.0 * (theta[i] - prices[i]) - (value - prices[i])) / (2.0 * dt);
      });
    } else {
      difference(theta, {s, r, q, t + dt}, {s, r, q, t - dt}, vol, vol, -2.0 * dt);
    }
    if (vol) {
      const double dv = *vol * 0.01;
      check_bump(*vol, dv);
      difference(vega, market, market, *vol + dv, *vol - dv, 2.0 * dv);
    }
  }
  const auto output = [&](const std::vector<double>& values) {
    return pluss::make_series(values, {static_cast<std::int64_t>(count)}, f64_cfg_(cfg, cfg.platform));
  };
  pricer::Result out{.price = output(prices)};
  if (greeks) {
    out.greeks = {.delta = output(delta), .gamma = output(gamma),
                  .vega = vol ? output(vega) : Series{}, .theta = output(theta), .rho = output(rho)};
  }
  return out;
}

} // namespace

Paths Field::simulate_paths(pluss::codem::Config cfg) const {
  if (custom) {
    validate();
    return inspect_custom_paths_(*this, cfg);
  }
  return simulate_paths(model, cfg);
}

Paths Field::simulate_paths(const Model& model_candidate, pluss::codem::Config cfg) const {
  PLUSS_CHECK(controls.engine == Engine::MonteCarlo,
              "subsp::math::finance::module::Field::simulate_paths: controls.engine must be MonteCarlo");
  Field tmp = *this;
  tmp.custom.reset();
  tmp.model = model_candidate;
  tmp.validate();
  const Platform platform = tmp.market.spot.defined() ? tmp.market.spot.platform() : cfg.platform;
  const auto out_cfg = f64_cfg_(cfg, platform);
  return model_candidate.visit(
      [&](const auto& m) {
        return simulate_one_(tmp.instrument, tmp.market, m, tmp.controls, out_cfg);
      });
}

void Field::simulate(pluss::codem::Config cfg) {
  paths = simulate_paths(cfg);
}

void Field::simulate(const Model& model_candidate, pluss::codem::Config cfg) {
  paths = simulate_paths(model_candidate, cfg);
}

void Field::clear_paths() {
  paths = Paths{};
}

std::string Field::model_name() const {
  if (custom) return custom->name;
  return model.visit(
      [](const auto& m) -> std::string {
        using M = std::decay_t<decltype(m)>;
        return std::string(model_name_<M>());
      });
}

std::string Field::engine_name() const {
  return std::string(engine_name_(controls.engine));
}

void Field::validate() const {
  internal::validation::require(*this);
  if (custom && custom->validate) custom->validate();
}

pricer::Result Field::price(pluss::codem::Config cfg) const {
  if (custom) {
    validate();
    return price_custom_(*this, cfg);
  }
  return price(model, cfg);
}

pricer::Result Field::price(const Model& model_candidate, pluss::codem::Config cfg) const {
  Field tmp = *this;
  tmp.custom.reset();
  tmp.model = model_candidate;
  tmp.validate();
  return model_candidate.visit(
      [&](const auto& m) {
        return price_one_(tmp.instrument, tmp.market, m, tmp.controls, cfg);
      });
}

namespace {

std::vector<double> broadcast_host_(const Series& x, std::int64_t n, const char* name) {
  PLUSS_CHECK(x.defined(), std::string("subsp::math::finance::module::Field::implied_vol: ") + name + " must be defined");
  Series v = x.to(pluss::pCPU, ScalarType::Float64);
  v = v.reshape({v.numel()});
  PLUSS_CHECK(v.numel() == 1 || v.numel() == n,
              std::string("subsp::math::finance::module::Field::implied_vol: ") + name + " must have one value or one per quote");
  if (v.numel() == 1 && n != 1) v = v.expand({n});
  return v.contiguous().host<double>();
}

}  // namespace

pluss::codem::Series Field::implied_vol(const pricing::ImpliedVolOptions& options, pluss::codem::Config cfg) const {
  return implied_vol(price(cfg).price, options, cfg);
}

pluss::codem::Series Field::implied_vol(const pluss::codem::Series& quotes,
                                        const pricing::ImpliedVolOptions& options,
                                        pluss::codem::Config cfg) const {
  PLUSS_CHECK(instrument.exercise == pricing::ExerciseStyle::European,
              "subsp::math::finance::module::Field::implied_vol: only European instruments have a Black-Scholes implied volatility");
  PLUSS_CHECK(quotes.defined(), "subsp::math::finance::module::Field::implied_vol: quotes must be defined");
  const std::int64_t n = std::max<std::int64_t>({quotes.numel(), instrument.strike.numel(), instrument.maturity.numel(), market.spot.numel()});
  const auto q = broadcast_host_(quotes, n, "quotes");
  const auto k = broadcast_host_(instrument.strike, n, "strike");
  const auto t = broadcast_host_(instrument.maturity, n, "maturity");
  const auto s = broadcast_host_(market.spot, n, "spot");
  const auto r = broadcast_host_(market.rate, n, "rate");
  const auto d = broadcast_host_(market.dividend_yield, n, "dividend_yield");
  std::vector<double> call;
  if (instrument.type == pricing::OptionType::Auto) call = broadcast_host_(instrument.is_call, n, "is_call");
  std::vector<double> out(static_cast<std::size_t>(n));
  for (std::size_t i = 0; i < out.size(); ++i) {
    const auto type = instrument.type == pricing::OptionType::Auto
                          ? (call[i] > 0.5 ? pricing::OptionType::Call : pricing::OptionType::Put)
                          : instrument.type;
    out[i] = pricing::detail::implied_vol(type, q[i], s[i], k[i], r[i], d[i], t[i], options);
  }
  return pluss::make_series(out, {n}, f64_cfg_(cfg, cfg.platform));
}

pluss::codem::Series Field::exercise_boundary(const pluss::codem::Series& times_to_maturity, pluss::codem::Config cfg) const {
  constexpr const char* who = "subsp::math::finance::module::Field::exercise_boundary: ";
  PLUSS_CHECK(instrument.exercise == pricing::ExerciseStyle::American, std::string(who) + "the instrument must be American");
  PLUSS_CHECK(!custom && model.holds<model::BlackScholes>(),
              std::string(who) + "only Black-Scholes has an exercise boundary curve (other models' exercise regions are surfaces); the model is " + model.name());
  PLUSS_CHECK(instrument.strike.defined() && instrument.strike.numel() == 1 && instrument.maturity.defined() && instrument.maturity.numel() == 1 &&
                  market.rate.defined() && market.rate.numel() == 1 && market.dividend_yield.defined() && market.dividend_yield.numel() == 1,
              std::string(who) + "one strike, maturity, rate and dividend yield are required");
  validate();
  const auto one = [](const Series& x) { return x.to(pluss::pCPU, ScalarType::Float64).host<double>()[0]; };
  PLUSS_CHECK(instrument.type != pricing::OptionType::Auto || instrument.is_call.numel() == 1, std::string(who) + "a single option is required");
  const bool call = instrument.type == pricing::OptionType::Auto ? one(instrument.is_call) > 0.5 : instrument.type == pricing::OptionType::Call;
  const double sigma = one(model.as<model::BlackScholes>().volatility);
  const double maturity = one(instrument.maturity);
  const auto t = times_to_maturity.to(pluss::pCPU, ScalarType::Float64).host<double>();
  for (double v : t) {
    PLUSS_CHECK(std::isfinite(v) && v >= 0.0 && v <= maturity, std::string(who) + "times_to_maturity must lie in [0, maturity]");
  }
  return pricing::detail::spectral_boundary(call ? pricing::OptionType::Call : pricing::OptionType::Put, one(instrument.strike), one(market.rate),
                                            one(market.dividend_yield), maturity, sigma, times_to_maturity,
                                            pricing::SpectralOptions{.nodes = controls.spectral.nodes, .quadrature = controls.spectral.quadrature,
                                                                     .max_iterations = controls.spectral.max_iterations, .tolerance = controls.spectral.tolerance})
      .to(cfg.platform, ScalarType::Float64);
}

pluss::codem::Series Field::residuals(const pluss::codem::Series& target_prices, pluss::codem::Config cfg) const {
  const auto out = price(cfg);
  return out.price.sub(target_prices);
}

pluss::codem::Series Field::loss(const pluss::codem::Series& target_prices, pluss::codem::Config cfg) const {
  const auto out = price(cfg);
  return evaluate_loss_(controls.loss, out.price, target_prices, controls.huber_delta);
}

double Field::loss_value(const pluss::codem::Series& target_prices, pluss::codem::Config cfg) const {
  return loss(target_prices, cfg).item<double>();
}

double Field::objective(const pluss::codem::Series& target_prices, pluss::codem::Config cfg) const {
  return loss(target_prices, cfg).item<double>();
}

std::function<double(const Model&)> Field::bind_objective(const pluss::codem::Series& target_prices,
                                                             pluss::codem::Config cfg) const {
  Field base = *this;
  return [base, target_prices, cfg](const Model& candidate) mutable -> double {
    base.custom.reset();
    base.model = candidate;
    return base.loss_value(target_prices, cfg);
  };
}

} // namespace pluss::subsp::math::finance::module
