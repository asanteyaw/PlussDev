#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "pluss/pluss.h"
#include "pluss/tils.h"

// One Slot cell, picked out and boxed (Slot has no indexed access, as Shelf and Stream have none).
[[maybe_unused]] static pluss::scribble::SlotValue slot_cell(const pluss::scribble::Slot& s, std::int64_t i) {
  return s.slice(i, i + 1).value();
}

namespace {

using pluss::scribble::Axel;
using pluss::scribble::Registry;
using pluss::scribble::Slot;
using pluss::scribble::SlotKind;

[[noreturn]] void fail(std::string_view msg) {
  throw std::runtime_error(std::string(msg));
}

void expect(bool condition, std::string_view msg) {
  if (!condition) fail(msg);
}

template <class Fn>
void expect_throw(Fn&& fn, std::string_view msg) {
  bool threw = false;
  try {
    fn();
  } catch (...) {
    threw = true;
  }
  if (!threw) fail(msg);
}

template <class Fn>
void expect_pluss_error(Fn&& fn, std::string_view msg) {
  try {
    fn();
  } catch (const pluss::Error&) {
    return;
  } catch (...) {
    fail(std::string(msg) + ": threw a non-Pluss error");
  }
  fail(std::string(msg) + ": did not throw");
}

std::filesystem::path write_temp_csv(const std::string& stem, const std::string& contents) {
  const auto dir = std::filesystem::temp_directory_path() / "plussmic_scribble_tests";
  std::filesystem::create_directories(dir);
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto path = dir / (stem + "_" + std::to_string(stamp) + ".csv");
  std::ofstream out(path, std::ios::out | std::ios::trunc | std::ios::binary);
  expect(out.is_open(), "failed to create temporary csv");
  out << contents;
  out.close();
  return path;
}

std::filesystem::path write_temp_text_file(const std::string& stem,
                                           const std::string& ext,
                                           const std::string& contents) {
  const auto dir = std::filesystem::temp_directory_path() / "plussmic_scribble_tests";
  std::filesystem::create_directories(dir);
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto path = dir / (stem + "_" + std::to_string(stamp) + "." + ext);
  std::ofstream out(path, std::ios::out | std::ios::trunc | std::ios::binary);
  expect(out.is_open(), "failed to create temporary text file");
  out << contents;
  out.close();
  return path;
}

pluss::scribble::SlotValue as_series_i64(std::int64_t v) {
  return pluss::make_series(std::vector<std::int64_t>{v}, {1});
}

pluss::scribble::SlotValue as_series_f64(double v) {
  return pluss::make_series(std::vector<double>{v}, {1});
}

pluss::scribble::SlotValue as_series_u64(std::uint64_t v) {
  auto s = pluss::series::zeros({1}, pluss::codem::ScalarType::UInt64);
  reinterpret_cast<std::uint64_t*>(s.raw_data())[0] = v;
  return s;
}

pluss::scribble::SlotValue as_series_bool(bool v) {
  auto s = pluss::series::zeros({1}, pluss::codem::ScalarType::Bool);
  reinterpret_cast<bool*>(s.raw_data())[0] = v;
  return s;
}

pluss::scribble::SlotValue as_note(std::string_view v) {
  return pluss::make_note(v);
}

bool is_series(const pluss::scribble::SlotValue& v) {
  return ((v).kind() == pluss::scribble::SlotKind::Series);
}

bool is_note(const pluss::scribble::SlotValue& v) {
  return ((v).kind() == pluss::scribble::SlotKind::Note);
}

bool is_timeline(const pluss::scribble::SlotValue& v) {
  return ((v).kind() == pluss::scribble::SlotKind::Timeline);
}

bool is_null_value(const pluss::scribble::SlotValue& v) {
  return (v).is_null();
}

std::int64_t to_i64(const pluss::scribble::SlotValue& v) {
  expect(is_series(v), "expected Series value");
  const auto& s = (v).as_series();
  expect(s.numel() == 1, "expected scalar Series");
  return s.to(pluss::codem::ScalarType::Int64).host<std::int64_t>()[0];
}

double to_f64(const pluss::scribble::SlotValue& v) {
  expect(is_series(v), "expected Series value");
  const auto& s = (v).as_series();
  expect(s.numel() == 1, "expected scalar Series");
  return s.to(pluss::codem::ScalarType::Float64).host<double>()[0];
}

bool to_bool(const pluss::scribble::SlotValue& v) {
  expect(is_series(v), "expected Series value");
  const auto& s = (v).as_series();
  expect(s.numel() == 1, "expected scalar Series");
  return s.host<bool>()[0];
}

std::string to_string_value(const pluss::scribble::SlotValue& v) {
  expect(is_note(v), "expected Note value");
  const auto& n = (v).as_note();
  expect(n.numel() == 1, "expected scalar Note");
  return std::string(n.at(0));
}

Slot make_ids_slot() {
  return Slot({
      as_series_i64(1),
      as_series_i64(2),
      as_series_i64(3),
      as_series_i64(4),
      as_series_i64(5),
  });
}

Slot make_city_slot() {
  return Slot({
      as_note("Accra"),
      as_note("Kumasi"),
      as_note("Tema"),
      as_note("Tamale"),
      as_note("Cape Coast"),
  });
}

void test_row_selection_1d_parity() {
  const auto data = pluss::make_series(std::vector<std::int64_t>{8, 3, 5, 1}, {4});
  const auto labels = pluss::table::Shelf(
      pluss::make_note({"eight", "three", "five", "one"}));
  const auto stream = pluss::kindle::Stream(data, std::nullopt, labels);
  const auto expected = stream.to_shelf().sample(6, 42, true);
  const auto sampled = stream.sample(6, 42, true);
  expect(sampled.size() == 6 && sampled.has_label(),
         "Stream sampling must retain one label for each sampled row");
  expect(sampled.as_series().host<std::int64_t>() == expected.as_series().host<std::int64_t>(),
         "Stream sampling must use Shelf row selection");
  for (std::int64_t i = 0; i < sampled.size(); ++i) {
    expect(sampled.label()->as_note().at(i) == expected.label().values().as_note().at(i),
           "Stream sampling must keep labels paired with values");
  }
  expect(stream.top(2).as_series().host<std::int64_t>() ==
             std::vector<std::int64_t>({8, 5}),
         "Stream top must order values with Shelf semantics");
  expect(stream.bottom(2).as_series().host<std::int64_t>() ==
             std::vector<std::int64_t>({1, 3}),
         "Stream bottom must order values with Shelf semantics");
  expect(stream.view(1, 3).size() == 2, "Stream view must retain the selected interval");

  const Slot mixed({as_series_i64(8), as_note("three"), pluss::series::null, as_series_i64(1)});
  const auto shuffled = mixed.shuffle(42);
  const auto shuffled_again = mixed.shuffle(42);
  expect(shuffled.to_json() == shuffled_again.to_json() && shuffled.size() == mixed.size(),
         "mixed Slot shuffle must be reproducible and keep every cell");
  const auto sampled_mixed = mixed.sample(8, 17, true);
  expect(sampled_mixed.size() == 8, "mixed Slot sampling with replacement must honor draw count");
  const auto rows = pluss::table::Shelf(pluss::make_series(
      std::vector<std::int64_t>{0, 1, 2, 3}, {4})).sample(8, 17, true)
          .as_series().host<std::int64_t>();
  expect(sampled_mixed.to_json() == mixed.take(rows).to_json(),
         "mixed Slot sampling must follow Shelf's row plan without coercing kinds");
  expect_pluss_error([&] { (void)mixed.top(2); },
                     "mixed Slot ordering must reject incomparable kinds with pluss::Error");
}

void test_shared_1d_semantic_matrix() {
  using pluss::table::Shelf;
  const auto mask = pluss::make_series({true, false, true, true});
  const Shelf shelf(pluss::make_series({1.0, 0.0, 3.0, 4.0}), mask);
  const auto stream = pluss::kindle::Stream::from_shelf(shelf);
  const auto slot = Slot::from_shelf(shelf);
  const auto same_numeric = [&](std::string_view operation, const Shelf& expected,
                                const pluss::kindle::Stream& actual_stream,
                                const Slot& actual_slot) {
    expect(actual_stream.kind() == pluss::kindle::StreamKind::Series &&
               actual_slot.kind() == SlotKind::Series &&
               expected.size() == actual_stream.size() && expected.size() == actual_slot.size(),
           std::string(operation) + ": result family, kind, and length");
    const auto nulls = expected.isnull().as_series().host<bool>();
    const auto streamed_nulls = actual_stream.isnull().as_series().host<bool>();
    const auto values = expected.as_series().to(pluss::codem::ScalarType::Float64).host<double>();
    const auto streamed = actual_stream.as_series().to(pluss::codem::ScalarType::Float64).host<double>();
    for (std::int64_t i = 0; i < expected.size(); ++i) {
      const auto at = static_cast<std::size_t>(i);
      expect(nulls[at] == streamed_nulls[at] && nulls[at] == slot_cell(actual_slot, i).is_null(),
             std::string(operation) + ": null mask");
      if (!nulls[at]) {
        const auto matches = [](double a, double b) {
          return a == b || (std::isnan(a) && std::isnan(b));
        };
        expect(matches(values[at], streamed[at]) &&
                   matches(values[at], slot_cell(actual_slot, i).to_dbl()),
               std::string(operation) + ": value at row " + std::to_string(i));
      }
    }
  };

  same_numeric("add", shelf.add(2.0), stream.add(2.0), slot.add(2.0));
  same_numeric("reverse subtract", shelf.rsub(10.0), stream.rsub(10.0), slot.rsub(10.0));
  same_numeric("cumulative sum", shelf.cumsum(), stream.cumsum(), slot.cumsum());
  same_numeric("cumulative maximum", shelf.cummax(), stream.cummax(), slot.cummax());
  same_numeric("fill null", shelf.fillnull(7.0), stream.fillnull(7.0), slot.fillnull(7.0));
  same_numeric("forward fill", shelf.ffill(), stream.ffill(), slot.ffill());
  same_numeric("shift", shelf.shift(1), stream.shift(1), slot.shift(1));
  same_numeric("arrange", shelf.arrange(), stream.arrange(), slot.arrange());
  same_numeric("is null", shelf.isnull(), stream.isnull(), slot.isnull());
  same_numeric("equal", shelf.eq(3.0), stream.eq(3.0), slot.eq(3.0));
  expect(stream.sum().to_dbl() == shelf.sum().to_dbl() &&
             slot.sum().to_dbl() == shelf.sum().to_dbl(),
         "sum scalar result matches Shelf");
  expect(stream.count().to_int() == shelf.count().to_int() &&
             slot.count().to_int() == shelf.count().to_int(),
         "count scalar result matches Shelf");

  const auto labels = Shelf(pluss::make_note({"one", "null", "three", "four"}));
  const auto labeled = stream.with_label(labels);
  const auto ordered = labeled.arrange(false);
  const auto expected_order = labeled.to_shelf().arrange(false);
  expect(ordered.has_label() && ordered.label()->as_note().at(0) ==
             expected_order.label().values().as_note().at(0),
         "Stream ordering keeps each label with its value");

  const Shelf special(pluss::make_series({std::numeric_limits<double>::quiet_NaN(),
                                         std::numeric_limits<double>::infinity(), 2.0}));
  const auto special_stream = pluss::kindle::Stream::from_shelf(special);
  const auto special_slot = Slot::from_shelf(special);
  same_numeric("is NaN", special.isnan(), special_stream.isnan(), special_slot.isnan());
  same_numeric("is infinite", special.isinf(), special_stream.isinf(), special_slot.isinf());
  same_numeric("fill NaN", special.fillnan(5.0), special_stream.fillnan(5.0),
               special_slot.fillnan(5.0));
  expect(special.nnull() == 0 && special_stream.nnull() == 0 && special_slot.nnull() == 0,
         "NaN and infinity are valid numeric values, not nulls");
  const Slot mixed({as_series_f64(1.0), as_note("two")});
  expect_pluss_error([&] { (void)mixed.cumsum(); },
                     "mixed numeric and text cumulative sum raises pluss::Error");
}

void test_paired_statistics_1d_parity() {
  const auto left = pluss::make_series({1.0, 2.0, 3.0, 4.0});
  const auto right = pluss::make_series({2.0, 4.0, 6.0, 8.0});
  const pluss::table::Shelf left_shelf(left), right_shelf(right);
  const pluss::kindle::Stream left_stream(left), right_stream(right);
  const Slot left_slot = Slot::from_shelf(left_shelf);
  const Slot right_slot = Slot::from_shelf(right_shelf);
  const auto expected_corr = left_shelf.corr(right_shelf);
  expect(std::abs(left_stream.corr(right_stream) - expected_corr) < 1e-12,
         "Stream correlation must match Shelf");
  expect(std::abs(left_slot.corr(right_slot) - expected_corr) < 1e-12,
         "Slot correlation must match Shelf");
  expect(left_stream.matmul(right_stream).to_dbl() ==
             left_shelf.matmul(right_shelf).to_dbl(),
         "Stream dot product must match Shelf");
  expect(left_slot.matmul(right_slot).to_dbl() ==
             left_shelf.matmul(right_shelf).to_dbl(),
         "Slot dot product must match Shelf");
  expect(left_stream.rsub(10.0).as_series().host<double>() ==
             left_shelf.rsub(10.0).as_series().host<double>(),
         "Stream reverse subtraction must match Shelf");
  expect(left_slot.rsub(10.0).to_json() ==
             Slot::from_shelf(left_shelf.rsub(10.0)).to_json(),
         "Slot reverse subtraction must match Shelf");
  const Slot flags({as_series_bool(true), as_series_bool(false)});
  expect(to_bool(slot_cell(flags.land(flags), 0)) && !to_bool(slot_cell(flags.land(flags), 1)),
         "Slot logical operations must return typed Bool cells");
  expect(flags.kindelize().land(flags.kindelize()).as_series().host<bool>() ==
             std::vector<bool>({true, false}),
         "Stream logical operations must match Shelf");
  const Slot nullable({as_series_f64(2.0), pluss::series::null, as_series_f64(4.0)});
  auto nullable_copy = nullable;
  nullable_copy.fillnull_(3.0);
  expect(nullable_copy.nnull() == 0 && nullable.nnull() == 1,
         "Slot fillnull_ must mutate only its own copy");
  auto stream_nullable = pluss::kindle::Stream(left, pluss::make_series({true, false, true, true}));
  auto stream_copy = stream_nullable;
  stream_copy.fillnull_(7.0);
  expect(stream_copy.nnull() == 0 && stream_nullable.nnull() == 1,
         "Stream fillnull_ must preserve copy-on-write isolation");
  const Slot mixed({as_series_f64(1), as_note("two")});
  expect_pluss_error([&] { (void)mixed.corr(right_slot); },
                     "mixed Slot correlation must reject incompatible kinds");
}

void test_1d_callback_shape_contracts() {
  const pluss::kindle::Stream stream(pluss::make_series({1.0, 2.0, 3.0}));
  const Slot slot({as_series_f64(1.0), as_note("two"), pluss::series::null});
  expect(stream.flow([](const pluss::kindle::Stream& x) { return x.head(1); }).size() == 1,
         "Stream flow permits a deliberate shape change");
  expect(slot.flow([](const Slot& x) { return x.head(1); }).size() == 1,
         "Slot flow permits a deliberate shape change");
  expect(stream.fold([](const pluss::kindle::Stream& x) { return x.sum().stream(); }).size() == 1,
         "Stream fold accepts a scalar reduction");
  expect(slot.fold([](const Slot& x) { return x.head(1); }).size() == 1,
         "Slot fold accepts a single-cell result");
  expect_pluss_error([&] {
    (void)stream.fold([](const pluss::kindle::Stream& x) { return x; });
  }, "Stream fold must reject a non-scalar Reduce result");
  expect_pluss_error([&] {
    (void)slot.transform([](const Slot& x) { return x.head(1); });
  }, "Slot transform must reject a changed Preserve length");
}

void test_remaining_1d_surface() {
  using pluss::table::Shelf;
  const auto values = pluss::make_series({1.0, 2.0, 3.0});
  const auto mask = Shelf(pluss::make_series({false, true, false}));
  const auto stream = pluss::kindle::Stream(values);
  expect(stream.name("measure").named() && stream.name("measure").name() == "measure",
         "Stream name should be retained");
  expect(!stream.name("measure").unname().named(), "Stream unname should clear name");
  expect(stream.put(mask, 9.0).to_shelf().as_series().host<double>()[1] == 9.0,
         "Stream put should replace the masked row");
  expect(stream.sort(false).to_shelf().as_series().host<double>()[0] == 3.0,
         "Stream sort should delegate to Shelf ordering");
  expect(stream.sample(0.5, 42).size() == 2,
         "Stream fractional sampling should use Shelf rounding");
  const auto mapped_stream = stream.map([](const pluss::kindle::StreamValue& cell) {
    return pluss::kindle::StreamValue(pluss::kindle::Stream(pluss::make_series({cell.to_dbl() + 1.0})));
  });
  expect(mapped_stream.to_shelf().as_series().host<double>()[0] == 2.0,
         "Stream scalar map should match Shelf cell mapping");
  expect(stream.between(1.0, 3.0, true, false).to_shelf().as_series().host<bool>()[2] == false,
         "Stream between should honor separate endpoint flags");
  expect(std::abs(stream.var(pluss::table::StatisticOptions{0, 1}).to_dbl() - 2.0 / 3.0) < 1e-10,
         "Stream variance should accept Shelf statistic options");
  expect(stream.catify("measurement").nkeys() == 1,
         "Stream catify should make one Catalog key");
  const pluss::kindle::Catalog stream_text_columns =
      pluss::kindle::Stream(pluss::make_note({"a,b", "c,d"})).nt().split(",");
  expect(stream_text_columns.nkeys() == 2 && stream_text_columns.nentries() == 2,
         "Stream text expansion should return a two-key Catalog");
  const pluss::kindle::Catalog stream_lag_columns = stream.ts().lag_block({1, 2});
  expect(stream_lag_columns.nkeys() == 2 && stream_lag_columns.nentries() == 3,
         "Stream time-series expansion should return a Catalog");
  expect(!stream.info_string().empty() && stream.describe().size() > 0,
         "Stream introspection should return content");
  expect(stream.group().by(pluss::kindle::Stream(pluss::make_note({"a", "a", "b"})))
                 .sum().nentries() == 2,
         "Stream grouping should delegate to Shelf and aggregate by key");

  const Slot mixed({as_series_f64(1.0), as_note("two"), pluss::series::null});
  expect(mixed.dtype().size() == 3 && slot_cell(mixed.dtype(), 2).is_null(),
         "mixed Slot dtype should preserve null positions");
  expect(slot_cell(mixed.put(mask, Slot({as_note("changed")})), 1).to_str() == "changed",
         "mixed Slot put should replace one selected cell");
  expect(mixed.filter(mask).size() == 1 && slot_cell(mixed.filter(mask), 0).to_str() == "two",
         "mixed Slot filter should honor a Shelf mask");
  std::int64_t mapped_cells = 0;
  const auto mapped_mixed = mixed.map([&](const pluss::scribble::SlotValue& cell) {
    ++mapped_cells;
    return cell;
  });
  expect(mapped_cells == 2 && slot_cell(mapped_mixed, 2).is_null(),
         "Slot scalar map should skip and preserve null cells");
  expect(slot_cell(mixed.put(mask, pluss::series::null), 1).is_null(),
         "mixed Slot put should support an explicit null");
  const std::vector<Shelf> conditions{mask};
  const std::vector<Slot> choices{Slot({as_note("chosen")})};
  const auto selected = Slot::select(conditions, choices, mixed);
  expect(slot_cell(selected, 1).to_str() == "chosen" && slot_cell(selected, 0).to_dbl() == 1.0,
         "Slot select should preserve mixed cells outside a chosen row");
  expect(mixed.regify("field").nfields() == 1,
         "Slot regify should make one Registry field");
  const Registry slot_text_fields = Slot({as_note("a,b"), as_note("c,d")}).nt().split(",");
  expect(slot_text_fields.nfields() == 2 && slot_text_fields.nstate() == 2,
         "Slot text expansion should return a two-field Registry");
  expect(mixed.info_string().find("Mixed") != std::string::npos,
         "mixed Slot info should report its kind");
  const Slot numeric({as_series_f64(1.0), as_series_f64(2.0), as_series_f64(3.0)});
  expect(numeric.sample(0.5, 42).size() == 2,
         "Slot fractional sampling should use Shelf rounding");
  expect(!slot_cell(numeric.between(1.0, 3.0, true, false), 2).to_dbl(),
         "Slot between should honor separate endpoint flags");
  expect(std::abs(numeric.var(pluss::table::StatisticOptions{0, 1}).to_dbl() - 2.0 / 3.0) < 1e-10,
         "Slot variance should accept Shelf statistic options");
  const std::vector<Slot> numeric_choices{Slot({as_series_f64(8.0)})};
  expect(slot_cell(Slot::select(conditions, numeric_choices, numeric), 1).to_dbl() == 8.0,
         "homogeneous Slot select should use Shelf and return Slot");
  expect(numeric.ts().diff().size() == 3,
         "Slot time-series operations should return Slot");
  const Registry slot_lag_fields = numeric.ts().lag_block({1, 2});
  expect(slot_lag_fields.nfields() == 2 && slot_lag_fields.nstate() == 3,
         "Slot time-series expansion should return a Registry");
  expect(numeric.group().by(Slot({as_note("a"), as_note("a"), as_note("b")}))
                 .sum().nstate() == 2,
         "Slot grouping should delegate through the 1D engine");
  expect_pluss_error([&] { (void)mixed.group(); },
                     "mixed Slot grouping should require one comparable kind");
}

void test_2d_numeric_delegation() {
  const pluss::kindle::Catalog catalog(std::vector<std::pair<std::string, pluss::kindle::Stream>>{
      {"measure", pluss::kindle::Stream(pluss::make_series({-2.0, 4.0, 8.0}))},
      {"label", pluss::kindle::Stream(pluss::make_note({"a", "b"}))},
  });
  const auto catalog_abs = catalog.abs();
  expect(catalog_abs.keys("measure").to_shelf().as_series().host<double>()[0] == 2.0 &&
             catalog_abs.keys("label").size() == 2,
         "Catalog abs should delegate numeric keys and retain ragged text keys");
  expect(catalog.clip(0.0, 5.0).keys("measure").to_shelf().as_series().host<double>()[2] == 5.0,
         "Catalog clip should delegate to Stream");

  const Registry registry({
      {"measure", Slot({as_series_f64(-2.0), as_series_f64(4.0), as_series_f64(8.0)})},
      {"label", Slot({as_note("a"), as_note("b")})},
  });
  const auto registry_abs = registry.abs();
  expect(slot_cell(registry_abs.fields("measure"), 0).to_dbl() == 2.0 &&
             registry_abs.fields("label").size() == 2,
         "Registry abs should delegate numeric fields and retain ragged text fields");
  expect(slot_cell(registry.clip(0.0, 5.0).fields("measure"), 2).to_dbl() == 5.0,
         "Registry clip should delegate to Slot");
}

void test_bucketize_1d_parity() {
  const auto values = pluss::make_series({0.0, 1.5, 3.0, 4.0, -1.0});
  const auto shelf = pluss::table::Shelf(values).bucketize({0.0, 2.0, 4.0});
  const auto stream = pluss::kindle::Stream(values).bucketize({0.0, 2.0, 4.0});
  const Slot slot({as_series_f64(0.0), as_series_f64(1.5),
                   as_series_f64(3.0), as_series_f64(4.0),
                   as_series_f64(-1.0)});
  const auto bucketed_slot = slot.bucketize({0.0, 2.0, 4.0});
  expect(stream.kind() == pluss::kindle::StreamKind::Series &&
             bucketed_slot.kind() == SlotKind::Series,
         "bucketize must return its own 1D family");
  expect(stream.size() == shelf.size() && bucketed_slot.size() == shelf.size(),
         "bucketize must preserve 1D length");
  const auto shelf_nulls = shelf.isnull().as_series().host<bool>();
  const auto stream_nulls = stream.isnull().to_shelf().as_series().host<bool>();
  const auto stream_values = stream.to_shelf().as_series().host<std::int64_t>();
  for (std::int64_t i = 0; i < shelf.size(); ++i) {
    expect(stream_nulls[static_cast<std::size_t>(i)] == shelf_nulls[static_cast<std::size_t>(i)] &&
               slot_cell(bucketed_slot, i).is_null() == stream_nulls[static_cast<std::size_t>(i)],
           "bucketize null masks must match Shelf");
    if (!stream_nulls[static_cast<std::size_t>(i)]) {
      expect(slot_cell(bucketed_slot, i).to_int() == stream_values[static_cast<std::size_t>(i)],
             "bucketize values must match Shelf");
    }
  }
  expect(slot_cell(bucketed_slot, 3).to_int() == 1,
         "right-closed bucketize should include the final upper endpoint");
  expect(slot_cell(bucketed_slot, 4).is_null(),
         "bucketize should mark values outside the configured bins null");
  expect_pluss_error([&] { (void)slot.bucketize({2.0, 1.0}); },
                     "bucketize must reject unordered edges");
  expect_pluss_error([&] {
    (void)Slot({as_series_f64(1.0), as_note("text")}).bucketize({0.0, 2.0});
  }, "mixed Slot bucketize must reject a text cell");
}

void test_window_1d_parity() {
  using pluss::table::ShelfWindowOp;
  const auto values = pluss::make_series({1.0, 2.0, 3.0});
  const auto shelf = pluss::table::Shelf(values).window(2, ShelfWindowOp::RollingSum);
  const auto stream = pluss::kindle::Stream(values).window(2, ShelfWindowOp::RollingSum);
  const auto slot = Slot({as_series_f64(1.0), as_series_f64(2.0),
                          as_series_f64(3.0)}).window(2, ShelfWindowOp::RollingSum);
  const auto expected = shelf.as_series().host<double>();
  const auto streamed = stream.to_shelf().as_series().host<double>();
  expect(stream.size() == 3 && slot.size() == 3,
         "rolling window must preserve 1D length");
  for (std::int64_t i = 0; i < 3; ++i) {
    expect(streamed[static_cast<std::size_t>(i)] == expected[static_cast<std::size_t>(i)] &&
               slot_cell(slot, i).to_dbl() == expected[static_cast<std::size_t>(i)],
           "rolling window must match Shelf values");
  }
  const auto nullable = Slot({as_series_f64(1.0), pluss::series::null,
                              as_series_f64(3.0)});
  const auto rolled = nullable.window(2, ShelfWindowOp::RollingSum);
  expect(slot_cell(rolled, 0).to_dbl() == 1.0 &&
             slot_cell(rolled, 1).to_dbl() == 1.0 &&
             slot_cell(rolled, 2).to_dbl() == 3.0,
         "rolling window should skip null observations using Shelf rules");
  const auto strict_count = nullable.window(2, ShelfWindowOp::RollingSum, 2);
  expect(slot_cell(strict_count, 0).is_null() &&
             slot_cell(strict_count, 1).is_null() &&
             slot_cell(strict_count, 2).is_null(),
         "rolling window must enforce min_periods after null skipping");
  expect_pluss_error([&] { (void)nullable.window(0, ShelfWindowOp::RollingMean); },
                     "rolling window must reject zero width");
  expect_pluss_error([&] {
    (void)Slot({as_series_f64(1.0), as_note("text")})
        .window(2, ShelfWindowOp::RollingSum);
  }, "mixed Slot rolling window must reject text cells");
}

void test_slot_methods() {
  auto ids = make_ids_slot();
  expect(ids.size() == 5, "ids field size mismatch");
  expect(ids.shape() == std::make_pair<std::int64_t, std::int64_t>(5, 1),
         "Slot::shape should be (size, 1)");
  expect(ids.ptype() == "Series", "homogeneous Series Slot ptype mismatch");
  expect(ids.kind() == SlotKind::Series, "homogeneous Series Slot kind mismatch");

  ids.push_(as_series_i64(6));
  expect(ids.size() == 6, "push_ should append");

  const auto head = ids.head(3);
  const auto tail = ids.tail(2);
  const auto slice = ids.slice(1, 4);
  const auto take = ids.take(std::vector<std::int64_t>{0, 2, 4});
  const auto filtered = ids.filter([](const pluss::scribble::SlotValue& v) {
    return is_series(v) && to_i64(v) >= 4;
  });
  const auto transformed = ids.transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
    if (is_series(v)) return as_series_i64(to_i64(v) * 2);
    return v;
  });
  const auto concat = head.concat(tail);
  const auto counts = ids.type_counts();

  expect(head.size() == 3, "head size mismatch");
  expect(tail.size() == 2, "tail size mismatch");
  expect(slice.size() == 3, "slice size mismatch");
  expect(take.size() == 3, "take size mismatch");
  expect(filtered.size() == 3, "filter size mismatch");
  expect(transformed.size() == ids.size(), "transform size mismatch");
  expect(concat.size() == 5, "concat size mismatch");
  expect(counts.at("Series") == 6, "type_counts[Series] mismatch");

  const auto stream = ids.kindelize();
  expect(stream.size() == ids.size(), "Slot::kindelize size mismatch");
  expect(stream.kind() == pluss::kindle::StreamKind::Series, "Slot::kindelize kind mismatch");
  const auto roundtrip = stream.scribbelize();
  expect(roundtrip.size() == ids.size(), "Stream::scribbelize size mismatch");

  const Slot nullable({
      as_series_i64(1),
      pluss::series::null,
      as_series_i64(1),
      as_series_i64(3),
  });
  expect(nullable.kind() == SlotKind::Series, "nullable homogeneous Slot kind should ignore nulls");
  // Nulls are missing values within the one kind: the slot is a Stream, its nulls the Stream's nulls.
  const auto nullable_stream = nullable.kindelize();
  expect(nullable_stream.size() == 4 && nullable_stream.nnull() == 1 && nullable.ptype() == "Series",
         "a nullable one-kind Slot kindelizes, keeping its null");
  const auto null_mask = nullable.isnull();
  const auto present_mask = nullable.notnull();
  const auto invalid_mask = nullable.invalid();
  expect(!to_bool(slot_cell(null_mask, 0)), "Slot::isnull should mark present scalar false");
  expect(to_bool(slot_cell(null_mask, 1)), "Slot::isnull should mark monostate true");
  expect(!to_bool(slot_cell(present_mask, 1)), "Slot::notnull should mark monostate false");
  expect(to_bool(slot_cell(invalid_mask, 1)), "Slot::invalid should mark monostate true");
  expect(slot_cell(nullable, 0).to_int() == 1, "SlotValue should extract a numeric cell");
  expect(slot_cell(nullable, 0).kind() == SlotKind::Series, "SlotValue kind mismatch");
  expect(slot_cell(nullable, 1).is_null(), "SlotValue should distinguish an explicit null");
  expect(slot_cell(nullable, 1).defined(), "explicit null SlotValue should be defined");
  expect_pluss_error([&]() { (void)slot_cell(nullable, 1).host(); },
               "SlotValue should reject scalar extraction from null");
  expect_pluss_error([&]() { (void)slot_cell(nullable, 0).as_note(); },
               "SlotValue should reject the wrong payload kind");
  const Slot mixed_cells({as_series_i64(3), as_note("Accra"), pluss::series::null});
  expect(mixed_cells.kind() == SlotKind::Mixed, "mixed Slot kind mismatch");
  expect(slot_cell(mixed_cells, 0).to_int() == 3, "mixed Slot numeric extraction mismatch");
  expect(slot_cell(mixed_cells, 1).to_str() == "Accra", "mixed Slot text extraction mismatch");
  expect(slot_cell(mixed_cells, 2).is_null(), "mixed Slot null extraction mismatch");
  const Slot mixed_gaps({as_series_i64(2), pluss::series::null, as_note("done"),
                         pluss::series::null, pluss::series::null});
  expect(slot_cell(mixed_gaps.ffill(1), 1).to_int() == 2 &&
             slot_cell(mixed_gaps.ffill(1), 3).to_str() == "done" &&
             slot_cell(mixed_gaps.ffill(1), 4).is_null(),
         "mixed Slot forward fill should respect kind boundaries and limit");
  expect(slot_cell(mixed_gaps.bfill(1), 1).to_str() == "done" &&
             slot_cell(mixed_gaps.shift(1), 2).is_null() &&
             mixed_gaps.append(Slot({as_note("more")})).size() == 6,
         "mixed Slot row operations should preserve one payload per cell");
  const auto held_cell = slot_cell(mixed_cells, 0);
  expect(mixed_cells.size() == 3 && to_i64(held_cell) == 3,
         "a picked-out cell owns its value");
  auto copied_mixed = mixed_cells;
  copied_mixed.push_(as_note("Lagos"));
  expect(mixed_cells.size() == 3 && copied_mixed.size() == 4,
         "mutating a copied compact Slot must preserve the original");
  const Slot mixed_nonfinite({as_series_f64(std::numeric_limits<double>::quiet_NaN()),
                              as_note("text"),
                              as_series_f64(std::numeric_limits<double>::infinity()),
                              as_series_f64(-std::numeric_limits<double>::infinity()),
                              pluss::series::null});
  expect(mixed_nonfinite.nnull() == 1, "mixed Slot null count mismatch");
  expect(mixed_nonfinite.nnan() == 1, "mixed Slot NaN count mismatch");
  expect(mixed_nonfinite.nposinf() == 1, "mixed Slot positive infinity count mismatch");
  expect(mixed_nonfinite.nneginf() == 1, "mixed Slot negative infinity count mismatch");
  const Slot numeric_nonfinite({as_series_f64(2.0),
                                as_series_f64(std::numeric_limits<double>::quiet_NaN()),
                                pluss::series::null,
                                as_series_f64(std::numeric_limits<double>::infinity())});
  const auto finite_flags = numeric_nonfinite.isfinite();
  expect(to_bool(slot_cell(finite_flags, 0)) && !to_bool(slot_cell(finite_flags, 1)) &&
             !to_bool(slot_cell(finite_flags, 2)) && !to_bool(slot_cell(finite_flags, 3)),
         "Slot::isfinite must separate a finite value from NaN, null, and infinity");
  expect(numeric_nonfinite.nnull() == 1 && numeric_nonfinite.nnan() == 1 &&
             numeric_nonfinite.nposinf() == 1,
         "numeric Slot state counters must not double count a cell");
  expect_pluss_error([&]() {
    (void)Slot({pluss::make_series({1.0, 2.0}), pluss::series::null});  // a list of cells: the first holds two values
  }, "Slot should reject a multi-value cell");
  // One Pluss value alone is a whole column (as Shelf takes it), so a two-value Series is two cells.
  expect(Slot({pluss::make_series({1.0, 2.0})}).size() == 2, "a single Pluss column is the Slot's cells");
  expect_pluss_error([&]() {
    auto copy = mixed_cells;
    copy.push_(pluss::make_series({1.0, 2.0}));
  }, "Slot::push_ should reject a multi-value cell");

  const auto filled = nullable.fillnull(9.0);
  expect(to_i64(slot_cell(filled, 1)) == 9, "Slot::fillnull(double) should fill monostate");
  const auto dropped_nulls = nullable.dropnull();
  expect(dropped_nulls.size() == 3, "Slot::dropnull should remove monostate values");
  const std::uint64_t precise = 9007199254740993ULL;
  std::vector<pluss::scribble::SlotValue> packed_cells;
  packed_cells.reserve(80);
  for (std::int64_t i = 0; i < 80; ++i) {
    switch (i % 5) {
      case 0:
        packed_cells.emplace_back(i == 5
                                      ? pluss::scribble::SlotValue(as_series_f64(std::numeric_limits<double>::quiet_NaN()))
                                      : pluss::scribble::SlotValue(as_series_u64(precise + static_cast<std::uint64_t>(i))));
        break;
      case 1: packed_cells.emplace_back(as_note("item")); break;
      case 2: packed_cells.emplace_back(pluss::timeline::from_epoch({i}, {1}, "UTC")); break;
      case 3: packed_cells.emplace_back(pluss::duration::nanos({i}, {1})); break;
      default: packed_cells.emplace_back(pluss::series::null); break;
    }
  }
  Slot packed_mixed(std::move(packed_cells));
  expect(packed_mixed.size() == 80 && packed_mixed.kind() == SlotKind::Mixed,
         "packed mixed Slot must preserve size and kind");
  expect((slot_cell(packed_mixed, 0)).as_series().host<std::uint64_t>()[0] == precise &&
             std::string((slot_cell(packed_mixed, 1)).as_note().at(0)) == "item" &&
             (slot_cell(packed_mixed, 2)).as_timeline().ticks()[0] == 2 &&
             (slot_cell(packed_mixed, 3)).as_duration().host()[0] == 3 &&
             slot_cell(packed_mixed, 4).is_null(),
         "packed mixed Slot must reconstruct every payload kind and null");
  expect(packed_mixed.nnull() == 16 && packed_mixed.nnan() == 1,
         "packed Slot must distinguish null cells from NaN values");
  auto packed_copy = packed_mixed;
  packed_copy.push_(as_note("added"));
  expect(packed_mixed.size() == 80 && packed_copy.size() == 81,
         "copy-on-write must preserve packed Slot originals");
  std::vector<pluss::scribble::SlotValue> packed_numbers;
  packed_numbers.reserve(80);
  for (std::uint64_t i = 0; i < 80; ++i) packed_numbers.emplace_back(as_series_u64(precise + i));
  const Slot packed_numeric(std::move(packed_numbers));
  expect(packed_numeric.tabelize().as_series().host<std::uint64_t>()[79] == precise + 79,
         "packed homogeneous Slot must delegate to Shelf without precision loss");
  auto appended_numeric = packed_numeric;
  appended_numeric.push_(as_series_u64(precise + 80));
  expect(appended_numeric.size() == 81 && packed_numeric.size() == 80 &&
             appended_numeric.kindelize().to_shelf().as_series().host<std::uint64_t>()[80] == precise + 80,
         "copy-on-write append must keep packed numeric data and exact dtype");
  const auto roundtrip_numeric = Slot::from_shelf(packed_numeric.tabelize());
  expect(roundtrip_numeric.ptype() == "Series" &&
             (slot_cell(roundtrip_numeric, 79)).as_series().host<std::uint64_t>()[0] == precise + 79,
         "large Shelf results must enter packed Slot storage without scalar conversion");
  auto packed_validity = pluss::series::ones({80}, pluss::codem::ScalarType::Bool);
  reinterpret_cast<bool*>(packed_validity.raw_data())[3] = false;
  const auto nullable_packed_shelf = pluss::table::Shelf(
      packed_numeric.tabelize().as_series(), packed_validity);
  const auto nullable_roundtrip = Slot::from_shelf(nullable_packed_shelf);
  expect(nullable_roundtrip.nnull() == 1 && slot_cell(nullable_roundtrip, 3).is_null() &&
             (slot_cell(nullable_roundtrip, 4)).as_series().host<std::uint64_t>()[0] == precise + 4,
         "large Shelf results must retain validity and exact neighboring values");
  expect(packed_mixed.ptype() == "Mixed" && packed_mixed.size() == 80,
         "packed Slot type queries must preserve mixed-kind metadata");
  const Slot wide_integers({as_series_u64(precise), as_series_u64(precise + 1)});
  expect(wide_integers.tabelize().as_series().host<std::uint64_t>()[0] == precise,
         "Slot::tabelize must not round a UInt64 cell through Float64");
  expect(wide_integers.kindelize().to_shelf().as_series().host<std::uint64_t>()[0] == precise,
         "Slot::kindelize must not round a UInt64 cell through Float64");
  expect((slot_cell(wide_integers.distinct(), 0)).as_series().host<std::uint64_t>()[0] == precise,
         "Slot::distinct must preserve the exact UInt64 payload");
  const auto wide_shelf = wide_integers.tabelize();
  expect((slot_cell(wide_shelf.scribbelize(), 0)).as_series().host<std::uint64_t>()[0] == precise &&
             (slot_cell(pluss::kindle::Stream::from_shelf(wide_shelf).scribbelize(), 0)).as_series()
                     .host<std::uint64_t>()[0] == precise,
         "Shelf and Stream bridges must preserve exact UInt64 cells");
  const auto added = nullable.add(2.0);
  expect(added.size() == nullable.size() && slot_cell(added, 0).to_dbl() == 3.0,
         "Slot::add should return a Slot with the computed value");
  expect(slot_cell(added, 1).is_null(), "Slot::add should retain explicit null cells");
  const auto pair_added = nullable.add(nullable);
  expect(slot_cell(pair_added, 0).to_dbl() == 2.0 && slot_cell(pair_added, 1).is_null(),
         "Slot::add(Slot) should preserve the Slot shape and null cells");
  const auto stream_from_nullable = pluss::kindle::Stream::from_shelf(nullable.tabelize());
  expect(slot_cell(nullable.sub(1.0), 0).to_dbl() ==
             stream_from_nullable.sub(1.0).to_shelf().as_series()
                 .to(pluss::codem::ScalarType::Float64).host<double>()[0],
         "Slot::sub should use Shelf arithmetic");
  expect(slot_cell(nullable.mul(2.0), 3).to_dbl() == 6.0 &&
             slot_cell(nullable.mul(2.0), 1).is_null(),
         "Slot::mul should retain values and explicit nulls");
  expect(slot_cell(nullable.div(2.0), 3).to_dbl() == 1.5,
         "Slot::div should match Shelf division");
  expect(slot_cell(nullable.cumprod(), 3).to_dbl() == 3.0 &&
             slot_cell(nullable.cumprod(), 1).is_null(),
         "Slot::cumprod should preserve null positions");
  expect(slot_cell(nullable.cummax(), 3).to_dbl() == 3.0 &&
             slot_cell(nullable.cummin(), 3).to_dbl() == 1.0,
         "Slot cumulative extrema should match Shelf");
  expect(nullable.prod().to_dbl() == 3.0,
         "Slot::prod should reduce non-null cells");
  const auto running = nullable.cumsum();
  expect(running.size() == nullable.size() && slot_cell(running, 1).is_null(),
         "Slot::cumsum should return a Slot and retain null cells");
  expect(slot_cell(running, 2).to_dbl() == 2.0,
         "Slot::cumsum should delegate cumulative semantics to Shelf");
  expect(slot_cell(running, 3).to_dbl() == 5.0,
         "Slot::cumsum should continue after a null by default");
  expect(slot_cell(nullable.cumsum(false), 3).is_null(),
         "Slot::cumsum(false) should null positions after the first null");
  expect(nullable.sum().to_dbl() == 5.0,
         "Slot::sum should reduce non-null cells through Shelf");
  expect(nullable.count().to_int() == 3,
         "Slot::count should follow Shelf's non-null count");
  const Slot bool_cells({as_series_bool(true), pluss::series::null,
                         as_series_bool(false), as_series_bool(true)});
  expect(bool_cells.any().to_int() == 1 &&
             bool_cells.all().to_int() == 0 &&
             bool_cells.count(false).to_int() == 1,
         "Slot Bool reductions should match Shelf and skip nulls");
  expect_pluss_error([&]() { (void)mixed_cells.count(); },
                     "mixed Slot count must reject ambiguous kinds");
  expect(std::abs(nullable.mean().to_dbl() - 5.0 / 3.0) < 1e-12,
         "Slot::mean should reduce non-null cells through Shelf");
  expect(nullable.min().to_dbl() == 1.0 &&
             nullable.max().to_dbl() == 3.0,
         "Slot extrema should reduce non-null cells through Shelf");
  expect(std::abs(nullable.var().to_dbl() - 4.0 / 3.0) < 1e-12 &&
             std::abs(nullable.std().to_dbl() - std::sqrt(4.0 / 3.0)) < 1e-12,
         "Slot variance and standard deviation should match Shelf");
  expect(slot_cell(nullable.abs(), 1).is_null(), "Slot::abs should retain nulls");
  expect(slot_cell(nullable.clip(1.5, 2.5), 3).to_dbl() ==
             nullable.tabelize().clip(1.5, 2.5).as_series()
                 .to(pluss::codem::ScalarType::Float64).host<double>()[3],
         "Slot::clip should follow Shelf bounds");
  expect(std::abs(slot_cell(nullable.log().exp(), 3).to_dbl() - 3.0) < 1e-12,
         "Slot exponential and logarithm should round-trip finite values");
  expect(slot_cell(nullable.rank(), 0).to_dbl() == 1.5 &&
             slot_cell(nullable.rank(), 1).is_null(),
         "Slot::rank should retain null positions and Shelf ranks");
  expect(slot_cell(nullable.gt(2.0), 1).is_null() &&
             slot_cell(nullable.gt(2.0), 3).to_int() == 1 &&
             slot_cell(nullable.eq(nullable), 0).to_int() == 1,
         "Slot named comparisons should delegate to Shelf and keep nulls");
  expect(slot_cell(nullable.between(0.0, 2.0), 0).to_int() == 1 &&
             slot_cell(nullable.between(0.0, 2.0), 3).to_int() == 0,
         "Slot numeric bounds should follow Shelf");
  expect(slot_cell(nullable.scan(pluss::table::ScanStatistic::Sum), 1).is_null() &&
             slot_cell(nullable.scan(pluss::table::ScanStatistic::Sum), 3).to_dbl() ==
                 slot_cell(nullable.cumsum(), 3).to_dbl(),
         "Slot::scan should use Shelf semantics while preserving null positions");
  expect(nullable.percentiles().size() == 3 &&
             nullable.csmin().to_str() == nullable.tabelize().csmin().to_str() &&
             nullable.csmax().to_str() == nullable.tabelize().csmax().to_str(),
         "Slot summary methods should wrap Shelf case labels as Slots");
  const Slot ordered_text({as_note("beta"), as_note("alpha")});
  expect(ordered_text.csmin().to_str() ==
             ordered_text.tabelize().csmin().to_str(),
         "Slot extreme case labels should also work for homogeneous Note cells");
  expect(slot_cell(ordered_text.eq(std::string_view{"alpha"}), 0).to_int() == 0 &&
             slot_cell(ordered_text.eq(std::string_view{"alpha"}), 1).to_int() == 1,
         "Slot named text comparison should delegate to Shelf");
  expect(std::isfinite(nullable.se().to_dbl()) &&
             std::isfinite(nullable.skew().to_dbl()),
         "Slot statistical reductions should return finite scalar values");
  expect_pluss_error([&]() { (void)mixed_cells.skew(); },
                     "mixed Slot statistics must reject implicit kind conversion");
  expect_pluss_error([&]() { (void)mixed_cells.add(2.0); },
                     "Slot::add should reject mixed numeric and text cells");
  expect_pluss_error([&]() { (void)mixed_cells.lt(2.0); },
                     "Slot ordering comparison should reject mixed payload kinds");
  expect(mixed_cells.eq(2.0).size() == mixed_cells.size(),
         "Slot equality on mixed kinds compares (another kind is not equal)");
  const Slot mixed_numeric_dtypes({as_series_i64(1), as_series_f64(2.0)});
  expect_pluss_error([&]() { (void)mixed_numeric_dtypes.add(2.0); },
                     "Slot::add should reject implicit numeric dtype coercion");

  const Slot dup_ids({
      as_series_i64(1),
      as_series_i64(1),
      as_series_i64(2),
      as_series_i64(3),
      as_series_i64(3),
  });
  expect(dup_ids.distinct().size() == 3, "Slot::distinct should delegate to Stream");
  expect(slot_cell(dup_ids.mode(), 0).to_dbl() == 1.0 &&
             slot_cell(dup_ids.duplicated(), 1).to_int() == 1,
         "Slot mode and duplicate marking should follow Shelf");
  expect(dup_ids.freq().size() >= 3, "Slot::freq should delegate to Stream");
  expect(dup_ids.ndistinct().to_int() == 3, "Slot::ndistinct should return scalar count");
  expect(to_f64(dup_ids.sum()) == 10.0, "Slot::sum should reduce through Stream");
  expect(to_f64(dup_ids.mean()) == 2.0, "Slot::mean should reduce through Stream");
  expect(to_i64(dup_ids.min()) == 1, "Slot::min should reduce through Stream");
  expect(to_i64(dup_ids.max()) == 3, "Slot::max should reduce through Stream");
  const auto cast_note = dup_ids.cast().note();
  expect(is_note(slot_cell(cast_note, 0)), "Slot::cast(Note) should convert payload");
  const Slot mixed_cast_input({as_series_i64(3), as_note("4"), pluss::series::null,
                               as_series_f64(2.5)});
  const auto mixed_cast_result = mixed_cast_input
      .cast({.series_dtype = pluss::codem::ScalarType::Float64}).series();
  expect(mixed_cast_result.size() == 4 &&
             to_f64(slot_cell(mixed_cast_result, 0)) == 3.0 &&
             to_f64(slot_cell(mixed_cast_result, 1)) == 4.0 &&
             is_null_value(slot_cell(mixed_cast_result, 2)) &&
             to_f64(slot_cell(mixed_cast_result, 3)) == 2.5,
         "mixed Slot cast should batch compatible values and restore cell order");

  const Slot note_dates({
      as_note("2024-01-01"),
      pluss::series::null,
      as_note("2024-01-03"),
  });
  const auto cast_timeline = note_dates.cast({.format = "%Y-%m-%d"}).timeline();
  expect(is_timeline(slot_cell(cast_timeline, 0)), "nullable homogeneous Slot cast should batch notes to timeline");
  expect(is_null_value(slot_cell(cast_timeline, 1)), "nullable homogeneous Slot cast should preserve nulls");
  expect(is_timeline(slot_cell(cast_timeline, 2)), "nullable homogeneous Slot cast should batch all note positions");
  const auto lower_notes = note_dates.nt().lower();
  expect(to_string_value(slot_cell(lower_notes, 0)) == "2024-01-01",
         "Slot::nt().lower should delegate through Stream and preserve values");
  expect(is_null_value(slot_cell(lower_notes, 1)), "Slot::nt().lower should preserve nulls");
  const auto years = cast_timeline.tl().year();
  expect(to_i64(slot_cell(years, 0)) == 2024, "Slot::tl().year should delegate through Stream");
  expect(is_null_value(slot_cell(years, 1)), "Slot::tl().year should preserve nulls");
  expect(to_i64(slot_cell(years, 2)) == 2024, "Slot::tl().year should keep later values");

  const Slot hetero({
      as_series_i64(1),
      as_note("x"),
  });
  expect(hetero.ptype() == "Mixed", "heterogeneous Slot ptype should be Mixed");
  expect(hetero.kind() == SlotKind::Mixed, "heterogeneous Slot kind should be Mixed");
  expect_throw([&]() { (void)hetero.kindelize(); }, "heterogeneous slot kindelize should throw");
  expect_throw([&]() { (void)hetero.fillnull(0.0); }, "Slot::fillnull(double) should reject non-Series values");
  expect_throw([&]() { (void)hetero.nt().lower(); }, "Slot::nt() should reject heterogeneous slots");

  const Slot all_null({
      pluss::series::null,
      pluss::series::null,
  });
  // Built cell by cell with no value showing a kind: the general payload, Mixed.
  expect(all_null.kind() == SlotKind::Mixed && all_null.ptype() == "Mixed", "an all-null cell-built Slot is Mixed");
  expect_throw([&]() { (void)all_null.kindelize(); }, "all-null Slot should reject kindelize");

  const Slot empty_slot({});
  expect(empty_slot.kind() == SlotKind::Mixed, "a cell-built Slot with no cells is Mixed");
  expect(empty_slot.kindelize().size() == 0, "empty Slot should convert to empty Stream");

  // Made from a typed column, a Slot keeps that payload empty or all null, as a Shelf or a Stream does.
  const Slot numbers = pluss::make_series(std::vector<double>{1, 2, 3});
  expect(numbers.head(0).kind() == SlotKind::Series && numbers.head(0).ptype() == "Series",
         "a Series slot cut to no cells is still Series");
  const auto missing = Slot(pluss::make_series(std::vector<double>{1, 2}), pluss::make_series(std::vector<bool>{false, false}));
  expect(missing.kind() == SlotKind::Series && missing.nnull() == 2, "an all-null Series column is a Series slot");
  expect_pluss_error([&] { (void)all_null.slice(0, 1).value().kind(); }, "a null cell has no payload");
}

