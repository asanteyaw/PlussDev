#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#if defined(__APPLE__)
#include <malloc/malloc.h>
#elif defined(__linux__)
#include <malloc.h>
#elif defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#endif

#include "pluss/pluss.h"

// One Slot cell, picked out and boxed (Slot has no indexed access, as Shelf and Stream have none).
[[maybe_unused]] static pluss::scribble::SlotValue slot_cell(const pluss::scribble::Slot& s, std::int64_t i) {
  return s.slice(i, i + 1).value();
}

// Compare the former per-cell variant vector with Slot's current hybrid layout.
// Timed measurements keep the same source cells alive for both layouts. A
// separate owned-memory measurement constructs fresh cells and moves them into
// each layout, so the source's payload is counted exactly once. On Apple and
// Linux we measure live allocator bytes; on Windows the available measure is
// process private bytes. These are process-level estimates, not exact deep
// sizes for either type.
namespace {

using Clock = std::chrono::steady_clock;
using Value = pluss::scribble::detail::SlotCell;  // the internal cell: this benchmark compares storage layouts
namespace sd = pluss::scribble::detail;
using Slot = pluss::scribble::Slot;

std::int64_t live_bytes() {
#if defined(__APPLE__)
  malloc_statistics_t stats{};
  malloc_zone_statistics(malloc_default_zone(), &stats);
  return static_cast<std::int64_t>(stats.size_in_use);
#elif defined(__linux__)
  return static_cast<std::int64_t>(mallinfo2().uordblks);
#elif defined(_WIN32)
  PROCESS_MEMORY_COUNTERS_EX counters{};
  if (GetProcessMemoryInfo(GetCurrentProcess(),
                           reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters),
                           sizeof(counters))) {
    return static_cast<std::int64_t>(counters.PrivateUsage);
  }
  return -1;
#else
  return -1;
#endif
}

constexpr std::string_view memory_metric() {
#if defined(__APPLE__) || defined(__linux__)
  return "allocator_live_bytes";
#elif defined(_WIN32)
  return "process_private_bytes";
#else
  return "unavailable";
#endif
}

