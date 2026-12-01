#pragma once

#include "pluss/subsp/math/finance/pricing.h"

namespace pluss::subsp::math::finance::pricing::detail {

double lsm_grid_price(OptionType type, ExerciseStyle style, double spot,
                      double strike, double rate, const Series& asset,
                      const Series& state, std::span<const double> times,
                      std::span<const double> dates, std::int64_t degree);

}