void test_registry_methods() {
  const auto ids = make_ids_slot();
  const auto city = make_city_slot();
  const auto score = Slot({
      as_series_f64(1.5),
      as_series_f64(2.5),
      as_series_f64(3.5),
      as_series_f64(4.5),
      as_series_f64(5.5),
  });

  auto reg = Registry({
      {"ids", ids},
      {"city", city},
      {"score", score},
  });

  expect(reg.nfields() == 3, "registry nfields mismatch");
  expect(reg.nfields() == reg.nfields(), "Registry::size should match nfields");
  expect(reg.nstate() == 5, "Registry::nstate mismatch");
  expect(reg.minstate() == 5, "Registry::minstate mismatch");
  expect(reg.maxstate() == 5, "Registry::maxstate mismatch");
  expect(reg.fields() == std::vector<std::string>({"ids", "city", "score"}),
         "Registry::fields should return field names in storage order");
  expect(reg.shape() == std::make_pair<std::int64_t, std::int64_t>(5, 3),
         "Registry::shape should be (max field length, number of fields)");
  expect(reg.contains("ids"), "registry should have ids");
  expect(!reg.get("missing").has_value(), "registry get(missing) should return nullopt");

  const auto ragged = Registry({
      {"short", Slot({as_series_i64(1), as_series_i64(2)})},
      {"long", Slot({as_note("a"), as_note("b"), as_note("c")})},
  });
  expect(ragged.minstate() == 2, "Registry::minstate should inspect ragged registries");
  expect(ragged.maxstate() == 3, "Registry::maxstate should inspect ragged registries");
  expect_throw([&]() { (void)ragged.nstate(); }, "Registry::nstate should throw for ragged registries");
  expect(ragged.shape() == std::make_pair<std::int64_t, std::int64_t>(3, 2),
         "Registry::shape should support length-heterogeneous fields");

  const auto empty = Registry({});
  expect(empty.nstate() == 0, "empty Registry::nstate should be zero");
  expect(empty.minstate() == 0, "empty Registry::minstate should be zero");
  expect(empty.maxstate() == 0, "empty Registry::maxstate should be zero");

  const auto head = reg.head(2);
  const auto tail = reg.tail(2);
  const auto slice = reg.slice(1, 4);
  const auto select = reg.fields({"ids", "city"});
  const auto drop = reg.drop({"score"});
  const auto rename = reg.rename({{"city", "location"}});
  expect(head.fields("ids").size() == 2, "Registry::head field size mismatch");
  expect(tail.fields("ids").size() == 2, "Registry::tail field size mismatch");
  expect(slice.fields("ids").size() == 3, "Registry::slice field size mismatch");
  expect(select.nfields() == 2, "Registry::fields field count mismatch");
  expect(drop.nfields() == 2, "Registry::drop field count mismatch");
  expect(rename.contains("location"), "Registry::rename should rename key");
  expect_throw([&]() { (void)reg.fields({"unknown"}); }, "Registry::fields unknown key should throw");

  const auto applied = reg.assign("ids", reg.fields("ids").transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
    if (is_series(v)) return as_series_i64(to_i64(v) + 10);
    return v;
  }));
  expect(to_i64(slot_cell(applied.fields("ids"), 0)) == 11, "Registry::set(transform) mismatch");

  reg.set("score") = reg.fields("score").transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
    if (is_series(v)) return as_series_f64(to_f64(v) * 2.0);
    return v;
  });
  expect(to_f64(slot_cell(reg.fields("score"), 0)) == 3.0, "Registry::set_ transform mismatch");

  const auto upper = reg.map([](const Slot& s) {
    return s.transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
      if (is_note(v)) {
        auto out = to_string_value(v);
        for (auto& ch : out) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        return as_note(out);
      }
      return v;
    });
  });
  expect(to_string_value(slot_cell(upper.fields("city"), 0)) == "ACCRA", "Registry::map mismatch");

  expect(reg.fields("ids").size() == 5, "Registry field size mismatch");

  const auto nullable = Registry({
      {"score", Slot({as_series_f64(1.0), pluss::series::null, as_series_f64(3.0)})},
      {"city", Slot({as_note("Accra"), as_note("Kumasi"), pluss::series::null})},
  });
  const auto score_nulls = nullable.fields({"score"}).isnull();
  expect(score_nulls.nfields() == 1, "Registry::fields should project selected fields");
  expect(to_bool(slot_cell(score_nulls.fields("score"), 1)), "Registry::fields(...).isnull should delegate to selected Slot");
  const auto all_nulls = nullable.isnull();
  expect(to_bool(slot_cell(all_nulls.fields("city"), 2)), "Registry::isnull() should apply to all fields");
  const auto filled_scores = nullable.fields({"score"}).fillnull(0.0);
  expect(to_f64(slot_cell(filled_scores.fields("score"), 1)) == 0.0, "Registry::fields(...).fillnull(double) mismatch");
  const auto filled_city = nullable.fields({"city"}).fillnull("missing");
  expect(to_string_value(slot_cell(filled_city.fields("city"), 2)) == "missing", "Registry::fields(...).fillnull(string) mismatch");
  const auto filled_scores_accessor = nullable.fields("score").fillnull(0.0);
  expect(to_f64(slot_cell(filled_scores_accessor, 1)) == 0.0,
         "Registry::fields(key).fillnull should delegate to Slot");
  const auto lowered_city = nullable.fields({"city"}).nt().lower();
  expect(to_string_value(slot_cell(lowered_city.fields("city"), 0)) == "accra",
         "Registry::fields(...).nt().lower should delegate to Slot");
  const auto dropped = nullable.fields({"score"}).dropnull();
  expect(dropped.fields("score").size() == 2, "Registry::fields(...).dropnull should delegate to selected Slot");

  const auto temporal_reg = Registry({
      {"when", Slot({as_note("2024-01-01"), pluss::series::null, as_note("2024-01-03")})},
  });
  const auto tl_reg = temporal_reg.fields({"when"}).cast({.format = "%Y-%m-%d"}).timeline();
  expect(is_timeline(slot_cell(tl_reg.fields("when"), 0)),
         "Registry::fields(...).cast(options).timeline should delegate to Slot");
  const auto years = tl_reg.fields({"when"}).tl().year();
  expect(to_i64(slot_cell(years.fields("when"), 0)) == 2024 && is_null_value(slot_cell(years.fields("when"), 1)),
         "Registry::fields(...).tl().year should preserve nullable timeline slots");

  const auto duplicate_reg = Registry({
      {"ids", Slot({as_series_i64(1), as_series_i64(1), as_series_i64(2)})},
      {"city", Slot({as_note("Accra"), as_note("Accra"), as_note("Kumasi")})},
  });
  expect(duplicate_reg.fields({"ids"}).distinct().fields("ids").size() == 2,
         "Registry::distinct(fields) should delegate to selected Slot");
  expect(duplicate_reg.fields({"city"}).freq().fields("city").size() >= 2,
         "Registry::freq(fields) should delegate to selected Slot");
  expect(to_i64(slot_cell(duplicate_reg.fields({"ids"}).ndistinct().fields("ids"), 0)) == 2,
         "Registry::ndistinct(fields) should delegate to selected Slot");
  expect(to_f64(duplicate_reg.fields("ids").sum()) == 4.0, "Slot::sum through Registry::fields mismatch");
  expect(to_f64(duplicate_reg.fields("ids").mean()) == 4.0 / 3.0, "Slot::mean through Registry::fields mismatch");
  const auto ids_as_note = duplicate_reg.fields({"ids"}).cast().note();
  expect(is_note(slot_cell(ids_as_note.fields("ids"), 0)), "Registry::cast(fields) should delegate to Slot");
  const auto ids_as_note_accessor = duplicate_reg.fields({"ids"}).cast().note();
  expect(is_note(slot_cell(ids_as_note_accessor.fields("ids"), 0)),
         "Registry::fields(...).cast().note should delegate to Slot");

  const auto axis_reg = Registry({
      {"score", Slot({as_series_f64(1.0), pluss::series::null, as_series_f64(3.0)})},
      {"city", Slot({as_note("Accra"), as_note("Kumasi"), pluss::series::null})},
      {"mixed", Slot({as_series_i64(1), as_note("x")})},
      {"all_null", Slot({pluss::series::null, pluss::series::null})},
      {"vacant", Slot({})},
  });
  expect(axis_reg.fieldaxis().series().contains("score"), "Registry::fieldaxis().series should select Series slots");
  expect(axis_reg.fieldaxis().note().contains("city"), "Registry::fieldaxis().note should select Note slots");
  expect(axis_reg.fieldaxis().mixed().contains("mixed"), "Registry::fieldaxis().mixed should select Mixed slots");
  expect(axis_reg.fieldaxis().nulls().contains("all_null"), "Registry::fieldaxis().nulls should select all-null slots");
  expect(axis_reg.fieldaxis().empty().contains("vacant"), "Registry::fieldaxis().empty should select empty slots");
  expect(axis_reg.fieldaxis().prefix("sc").contains("score"), "Registry::fieldaxis().prefix should filter by field prefix");

  const auto other = Registry({
      {"ids", Slot({as_series_i64(9)})},
      {"flag", Slot({as_series_bool(true)})},
  });
  const auto combined = reg.combine(other, "_rhs");
  expect(combined.nfields() == 5, "Registry::combine field count mismatch");
  expect(combined.contains("ids_rhs"), "Registry::combine should suffix colliding key");

  const auto with_new = reg.assign("status", Slot({as_note("ok"), as_note("ok")}));
  expect(with_new.contains("status"), "Registry::set should add new field");
  reg.set("city_copy") = city;
  expect(reg.contains("city_copy"), "Registry::set_ should add new field");

  expect(!reg.to_string().empty(), "Registry::to_string should not be empty");
  expect(!reg.to_json().empty(), "Registry::to_json should not be empty");

  std::int64_t iter_count = 0;
  for (const auto& key : reg) {
    (void)key;
    ++iter_count;
  }
  expect(iter_count == reg.nfields(), "Registry iterator mismatch");

  const auto clean = Registry({
      {"ids", ids},
      {"city", city},
  });
  const auto cat = clean.kindelize();
  expect(cat.nkeys() == 2, "Registry::kindelize key count mismatch");
  const auto from_cat = cat.scribbelize();
  expect(from_cat.nfields() == 2, "Catalog::scribbelize field count mismatch");

  const auto mixed = Registry({
      {"ids", ids},
      {"mixed", Slot({as_series_i64(7), as_note("bad")})},
  });
  expect_throw([&]() { (void)mixed.kindelize(); }, "Registry::kindelize should throw on heterogeneous slot");
}