double ms_since(Clock::time_point start) {
  return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::vector<Value> make_cells(std::size_t n, std::string_view mix) {
  std::vector<Value> cells;
  cells.reserve(n);
  for (std::size_t i = 0; i < n; ++i) {
    const auto numeric = [&] { cells.emplace_back(pluss::make_series(static_cast<double>(i % 1000))); };
    const auto text = [&] { cells.emplace_back(pluss::make_note("tag_" + std::to_string(i % 128))); };
    if (mix == "numeric") numeric();
    else if (mix == "text") text();
    else if (mix == "nullable_numeric") {
      if (i % 10 == 0) cells.emplace_back(std::monostate{});
      else numeric();
    } else if (mix == "numeric_text") {
      if (i % 2 == 0) numeric();
      else text();
    } else if (mix == "mostly_numeric") {
      if (i % 10 == 0) text();
      else numeric();
    } else if (mix == "mixed") {
      switch (i % 5) {
        case 0: numeric(); break;
        case 1: text(); break;
        case 2: cells.emplace_back(pluss::timeline::from_epoch(
                    1704067200000000000LL + static_cast<std::int64_t>(i) * 1000000000LL)); break;
        case 3: cells.emplace_back(pluss::duration::nanos(static_cast<std::int64_t>(i))); break;
        default: cells.emplace_back(std::monostate{}); break;
      }
    } else {
      throw std::invalid_argument("unknown mix: " + std::string(mix));
    }
  }
  return cells;
}

struct Result {
  double construct_ms{};
  double cold_ms{};
  double warm_ms{};
  double scan_ms{};
  std::int64_t retained_bytes{};
  std::int64_t after_cold_bytes{};
  std::int64_t after_scan_bytes{};
};

std::vector<std::size_t> probes_for(std::size_t n) {
  const auto count = std::min<std::size_t>(n, 4096);
  std::vector<std::size_t> probes;
  probes.reserve(count);
  // 97 is coprime with every standard benchmark size below. The fallback
  // handles arbitrary user-selected sizes without duplicating probe indices.
  const auto step = std::gcd(n, std::size_t{97}) == 1 ? std::size_t{97} : std::size_t{1};
  for (std::size_t i = 0; i < count; ++i) probes.push_back((i * step) % n);
  return probes;
}

volatile std::uint64_t sink = 0;

template <class Container, class Construct, class Read>
Result measure(const Construct& construct, const Read& read,
               const std::vector<std::size_t>& probes, std::size_t n) {
  const auto baseline = live_bytes();
  const auto started = Clock::now();
  Container values = construct();
  Result out;
  out.construct_ms = ms_since(started);
  const auto retained = live_bytes();
  if (baseline >= 0 && retained >= 0) out.retained_bytes = retained - baseline;
  else out.retained_bytes = -1;

  const auto access = [&](std::size_t i) { sink = sink + read(values, i).index(); };
  auto began = Clock::now();
  for (auto i : probes) access(i);
  out.cold_ms = ms_since(began);
  const auto after_cold = live_bytes();
  if (baseline >= 0 && after_cold >= 0) out.after_cold_bytes = after_cold - baseline;
  else out.after_cold_bytes = -1;
  began = Clock::now();
  for (auto i : probes) access(i);
  out.warm_ms = ms_since(began);
  began = Clock::now();
  for (std::size_t i = 0; i < n; ++i) access(i);
  out.scan_ms = ms_since(began);
  const auto after_scan = live_bytes();
  if (baseline >= 0 && after_scan >= 0) out.after_scan_bytes = after_scan - baseline;
  else out.after_scan_bytes = -1;
  return out;
}

template <class F>
double median(const std::vector<Result>& results, F field) {
  std::vector<double> values;
  values.reserve(results.size());
  for (const auto& result : results) values.push_back(static_cast<double>(field(result)));
  std::sort(values.begin(), values.end());
  return values[values.size() / 2];
}

template <class Construct>
std::int64_t owned_bytes(const Construct& construct) {
  const auto before = live_bytes();
  auto values = construct();
  const auto after = live_bytes();
  sink = sink + values.size();
  return before >= 0 && after >= 0 ? after - before : -1;
}

std::int64_t median_bytes(std::vector<std::int64_t> values) {
  std::sort(values.begin(), values.end());
  return values[values.size() / 2];
}

void print_result(std::string_view mix, std::size_t n, std::string_view layout,
                  const std::vector<Result>& results, std::size_t probes,
                  std::int64_t owned_retained) {
  std::cout << mix << ',' << n << ',' << layout << ',' << memory_metric() << ','
            << probes << ',' << results.size() << ','
            << median(results, [](const Result& x) { return x.construct_ms; }) << ','
            << median(results, [](const Result& x) { return x.cold_ms; }) << ','
            << median(results, [](const Result& x) { return x.warm_ms; }) << ','
            << median(results, [](const Result& x) { return x.scan_ms; }) << ','
            << median(results, [](const Result& x) { return x.retained_bytes; }) << ','
            << median(results, [](const Result& x) { return x.after_cold_bytes; }) << ','
            << median(results, [](const Result& x) { return x.after_scan_bytes; }) << ','
            << owned_retained << '\n';
}

void run_case(std::string_view mix, std::size_t n, int repeats) {
  auto source = make_cells(n, mix);
  const auto probes = probes_for(n);
  std::vector<Result> direct_results;
  std::vector<Result> slot_results;
  std::vector<Result> materialized_results;
  std::vector<std::int64_t> direct_owned, slot_owned, materialized_owned;
  direct_results.reserve(static_cast<std::size_t>(repeats));
  slot_results.reserve(static_cast<std::size_t>(repeats));
  materialized_results.reserve(static_cast<std::size_t>(repeats));
  direct_owned.reserve(static_cast<std::size_t>(repeats));
  slot_owned.reserve(static_cast<std::size_t>(repeats));
  materialized_owned.reserve(static_cast<std::size_t>(repeats));
  const auto direct = [&] {
    direct_results.push_back(measure<std::vector<Value>>(
        [&] { return source; },
        [](const std::vector<Value>& v, std::size_t i) -> const Value& { return v[i]; },
        probes, n));
  };
  const auto slot = [&] {
    slot_results.push_back(measure<Slot>(
        [&] { return sd::make_slot(source); },
        [](const Slot& v, std::size_t i) -> const Value& { return sd::slot_at(v, static_cast<std::int64_t>(i)); },
        probes, n));
  };
  const auto materialized = [&] {
    materialized_results.push_back(measure<Slot>(
        [&] {
          auto out = sd::make_slot(source);
          (void)sd::slot_cells(out); // Drop packed buffers and keep the direct vector.
          return out;
        },
        [](const Slot& v, std::size_t i) -> const Value& { return sd::slot_at(v, static_cast<std::int64_t>(i)); },
        probes, n));
  };
  for (int i = 0; i < repeats; ++i) {
    if (i % 2 == 0) { direct(); slot(); if (n >= 32) materialized(); }
    else { if (n >= 32) materialized(); slot(); direct(); }
    direct_owned.push_back(owned_bytes([&] { return make_cells(n, mix); }));
    slot_owned.push_back(owned_bytes([&] { return sd::make_slot(make_cells(n, mix)); }));
    if (n >= 32) materialized_owned.push_back(owned_bytes([&] {
      auto out = sd::make_slot(make_cells(n, mix));
      (void)sd::slot_cells(out);
      return out;
    }));
  }
  print_result(mix, n, "variant_vector", direct_results, probes.size(), median_bytes(direct_owned));
  print_result(mix, n, n < 32 ? "slot_direct" : "slot_packed",
               slot_results, probes.size(), median_bytes(slot_owned));
  if (n >= 32) print_result(mix, n, "slot_materialized",
                            materialized_results, probes.size(), median_bytes(materialized_owned));
}

} // namespace

int main(int argc, char** argv) {
  try {
    const auto n = argc > 1 ? std::stoull(argv[1]) : 100000ULL;
    const auto repeats = argc > 2 ? std::stoi(argv[2]) : 5;
    if (n == 0 || repeats < 1) throw std::invalid_argument("rows and repeats must be positive");
    const std::string_view selected = argc > 3 ? argv[3] : "all";
    const std::vector<std::string_view> mixes = {
        "numeric", "text", "nullable_numeric", "numeric_text", "mostly_numeric", "mixed"};
    std::cout << std::fixed << std::setprecision(4)
              << "mix,rows,layout,memory_metric,probes,repeats,construct_ms,cold_ms,warm_ms,scan_ms,retained_bytes,after_cold_bytes,after_scan_bytes,owned_retained_bytes\n";
    for (auto mix : mixes) {
      if (selected == "all" || selected == mix) run_case(mix, n, repeats);
    }
    if (selected != "all" && std::find(mixes.begin(), mixes.end(), selected) == mixes.end())
      throw std::invalid_argument("unknown mix: " + std::string(selected));
    std::cerr << "benchmark_sink=" << sink << '\n';
  } catch (const std::exception& error) {
    std::cerr << "slot_storage_benchmark: " << error.what() << '\n';
    return 1;
  }
}
