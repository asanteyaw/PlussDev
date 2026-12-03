#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>

#include "pluss/pluss.h"

// Run with: plussmic_stack_benchmark [depth] [rows] [columns] [repetitions]
// Inputs are built before timing. Atlas and Archive see the same numeric cells.
namespace {
using Clock = std::chrono::steady_clock;
volatile double sink = 0.0;

template <class F>
double median_ms(F&& operation, int repetitions) {
  std::vector<double> elapsed;
  elapsed.reserve(static_cast<std::size_t>(repetitions));
  for (int i = 0; i < repetitions; ++i) {
    const auto started = Clock::now();
    operation();
    elapsed.push_back(std::chrono::duration<double, std::milli>(Clock::now() - started).count());
  }
  std::sort(elapsed.begin(), elapsed.end());
  return elapsed[elapsed.size() / 2];
}
} // namespace

int main(int argc, char** argv) {
  const auto depth = argc > 1 ? std::max(2, std::stoi(argv[1])) : 24;
  const auto rows = argc > 2 ? std::max(2, std::stoi(argv[2])) : 4096;
  const auto columns = argc > 3 ? std::max(1, std::stoi(argv[3])) : 8;
  const auto reps = argc > 4 ? std::max(3, std::stoi(argv[4])) : 11;

  std::vector<pluss::table::DataFrame> frames;
  frames.reserve(depth);
  for (int d = 0; d < depth; ++d) {
    std::vector<std::pair<std::string, pluss::table::Shelf>> features;
    features.reserve(columns);
    for (int c = 0; c < columns; ++c) {
      std::vector<double> values(static_cast<std::size_t>(rows));
      for (int r = 0; r < rows; ++r) values[static_cast<std::size_t>(r)] = d + c + r * 0.001;
      features.emplace_back("f" + std::to_string(c),
                            pluss::table::Shelf(pluss::make_series(std::move(values), {rows})));
    }
    frames.emplace_back(std::move(features));
  }
  const pluss::table::Atlas atlas(frames);
  const auto archive = atlas.kindelize();
  const auto axel = atlas.scribbelize();
  pluss::kindle::TabelizePolicy strict;
  strict.align = pluss::kindle::Align::Strict;
  strict.align_by = pluss::kindle::AlignBy::Pos;

  const auto atlas_construct = median_ms([&] {
    const pluss::table::Atlas value(frames);
    sink = sink + value.depth();
  }, reps);
  const auto archive_construct = median_ms([&] {
    const pluss::kindle::Archive value(archive.catalogs());
    sink = sink + value.depth();
  }, reps);
  const auto atlas_slice = median_ms([&] {
    const auto value = atlas.slice_frames(1, depth - 1);
    sink = sink + value.depth();
  }, reps);
  const auto atlas_slice_with_validation = median_ms([&] {
    const auto& source = atlas.frames();
    std::vector<pluss::table::DataFrame> selected(source.begin() + 1, source.end() - 1);
    const pluss::table::Atlas value(std::move(selected));
    sink = sink + value.depth();
  }, reps);
  const auto archive_slice = median_ms([&] {
    const auto value = archive.slice_depth(1, depth - 1);
    sink = sink + value.depth();
  }, reps);
  const auto atlas_scan = median_ms([&] {
    for (const auto& frame : atlas.frames()) {
      sink = sink + frame.features("f0").sum().to_dbl();
    }
  }, reps);
  const auto archive_scan = median_ms([&] {
    for (const auto& catalog : archive.catalogs()) {
      sink = sink + catalog.keys("f0").sum().to_dbl();
    }
  }, reps);
  const auto atlas_depth_sum = median_ms([&] {
    const auto result = atlas.sum_depth();
    sink = sink + result.features("f0").sum().to_dbl();
  }, reps);
  const auto dataframe_depth_sum = median_ms([&] {
    auto result = frames.front();
    for (std::size_t i = 1; i < frames.size(); ++i) result = result.add(frames[i]);
    sink = sink + result.features("f0").sum().to_dbl();
  }, reps);
  const auto archive_depth_sum = median_ms([&] {
    const auto result = archive.sum_depth();
    sink = sink + result.keys("f0").sum().to_dbl();
  }, reps);
  const auto axel_depth_sum = median_ms([&] {
    const auto result = axel.sum_depth();
    sink = sink + result.fields("f0").tabelize().as_series().sum().item<double>();
  }, reps);
  pluss::kindle::ArchiveDepthReduceOptions positional_depth;
  positional_depth.matching = pluss::kindle::ArchiveDepthMatching::Position;
  const auto archive_positional_sum = median_ms([&] {
    const auto result = archive.sum_depth(positional_depth);
    sink = sink + result.keys("f0").sum().to_dbl();
  }, reps);
  std::vector<pluss::kindle::Catalog> sparse_slices;
  sparse_slices.reserve(static_cast<std::size_t>(depth));
  for (int d = 0; d < depth; ++d) {
    const auto key = "f" + std::to_string(d % columns);
    sparse_slices.emplace_back(std::vector<std::pair<std::string, pluss::kindle::Stream>>{
        {key, archive.catalog(d).keys(key)}});
  }
  const pluss::kindle::Archive sparse_archive(std::move(sparse_slices));
  const auto sparse_archive_depth_sum = median_ms([&] {
    const auto result = sparse_archive.sum_depth();
    sink = sink + result.keys("f0").sum().to_dbl();
  }, reps);
  // Reference cost of probing every key at every depth on the same sparse
  // panel. Both paths delegate each gathered key to Catalog::sum.
  const auto sparse_depth_probe_sum = median_ms([&] {
    for (int c = 0; c < columns; ++c) {
      const auto key = "f" + std::to_string(c);
      std::vector<std::pair<std::string, pluss::kindle::Stream>> gathered;
      for (std::size_t d = 0; d < sparse_archive.catalogs().size(); ++d) {
        auto stream = sparse_archive.catalogs()[d].get(key);
        if (stream) gathered.emplace_back("depth_" + std::to_string(d), std::move(*stream));
      }
      if (gathered.empty()) continue;
      pluss::kindle::CatalogReduceOptions options;
      options.axis = pluss::kindle::Axis::Key;
      const auto result = pluss::kindle::Catalog(std::move(gathered)).sum(options);
      if (c == 0) sink = sink + result.sum().to_dbl();
    }
  }, reps);
  std::vector<std::pair<std::string, pluss::kindle::Stream>> one_key_depth;
  one_key_depth.reserve(static_cast<std::size_t>(depth));
  for (int d = 0; d < depth; ++d)
    one_key_depth.emplace_back("d" + std::to_string(d), archive.catalog(d).keys("f0"));
  const pluss::kindle::Catalog one_key_catalog(std::move(one_key_depth));
  pluss::kindle::CatalogReduceOptions key_reduce;
  key_reduce.axis = pluss::kindle::Axis::Key;
  const auto catalog_depth_sum = median_ms([&] {
    const auto result = one_key_catalog.sum(key_reduce);
    sink = sink + result.sum().to_dbl();
  }, reps);
  const auto archive_coord_construct = median_ms([&] {
    for (const auto& key : archive.catalog(0).keys()) {
      std::vector<std::pair<std::string, pluss::kindle::Stream>> dated;
      dated.reserve(static_cast<std::size_t>(depth));
      for (int d = 0; d < depth; ++d)
        dated.emplace_back("d" + std::to_string(d), archive.catalog(d).keys(key));
      const pluss::kindle::Catalog gathered(std::move(dated));
      sink = sink + gathered.nkeys();
    }
  }, reps);
  const auto archive_to_atlas = median_ms([&] {
    const auto value = archive.tabelize(strict);
    sink = sink + value.depth();
  }, reps);
  const auto planned_archive_to_atlas = median_ms([&] {
    std::vector<pluss::table::DataFrame> converted;
    converted.reserve(static_cast<std::size_t>(depth));
    for (const auto& catalog : archive.catalogs()) converted.push_back(catalog.tabelize(strict));
    const pluss::table::Atlas value(std::move(converted));
    sink = sink + value.depth();
  }, reps);
  const auto small_atlas = atlas.slice_frames(0, std::min(depth, 2));
  const auto small_axel = small_atlas.scribbelize();
  const auto atlas_to_axel = median_ms([&] {
    const auto value = small_atlas.scribbelize();
    sink = sink + value.depth();
  }, reps);
  const auto atlas_to_axel_via_archive = median_ms([&] {
    const auto value = small_atlas.kindelize().scribbelize();
    sink = sink + value.depth();
  }, reps);
  const auto axel_to_atlas = median_ms([&] {
    const auto value = small_axel.tabelize();
    sink = sink + value.depth();
  }, reps);
  const auto axel_to_atlas_via_archive = median_ms([&] {
    const auto value = small_axel.kindelize().tabelize();
    sink = sink + value.depth();
  }, reps);
  std::cout << "{\"depth\":" << depth << ",\"rows\":" << rows
            << ",\"columns\":" << columns << ",\"repetitions\":" << reps
            << ",\"atlas_construct_ms\":" << atlas_construct
            << ",\"archive_construct_ms\":" << archive_construct
            << ",\"atlas_slice_ms\":" << atlas_slice
            << ",\"atlas_slice_with_validation_ms\":" << atlas_slice_with_validation
            << ",\"archive_slice_ms\":" << archive_slice
            << ",\"atlas_scan_ms\":" << atlas_scan
            << ",\"archive_scan_ms\":" << archive_scan
            << ",\"atlas_depth_sum_ms\":" << atlas_depth_sum
            << ",\"archive_depth_sum_ms\":" << archive_depth_sum
            << ",\"axel_depth_sum_ms\":" << axel_depth_sum
            << ",\"archive_positional_sum_ms\":" << archive_positional_sum
            << ",\"sparse_archive_depth_sum_ms\":" << sparse_archive_depth_sum
            << ",\"sparse_depth_probe_sum_ms\":" << sparse_depth_probe_sum
            << ",\"catalog_depth_sum_ms\":" << catalog_depth_sum
            << ",\"archive_coord_construct_ms\":" << archive_coord_construct
            << ",\"archive_to_atlas_ms\":" << archive_to_atlas
            << ",\"planned_archive_to_atlas_ms\":" << planned_archive_to_atlas
            << ",\"dataframe_depth_sum_ms\":" << dataframe_depth_sum
            << ",\"atlas_to_axel_ms\":" << atlas_to_axel
            << ",\"atlas_to_axel_via_archive_ms\":" << atlas_to_axel_via_archive
            << ",\"axel_to_atlas_ms\":" << axel_to_atlas
            << ",\"axel_to_atlas_via_archive_ms\":" << axel_to_atlas_via_archive
            << ",\"sink\":" << sink << "}\n";
}