void test_scribble_lvalue_name_ranges() {
  const auto reg = Registry({
      {"ids", Slot({as_series_i64(1), as_series_i64(2), as_series_i64(3)})},
      {"city", Slot({as_note("Accra"), as_note("Kumasi"), as_note("Tema")})},
      {"score", Slot({as_series_f64(1.5), pluss::series::null, as_series_f64(3.5)})},
  });
  const std::vector<std::string> keys{"ids", "city"};
  const auto selected = reg.fields(keys);
  expect(selected.nfields() == 2, "Registry lvalue fields should accept reusable key vectors");
  expect(reg.contains_all(keys), "Registry lvalue has_all should accept reusable key vectors");

  const std::vector<std::string> score{"score"};
  const auto filled = reg.fields(score).fillnull(0.0);
  expect(to_f64(slot_cell(filled.fields("score"), 1)) == 0.0, "Registry lvalue fillnull should delegate to Slot");

  const auto casted = reg.fields(std::vector<std::string>{"ids"}).cast().note();
  expect(is_note(slot_cell(casted.fields("ids"), 0)), "Registry lvalue cast should delegate to Slot");

  const auto axel = Axel({
      reg,
      Registry({
          {"ids", Slot({as_series_i64(10), as_series_i64(20), as_series_i64(30)})},
          {"city", Slot({as_note("Tamale"), as_note("Tema"), as_note("Accra")})},
          {"score", Slot({as_series_f64(9.0), pluss::series::null, as_series_f64(7.0)})},
      }),
  });
  const auto axel_selected = axel.fields(keys);
  expect(axel_selected.registry(0).nfields() == 2, "Axel lvalue fields should delegate to Registry");

  const auto axel_dropnull = axel.fields(score).dropnull();
  expect(axel_dropnull.registry(0).fields("score").size() == 2,
         "Axel lvalue dropnull should delegate to Registry");
}

void test_registry_loaders() {
  const auto csv_path = write_temp_csv(
      "registry_loader",
      "id,mixed,when,text\n"
      "1,10,2024-01-01T00:00:00Z,alpha\n"
      "2,hello,,beta\n"
      "3,3.5,2024-01-03T00:00:00Z,\n");

  const auto reg_csv = Registry::load_csv(csv_path.string());
  expect(reg_csv.contains("id"), "Registry::load_csv should load id");
  expect(reg_csv.contains("mixed"), "Registry::load_csv should load mixed");
  expect(reg_csv.contains("when"), "Registry::load_csv should load when");
  expect(reg_csv.contains("text"), "Registry::load_csv should load text");
  expect(reg_csv.fields("mixed").size() == 3, "Registry::load_csv should preserve field length");

  const auto& mixed0 = slot_cell(reg_csv.fields("mixed"), 0);
  const auto& mixed1 = slot_cell(reg_csv.fields("mixed"), 1);
  const auto& mixed2 = slot_cell(reg_csv.fields("mixed"), 2);
  expect(is_series(mixed0), "mixed[0] should infer as numeric Series scalar");
  expect(is_note(mixed1), "mixed[1] should infer as Note scalar");
  expect(is_series(mixed2), "mixed[2] should infer as numeric Series scalar");

  const auto& when1 = slot_cell(reg_csv.fields("when"), 1);
  expect(is_null_value(when1), "when[1] should infer as null/monostate");
  expect(is_timeline(slot_cell(reg_csv.fields("when"), 0)), "when[0] should infer as Timeline scalar");

  const auto reg_via_load = Registry::load("csv", csv_path.string());
  expect(reg_via_load.nfields() == reg_csv.nfields(), "Registry::load(csv) should match Registry::load_csv");

  pluss::loader::Config csv_cfg;
  csv_cfg.emplace("ncases", 2);
  const auto reg_cfg = Registry::load_csv(csv_path.string(), csv_cfg);
  expect(reg_cfg.fields("id").size() == 2, "Registry::load_csv(config) should honor nrows");

  const auto txt_path = write_temp_text_file(
      "registry_loader_txt",
      "txt",
      "id mixed when text\n"
      "1 10 2024-01-01T00:00:00Z alpha\n"
      "2 hello  beta\n"
      "3 3.5 2024-01-03T00:00:00Z \n");
  const auto reg_txt = Registry::load_txt(
      txt_path.string(),
      pluss::loader::config_from({
          {"txt_mode", "whitespace"},
          {"header", true},
      }));
  expect(reg_txt.contains("id"), "Registry::load_txt should load id");
  expect(reg_txt.fields("id").size() == 3, "Registry::load_txt row count mismatch");

  const auto json_path = write_temp_text_file(
      "registry_loader_json",
      "json",
      R"({"id":[1,2,3], "mixed":[10,"hello",3.5], "when":["2024-01-01T00:00:00Z",null,"2024-01-03T00:00:00Z"]})");
  const auto reg_json = Registry::load_json(json_path.string());
  expect(reg_json.contains("mixed"), "Registry::load_json should load mixed");
  expect(reg_json.fields("mixed").size() == 3, "Registry::load_json row count mismatch");
  expect(is_series(slot_cell(reg_json.fields("mixed"), 0)), "Registry::load_json mixed[0] kind mismatch");
  expect(is_note(slot_cell(reg_json.fields("mixed"), 1)), "Registry::load_json mixed[1] kind mismatch");
  expect(is_series(slot_cell(reg_json.fields("mixed"), 2)), "Registry::load_json mixed[2] kind mismatch");

  auto reg_save_json = write_temp_text_file("registry_save_json", "json", "");
  reg_csv.save_json(reg_save_json.string());
  {
    std::ifstream in(reg_save_json, std::ios::in | std::ios::binary);
    expect(in.is_open(), "Registry::save_json should create output file");
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    expect(text.find("\"_type\": \"Registry\"") != std::string::npos,
           "heterogeneous Registry::save_json should emit native Registry JSON");
  }

  const auto stream_compatible = Registry({
      {"id", Slot({as_series_i64(1), as_series_i64(2), as_series_i64(3)})},
      {"score", Slot({as_series_f64(1.0), as_series_f64(2.0), as_series_f64(3.0)})},
  });
  auto reg_json_table = write_temp_text_file("registry_save_json_table", "json", "");
  stream_compatible.save_json(reg_json_table.string());
  const auto reg_json_roundtrip = Registry::load_json(reg_json_table.string());
  expect(reg_json_roundtrip.contains("id"), "stream-compatible Registry::save_json roundtrip should preserve id field");

  auto reg_save_txt = write_temp_text_file("registry_save_txt", "txt", "");
  stream_compatible.save_txt(reg_save_txt.string(), pluss::loader::config_from({{"header", true}}));
  const auto reg_txt_roundtrip = Registry::load_txt(
      reg_save_txt.string(),
      pluss::loader::config_from({{"header", true}, {"txt_mode", "delimited"}}));
  expect(reg_txt_roundtrip.fields("id").size() == stream_compatible.fields("id").size(),
         "Registry::save_txt roundtrip row count mismatch");

  auto reg_save_as_json = write_temp_text_file("registry_save_as_json", "json", "");
  stream_compatible.save_as("json", reg_save_as_json.string(), pluss::loader::config_from({{"orient", "split"}}));
  const auto reg_save_as_roundtrip = Registry::load_json(reg_save_as_json.string());
  expect(reg_save_as_roundtrip.fields("id").size() == stream_compatible.fields("id").size(),
         "Registry::save_as(json) roundtrip row count mismatch");

  const auto hetero = Registry({
      {"mixed", Slot({as_series_i64(1), as_note("x")})},
  });
  auto hetero_json = write_temp_text_file("registry_hetero_json", "json", "");
  hetero.save_json(hetero_json.string());
  expect(std::filesystem::exists(hetero_json), "Registry::save_json should work for heterogeneous Registry");

  expect_throw(
      [&]() { (void)Registry::load_parquet("not_implemented.parquet"); },
      "Registry::load_parquet should throw on invalid parquet path");
}

void test_axel_methods() {
  const auto r0 = Registry({
      {"ids", Slot({as_series_i64(1), as_series_i64(2), as_series_i64(3)})},
      {"city", Slot({as_note("Accra"), as_note("Kumasi"), as_note("Tema")})},
  });
  const auto r1 = Registry({
      {"ids", Slot({as_series_i64(10), as_series_i64(20), as_series_i64(30)})},
      {"city", Slot({as_note("Accra"), as_note("Kumasi"), as_note("Tema")})},
  });
  const auto labels = Slot({as_note("train"), as_note("test")});
  const auto axel = Axel({r0, r1}, labels);

  expect(axel.depth() == 2, "Axel depth mismatch");
  expect(axel.size() == axel.depth(), "Axel::size should match depth");
  expect(to_i64(slot_cell(axel.dloc(-1).fields("ids"), 0)) == 10,
         "Axel::dloc(-1) should select the last registry");
  expect_pluss_error([&] { (void)axel.dloc(-3); },
                     "Axel::dloc should reject out-of-range negative indices");
  expect(axel.shape() == std::tuple<std::int64_t, std::int64_t, std::int64_t>{2, 3, 2},
         "Axel::shape should report depth and maximum state/field extents");
  const auto ragged_axel = Axel({r0, Registry({{"ids", Slot({as_series_i64(10)})}})});
  expect(ragged_axel.minfields() == 1 && ragged_axel.maxfields() == 2 &&
             ragged_axel.minstates() == 1 && ragged_axel.maxstates() == 3,
         "Axel shape bounds should account for ragged registries");
  expect_pluss_error([&] { (void)ragged_axel.nfields(); },
                     "Axel::nfields should reject differing field counts");
  expect_pluss_error([&] { (void)ragged_axel.nstates(); },
                     "Axel::nstates should reject differing state counts");
  expect(axel.labels().has_value(), "Axel labels should be present");
  expect(axel.label().has(), "Axel::label should report explicit labels");
  expect(axel.label().values().size() == 2, "Axel::label().values size mismatch");
  expect(to_i64(slot_cell(axel.loc("test").fields("ids"), 0)) == 10,
         "Axel::loc(string) should select its labeled registry");
  const auto by_label = axel.align_depth(Slot({as_note("test"), as_note("train")}));
  expect(to_i64(slot_cell(by_label.registry(0).fields("ids"), 0)) == 10,
         "Axel::align_depth should reorder registries with their labels");
  expect(to_i64(slot_cell(axel.label().sort().registry(0).fields("ids"), 0)) == 10,
         "Axel::label().sort should order registries by label");
  expect(to_i64(slot_cell(axel.sort_depth(false).registry(0).fields("ids"), 0)) == 1,
         "Axel::sort_depth(descending) should order registries by label");
  expect(!axel.label().reset().label().has(), "Axel::label().reset should remove depth labels");
  expect(to_i64(slot_cell(axel.label().range().label().values(), 1)) == 1,
         "Axel::label().range should assign positional labels");
  expect_pluss_error([&] { (void)axel.loc("missing"); },
                     "Axel::loc must report an unknown label as pluss::Error");
  expect_pluss_error([&] { (void)axel.align_depth(Slot({as_note("missing")})); },
                     "Axel::align_depth must report an unknown label as pluss::Error");
  const auto mixed_labels = axel.relabel_depth(Slot({as_note("train"), as_series_i64(7)}));
  expect(to_i64(slot_cell(mixed_labels.loc(std::int64_t{7}).fields("ids"), 0)) == 10,
         "Axel::loc(int64) should select a numeric label in a mixed label slot");
  expect(to_i64(slot_cell(mixed_labels.align_depth(Slot({as_series_i64(7), as_note("train")}))
                              .registry(0).fields("ids"), 0)) == 10,
         "Axel::align_depth should match mixed depth labels by kind and value");
  const auto day_labels = Slot({pluss::make_timeline({"2024-01-01T00:00:00Z"}),
                                pluss::make_timeline({"2024-01-02T00:00:00Z"})});
  expect(to_i64(slot_cell(axel.relabel_depth(day_labels)
                              .loc(pluss::make_timeline({"2024-01-02T00:00:00Z"}))
                              .fields("ids"), 0)) == 10,
         "Axel::loc(Timeline) should select its labeled registry");
  expect_pluss_error([&] { (void)mixed_labels.sort_depth(); },
                     "Axel::sort_depth must reject mixed labels without an ordering policy");
  expect_pluss_error([&] {
    (void)axel.relabel_depth(Slot({as_series_f64(7.5), as_series_f64(8.0)}))
        .loc(std::int64_t{7});
  }, "Axel::loc(int64) must not truncate a fractional depth label");
  expect(axel.head(1).depth() == 1, "Axel::head depth mismatch");
  expect(axel.tail(1).depth() == 1, "Axel::tail depth mismatch");
  expect(axel.slice(0, 2).depth() == 2, "Axel::slice depth mismatch");

  const auto mapped = axel.map_registries([](const Registry& reg) {
    return reg.assign("flag", Slot({as_series_bool(true), as_series_bool(false), as_series_bool(true)}));
  });
  expect(mapped.registry(0).contains("flag"), "Axel::map_registries should transform registries");
  expect(axel.has("ids"), "Axel::has should scan registries");
  expect(!axel.has("missing"), "Axel::has should return false for absent fields");

  const auto selected = axel.fields({"ids"});
  expect(selected.registry(0).nfields() == 1, "Axel::fields should project keys");
  const auto dropped = axel.drop({"city"});
  expect(!dropped.registry(0).contains("city"), "Axel::drop should delegate to Registry");
  const auto renamed = axel.rename("city", "town");
  expect(renamed.registry(0).contains("town"), "Axel::rename should delegate to Registry");

  const auto applied = axel.map_registries([](const Registry& reg) {
    if (!reg.contains("ids")) return reg;
    return reg.assign("ids", reg.fields("ids").transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
      if (is_series(v)) return as_series_i64(to_i64(v) * 2);
      return v;
    }));
  });
  expect(to_i64(slot_cell(applied.registry(0).fields("ids"), 0)) == 2, "Axel::map_registries(set) mismatch");
  const auto value_mapped = axel.map([](const pluss::scribble::SlotValue& value) {
    if (is_series(value)) return as_series_i64(to_i64(value) * 2);
    return value;
  });
  expect(to_i64(slot_cell(value_mapped.registry(0).fields("ids"), 0)) == 2,
         "Axel::map did not apply the callback to values");

  const auto nullable_axel = Axel({
      Registry({
          {"score", Slot({as_series_f64(1.0), pluss::series::null, as_series_f64(3.0)})},
          {"city", Slot({as_note("Accra"), as_note("Kumasi"), pluss::series::null})},
      }),
      Registry({
          {"score", Slot({as_series_f64(4.0), as_series_f64(5.0), pluss::series::null})},
          {"city", Slot({as_note("Tema"), pluss::series::null, as_note("Tamale")})},
      }),
  });
  const auto ax_nulls = nullable_axel.fields({"score"}).isnull();
  expect(to_bool(slot_cell(ax_nulls.registry(0).fields("score"), 1)), "Axel::fields(...).isnull should delegate to Registry");
  const auto ax_filled = nullable_axel.fields({"score"}).fillnull(0.0);
  expect(to_f64(slot_cell(ax_filled.registry(1).fields("score"), 2)) == 0.0,
         "Axel::fields(...).fillnull(double) should delegate to Registry");
  const auto ax_filled_accessor = nullable_axel.fields({"score"}).fillnull(0.0);
  expect(to_f64(slot_cell(ax_filled_accessor.registry(1).fields("score"), 2)) == 0.0,
         "Axel::fields(...).fillnull should delegate to Registry");
  const auto ax_dropnull = nullable_axel.fields({"score"}).dropnull();
  expect(ax_dropnull.registry(0).fields("score").size() == 2,
         "Axel::fields(...).dropnull should delegate to Registry");
  expect(to_f64(slot_cell(nullable_axel.fields({"score"}).ffill().registry(0).fields("score"), 1)) == 1.0,
         "Axel::ffill should fill within each registry");
  expect(to_f64(slot_cell(nullable_axel.fields({"score"}).bfill().registry(0).fields("score"), 1)) == 3.0,
         "Axel::bfill should fill within each registry");
  const auto ax_upper = nullable_axel.fields({"city"}).nt().upper();
  expect(to_string_value(slot_cell(ax_upper.registry(0).fields("city"), 0)) == "ACCRA",
         "Axel::fields(...).nt().upper should delegate to Registry");

  const auto ax_distinct = axel.fields({"city"}).distinct();
  expect(ax_distinct.registry(0).fields("city").size() == 3, "Axel::distinct(fields) should delegate to Registry");
  const auto ax_ndistinct = axel.fields({"city"}).ndistinct();
  expect(to_i64(slot_cell(ax_ndistinct.registry(0).fields("city"), 0)) == 3,
         "Axel::ndistinct(fields) should delegate to Registry");
  const auto ax_cast = axel.fields({"ids"}).cast().note();
  expect(is_note(slot_cell(ax_cast.registry(0).fields("ids"), 0)), "Axel::cast(fields) should delegate to Registry");
  const auto ax_cast_accessor = axel.fields({"ids"}).cast().note();
  expect(is_note(slot_cell(ax_cast_accessor.registry(0).fields("ids"), 0)),
         "Axel::fields(...).cast().note should delegate to Registry");
  const auto ax_fieldaxis = nullable_axel.fieldaxis().note();
  expect(ax_fieldaxis.registry(0).contains("city") && !ax_fieldaxis.registry(0).contains("score"),
         "Axel::fieldaxis().note should project per-registry note fields");

  const auto concat = axel.concat_depth(axel);
  expect(concat.depth() == 4, "Axel::concat_depth mismatch");
  expect(concat.labels().has_value(), "concat_depth should keep labels when both inputs labeled");
  expect(concat.labels()->size() == 4, "concat_depth labels size mismatch");

  const auto archive = axel.kindelize();
  expect(archive.depth() == 2, "Axel::kindelize archive depth mismatch");
  const auto back = archive.scribbelize();
  expect(back.depth() == 2, "Archive::scribbelize depth mismatch");

  expect(!axel.to_string().empty(), "Axel::to_string should not be empty");
  expect(!axel.to_json().empty(), "Axel::to_json should not be empty");

  expect_throw(
      [&]() {
        (void)Axel({r0, r1}, Slot({as_note("one_label")}));
      },
      "Axel constructor should enforce label/depth alignment");
}

void test_axel_persistence() {
  const auto first = Registry({
      {"mixed", Slot({as_series_i64(7), as_note("café"), pluss::series::null,
                       pluss::timeline::from_epoch({1'700'000'000'000'000'000LL}, {1}, "UTC"),
                       pluss::duration::nanos({-42}, {1})})},
      {"short", Slot({as_series_f64(1.5), as_series_f64(2.5)})},
  }).title("first slice").ragged(pluss::mic::Policy::Ragged{}).kinds(pluss::scribble::Policy::series_only);
  const auto second = Registry({
      {"other", Slot({as_series_bool(true), pluss::series::null})},
  });
  const auto source = Axel({first, second}, Slot({as_note("day one"), as_series_i64(2)}));
  const auto path = write_temp_text_file("axel_native_roundtrip", "plax", "");
  source.save(path.string());
  const auto restored = Axel::load(path.string());
  expect(restored.depth() == 2 && restored.minfields() == 1 && restored.maxfields() == 2,
         "Axel snapshot should preserve ragged depth and field counts");
  expect(restored.registry(0).fields("mixed").size() == 5 && restored.registry(0).fields("short").size() == 2,
         "Axel snapshot should preserve ragged field lengths");
  expect(to_i64(slot_cell(restored.registry(0).fields("mixed"), 0)) == 7 &&
             to_string_value(slot_cell(restored.registry(0).fields("mixed"), 1)) == "café" &&
             is_null_value(slot_cell(restored.registry(0).fields("mixed"), 2)) &&
             slot_cell(restored.registry(0).fields("mixed"), 3).kind() == SlotKind::Timeline &&
             slot_cell(restored.registry(0).fields("mixed"), 4).kind() == SlotKind::Duration,
         "Axel snapshot should preserve mixed cells and nulls");
  expect(restored.registry(0).title() == "first slice" && restored.registry(0).ragged().has_value() &&
             restored.registry(0).kinds().has_value(),
         "Axel snapshot should preserve registry metadata and policies");
  expect(restored.label().has() && to_i64(slot_cell(restored.label().values(), 1)) == 2 &&
             restored.loc("day one").contains("short"),
         "Axel snapshot should preserve mixed depth labels");
  expect_pluss_error([&] { (void)Axel::load("/no/such/axel.plax"); },
                     "Axel::load should report a missing file as pluss::Error");
  const auto invalid = write_temp_text_file("axel_invalid_snapshot", "plax", "invalid");
  expect_pluss_error([&] { (void)Axel::load(invalid.string()); },
                     "Axel::load should reject a non-snapshot as pluss::Error");

  std::vector<double> many(128);
  std::iota(many.begin(), many.end(), 0.0);
  std::vector<bool> valid(many.size(), true);
  valid[37] = false;
  const auto packed = Slot::from_shelf(pluss::table::Shelf(pluss::make_series(many), pluss::make_series(valid)));
  const auto labeled = Registry({{"measure", packed}})
                           .labels().set(pluss::make_note(std::vector<std::string>(many.size(), "state")));
  const auto packed_path = write_temp_text_file("axel_packed_roundtrip", "plax", "");
  Axel({labeled}).save(packed_path.string());
  const auto packed_back = Axel::load(packed_path.string()).registry(0);
  expect(packed_back.fields("measure").kind() == SlotKind::Series && packed_back.fields("measure").size() == 128 &&
             is_null_value(slot_cell(packed_back.fields("measure"), 37)) &&
             to_f64(slot_cell(packed_back.fields("measure"), 38)) == 38.0 &&
             packed_back.labels().has(),
         "Axel snapshot should round-trip a packed column, its validity mask, and state labels");

  std::vector<pluss::scribble::SlotValue> mixed_cells;
  mixed_cells.reserve(96);
  for (int i = 0; i < 96; ++i) {
    if (i % 3 == 0) mixed_cells.emplace_back(as_series_i64(i));
    else if (i % 3 == 1) mixed_cells.emplace_back(as_note("entry" + std::to_string(i)));
    else mixed_cells.emplace_back(pluss::series::null);
  }
  const auto grouped = Slot(std::move(mixed_cells));
  expect(pluss::scribble::detail::slot_packed_view(grouped).has_value(),
         "large mixed Slot should retain grouped storage before persistence");
  const auto grouped_path = write_temp_text_file("axel_grouped_roundtrip", "plax", "");
  Axel({Registry({{"mixed", grouped}})}).save(grouped_path.string());
  const auto grouped_back = Axel::load(grouped_path.string()).registry(0).fields("mixed");
  expect(pluss::scribble::detail::slot_packed_view(grouped_back).has_value() && grouped_back.size() == 96 &&
             to_i64(slot_cell(grouped_back, 3)) == 3 &&
             to_string_value(slot_cell(grouped_back, 4)) == "entry4" &&
             is_null_value(slot_cell(grouped_back, 5)),
         "Axel snapshot should keep large mixed Slots grouped through save and load");
}

} // namespace

void test_slot_kind_policy() {
  namespace P = pluss::scribble::Policy;
  const auto f = [](double v) { return pluss::scribble::SlotValue(pluss::make_series(v)); };
  const auto nt = [](const char* s) { return pluss::scribble::SlotValue(pluss::make_note(s)); };
  const pluss::scribble::SlotValue null = pluss::series::null;
  const auto mixed = Slot({f(4.0), nt("x"), f(1.0), null, f(9.0), nt("y")});
  const auto& only = P::series_only;

  // Strict by default: a mixed Slot refuses numeric work.
  expect_pluss_error([&] { (void)mixed.sum(); }, "mixed sum must throw without a policy");
  expect_pluss_error([&] { (void)mixed.sum(P::Kinds{}); }, "explicit Strict behaves as no policy");
  expect_pluss_error([&] { (void)mixed.cumsum(); }, "mixed cumsum must throw without a policy");

  // Reductions use the chosen cells only.
  expect(mixed.sum(only).to_dbl() == 14.0, "series_only sum");
  expect(std::abs(mixed.mean(only).to_dbl() - 14.0 / 3.0) < 1e-12, "series_only mean skips nulls and text");
  expect(mixed.count(true, only).to_int() == 3, "series_only count");
  expect(mixed.min(only).to_dbl() == 1.0 && mixed.max(only).to_dbl() == 9.0, "series_only min/max");
  expect(mixed.csmin(only).to_int() == 2 && mixed.csmax(only).to_int() == 4, "csmin/csmax report Slot positions");
  expect(mixed.min(P::Kinds{P::Mixed::Only, SlotKind::Note}).to_str() == "x", "Only Note min");
  expect_pluss_error([&] { (void)mixed.sum(P::by_kind); }, "ByKind is rejected for reductions");

  // Value transforms: Natural keeps other cells in place.
  const auto cum = mixed.cumsum(true, only);
  expect(cum.size() == 6 && to_f64(slot_cell(cum, 0)) == 4.0 && to_f64(slot_cell(cum, 2)) == 5.0 && to_f64(slot_cell(cum, 4)) == 14.0,
         "series_only cumsum accumulates across number cells");
  expect(to_string_value(slot_cell(cum, 1)) == "x" && to_string_value(slot_cell(cum, 5)) == "y", "cumsum keeps text in place");
  expect(is_null_value(slot_cell(cum, 3)), "cumsum keeps the null cell null");
  const auto nulled = mixed.mul(2.0, P::Kinds{P::Mixed::Only, SlotKind::Series, {}, P::Others::Null});
  expect(to_f64(slot_cell(nulled, 4)) == 18.0 && is_null_value(slot_cell(nulled, 1)), "Others::Null blanks text cells");
  const auto dropped = mixed.mul(2.0, P::Kinds{P::Mixed::Only, SlotKind::Series, {}, P::Others::Drop});
  expect(dropped.size() == 4 && to_f64(slot_cell(dropped, 0)) == 8.0, "Others::Drop keeps only the chosen cells");

  // Measurements: Natural gives null; Keep has no meaning.
  const auto ranks = mixed.rank(pluss::table::RankTieRule::Average, pluss::table::RankNullRule::Keep, true,
                                false, only);
  expect(to_f64(slot_cell(ranks, 0)) == 2.0 && to_f64(slot_cell(ranks, 2)) == 1.0 && to_f64(slot_cell(ranks, 4)) == 3.0,
         "series_only rank");
  expect(is_null_value(slot_cell(ranks, 1)) && is_null_value(slot_cell(ranks, 5)), "rank gives text cells null");
  expect_pluss_error([&] { (void)mixed.gt(3.0, P::Kinds{P::Mixed::Only, SlotKind::Series, {}, P::Others::Keep}); },
                     "Keep is rejected for measurements");
  const auto big = mixed.gt(3.0, only);
  expect(to_bool(slot_cell(big, 0)) && !to_bool(slot_cell(big, 2)) && is_null_value(slot_cell(big, 1)), "series_only gt");

  // Ordering: Only sorts the chosen kind, others follow; ByKind sorts each kind.
  const auto up = mixed.sort(true, true, only);
  expect(to_f64(slot_cell(up, 0)) == 1.0 && to_f64(slot_cell(up, 1)) == 4.0 && to_f64(slot_cell(up, 2)) == 9.0 && is_null_value(slot_cell(up, 3)),
         "series_only sort orders numbers, nulls after");
  expect(to_string_value(slot_cell(up, 4)) == "x" && to_string_value(slot_cell(up, 5)) == "y", "others follow in original order");
  const auto byk = Slot({nt("pear"), f(3.0), nt("apple"), f(2.0)}).sort(true, true, P::by_kind);
  expect(to_f64(slot_cell(byk, 0)) == 2.0 && to_f64(slot_cell(byk, 1)) == 3.0 && to_string_value(slot_cell(byk, 2)) == "apple" &&
             to_string_value(slot_cell(byk, 3)) == "pear",
         "by_kind sort: Series first, then Note, each ordered");
  const auto notes_first = Slot({nt("pear"), f(3.0), nt("apple")})
                               .sort(true, true, P::Kinds{P::Mixed::ByKind, SlotKind::Series, {SlotKind::Note}});
  expect(to_string_value(slot_cell(notes_first, 0)) == "apple" && to_f64(slot_cell(notes_first, 2)) == 3.0,
         "by_kind order puts Note first when asked");
  const auto best = mixed.top(2, only);
  expect(best.size() == 2 && to_f64(slot_cell(best, 0)) == 9.0 && to_f64(slot_cell(best, 1)) == 4.0, "series_only top");
  const auto dup = Slot({f(1.0), nt("a"), f(1.0), nt("a"), nt("b")})
                       .duplicated(true, false, P::by_kind);
  expect(!to_bool(slot_cell(dup, 0)) && to_bool(slot_cell(dup, 2)) && !to_bool(slot_cell(dup, 1)) && to_bool(slot_cell(dup, 3)) &&
             !to_bool(slot_cell(dup, 4)),
         "by_kind duplicated within each kind");

  // Binary with a Slot: both chosen kind -> compute; chosen facing other -> null.
  const auto other = Slot({f(1.0), f(1.0), nt("z"), f(1.0), f(1.0), f(1.0)});
  const auto sum2 = mixed.add(other, only);
  expect(to_f64(slot_cell(sum2, 0)) == 5.0 && to_f64(slot_cell(sum2, 4)) == 10.0, "series_only add(Slot)");
  expect(to_string_value(slot_cell(sum2, 1)) == "x" && is_null_value(slot_cell(sum2, 2)), "text passes, number+text null");
  expect_pluss_error([&] { (void)mixed.add(Slot({f(1.0)}), only); }, "add(Slot) needs equal lengths");

  // Equality on a mixed Slot needs no policy.
  const auto e = mixed.eq(4.0);
  expect(to_bool(slot_cell(e, 0)) && !to_bool(slot_cell(e, 1)) && !to_bool(slot_cell(e, 2)) && is_null_value(slot_cell(e, 3)),
         "mixed eq(number): other kinds are not equal, null stays null");
  const auto n = mixed.ne("x");
  expect(!to_bool(slot_cell(n, 1)) && to_bool(slot_cell(n, 0)) && to_bool(slot_cell(n, 5)), "mixed ne(text)");
  const auto pairwise = mixed.eq(Slot({f(4.0), nt("x"), nt("1"), null, f(8.0), f(1.0)}));
  expect(to_bool(slot_cell(pairwise, 0)) && to_bool(slot_cell(pairwise, 1)) && !to_bool(slot_cell(pairwise, 2)) &&
             is_null_value(slot_cell(pairwise, 3)) && !to_bool(slot_cell(pairwise, 4)) && !to_bool(slot_cell(pairwise, 5)),
         "mixed eq(Slot) compares cell by cell, kinds must match");

  // A homogeneous numeric Slot gives the same results with or without a policy.
  const auto plain = Slot({f(3.0), null, f(1.0), f(2.0)});
  expect(plain.sum(only).to_dbl() == plain.sum().to_dbl(), "policy is a no-op on a numeric Slot");
  const auto a = plain.cumsum(true, only);
  const auto b = plain.cumsum();
  for (std::int64_t i = 0; i < a.size(); ++i)
    expect(is_null_value(slot_cell(a, i)) == is_null_value(slot_cell(b, i)) &&
               (is_null_value(slot_cell(a, i)) || to_f64(slot_cell(a, i)) == to_f64(slot_cell(b, i))),
           "cumsum with policy matches plain cumsum");

  // No cells of the chosen kind: transforms pass through; reductions follow Shelf.
  const auto words = Slot({nt("a"), nt("b")});
  const auto same = words.abs(only);
  expect(to_string_value(slot_cell(same, 0)) == "a" && to_string_value(slot_cell(same, 1)) == "b",
         "abs on text only passes cells through");
  expect_pluss_error([&] { (void)words.sum(only); }, "sum with no number cells follows Shelf");
  expect(is_null_value(slot_cell(Slot({null, null}).abs(), 0)), "all-null Slot abs gives null like an all-null Shelf");
  expect_pluss_error([&] { (void)mixed.sum(P::Kinds{P::Mixed::Only, SlotKind::Mixed}); },
                     "Only needs a real kind");
}

void test_slot_shelf_view_cache() {
  // A Slot built from a Shelf keeps that Shelf as its view; changing a Shelf
  // handed out by tabelize() in place must not change the Slot, and push_ must
  // drop the stale view.
  std::vector<double> xs(40, 1.0);
  std::vector<bool> keep(40, true);
  keep[3] = false;
  const auto source = pluss::table::Shelf(pluss::make_series(xs), pluss::make_series(keep));
  auto slot = Slot::from_shelf(source);
  expect(slot.nnull() == 1, "Slot from a masked Shelf keeps its null");
  auto view = slot.tabelize();
  view.fillnull_(5.0);
  expect(slot.nnull() == 1 && is_null_value(slot_cell(slot, 3)), "fillnull_ on a handed-out Shelf leaves the Slot");
  auto grown = slot;
  grown.push_(pluss::make_series(2.0));
  expect(grown.size() == 41 && slot.size() == 40, "push_ copies before changing a shared Slot");
  expect(grown.tabelize().size() == 41, "push_ drops the cached Shelf view");
  expect(to_f64(slot_cell(grown, 40)) == 2.0 && grown.sum().to_dbl() == 41.0, "pushed cell is used by later reductions");

  // The per-kind split of a mixed Slot is cached; push_ must drop it, and a copy
  // that grows must not change the original's buffers.
  std::vector<pluss::scribble::SlotValue> cells;
  for (int i = 0; i < 40; ++i)
    cells.push_back(i % 4 == 0 ? pluss::scribble::SlotValue(pluss::make_note("x")) : pluss::scribble::SlotValue(pluss::make_series(1.0)));
  auto mixed = Slot(std::move(cells));
  namespace P = pluss::scribble::Policy;
  expect(mixed.sum(P::series_only).to_dbl() == 30.0, "mixed sum before push");
  auto bigger = mixed;
  bigger.push_(pluss::make_series(10.0));
  expect(bigger.sum(P::series_only).to_dbl() == 40.0, "push_ drops the cached kind split");
  expect(mixed.sum(P::series_only).to_dbl() == 30.0 && mixed.size() == 40, "the original keeps its cells");
  const auto doubled = mixed.mul(2.0, P::series_only);
  expect(to_string_value(slot_cell(doubled, 0)) == "x" && to_f64(slot_cell(doubled, 1)) == 2.0 && to_f64(slot_cell(mixed, 1)) == 1.0,
         "write-back shares untouched buffers without changing the source");
}

// SlotValue is the one public cell: a Pluss value (Series, Note, Timeline, Duration) or pluss::series::null, read with
// named, checked methods; wrong reads raise pluss::Error. Slot has no indexed access (as Shelf, Stream). A whole Pluss
// column converts to a Slot as it does to a Shelf or a Stream.
void test_slot_value_cells() {
  using pluss::scribble::SlotValue;
  using pluss::codem::ScalarType;
  const Slot cells({as_series_f64(1.5), as_series_i64(7), as_series_bool(true), as_note("two"), pluss::series::null,
                    pluss::make_timeline({"2024-01-01T00:00:00Z"})});
  expect(cells.size() == 6 && cells.ptype() == "Mixed", "SlotValue cells: one per value; mixed kinds are Mixed");
  const auto pick = [&](std::int64_t i) { return cells.slice(i, i + 1).value(); };
  expect(pick(0).as_series().scalar_type() == ScalarType::Float64 && pick(0).to_dbl() == 1.5, "a Float64 cell");
  expect(pick(1).as_series().scalar_type() == ScalarType::Int64 && pick(1).to_int() == 7, "an Int64 cell");
  expect(pick(2).as_series().scalar_type() == ScalarType::Bool, "a Bool cell");
  expect(pick(3).kind() == SlotKind::Note && pick(3).to_str() == "two", "a Note cell");
  expect(pick(4).is_null() && pick(4).defined(), "pluss::series::null is a null cell");
  expect(pick(5).kind() == SlotKind::Timeline, "a Timeline cell");
  expect(!SlotValue{}.defined(), "a default SlotValue is undefined, not null");

  expect_pluss_error([&] { (void)pick(3).as_series(); }, "a wrong-kind read raises pluss::Error");
  expect_pluss_error([&] { (void)pick(4).to_dbl(); }, "reading a null raises pluss::Error");
  expect_pluss_error([&] { (void)cells.value(); }, "value() on a longer Slot raises pluss::Error");
  expect_pluss_error([&] { (void)Slot({SlotValue{}}); }, "an undefined cell is refused");

  // A whole column converts implicitly, as to a Shelf or a Stream; a null is part of the slot's ptype.
  const Slot column = pluss::make_series(std::vector<double>{1, 2, 3});
  expect(column.size() == 3 && column.ptype() == "Series", "a Series column is a Series Slot");
  // A null is a missing value within one kind: a Series slot with a null is a Series slot, and still a Stream.
  const Slot gappy({as_series_f64(1), pluss::series::null, as_series_f64(3)});
  expect(gappy.ptype() == "Series" && gappy.kindelize().size() == 3 && gappy.kindelize().nnull() == 1,
         "one kind with nulls is that kind");

  // Callbacks receive and return SlotValue.
  const auto doubled = Slot({as_series_f64(1), as_series_f64(2), pluss::series::null}).map([](const SlotValue& v) -> SlotValue {
    return pluss::make_series(std::vector<double>{v.to_dbl() * 2}, {1});
  });
  expect(doubled.slice(1, 2).value().to_dbl() == 4.0 && doubled.slice(2, 3).value().is_null(), "map gives and takes SlotValue");
  const auto kept = cells.filter([](const SlotValue& v) { return !v.is_null() && v.kind() == SlotKind::Series; });
  expect(kept.size() == 3, "filter's predicate reads SlotValue");

  // A rank-0 Duration fill (pluss::duration::nanos(0)) is one cell like any other.
  const auto filled = Slot({pluss::duration::nanos(std::vector<std::int64_t>{5}), pluss::series::null}).fillnull(pluss::duration::nanos(0));
  expect(filled.tabelize().size() == 2 && filled.slice(1, 2).value().kind() == SlotKind::Duration,
         "a scalar Duration fill becomes a one-value cell");

  // Registry and Catalog take Pluss columns directly, as DataFrame does.
  const pluss::scribble::Registry rg({{"ages", pluss::make_series({23, 45, 24})}, {"names", pluss::make_note({"Ama", "Kofi"})}});
  expect(rg.fields("ages").size() == 3 && rg.fields("names").size() == 2, "Registry from Pluss columns");
  const pluss::kindle::Catalog ct({{"ages", pluss::make_series({23, 45, 24})}, {"names", pluss::make_note({"Ama", "Kofi"})}});
  expect(ct.keys("ages").size() == 3 && ct.keys("names").size() == 2, "Catalog from Pluss columns");
}

// Slot::mix: plain C++ values become Pluss cells (numbers keep their dtype; ISO dates and date-times are Timeline,
// ISO durations Duration, other text Note); Pluss values and pluss::series::null pass through.
void test_slot_mix() {
  using pluss::codem::ScalarType;
  const auto slot = Slot::mix({"kofi", "2025-11-11", 2.34, "Claude", std::int64_t{7}, true, 1.5f, "PT1H30M",
                               "2025-11-11T08:30:00Z", "2025", pluss::series::null, pluss::make_note({"given"})});
  const auto pick = [&](std::int64_t i) { return slot.slice(i, i + 1).value(); };
  expect(slot.size() == 12 && slot.ptype() == "Mixed", "mix: one cell per value, mixed kinds");
  expect(pick(0).kind() == SlotKind::Note && pick(0).to_str() == "kofi", "mix: text is a Note");
  expect(pick(1).kind() == SlotKind::Timeline, "mix: an ISO date is a Timeline");
  expect(pick(2).as_series().scalar_type() == ScalarType::Float64 && pick(2).to_dbl() == 2.34, "mix: a double is Float64");
  expect(pick(4).as_series().scalar_type() == ScalarType::Int64 && pick(4).to_int() == 7, "mix: an int64 is Int64");
  expect(pick(5).as_series().scalar_type() == ScalarType::Bool, "mix: a bool is Bool");
  expect(pick(6).as_series().scalar_type() == ScalarType::Float32, "mix: a float is Float32");
  expect(pick(7).kind() == SlotKind::Duration &&
             pick(7).as_duration().host()[0] == pluss::duration::make("PT1H30M").host()[0],
         "mix: an ISO duration is a Duration");
  expect(pick(8).kind() == SlotKind::Timeline, "mix: an ISO date-time is a Timeline");
  expect(pick(9).kind() == SlotKind::Note, "mix: a bare year stays text");
  expect(pick(10).is_null(), "mix: pluss::series::null is a null cell");
  expect(pick(11).kind() == SlotKind::Note && pick(11).to_str() == "given", "mix: a Pluss value passes through");
  // A one-kind mix is that kind's Slot; it goes straight into a Registry.
  expect(Slot::mix({1, 2, 3}).ptype() == "Series", "mix: one kind is that kind");
  const pluss::scribble::Registry rg({{"items", Slot::mix({"kofi", "2025-11-11", 2.34, "Claude"})}});
  expect(rg.fields("items").size() == 4, "mix: a Registry field");
  expect_pluss_error([&] { (void)Slot::mix({"2025-13-45"}); }, "mix: an ISO-shaped but invalid date raises");
}

void test_slot_kind_policy_accessors() {
  namespace P = pluss::scribble::Policy;
  const auto f = [](double v) { return pluss::scribble::SlotValue(pluss::make_series(v)); };
  const auto nt = [](const char* s) { return pluss::scribble::SlotValue(pluss::make_note(s)); };
  const pluss::scribble::SlotValue null = pluss::series::null;
  const auto mixed = Slot({nt("Pear"), f(3.0), nt("apple,fig"), null, f(5.0)});

  // nt(): text transforms keep other cells; text measurements give them null.
  expect_pluss_error([&] { (void)mixed.nt().upper(); }, "nt() on a mixed Slot stays strict");
  const auto up = mixed.nt(P::note_only).upper();
  expect(to_string_value(slot_cell(up, 0)) == "PEAR" && to_f64(slot_cell(up, 1)) == 3.0 && is_null_value(slot_cell(up, 3)),
         "nt(note_only).upper keeps number cells");
  const auto len = mixed.nt(P::note_only).length();
  expect(to_i64(slot_cell(len, 0)) == 4 && is_null_value(slot_cell(len, 1)) && is_null_value(slot_cell(len, 4)),
         "nt(note_only).length gives number cells null");
  expect_pluss_error([&] { (void)mixed.nt(P::series_only); }, "nt() needs a choice naming Note cells");
  const auto parts = mixed.nt(P::note_only).split(",");
  expect(!parts.fields().empty(), "nt(note_only).split gives fields");
  const auto first = parts.fields(parts.fields().front());
  expect(first.size() == mixed.size() && is_null_value(slot_cell(first, 1)), "split rows of number cells are null");

  // tl(): time cells only.
  const auto when = Slot({pluss::scribble::SlotValue(pluss::make_timeline({"2024-03-05T00:00:00Z"})), f(1.0),
                          pluss::scribble::SlotValue(pluss::make_timeline({"2021-07-01T00:00:00Z"}))});
  const auto years = when.tl(P::timeline_only).year();
  expect(to_i64(slot_cell(years, 0)) == 2024 && is_null_value(slot_cell(years, 1)) && to_i64(slot_cell(years, 2)) == 2021,
         "tl(timeline_only).year");

  // ts(): numbers only, other cells keep their place.
  const auto steps = Slot({f(1.0), nt("gap"), f(4.0), f(9.0)}).ts(P::series_only).diff();
  expect(is_null_value(slot_cell(steps, 0)) && to_string_value(slot_cell(steps, 1)) == "gap" && to_f64(slot_cell(steps, 2)) == 3.0 &&
             to_f64(slot_cell(steps, 3)) == 5.0,
         "ts(series_only).diff runs across the number cells");

  // Text comparisons and between with Slot bounds.
  const auto early = mixed.lt("Q", P::note_only);  // byte order: "Pear" < "Q" < "apple,fig"
  expect(to_bool(slot_cell(early, 0)) && !to_bool(slot_cell(early, 2)) && is_null_value(slot_cell(early, 1)), "lt(text, note_only)");
  const auto inside = Slot({f(2.0), nt("x"), f(9.0)})
                          .between(Slot({f(1.0), f(0.0), f(1.0)}), Slot({f(5.0), f(5.0), f(5.0)}), true, P::series_only);
  expect(to_bool(slot_cell(inside, 0)) && is_null_value(slot_cell(inside, 1)) && !to_bool(slot_cell(inside, 2)), "between(Slot, Slot)");

  // Logic on Bool cells mixed with text.
  const auto b = [](bool v) { return pluss::scribble::SlotValue(pluss::make_series(std::vector<bool>{v})); };
  const auto both = Slot({b(true), nt("n/a"), b(false)}).land(Slot({b(true), b(true), b(true)}), P::series_only);
  expect(to_bool(slot_cell(both, 0)) && is_null_value(slot_cell(both, 1)) && !to_bool(slot_cell(both, 2)), "land(series_only)");

  // describe, group, mode by kind.
  expect(mixed.describe(false, P::series_only).size() > 0, "describe(series_only)");
  const auto totals = mixed.group({}, P::series_only).by(Slot({nt("a"), nt("a"), nt("b"), nt("a"), nt("a")})).sum();
  expect(!totals.fields().empty(), "group(series_only) takes the key at the same cells");
  const auto modes = Slot({f(2.0), nt("x"), f(2.0), nt("x"), nt("y")}).mode(true, P::by_kind);
  expect(modes.size() == 2 && to_f64(slot_cell(modes, 0)) == 2.0 && to_string_value(slot_cell(modes, 1)) == "x", "mode(by_kind)");
  expect_pluss_error([&] { (void)modes.mode(false, P::by_kind); }, "mode by_kind needs drop_nulls");
}

int main() {
  ::setenv("PLUSS_ERROR_NATIVE_TRACE", "0", 0);
  try {
    test_row_selection_1d_parity();
    test_shared_1d_semantic_matrix();
    test_paired_statistics_1d_parity();
    test_1d_callback_shape_contracts();
    test_remaining_1d_surface();
    test_2d_numeric_delegation();
    test_bucketize_1d_parity();
    test_window_1d_parity();
    test_slot_methods();
    test_slot_kind_policy();
    test_slot_shelf_view_cache();
    test_slot_kind_policy_accessors();
    test_slot_value_cells();
    test_slot_mix();
    test_registry_methods();
    test_scribble_lvalue_name_ranges();
    test_registry_loaders();
    test_axel_methods();
    test_axel_persistence();
  } catch (const std::exception& e) {
    std::cerr << "[scribble_model_tests] failure: " << e.what() << "\n";
    return 1;
  }

  std::cout << "[scribble_model_tests] all checks passed\n";
  return 0;
}
