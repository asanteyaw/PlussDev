#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "pluss/pluss.h"
#include "pluss/tils.h"
#include "common/ObservationDomain.h"
#include "common/AlignmentPolicy.h"

namespace {

// Tests that read a ragged Catalog as one table opt in to padding (it is not a default).
const pluss::kindle::TabelizePolicy kPadded{.align = pluss::kindle::Align::Outer};

using pluss::kindle::Catalog;
using pluss::kindle::CatalogReduceOptions;
using pluss::kindle::Axis;
using pluss::kindle::Stream;
using pluss::kindle::StreamKind;
using pluss::table::DataFrame;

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

template <class Fn>
void expect_no_throw(Fn&& fn, std::string_view msg) {
  try {
    fn();
  } catch (const std::exception& e) {
    fail(std::string(msg) + ": " + e.what());
  } catch (...) {
    fail(std::string(msg) + ": unknown exception");
  }
}

std::filesystem::path project_root() {
  return std::filesystem::path(PLUSSMIC_SOURCE_DIR);
}

std::filesystem::path data_file(std::string_view name) {
  return project_root() / "data" / std::string(name);
}

std::filesystem::path temp_csv_path(std::string_view stem) {
  const auto dir = std::filesystem::temp_directory_path() / "plussmic_kindle_tests";
  std::filesystem::create_directories(dir);
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  return dir / (std::string(stem) + "_" + std::to_string(stamp) + ".csv");
}

pluss::Series bool_mask(std::initializer_list<bool> values) {
  const auto n = static_cast<std::int64_t>(values.size());
  auto out = pluss::series::zeros({n}, pluss::codem::ScalarType::Bool);
  auto* p = reinterpret_cast<bool*>(out.raw_data());
  std::int64_t i = 0;
  for (const bool v : values) p[i++] = v;
  return out;
}

double scalar_stream_to_double(const Stream& s) {
  expect(s.kind() == StreamKind::Series, "scalar_stream_to_double expects Series stream");
  const auto values = s.as_series().to(pluss::codem::ScalarType::Float64).host<double>();
  expect(values.size() == 1, "scalar stream must contain one value");
  return values[0];
}

double scalar_stream_to_double(const pluss::kindle::StreamValue& s) {
  return s.to_dbl();
}

DataFrame make_base_frame() {
  const std::array<std::int64_t, 1> shape{5};
  const auto ids = pluss::make_series(std::vector<std::int64_t>{3, 1, 2, 5, 4}, {5});
  const auto metric = pluss::make_series(std::vector<double>{10.0, 20.0, 30.0, 40.0, 50.0}, {5});
  const auto metric_mask = bool_mask({true, false, true, true, false});
  const auto city = pluss::make_note(std::vector<std::string>{"Accra", "Kumasi", "Accra", "Tema", "Kumasi"}, shape);
  const auto text = pluss::make_note(
      std::vector<std::string>{"Heavy Rain", "Clear day", "Fog near school", "Heavy rain near mall", "storm warning"},
      shape);
  const auto timeline = pluss::make_timeline({
      "2024-01-01T00:00:00Z",
      "2024-01-02T00:00:00Z",
      "2024-01-03T00:00:00Z",
      "2024-01-04T00:00:00Z",
      "2024-01-05T00:00:00Z",
  });
  const auto indexed_timeline = pluss::make_timeline({
      "2024-01-01T00:00:00Z",
      "2024-01-02T00:00:00Z",
      "2024-01-03T00:00:00Z",
      "2024-01-04T00:00:00Z",
      "2024-01-05T00:00:00Z",
  });
  const auto cases = pluss::table::Shelf(
      pluss::make_note(std::vector<std::string>{"cs_0", "cs_1", "cs_2", "cs_3", "cs_4"}, shape));

  return DataFrame({
                       {"id", pluss::table::Shelf(ids)},
                       {"metric", pluss::table::Shelf(metric, metric_mask)},
                       {"city", pluss::table::Shelf(city)},
                       {"text", pluss::table::Shelf(text)},
                       {"timestamp", pluss::table::Shelf(timeline)},
                       {"time_index", pluss::table::Shelf(indexed_timeline)},
                   },
                   cases);
}

Catalog make_base_catalog() {
  return make_base_frame().kindelize();
}

Stream labeled_series(std::vector<double> values, std::vector<std::string> labels) {
  const auto n = static_cast<std::int64_t>(values.size());
  expect(static_cast<std::int64_t>(labels.size()) == n, "labeled_series label size mismatch");
  const std::array<std::int64_t, 1> shape{n};
  auto label = pluss::table::Shelf(pluss::make_note(std::move(labels), shape));
  return Stream(pluss::make_series(std::move(values), {n}), std::nullopt, std::move(label));
}

Stream labeled_note(std::vector<std::string> values, std::vector<std::string> labels) {
  const auto n = static_cast<std::int64_t>(values.size());
  expect(static_cast<std::int64_t>(labels.size()) == n, "labeled_note label size mismatch");
  const std::array<std::int64_t, 1> shape{n};
  auto label = pluss::table::Shelf(pluss::make_note(std::move(labels), shape));
  return Stream(pluss::make_note(std::move(values), shape), std::nullopt, std::move(label));
}

std::vector<std::string> note_values(const pluss::Note& note) {
  std::vector<std::string> out;
  out.reserve(static_cast<std::size_t>(note.numel()));
  for (std::int64_t i = 0; i < note.numel(); ++i) {
    out.emplace_back(note.at(i));
  }
  return out;
}

void test_stream_methods() {
  const auto catalog = make_base_catalog();
  auto metric = catalog.keys("metric");

  expect(metric.defined(), "metric stream should be defined");
  expect(metric.kind() == StreamKind::Series, "metric should be Series stream");
  expect(metric.size() == 5, "metric stream size mismatch");
  expect(metric.nnull() == 2, "Stream::nnull should count masked nulls");
  expect(metric.nnan() == 0 && metric.nposinf() == 0 && metric.nneginf() == 0,
         "finite Stream should have zero nonfinite counts");
  expect(!metric.empty(), "metric stream should not be empty");
  expect(metric.shape() == std::make_pair<std::int64_t, std::int64_t>(5, 1),
         "metric stream shape should be (size, 1)");
  expect(metric.ptype() == "Series", "metric stream ptype mismatch");
  expect(metric.has_label(), "metric should carry cases after kindelize");
  expect(pluss::kindle::detail::has_mask(metric), "metric should carry validity mask");

  metric = metric.with_meta("source", "test");
  expect(metric.meta("source").value_or("") == "test", "meta write/read mismatch");
  metric = metric.drop_meta("source");
  expect(!metric.meta("source").has_value(), "meta should be removed");

  const auto filled = metric.fillnull(0.0);
  expect(!pluss::kindle::detail::has_mask(filled), "fillnull should clear validity mask");
  expect(filled.as_series().host<double>() == std::vector<double>({10.0, 0.0, 30.0, 40.0, 0.0}),
         "Stream::fillnull(double) should preserve valid values and replace only null rows");
  const auto dropped = metric.dropnull();
  expect(dropped.size() == 3, "dropnull should keep only valid rows");
  const auto taken = metric.take(std::vector<std::int64_t>{0, 2, 4});
  expect(taken.size() == 3, "take size mismatch");
  const auto picked = Stream::select(
      {pluss::table::Shelf(bool_mask({true, false, true}))},
      {labeled_series({10.0, 20.0, 30.0}, {"r0", "r1", "r2"})},
      labeled_series({1.0, 2.0, 3.0}, {"l0", "l1", "l2"}));
  expect(picked.as_series().host<double>() == std::vector<double>({10.0, 2.0, 30.0}),
         "Stream::select should choose row-wise payload values");
  expect(note_values(picked.label()->cast().note().as_note()) == std::vector<std::string>({"r0", "l1", "r2"}),
         "Stream::select should choose row-wise labels");

  const auto mask = (filled > 15.0).as_series();
  expect(filled.gt(15.0).as_series().host<bool>() == mask.host<bool>() &&
             filled.eq(filled).as_series().host<bool>() ==
                 filled.to_shelf().eq(filled.to_shelf()).as_series().host<bool>() &&
             filled.between(5.0, 35.0).as_series().host<bool>() ==
                 filled.to_shelf().between(5.0, 35.0).as_series().host<bool>(),
         "Stream named comparisons should match Shelf and comparison operators");
  expect(filled.gt(15.0).has_label(), "Stream comparison flags should keep case labels");
  const Stream text_values(pluss::make_note({"alpha", "beta"}));
  expect(text_values.eq(std::string_view{"beta"}).as_series().host<bool>() ==
             std::vector<bool>({false, true}),
         "Stream named text comparison should delegate to Shelf");
  expect_pluss_error([&] { (void)filled.eq(Stream(pluss::make_note({"one"}))); },
                     "Stream comparison should reject unlike payload kinds");
  const auto filtered = filled.filter(mask);
  expect(filtered.size() == 2, "filter result size mismatch");
  const auto ordered = labeled_series({3.0, 1.0, 2.0}, {"c", "a", "b"}).arrange();
  expect(ordered.as_series().host<double>() == std::vector<double>({1.0, 2.0, 3.0}) &&
             ordered.has_label() &&
             note_values(ordered.label()->as_note()) == std::vector<std::string>({"a", "b", "c"}),
         "Stream::arrange should move case labels with values");
  const auto extended = ordered.append(labeled_series({4.0}, {"d"}));
  expect(extended.size() == 4 && extended.has_label() &&
             note_values(extended.label()->as_note())[3] == "d",
         "Stream::append should retain appended case labels");
  expect(metric.ffill(1).to_shelf().as_series().host<double>()[1] == 10.0 &&
             metric.bfill(1).to_shelf().as_series().host<double>()[1] == 30.0 &&
             metric.shift(1).nnull() == 2,
         "Stream row operations should retain null and label contracts");

  const auto math_out = ((filled + 3.0) * 2.0) / 2.0;
  expect(math_out.size() == 5, "stream arithmetic size mismatch");
  const auto named_add = filled.add(3.0);
  expect(named_add.as_series().host<double>() == (filled + 3.0).as_series().host<double>(),
         "Stream::add should match arithmetic and return a Stream");
  const auto pair_add = filled.add(filled);
  expect(pair_add.as_series().host<double>()[0] == 20.0,
         "Stream::add(Stream) should wrap the Shelf result as Stream");
  const auto running = metric.cumsum();
  expect(running.size() == metric.size() && running.nnull() == metric.nnull(),
         "Stream::cumsum should retain length and null positions");
  expect(running.as_series().host<double>()[2] == 40.0,
         "Stream::cumsum should use Shelf cumulative semantics");
  expect(metric.cumsum(false).nnull() == 4,
         "Stream::cumsum(false) should null all positions after the first null");
  const Stream bool_stream(bool_mask({true, false, true}));
  expect(bool_stream.count().to_int() == 2 &&
             bool_stream.count(false).to_int() == 1 &&
             bool_stream.any().to_int() == 1 &&
             bool_stream.all().to_int() == 0,
         "Stream Bool reductions should follow Shelf");
  expect(filled.rank().size() == filled.size() &&
             filled.duplicated().size() == filled.size(),
         "Stream rank and duplicated should preserve row count");
  expect(metric.scan(pluss::table::ScanStatistic::Sum).to_shelf().as_series().host<double>() ==
             metric.cumsum().to_shelf().as_series().host<double>(),
         "Stream::scan should delegate cumulative statistics and preserve row positions");
  expect(filled.percentiles().size() == 3 &&
             filled.csmin().to_str() == filled.to_shelf().csmin().to_str() &&
             filled.csmax().to_str() == filled.to_shelf().csmax().to_str(),
         "Stream summary methods should match Shelf shapes and extreme case labels");
  expect(std::isfinite(filled.se().to_dbl()) &&
             std::isfinite(filled.skew().to_dbl()) &&
             std::isfinite(filled.kurtosis().to_dbl()),
         "Stream statistical reductions should expose finite scalar results");

  const auto mean = filled.mean();
  expect(std::fabs(scalar_stream_to_double(mean) - 16.0) < 1e-9, "stream mean mismatch");
  expect(std::fabs(mean.to_dbl() - 16.0) < 1e-9,
         "StreamValue should extract a reduced numeric scalar");
  expect(mean.stream().kind() == StreamKind::Series, "StreamValue kind mismatch");
  expect_pluss_error([&]() { (void)filled.value().to_dbl(); },
               "StreamValue should reject scalar extraction from multiple values");
  const auto null_scalar = Stream(pluss::make_series({7.0}), bool_mask({false}));
  expect_pluss_error([&]() { (void)null_scalar.value().host(); },
               "StreamValue should reject a masked null scalar");

  const auto invalid = metric.invalid();
  expect(invalid.kind() == StreamKind::Series, "Stream::invalid should return boolean Series stream");

  const auto distinct = metric.distinct();
  expect(distinct.size() == 3, "Stream::distinct should drop nulls by default");
  const auto distinct_keep_null = metric.distinct({.dropnull = false});
  expect(distinct_keep_null.size() == 4, "Stream::distinct(false) should keep one null bucket");

  const auto freq = catalog.keys("city").freq();
  expect(freq.size() == 3, "Stream::freq(city) should return one count per distinct city");
  expect(freq.has_label(), "Stream::freq should label counts by observed values");

  const auto ndistinct = catalog.keys("city").ndistinct();
  expect(static_cast<std::int64_t>(scalar_stream_to_double(ndistinct)) == 3,
         "Stream::ndistinct(city) mismatch");
}

void test_stream_accessors() {
  const auto catalog = make_base_catalog();
  const auto text = catalog.keys("text");
  const auto lower = text.nt().lower();
  expect(lower.kind() == StreamKind::Note, "Stream::nt().lower should keep Note kind");
  expect(std::string(lower.as_note().at(0)) == "heavy rain", "Stream::nt().lower value mismatch");

  const auto timestamp = catalog.keys("timestamp");
  const auto year = timestamp.tl().year();
  expect(year.kind() == StreamKind::Series, "Stream::tl().year should yield Series");
  expect(year.as_series().host<std::int64_t>() == std::vector<std::int64_t>({2024, 2024, 2024, 2024, 2024}),
         "Stream::tl().year values mismatch");

  const auto ids_as_note = catalog.keys("id").cast().note();
  expect(ids_as_note.kind() == StreamKind::Note, "Stream::cast().note should convert Series to Note");

  const std::array<std::int64_t, 1> shape2{2};
  const auto date_text = Stream(pluss::make_note(std::vector<std::string>{"2024-01-01", "2024-01-02"}, shape2));
  const auto parsed = date_text.cast({.format = "%Y-%m-%d", .invalid = pluss::table::ParseInvalid::Null}).timeline();
  expect(parsed.kind() == StreamKind::Timeline, "Stream::cast(options).timeline should parse Note dates");

  const auto metric = catalog.keys("metric").fillnull(0.0);
  const auto lagged = metric.ts().lag(1);
  expect(lagged.kind() == StreamKind::Series, "Stream::ts().lag should yield Series");
  expect(lagged.size() == metric.size(), "Stream::ts().lag should preserve length");
  expect(lagged.has_label(), "Stream::ts().lag should preserve labels");

  const auto label_values = metric.lbl().values();
  expect(label_values.kind() == StreamKind::Note, "Stream::lbl().values should expose label payload");
  expect(label_values.size() == metric.size(), "Stream::lbl().values size mismatch");
  const auto relabeled = metric.lbl().set(
      Stream(pluss::make_note(std::vector<std::string>{"a", "b", "c", "d", "e"}, std::array<std::int64_t, 1>{5})));
  expect(relabeled.has_label(), "Stream::lbl().set should attach labels");
  const auto reset = relabeled.lbl().reset();
  expect(!reset.has_label(), "Stream::lbl().reset should clear labels");

  auto fig = metric.plot().line();
  (void)fig;
}

void test_catalog_plot_accessor() {
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"short", labeled_series({10.0, 12.0, 11.0}, {"Mon", "Tue", "Wed"})},
      {"long", labeled_series({3.0, 4.0, 6.0, 5.0, 7.0}, {"Mon", "Tue", "Wed", "Thu", "Fri"})},
  });

  expect_no_throw([&]() {
    auto fig = ragged.plot().line({"short", "long"});
    (void)fig;
  }, "Catalog::plot().line should support ragged multi-stream plots without tabelize");

  expect_no_throw([&]() {
    auto fig = ragged.plot().step({"short", "long"});
    (void)fig;
  }, "Catalog::plot().step should support ragged multi-stream plots");

  expect_no_throw([&]() {
    auto fig = ragged.plot().area({"short", "long"});
    (void)fig;
  }, "Catalog::plot().area should support ragged multi-stream plots");

  expect_no_throw([&]() {
    auto fig = ragged.plot().hist({"short", "long"}, 12);
    (void)fig;
  }, "Catalog::plot().hist should overlay independent stream lengths");

  expect_no_throw([&]() {
    auto fig = ragged.plot().density({"short", "long"}, 96);
    (void)fig;
  }, "Catalog::plot().density should overlay independent stream lengths");

  const auto ragged_xy = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"x", labeled_series({1.0, 2.0, 3.0, 4.0, 5.0}, {"a", "b", "c", "d", "e"})},
      {"y", labeled_series({10.0, 30.0, 50.0}, {"a", "c", "e"})},
      {"desk", labeled_note({"A", "B", "A", "B", "A"}, {"a", "b", "c", "d", "e"})},
  });

  expect_no_throw([&]() {
    auto fig = ragged_xy.plot().scatter("x", "y");
    (void)fig;
  }, "Catalog::plot().scatter should support ragged x/y alignment");

  expect_no_throw([&]() {
    auto fig = ragged_xy.plot().scatter("x", "y", "desk");
    (void)fig;
  }, "Catalog::plot().scatter should align ragged hue by the same pairwise basis");

  const auto paired = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0, 4.0}, {4}))},
      {"y", Stream(pluss::make_series(std::vector<double>{5.0, 7.0, 6.0, 8.0}, {4}))},
      {"hue",
       Stream(pluss::make_note(std::vector<std::string>{"A", "A", "B", "B"}, {4}))},
  });

  expect_no_throw([&]() {
    auto fig = paired.plot().scatter("x", "y", "hue");
    (void)fig;
  }, "Catalog::plot().scatter should support grouped hue rendering");

  expect_no_throw([&]() {
    auto fig = paired.plot().bar("x", "y");
    (void)fig;
  }, "Catalog::plot().bar should plot an explicit x/y stream pair");

  expect_no_throw([&]() {
    auto fig = ragged.plot().scatter_matrix({"short", "long"});
    (void)fig;
  }, "Catalog::plot().scatter_matrix should support ragged pairwise inner alignment");

  expect_no_throw([&]() {
    auto fig = ragged.plot().corr_heatmap({"short", "long"});
    (void)fig;
  }, "Catalog::plot().corr_heatmap should support ragged pairwise inner alignment");

  expect_throw(
      [&]() {
        (void)ragged.plot().line("short", {"short", "long"});
      },
      "Catalog::plot().line(shared x) should reject y streams whose lengths do not match the shared x stream");

  pluss::kindle::CatalogLinePlotOptions line_inner;
  line_inner.align.mode = pluss::table::XYAlignMode::Inner;
  expect_no_throw([&]() {
    auto fig = ragged.plot().line("long", "short", line_inner);
    (void)fig;
  }, "Catalog::plot().line(shared x, Inner) should trim y to the shared overlap");

  pluss::kindle::CatalogLinePlotOptions line_pad;
  line_pad.align.mode = pluss::table::XYAlignMode::PadScalar;
  line_pad.align.pad_scalar = 0.0;
  expect_no_throw([&]() {
    auto fig = ragged.plot().line("long", "short", line_pad);
    (void)fig;
  }, "Catalog::plot().line(shared x, PadScalar) should pad missing y values against the x anchor");

  pluss::kindle::CatalogStepPlotOptions step_inner;
  step_inner.align.mode = pluss::table::XYAlignMode::Inner;
  expect_no_throw([&]() {
    auto fig = ragged.plot().step("long", "short", step_inner);
    (void)fig;
  }, "Catalog::plot().step(shared x, Inner) should trim ragged y values to the overlap");

  pluss::kindle::CatalogAreaPlotOptions area_pad;
  area_pad.align.mode = pluss::table::XYAlignMode::PadScalar;
  area_pad.align.pad_scalar = 0.0;
  expect_no_throw([&]() {
    auto fig = ragged.plot().area("long", "short", area_pad);
    (void)fig;
  }, "Catalog::plot().area(shared x, PadScalar) should pad ragged y values against the x anchor");

  pluss::kindle::CatalogBarPlotOptions bar_pad;
  bar_pad.align.mode = pluss::table::XYAlignMode::PadScalar;
  bar_pad.align.pad_scalar = 0.0;
  expect_no_throw([&]() {
    auto fig = ragged.plot().bar("long", "short", bar_pad);
    (void)fig;
  }, "Catalog::plot().bar(shared x, PadScalar) should pad ragged y values against the x anchor");

  const auto reduced = paired.keys({"x", "y"}).sum(pluss::kindle::Axis::Key);
  expect(reduced.size() == 4 && reduced.kind() == StreamKind::Series,
         "Catalog::sum(Axis::Key) should behave like cross-key reduction");
}

void test_catalog_plot_feature_selection() {
  const auto cat = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", labeled_series({1.0, 2.0, 3.0}, {"Mon", "Tue", "Wed"})},
      {"b", labeled_series({3.0, 4.0, 6.0}, {"Mon", "Tue", "Wed"})},
      {"c", labeled_series({2.0, 1.0, 0.0}, {"Mon", "Tue", "Wed"})},
  });
  const auto traces = [](const pluss::pl::Studio& fig) { return fig.panes().front().trace_count(); };
  const auto message = [](auto&& fn) {
    try { fn(); } catch (const pluss::Error& e) { return e.message(); }
    return std::string{};
  };
  const auto has = [](const std::string& text, std::string_view needle) { return text.find(needle) != std::string::npos; };

  // x first, then y.
  expect(traces(cat.plot().line("a", {"b", "c"})) == 2, "Catalog line(x, {y1, y2}) draws two traces");
  expect(traces(cat.plot().bar("a", "b")) == 1, "Catalog bar(x, y) draws one trace");
  // Shortcut: no names draws every numeric stream on one axes.
  expect(cat.plot().line().panes().size() == 1 && traces(cat.plot().line()) == 3, "Catalog line() draws every numeric stream");
  expect(traces(cat.plot().step()) == 3 && traces(cat.plot().area()) == 3 && traces(cat.plot().bar()) == 3, "Catalog shortcut for step/area/bar");
  // Knobs.
  expect(traces(cat.plot().line({.keys = {.all_keys = true}})) == 3, "Catalog all_keys");
  expect(traces(cat.plot().line({.keys = {.include_keys = {"c", "a"}}})) == 2, "Catalog include_keys");
  expect(traces(cat.plot().line({.keys = {.exclude_keys = {"b"}}})) == 2, "Catalog exclude_keys");
  expect(traces(cat.plot().line("a", {.keys = {.all_keys = true}})) == 2, "Catalog all_keys leaves x out");
  expect(traces(cat.plot().step({.keys = {.include_keys = {"b"}}})) == 1 && traces(cat.plot().area({.keys = {.include_keys = {"b", "c"}}})) == 2 &&
             traces(cat.plot().bar({.keys = {.exclude_keys = {"a", "b"}}})) == 1,
         "Catalog keys on step/area/bar");
  // Accessor-level selection, per-plot override, names override both.
  const auto acc = cat.plot({.include_keys = {"a", "b"}});
  expect(traces(acc.line()) == 2 && traces(acc.bar()) == 2, "Catalog accessor-level include_keys");
  expect(traces(acc.line({.keys = {.include_keys = {"c"}}})) == 1, "Catalog per-plot selection overrides the accessor");
  expect(traces(acc.line("a", {"c"}, {.keys = {.include_keys = {"b"}}})) == 1, "Catalog names override both");
  expect(acc.hist().panes().front().trace_count() == 2, "Catalog accessor-level selection applies to hist");
  expect(cat.plot({.exclude_keys = {"c"}}, {.width = 640.0}).line().panes().size() == 1, "Catalog accessor keys with style options");
  // Misuse: every message speaks of keys, never features.
  const auto both = message([&] { (void)cat.plot().line({.keys = {.all_keys = true, .exclude_keys = {"a"}}}); });
  expect(has(both, "Catalog::plot().line: all_keys and exclude_keys cannot be combined") && has(both, "set exclude_keys instead"), "Catalog: " + both);
  expect(!has(both, "feature") && !has(both, "column"), "Catalog error must not say feature or column: " + both);
  const auto inc_exc = message([&] { (void)cat.plot().line({.keys = {.include_keys = {"a"}, .exclude_keys = {"b"}}}); });
  expect(has(inc_exc, "include_keys and exclude_keys cannot both be set") && !has(inc_exc, "feature"), "Catalog: " + inc_exc);
  const auto unknown = message([&] { (void)cat.plot().line({.keys = {.include_keys = {"zz"}}}); });
  expect(has(unknown, "unknown key 'zz'") && has(unknown, "Available keys = [a, b, c]") && !has(unknown, "feature"), "Catalog: " + unknown);
  const auto typo = message([&] { (void)cat.plot().line({.keys = {.exclude_keys = {"bb"}}}); });
  expect(has(typo, "Did you mean 'b'?") && has(typo, "Available keys = [a, b, c]"), "Catalog: " + typo);
  const auto as_x = message([&] { (void)cat.plot().line("a", {.keys = {.include_keys = {"a"}}}); });
  expect(has(as_x, "also the x key") && !has(as_x, "feature"), "Catalog: " + as_x);
  const auto empty = message([&] { (void)cat.plot().line({.keys = {.exclude_keys = {"a", "b", "c"}}}); });
  expect(has(empty, "leaves no numeric key to draw") && !has(empty, "feature") && !has(empty, "frame"), "Catalog: " + empty);
  // The frame wording handed to a Catalog is rejected with the key wording.
  const auto wrong = message([&] { (void)cat.plot({.include_features = {"a"}}); });
  expect(has(wrong, "a Catalog selects keys, not features") && has(wrong, "include_keys"), "Catalog: " + wrong);
  const auto hist_misuse = message([&] { (void)cat.plot().hist(std::initializer_list<std::string_view>{}, {.keys = {.all_keys = true, .include_keys = {"a"}}}); });
  expect(has(hist_misuse, "Catalog::plot().hist: all_keys and include_keys cannot be combined"), "Catalog: " + hist_misuse);
}

void test_catalog_plot3d_accessor() {
  const auto clean = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0, 4.0}, {4}))},
      {"y", Stream(pluss::make_series(std::vector<double>{5.0, 7.0, 6.0, 8.0}, {4}))},
      {"z", Stream(pluss::make_series(std::vector<double>{2.0, 3.0, 1.0, 4.0}, {4}))},
  });

  expect_no_throw([&]() {
    auto fig = clean.plot3d().scatter("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().scatter should render a well-aligned catalog");

  expect_no_throw([&]() {
    auto fig = clean.plot3d().scatter("x", "y", "z", "x", "y");
    (void)fig;
  }, "Catalog::plot3d().scatter should support size/color keys");

  expect_no_throw([&]() {
    auto fig = clean.plot3d().line("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().line should render a well-aligned catalog");

  expect_no_throw([&]() {
    auto fig = clean.plot3d().hist("x", "y");
    (void)fig;
  }, "Catalog::plot3d().hist should render a well-aligned catalog");

  expect_no_throw([&]() {
    auto fig = clean.plot3d().surface("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().surface should render a well-aligned catalog");

  expect_no_throw([&]() {
    auto fig = clean.plot3d().wireframe("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().wireframe should render a well-aligned catalog");

  expect_throw(
      [&]() { (void)clean.plot3d().scatter("missing", "y", "z"); },
      "Catalog::plot3d().scatter should reject an unknown x key");

  // Catalog only enforces per-key type homogeneity, not length homogeneity
  // across keys -- x/y/z here are individually well-formed but ragged
  // relative to each other. Labeled streams should reconcile by shared
  // label; the earlier x/y/z lengths differ but "a"/"c"/"e" are common to
  // both, so exactly those 3 rows should survive alignment.
  const auto ragged_labeled = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"x", labeled_series({1.0, 2.0, 3.0, 4.0, 5.0}, {"a", "b", "c", "d", "e"})},
      {"y", labeled_series({10.0, 30.0, 50.0}, {"a", "c", "e"})},
      {"z", labeled_series({100.0, 300.0, 500.0}, {"a", "c", "e"})},
  });
  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot3d().scatter("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().scatter should align ragged labeled x/y/z by shared label");
  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot3d().line("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().line should align ragged labeled x/y/z by shared label");

  // Unlabeled ragged streams have no label to reconcile by, so Auto must
  // fall back to positional alignment (truncated to the shortest stream)
  // rather than throwing.
  const auto ragged_unlabeled = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0, 4.0}, {4}))},
      {"y", Stream(pluss::make_series(std::vector<double>{5.0, 7.0}, {2}))},
      {"z", Stream(pluss::make_series(std::vector<double>{2.0, 3.0, 1.0}, {3}))},
  });
  expect_no_throw([&]() {
    auto fig = ragged_unlabeled.plot3d().scatter("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().scatter should fall back to positional alignment for unlabeled ragged streams");

  // Regression: a catalog carrying an *unrelated* ragged/mismatched key
  // must not affect plotting keys that are themselves well-aligned. Before
  // the fix, scatter/line/hist derived their row count from
  // Catalog::nrows() (which throws if *any* two streams in the whole
  // catalog differ in length), so this would have failed even though
  // x/y/z here are perfectly consistent with each other.
  const auto unrelated_ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0, 4.0}, {4}))},
      {"y", Stream(pluss::make_series(std::vector<double>{5.0, 7.0, 6.0, 8.0}, {4}))},
      {"z", Stream(pluss::make_series(std::vector<double>{2.0, 3.0, 1.0, 4.0}, {4}))},
      {"unrelated", Stream(pluss::make_series(std::vector<double>{9.0, 9.0}, {2}))},
  });
  expect_throw([&]() { (void)unrelated_ragged.nentries(); },
               "sanity check: this catalog really is ragged at the whole-catalog level");
  expect_no_throw([&]() {
    auto fig = unrelated_ragged.plot3d().scatter("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().scatter must not be affected by an unrelated ragged key elsewhere in the catalog");
  expect_no_throw([&]() {
    auto fig = unrelated_ragged.plot3d().line("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().line must not be affected by an unrelated ragged key elsewhere in the catalog");
  expect_no_throw([&]() {
    auto fig = unrelated_ragged.plot3d().hist("x", "y");
    (void)fig;
  }, "Catalog::plot3d().hist must not be affected by an unrelated ragged key elsewhere in the catalog");
  expect_no_throw([&]() {
    auto fig = unrelated_ragged.plot3d().surface("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().surface must not be affected by an unrelated ragged key elsewhere in the catalog");
  expect_no_throw([&]() {
    auto fig = unrelated_ragged.plot3d().wireframe("x", "y", "z");
    (void)fig;
  }, "Catalog::plot3d().wireframe must not be affected by an unrelated ragged key elsewhere in the catalog");

  // Explicit align_by override via the Catalog*3DPlotOptions wrapper: force
  // Pos alignment on labeled-but-differently-ordered streams to confirm the
  // override actually changes which rows survive.
  const auto reordered_labeled = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"x", labeled_series({1.0, 2.0, 3.0}, {"a", "b", "c"})},
      {"y", labeled_series({30.0, 10.0, 20.0}, {"c", "a", "b"})},
      {"z", labeled_series({300.0, 100.0, 200.0}, {"c", "a", "b"})},
  });
  pluss::kindle::CatalogScatter3DPlotOptions pos_options;
  pos_options.align_by = pluss::table::XYAlignBy::Pos;
  expect_no_throw([&]() {
    auto fig = reordered_labeled.plot3d().scatter("x", "y", "z", std::nullopt, std::nullopt, pos_options);
    (void)fig;
  }, "Catalog::plot3d().scatter(CatalogScatter3DPlotOptions) should honor an explicit Pos override");

  pluss::kindle::CatalogLine3DPlotOptions line_pos_options;
  line_pos_options.align_by = pluss::table::XYAlignBy::Pos;
  expect_no_throw([&]() {
    auto fig = reordered_labeled.plot3d().line("x", "y", "z", line_pos_options);
    (void)fig;
  }, "Catalog::plot3d().line(CatalogLine3DPlotOptions) should honor an explicit Pos override");

  pluss::kindle::CatalogHist3DPlotOptions hist_pos_options;
  hist_pos_options.align_by = pluss::table::XYAlignBy::Pos;
  expect_no_throw([&]() {
    auto fig = reordered_labeled.plot3d().hist("x", "y", hist_pos_options);
    (void)fig;
  }, "Catalog::plot3d().hist(CatalogHist3DPlotOptions) should honor an explicit Pos override");

  pluss::table::Scatter3DPlotOptions scatter_strict;
  scatter_strict.align.mode = pluss::table::XYAlignMode::Strict;
  expect_throw(
      [&]() { (void)ragged_unlabeled.plot3d().scatter("x", "y", "z", std::nullopt, std::nullopt, scatter_strict); },
      "Catalog::plot3d().scatter(Strict) should reject ragged unlabeled coordinates");

  pluss::table::Scatter3DPlotOptions scatter_pad;
  scatter_pad.align.mode = pluss::table::XYAlignMode::PadScalar;
  scatter_pad.align.pad_scalar = 0.0;
  expect_no_throw([&]() {
    auto fig = ragged_unlabeled.plot3d().scatter("x", "y", "z", std::nullopt, std::nullopt, scatter_pad);
    (void)fig;
  }, "Catalog::plot3d().scatter(PadScalar) should pad ragged unlabeled coordinates from the x anchor");

  pluss::table::Line3DPlotOptions line_strict;
  line_strict.align.mode = pluss::table::XYAlignMode::Strict;
  expect_throw(
      [&]() { (void)ragged_unlabeled.plot3d().line("x", "y", "z", line_strict); },
      "Catalog::plot3d().line(Strict) should reject ragged unlabeled coordinates");

  pluss::table::Line3DPlotOptions line_pad3d;
  line_pad3d.align.mode = pluss::table::XYAlignMode::PadScalar;
  line_pad3d.align.pad_scalar = 0.0;
  expect_no_throw([&]() {
    auto fig = ragged_unlabeled.plot3d().line("x", "y", "z", line_pad3d);
    (void)fig;
  }, "Catalog::plot3d().line(PadScalar) should pad ragged unlabeled coordinates from the x anchor");

  pluss::table::Hist3DPlotOptions hist_strict;
  hist_strict.align.mode = pluss::table::XYAlignMode::Strict;
  expect_throw(
      [&]() { (void)ragged_unlabeled.plot3d().hist("x", "y", hist_strict); },
      "Catalog::plot3d().hist(Strict) should reject ragged unlabeled coordinates");

  pluss::table::Hist3DPlotOptions hist_pad;
  hist_pad.align.mode = pluss::table::XYAlignMode::PadScalar;
  hist_pad.align.pad_scalar = 0.0;
  expect_no_throw([&]() {
    auto fig = ragged_unlabeled.plot3d().hist("x", "y", hist_pad);
    (void)fig;
  }, "Catalog::plot3d().hist(PadScalar) should pad ragged unlabeled coordinates from the x anchor");
}

void test_catalog_accessors() {
  const auto base = make_base_catalog();

  const auto lower = base.keys({"text"}).nt().lower();
  expect(lower.keys("text").kind() == StreamKind::Note, "Catalog::keys().nt().lower should keep Note kind");
  expect(std::string(lower.keys("text").as_note().at(0)) == "heavy rain",
         "Catalog::keys().nt().lower value mismatch");

  const auto year = base.keys({"timestamp"}).tl().year();
  expect(year.keys("timestamp").kind() == StreamKind::Series,
         "Catalog::keys().tl().year should yield Series");
  expect(year.keys("timestamp").as_series().host<std::int64_t>() ==
             std::vector<std::int64_t>({2024, 2024, 2024, 2024, 2024}),
         "Catalog::keys().tl().year values mismatch");

  const auto filled = base.keys({"metric"}).fillnull(0.0);
  expect(filled.keys("metric").as_series().host<double>() == std::vector<double>({10.0, 0.0, 30.0, 40.0, 0.0}),
         "Catalog::keys().fillnull should preserve valid values and replace only null rows");

  const auto dropped = base.keys({"metric"}).dropnull();
  expect(dropped.nentries() == 3, "Catalog::keys().dropnull should drop rows by selected key mask");
  expect(dropped.nkeys() == 1 && dropped.contains("metric"),
         "Catalog::keys().dropnull should keep the projected key set");
  expect(dropped.keys("metric").as_series().host<double>() == std::vector<double>({10.0, 30.0, 40.0}),
         "Catalog::keys().dropnull should keep only valid rows from the projected key");

  const auto lagged = base.keys({"metric"}).ts().lag(1);
  expect(lagged.keys("metric").kind() == StreamKind::Series,
         "Catalog::keys().ts().lag should keep Series kind");
  expect(lagged.keys("metric").size() == base.keys("metric").size(),
         "Catalog::keys().ts().lag should preserve selected stream length");

  const auto ids_as_note = base.keys({"id"}).cast().note();
  expect(ids_as_note.keys("id").kind() == StreamKind::Note,
         "Catalog::keys().cast().note should convert selected Series streams");

  const std::array<std::int64_t, 1> shape2{2};
  const auto note_dates = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"date_text", Stream(pluss::make_note(std::vector<std::string>{"2024-03-01", "2024-03-02"}, shape2))},
  });
  const auto parsed = note_dates.cast(
      pluss::table::ShelfCastTarget::Timeline,
      pluss::table::ShelfCastOptions{.format = "%Y-%m-%d", .invalid = pluss::table::ParseInvalid::Null});
  expect(parsed.keys("date_text").kind() == StreamKind::Timeline,
         "Catalog::cast({}, Timeline, options) should forward full parse options");
}

void test_catalog_reductions() {
  auto base = make_base_catalog().keys({"id", "metric"}).astype(pluss::codem::ScalarType::Float64);

  const auto record_sum = base.sum();
  expect(record_sum.size() == 2 && record_sum.has_label(),
         "Catalog::sum() should return one labeled value per key");
  expect(record_sum.as_series().host<double>() == std::vector<double>({15.0, 80.0}),
         "Catalog::sum() key values mismatch");

  const auto key_sum = base.sum(Axis::Key);
  expect(key_sum.as_series().host<double>() ==
             std::vector<double>({13.0, 1.0, 32.0, 45.0, 4.0}),
         "Catalog::sum(Key) should reduce across selected keys row-wise");

  const auto pop_var = base.var(CatalogReduceOptions{.unbiased = false});
  expect(std::fabs(pop_var.as_series().host<double>()[0] - 2.0) < 1e-9,
         "Catalog::var(population) mismatch");

  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"left", Stream(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0, 4.0, 5.0}, {5}))},
      {"right", Stream(pluss::make_series(std::vector<double>{10.0, 20.0, 30.0}, {3}))},
  });

  const auto inner = ragged.sum(CatalogReduceOptions{.axis = Axis::Key, .align = pluss::kindle::Align::Inner});
  expect(inner.as_series().host<double>() == std::vector<double>({11.0, 22.0, 33.0}),
         "Catalog::sum(Key, Inner) should trim to common length");

  const auto outer = ragged.sum(CatalogReduceOptions{.axis = Axis::Key, .align = pluss::kindle::Align::Outer});
  expect(outer.as_series().host<double>() == std::vector<double>({11.0, 22.0, 33.0, 4.0, 5.0}),
         "Catalog::sum(Key, Outer) should preserve the longest stream and ignore missing values by default");

  expect_throw(
      [&]() {
        (void)ragged.sum(CatalogReduceOptions{.axis = Axis::Key, .align = pluss::kindle::Align::Strict});
      },
      "Catalog::sum(Key, Strict) should reject unequal lengths");

  expect_throw(
      [&]() {
        (void)make_base_catalog().keys({"id", "city"}).sum(Axis::Key);
      },
      "Catalog::sum(Key) should reject non-Series streams");
}


std::vector<double> stream_values(const Stream& s) {
  return s.as_series().to(pluss::codem::ScalarType::Float64).host<double>();
}

// valid[i] == false where the reduction has no value at position i.
std::vector<bool> stream_valid(const Stream& s) {
  if (!pluss::kindle::detail::has_mask(s)) return std::vector<bool>(stream_values(s).size(), true);
  return pluss::kindle::detail::validity_mask(s)->host<bool>();
}

bool near_all(const std::vector<double>& got, const std::vector<double>& want, double tol = 1e-9) {
  if (got.size() != want.size()) return false;
  for (std::size_t i = 0; i < got.size(); ++i) {
    if (std::fabs(got[i] - want[i]) > tol * (1.0 + std::fabs(want[i]))) return false;
  }
  return true;
}

Stream dstream(const std::vector<double>& v) {
  return Stream(pluss::make_series(v, {static_cast<std::int64_t>(v.size())}));
}

Stream with_nulls_stream(const std::vector<double>& v, const std::vector<bool>& valid) {
  std::vector<double> mask;
  for (const bool b : valid) mask.push_back(b ? 1.0 : 0.0);
  return pluss::kindle::detail::with_mask(
      dstream(v), pluss::make_series(mask, {static_cast<std::int64_t>(mask.size())}).to(pluss::codem::ScalarType::Bool));
}

// The randomized references below use NaN as shorthand for "no value here"; a NaN is a real value in a stream, so the streams under
// test are built with a validity mask instead (the reference still skips the same positions).
Stream nan_marked_null_stream(const std::vector<double>& v) {
  std::vector<double> values = v;
  std::vector<bool> valid(v.size(), true);
  for (std::size_t i = 0; i < v.size(); ++i) {
    if (std::isnan(v[i])) { valid[i] = false; values[i] = 0.0; }
  }
  return with_nulls_stream(values, valid);
}

// Independent reference: reduce each position over the streams that have a usable value there.
struct NaiveJagged {
  std::vector<double> value;
  std::vector<bool> valid;
};

NaiveJagged naive_jagged(const std::vector<std::vector<double>>& cols, const std::string& op, bool skipnull,
                         bool unbiased, bool ended_null = false, bool tail = false, std::int64_t min_streams = 1,
                         bool inner = false) {
  std::size_t longest = 0, shortest = cols.empty() ? 0 : cols[0].size();
  for (const auto& c : cols) {
    longest = std::max(longest, c.size());
    shortest = std::min(shortest, c.size());
  }
  // Common index space [0, longest); the policy keeps the window [begin, end).
  const std::size_t begin = (inner && tail) ? longest - shortest : 0;
  const std::size_t end = inner ? begin + shortest : longest;
  NaiveJagged out;
  out.value.assign(end - begin, 0.0);
  out.valid.assign(end - begin, true);
  for (std::size_t j = 0; j < end - begin; ++j) {
    const std::size_t at = begin + j;
    std::vector<double> xs;
    bool poisoned = false;
    std::size_t present = 0;
    for (const auto& c : cols) {
      const std::size_t off = tail ? longest - c.size() : 0;
      if (at < off || at >= off + c.size()) continue;
      ++present;
      const double x = c[at - off];
      if (std::isnan(x)) { poisoned = true; continue; }
      xs.push_back(x);
    }
    bool ok = static_cast<std::int64_t>(xs.size()) >= min_streams && !(poisoned && !skipnull) &&
              !(ended_null && present != cols.size());
    double v = 0.0;
    if (ok) {
      double sum = 0.0;
      for (double x : xs) sum += x;
      const double cnt = static_cast<double>(xs.size());
      if (op == "sum") v = sum;
      else if (op == "mean") v = sum / cnt;
      else if (op == "min") v = *std::min_element(xs.begin(), xs.end());
      else if (op == "max") v = *std::max_element(xs.begin(), xs.end());
      else {
        const double ddof = unbiased ? 1.0 : 0.0;
        ok = cnt - ddof > 0.0;
        if (ok) {
          double mean = sum / cnt, ss = 0.0;
          for (double x : xs) ss += (x - mean) * (x - mean);
          v = ss / (cnt - ddof);
          if (op == "std") v = std::sqrt(v);
        }
      }
    }
    out.value[j] = ok ? v : 0.0;
    out.valid[j] = ok;
  }
  return out;
}

Catalog jagged_catalog(const std::vector<std::vector<double>>& cols) {
  std::vector<std::pair<std::string, Stream>> streams;
  for (std::size_t i = 0; i < cols.size(); ++i) streams.emplace_back("s" + std::to_string(i), dstream(cols[i]));
  return Catalog(std::move(streams));
}

Catalog jagged_catalog_nan_as_null(const std::vector<std::vector<double>>& cols) {
  std::vector<std::pair<std::string, Stream>> streams;
  for (std::size_t i = 0; i < cols.size(); ++i) streams.emplace_back("s" + std::to_string(i), nan_marked_null_stream(cols[i]));
  return Catalog(std::move(streams));
}

Stream reduce_by_name(const Catalog& c, const std::string& op, const CatalogReduceOptions& o) {
  if (op == "sum") return c.sum(o);
  if (op == "mean") return c.mean(o);
  if (op == "min") return c.min(o);
  if (op == "max") return c.max(o);
  if (op == "var") return c.var(o);
  return c.std(o);
}

void test_catalog_jagged_reductions() {
  // The motivating example: three streams of length 3, 5 and 6.
  const std::vector<std::vector<double>> cols = {
      {2.3, 1.3, 2.5},
      {2.6, 0.3, 1.9, 2.1, 3.7},
      {3.6, 4.3, 0.9, 0.1, 3.1, 0.01},
  };
  const auto ragged = jagged_catalog(cols);
  CatalogReduceOptions by_key;
  by_key.axis = Axis::Key;

  // Default: position i reduces over the streams that reach it.
  expect(near_all(stream_values(ragged.sum(Axis::Key)), {8.5, 5.9, 5.3, 2.2, 6.8, 0.01}),
         "sum over a ragged catalog should reduce only the streams present at each position");
  expect(near_all(stream_values(ragged.mean(Axis::Key)),
                  {8.5 / 3, 5.9 / 3, 5.3 / 3, 1.1, 3.4, 0.01}),
         "mean should divide by the number of streams present, not the number of streams");
  expect(near_all(stream_values(ragged.min(Axis::Key)), {2.3, 0.3, 0.9, 0.1, 3.1, 0.01}),
         "min should ignore ended streams");
  expect(near_all(stream_values(ragged.max(Axis::Key)), {3.6, 4.3, 2.5, 2.1, 3.7, 0.01}),
         "max should ignore ended streams");
  const auto var = ragged.var(Axis::Key);
  expect(std::fabs(stream_values(var)[3] - 2.0) < 1e-12, "unbiased variance of {2.1, 0.1} is 2");
  expect(!stream_valid(var)[5], "variance at a position with one contributor is undefined (null)");
  expect(stream_valid(var)[0] && stream_valid(var)[4], "variance is defined where two or more streams contribute");
  expect(std::fabs(stream_values(ragged.std(Axis::Key))[3] - std::sqrt(2.0)) < 1e-12,
         "std is the square root of the variance");
  CatalogReduceOptions biased = by_key;
  biased.unbiased = false;
  expect(stream_valid(ragged.var(biased))[5] && stream_values(ragged.var(biased))[5] == 0.0,
         "population variance of a single value is 0");

  // The padded alignment options are still available explicitly.
  CatalogReduceOptions strict = by_key;
  strict.align = pluss::kindle::Align::Strict;
  expect_throw([&] { (void)ragged.sum(strict); }, "Align::Strict should still reject ragged input");
  CatalogReduceOptions inner = by_key;
  inner.align = pluss::kindle::Align::Inner;
  expect(near_all(stream_values(ragged.sum(inner)), {8.5, 5.9, 5.3}), "Align::Inner trims to the shortest stream");

  // Nulls inside a stream are skipped like missing positions; skipnull=false lets them poison the position.
  const auto with_null = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"s0", with_nulls_stream({1.0, 99.0, 3.0}, {true, false, true})}, {"s1", dstream({10.0, 20.0})}});
  expect(near_all(stream_values(with_null.sum(Axis::Key)), {11.0, 20.0, 3.0}),
         "a null is skipped like an absent value");
  CatalogReduceOptions keep_null = by_key;
  keep_null.skipnull = false;
  const auto poisoned = with_null.sum(keep_null);
  expect(stream_valid(poisoned)[0] && !stream_valid(poisoned)[1] && stream_valid(poisoned)[2],
         "skipnull=false should null only the position that contains a null");

  // NaN is a value, not a missing cell: it is not skipped, and it propagates through the position it sits in.
  const auto with_nan = jagged_catalog({{1.0, std::nan(""), 3.0}, {10.0, 20.0}});
  const auto nan_sum = with_nan.sum(Axis::Key);
  expect(stream_valid(nan_sum) == std::vector<bool>({true, true, true}), "a NaN position is still a valid (non-null) position");
  expect(stream_values(nan_sum)[0] == 11.0 && std::isnan(stream_values(nan_sum)[1]) && stream_values(nan_sum)[2] == 3.0,
         "a NaN is not skipped: it propagates through its own position only");

  // Equal-length catalogs behave exactly as before.
  const auto even = jagged_catalog({{1.0, 2.0}, {3.0, 4.0}});
  expect(near_all(stream_values(even.sum(Axis::Key)), {4.0, 6.0}), "equal lengths reduce as before");

  // ended = Null: a finished stream makes the result unknown from there on.
  CatalogReduceOptions ended_null = by_key;
  ended_null.ended = pluss::kindle::RaggedEnd::Null;
  const auto nulled = ragged.sum(ended_null);
  expect(stream_values(nulled).size() == 6, "ended=Null keeps the length of the longest stream");
  expect(stream_valid(nulled) == std::vector<bool>({true, true, true, false, false, false}),
         "ended=Null nulls every position after the shortest stream ends");
  const auto nulled_values = stream_values(nulled);
  expect(near_all(std::vector<double>(nulled_values.begin(), nulled_values.begin() + 3), {8.5, 5.9, 5.3}),
         "ended=Null leaves the fully-supported positions intact");

  // min_streams: require N contributing streams.
  CatalogReduceOptions two = by_key;
  two.min_streams = 2;
  expect(stream_valid(ragged.sum(two)) == std::vector<bool>({true, true, true, true, true, false}),
         "min_streams=2 nulls the position only one stream reaches");
  CatalogReduceOptions all = by_key;
  all.min_streams = 3;
  expect(stream_valid(ragged.sum(all)) == std::vector<bool>({true, true, true, false, false, false}),
         "min_streams equal to the stream count matches ended=Null for null-free data");

  // anchor = Tail: line the last values up instead of the first.
  const auto pair = jagged_catalog({{1.0, 2.0, 3.0}, {10.0, 20.0}});
  CatalogReduceOptions tail = by_key;
  tail.anchor = pluss::kindle::RaggedAnchor::Tail;
  expect(near_all(stream_values(pair.sum(tail)), {1.0, 12.0, 23.0}), "anchor=Tail aligns the ends");
  expect(near_all(stream_values(pair.sum(by_key)), {11.0, 22.0, 3.0}), "anchor=Head aligns the starts");

  // The flags only apply to the jagged path; elsewhere they are an error, never ignored.
  // Inner runs natively too, so the flags are valid with it: inside the shared
  // window every stream is present, and ended=Null changes nothing.
  CatalogReduceOptions inner_null = ended_null;
  inner_null.align = pluss::kindle::Align::Inner;
  const auto inner_nulled = ragged.sum(inner_null);
  expect(near_all(stream_values(inner_nulled), {8.5, 5.9, 5.3}) &&
             stream_valid(inner_nulled) == std::vector<bool>({true, true, true}),
         "ended=Null with Align::Inner is valid and finds no absent records inside the window");
  CatalogReduceOptions bad = ended_null;
  bad.align_by = pluss::kindle::AlignBy::Label;
  expect_throw([&] { (void)ragged.sum(bad); }, "ended=Null with label alignment (the padding path) should be rejected");
  CatalogReduceOptions bad_fill = tail;
  bad_fill.fill_scalar = 0.0;
  expect_throw([&] { (void)ragged.sum(bad_fill); }, "anchor=Tail with fill_scalar should be rejected");
  CatalogReduceOptions record_axis;
  record_axis.min_streams = 2;
  expect_throw([&] { (void)ragged.sum(record_axis); }, "jagged flags on the Record axis should be rejected");
  CatalogReduceOptions zero = by_key;
  zero.min_streams = 0;
  expect_throw([&] { (void)ragged.sum(zero); }, "min_streams < 1 should be rejected");

  // Randomized cross-check against an independent implementation, including inputs
  // large enough to take the parallel path.
  std::mt19937_64 rng(20261008);
  const std::vector<std::string> ops = {"sum", "mean", "min", "max", "var", "std"};
  for (int trial = 0; trial < 120; ++trial) {
    const std::size_t k = 1 + rng() % 6;
    std::vector<std::vector<double>> random_cols(k);
    for (auto& c : random_cols) {
      c.resize(1 + rng() % 60);
      for (auto& x : c) x = (rng() % 11 == 0) ? std::nan("") : static_cast<double>(static_cast<std::int64_t>(rng() % 2001) - 1000) / 7.0;
    }
    const auto catalog = jagged_catalog_nan_as_null(random_cols);
    for (const auto& op : ops) {
      for (const bool skipnull : {true, false}) {
        CatalogReduceOptions o = by_key;
        o.skipnull = skipnull;
        o.ended = (rng() % 2) ? pluss::kindle::RaggedEnd::Null : pluss::kindle::RaggedEnd::Skip;
        o.anchor = (rng() % 2) ? pluss::kindle::RaggedAnchor::Tail : pluss::kindle::RaggedAnchor::Head;
        o.min_streams = 1 + static_cast<std::int64_t>(rng() % 3);
        const bool inner = (rng() % 3) == 0;
        o.align = inner ? pluss::kindle::Align::Inner : pluss::kindle::Align::Outer;
        const auto got = reduce_by_name(catalog, op, o);
        const auto want = naive_jagged(random_cols, op, skipnull, true, o.ended == pluss::kindle::RaggedEnd::Null,
                                       o.anchor == pluss::kindle::RaggedAnchor::Tail, o.min_streams, inner);
        expect(near_all(stream_values(got), want.value, 1e-9) && stream_valid(got) == want.valid,
               "jagged " + op + " should match the reference implementation");
      }
    }
  }
  std::vector<std::vector<double>> big(3);
  for (std::size_t i = 0; i < big.size(); ++i) {
    big[i].resize(100000 + 777 * i);
    for (std::size_t j = 0; j < big[i].size(); ++j) big[i][j] = std::sin(0.001 * static_cast<double>(j * (i + 1)));
  }
  const auto big_catalog = jagged_catalog(big);
  for (const auto& op : ops) {
    const auto got = reduce_by_name(big_catalog, op, by_key);
    const auto want = naive_jagged(big, op, true, true);
    expect(near_all(stream_values(got), want.value, 1e-9) && stream_valid(got) == want.valid,
           "parallel jagged " + op + " should match the reference implementation");
  }
}


void test_ragged_policy_and_layout() {
  using namespace pluss::kindle;
  const auto d = [](OpClass c) { return RaggedPolicy::defaults(c); };

  // The documented default for every operation class.
  expect(d(OpClass::Reduce) == RaggedPolicy{}, "Reduce: longest, head, skip absent, skip nulls, preserve");
  // No method pads silently: absence stays absence until the user opts in...
  for (const auto c : {OpClass::Reduce, OpClass::Elementwise, OpClass::Relational, OpClass::Pairwise, OpClass::Plot,
                       OpClass::Persist, OpClass::Rows}) {
    expect(d(c).absent == RaggedAbsent::Skip && d(c).materialize == RaggedMaterialize::Preserve,
           "no kind of operation pads by default");
  }
  // ...except a table the user asks for (tabelize): it pads with nulls.
  expect(d(OpClass::Rectangular).absent == RaggedAbsent::Null && d(OpClass::Rectangular).materialize == RaggedMaterialize::Pad,
         "Rectangular: pad with nulls, never trim");
  expect(d(OpClass::Elementwise).domain == RaggedDomain::Longest && d(OpClass::Relational).domain == RaggedDomain::Longest,
         "Elementwise, Relational: every record considered");
  expect(d(OpClass::Pairwise).domain == RaggedDomain::Shortest, "Pairwise: complete pairs only");
  expect(d(OpClass::Plot) == RaggedPolicy{} && d(OpClass::Rows) == RaggedPolicy{}, "Plot, Rows: draw or keep what exists");
  expect(d(OpClass::Persist).loss == RaggedLoss::Error, "Persist: lossless");
  for (const auto c : {OpClass::Reduce, OpClass::Elementwise, OpClass::Relational, OpClass::Pairwise, OpClass::Plot,
                       OpClass::Rectangular, OpClass::Persist, OpClass::Rows}) {
    d(c).validate("defaults");  // every default is a valid policy
  }

  // Contradictory policies are rejected.
  RaggedPolicy bad;
  bad.min_support = 0;
  expect_throw([&] { bad.validate("t"); }, "min_support < 1 should be rejected");
  bad = {};
  bad.absent = RaggedAbsent::Fill;
  expect_throw([&] { bad.validate("t"); }, "absent=Fill without a fill value should be rejected");
  bad = {};
  bad.fill = 1.0;
  expect_throw([&] { bad.validate("t"); }, "a fill value without absent=Fill should be rejected");
  bad = {};
  bad.domain = RaggedDomain::Anchor;
  expect_throw([&] { bad.validate("t"); }, "domain=Anchor without an anchor stream should be rejected");

  // Layouts of three streams with 3, 5 and 6 records.
  const auto catalog = jagged_catalog({{2.3, 1.3, 2.5}, {2.6, 0.3, 1.9, 2.1, 3.7}, {3.6, 4.3, 0.9, 0.1, 3.1, 0.01}});
  const auto layout = [&](RaggedDomain dom, RaggedAlignment al) {
    RaggedPolicy p;
    p.domain = dom;
    p.alignment = al;
    if (dom == RaggedDomain::Anchor) p.anchor_stream = "s1";
    return RaggedLayout::of(catalog, p, "test");
  };
  const auto head = layout(RaggedDomain::Longest, RaggedAlignment::Head);
  expect(head.extent == std::vector<std::int64_t>({3, 5, 6}) && head.longest == 6 && head.shortest == 3 && head.ragged() &&
             head.domain() == 6 && head.trimmed() == 0 && head.offset == std::vector<std::int64_t>({0, 0, 0}),
         "head/longest layout");
  expect(head.presence() == std::vector<std::int64_t>({3, 3, 3, 2, 2, 1}), "head presence: streams still running at each index");
  using pluss::mic::ObservationState;
  const auto present = head.locate_positional(0, 1);
  const auto null_cell = present.with_validity(false);
  const auto absent = head.locate_positional(0, 4);
  expect(present.state == ObservationState::Value && present.physical_position == 1,
         "an existing valid record has a physical position");
  expect(null_cell.state == ObservationState::Null && null_cell.physical_position == 1,
         "an existing null retains its physical position");
  expect(absent.state == ObservationState::Absent && !absent.physical_position.has_value(),
         "an absent record has no physical position");
  expect(absent.with_validity(false).state == ObservationState::Absent,
         "validity cannot turn absence into null");
  expect_pluss_error([&] { (void)head.locate_positional(3, 0); },
                     "an unknown stream index raises pluss::Error");
  expect_pluss_error([&] { (void)head.locate_positional(0, 6); },
                     "a row outside the selected domain raises pluss::Error");
  const auto tail = layout(RaggedDomain::Longest, RaggedAlignment::Tail);
  expect(tail.offset == std::vector<std::int64_t>({3, 1, 0}) &&
             tail.presence() == std::vector<std::int64_t>({1, 2, 2, 3, 3, 3}),
         "tail alignment lines the last records up");
  expect(tail.locate_positional(0, 3).physical_position == 0 &&
             tail.locate_positional(0, 5).physical_position == 2 &&
             tail.locate_positional(0, 0).state == ObservationState::Absent,
         "tail alignment maps logical rows to the right physical records");
  const auto short_head = layout(RaggedDomain::Shortest, RaggedAlignment::Head);
  expect(short_head.window_begin == 0 && short_head.window_end == 3 && short_head.trimmed() == 3 &&
             short_head.presence() == std::vector<std::int64_t>({3, 3, 3}),
         "shortest/head keeps the first common indices and counts what it cuts");
  const auto short_tail = layout(RaggedDomain::Shortest, RaggedAlignment::Tail);
  expect(short_tail.window_begin == 3 && short_tail.window_end == 6 && short_tail.presence() == std::vector<std::int64_t>({3, 3, 3}),
         "shortest/tail keeps the last common indices");
  const auto anchor_head = layout(RaggedDomain::Anchor, RaggedAlignment::Head);
  expect(anchor_head.window_begin == 0 && anchor_head.window_end == 5 &&
             anchor_head.presence() == std::vector<std::int64_t>({3, 3, 3, 2, 2}),
         "an anchor stream sets the window");
  const auto anchor_tail = layout(RaggedDomain::Anchor, RaggedAlignment::Tail);
  expect(anchor_tail.window_begin == 1 && anchor_tail.window_end == 6 &&
             anchor_tail.presence() == std::vector<std::int64_t>({2, 2, 3, 3, 3}),
         "an anchor stream under tail alignment");
  expect_throw([&] { (void)layout(RaggedDomain::Exact, RaggedAlignment::Head); }, "domain=Exact rejects a ragged catalog");
  RaggedPolicy exact;
  exact.domain = RaggedDomain::Exact;
  expect(RaggedLayout::of(jagged_catalog({{1.0, 2.0}, {3.0, 4.0}}), exact, "t").domain() == 2, "domain=Exact accepts equal lengths");
  RaggedPolicy strict_loss;
  strict_loss.domain = RaggedDomain::Shortest;
  strict_loss.loss = RaggedLoss::Error;
  expect_throw([&] { (void)RaggedLayout::of(catalog, strict_loss, "t"); }, "loss=Error refuses a policy that cuts records");
  RaggedPolicy missing_anchor;
  missing_anchor.domain = RaggedDomain::Anchor;
  missing_anchor.anchor_stream = "nope";
  expect_throw([&] { (void)RaggedLayout::of(catalog, missing_anchor, "t"); }, "an unknown anchor stream should be rejected");

  // Conversions from the older option structs.
  expect(to_ragged(CatalogReduceOptions{}) == d(OpClass::Reduce), "default reduce options are the Reduce defaults");
  CatalogReduceOptions legacy;
  legacy.align = Align::Inner;
  legacy.ended = RaggedEnd::Null;
  legacy.anchor = RaggedAnchor::Tail;
  legacy.min_streams = 2;
  legacy.skipnull = false;
  const auto converted = to_ragged(legacy);
  expect(converted.domain == RaggedDomain::Shortest && converted.absent == RaggedAbsent::Null &&
             converted.alignment == RaggedAlignment::Tail && converted.min_support == 2 && converted.nulls == RaggedNulls::Propagate,
         "CatalogReduceOptions convert field by field");
  expect(TabelizePolicy{}.align == Align::Outer, "tabelize pads by default: the user asked for one table");
  expect(to_ragged(TabelizePolicy{}).domain == RaggedDomain::Longest, "the default TabelizePolicy keeps every record");
  expect(to_tabelize(d(OpClass::Rectangular), "t").align == Align::Outer, "Rectangular maps to Outer");
  RaggedPolicy fill = d(OpClass::Rectangular);
  fill.absent = RaggedAbsent::Fill;
  fill.fill = 7.0;
  expect(to_tabelize(fill, "t").fill == FillPolicy::Scalar && to_tabelize(fill, "t").fill_scalar == 7.0, "Fill maps to a scalar fill");
  RaggedPolicy tail_policy = d(OpClass::Rectangular);
  tail_policy.alignment = RaggedAlignment::Tail;
  expect_throw([&] { (void)to_tabelize(tail_policy, "t"); }, "tabelize cannot honour Tail alignment and must say so");

  // tabelize pads by default (the user asked for a table) and refuses or trims only when asked.
  expect(catalog.tabelize().ncases() == 6, "default tabelize keeps every record of the longest stream");
  expect_throw([&] { (void)catalog.tabelize(TabelizePolicy{.align = Align::Strict}); }, "Align::Strict refuses ragged keys");
  TabelizePolicy inner;
  inner.align = Align::Inner;
  expect(catalog.tabelize(inner).ncases() == 3, "Align::Inner is still available explicitly");
  expect(catalog.tabelize(d(OpClass::Rectangular)).ncases() == 6, "tabelize(RaggedPolicy) with the Rectangular defaults pads");
  RaggedPolicy unpadded = d(OpClass::Rectangular);
  unpadded.absent = RaggedAbsent::Skip;
  unpadded.materialize = RaggedMaterialize::Preserve;
  expect_throw([&] { (void)catalog.tabelize(unpadded); }, "a policy that does not pad refuses ragged keys");
  RaggedPolicy cut = d(OpClass::Rectangular);
  cut.domain = RaggedDomain::Shortest;
  cut.loss = RaggedLoss::Error;
  expect_throw([&] { (void)catalog.tabelize(cut); }, "tabelize(RaggedPolicy) honours loss=Error");

  // Reductions use the layout: Inner with tail alignment reduces the aligned tails.
  CatalogReduceOptions tails;
  tails.axis = Axis::Key;
  tails.align = Align::Inner;
  tails.anchor = RaggedAnchor::Tail;
  expect(near_all(stream_values(catalog.sum(tails)), {4.3, 6.5, 6.21}),
         "Inner + Tail sums the last three records of each stream");
  CatalogReduceOptions heads = tails;
  heads.anchor = RaggedAnchor::Head;
  expect(near_all(stream_values(catalog.sum(heads)), {8.5, 5.9, 5.3}), "Inner + Head sums the first three records");
}

void test_observation_domains() {
  using pluss::mic::AlignmentMap;
  using pluss::mic::ObservationDomain;
  using pluss::mic::ObservationState;
  const auto dense = ObservationDomain::dense(3);
  expect(dense.form() == ObservationDomain::Form::Dense && dense.size() == 3 &&
             dense.logical_extent() == 3 && dense.positions().empty() &&
             dense.locate(2).physical_position == 2 &&
             dense.locate(3).state == ObservationState::Absent,
         "dense domain uses the identity mapping without a row index");
  const auto ranged = ObservationDomain::range(4, 2);
  expect(ranged.form() == ObservationDomain::Form::Range && ranged.logical_extent() == 6 &&
             ranged.locate(4).physical_position == 0 &&
             ranged.locate(5).physical_position == 1 &&
             ranged.locate(3).state == ObservationState::Absent,
         "range domain maps an aligned tail without a row index");
  const auto sparse = ObservationDomain::sparse({0, 2, 5});
  expect(sparse.form() == ObservationDomain::Form::Sparse && sparse.size() == 3 &&
             sparse.logical_extent() == 6 && sparse.locate(2).physical_position == 1 &&
             sparse.locate(1).state == ObservationState::Absent &&
             sparse.locate(5).with_validity(false).state == ObservationState::Null &&
             sparse.locate(1).with_validity(false).state == ObservationState::Absent,
         "sparse domain distinguishes interior absence from an invalid observation");
  expect_pluss_error([&] { (void)ObservationDomain::dense(-1); },
                     "negative dense extent raises pluss::Error");
  expect_pluss_error([&] { (void)ObservationDomain::range(-1, 3); },
                     "negative range start raises pluss::Error");
  expect_pluss_error([&] { (void)ObservationDomain::sparse({0, 2, 2}); },
                     "duplicate sparse position raises pluss::Error");
  expect_pluss_error([&] { (void)ObservationDomain::sparse({2, 1}); },
                     "unordered sparse positions raise pluss::Error");
  const auto positional = AlignmentMap::positional(sparse, 7);
  expect(positional.implicit() && positional.locate(2).physical_position == 1 &&
             positional.locate(1).state == ObservationState::Absent &&
             positional.locate(6).state == ObservationState::Absent,
         "positional alignment preserves sparse holes without a gather vector");
  const auto gathered = AlignmentMap::gather({2, -1, 0});
  expect(!gathered.implicit() && gathered.locate(0).physical_position == 2 &&
             gathered.locate(1).state == ObservationState::Absent &&
             gathered.locate(2).physical_position == 0,
         "label alignment uses an explicit gather with absence distinct from null");
  const auto identity = AlignmentMap::gather({0, 1, 2});
  expect(identity.implicit() && identity.identity_for(3) && !identity.identity_for(2) &&
             identity.locate(2).physical_position == 2,
         "identity label alignment retains an implicit no-copy mapping");
  expect(!positional.identity_for(3) && !gathered.identity_for(3),
         "sparse and reordered mappings cannot use the identity fast path");
  expect_pluss_error([&] { (void)AlignmentMap::gather({0, -2}); },
                     "invalid gather position raises pluss::Error");

  const Catalog catalog(std::vector<std::pair<std::string, Stream>>{
      {"short", Stream(pluss::make_series({10.0, 0.0}), bool_mask({true, false}))},
      {"long", Stream(pluss::make_series({1.0, 2.0, 3.0}))},
  });
  const auto frame = catalog.tabelize(kPadded);
  const auto short_nulls = frame.features("short").isnull().as_series().host<bool>();
  expect(short_nulls == std::vector<bool>({false, true, true}) &&
             frame.features("long").as_series().host<double>() ==
                 std::vector<double>({1.0, 2.0, 3.0}),
         "Catalog positional alignment preserves both stored null and padded absence");

  constexpr std::uint64_t precise = (std::uint64_t{1} << 53) + 17;
  const Catalog exact(std::vector<std::pair<std::string, Stream>>{
      {"wide", Stream(pluss::make_series(std::vector<std::uint64_t>{precise, precise + 1}, {2}))},
  });
  expect(exact.tabelize(kPadded).features("wide").as_series().host<std::uint64_t>() ==
             std::vector<std::uint64_t>({precise, precise + 1}),
         "rectangular interop preserves wide integers without text conversion");
}

void test_catalog_join_policy() {
  using namespace pluss::kindle;
  const auto left = jagged_catalog({{1.0, 2.0, 3.0}});   // stream "s0"
  Catalog right(std::vector<std::pair<std::string, Stream>>{
      {"s0", dstream({2.0, 3.0, 4.0})},
      {"payload", dstream({20.0, 30.0, 40.0})},
  });
  CatalogJoinSpec spec;
  spec.left_keys = {"s0"};
  spec.right_keys = {"s0"};

  const auto inner = left.join_detailed(right, spec);
  expect(stream_values(inner.catalog.keys("s0")) == std::vector<double>({2.0, 3.0}) &&
             stream_values(inner.catalog.keys("payload")) == std::vector<double>({20.0, 30.0}),
         "Catalog::join matches on the key streams");
  expect(inner.report.match.left_dropped == 1 && inner.report.match.right_dropped == 1, "the report counts omitted records");

  CatalogJoinOptions refuse;
  refuse.ragged.loss = RaggedLoss::Error;
  expect_throw([&] { (void)left.join(right, spec, refuse); }, "loss=Error refuses a join that omits records");

  spec.how = pluss::relational::JoinHow::Outer;
  const auto outer = left.join_detailed(right, spec, refuse);   // an outer join omits nothing
  expect(outer.report.output_records == 4 && outer.report.match.left_dropped == 0 && outer.report.match.right_dropped == 0,
         "an outer join passes loss=Error");

  CatalogJoinOptions bad_policy;
  bad_policy.ragged.alignment = RaggedAlignment::Label;
  expect_throw([&] { (void)left.join(right, spec, bad_policy); }, "label alignment is not a join mode");
  CatalogJoinOptions bad_absent;
  bad_absent.ragged.absent = RaggedAbsent::Fill;
  bad_absent.ragged.fill = 0.0;
  expect_throw([&] { (void)left.join(right, spec, bad_absent); }, "a join has no padding to fill: absent must be Skip or Null");
}


std::vector<double> reduce_ref(const std::vector<double>& values, const std::vector<std::int64_t>& source,
                               std::int64_t shift, std::int64_t lo, std::int64_t hi, const std::string& op,
                               bool unbiased, bool* ok) {
  std::vector<double> xs;
  for (auto e = lo; e < hi; ++e) {
    const auto p = source[static_cast<std::size_t>(e)] + shift;
    if (p < 0 || p >= static_cast<std::int64_t>(values.size())) continue;
    if (std::isnan(values[static_cast<std::size_t>(p)])) continue;
    xs.push_back(values[static_cast<std::size_t>(p)]);
  }
  *ok = true;
  const double n = static_cast<double>(xs.size());
  if (op == "count") return {n};
  if (op == "ndistinct") {
    std::sort(xs.begin(), xs.end());
    return {static_cast<double>(std::unique(xs.begin(), xs.end()) - xs.begin())};
  }
  if (xs.empty()) { *ok = false; return {0.0}; }
  double s = 0.0;
  for (double x : xs) s += x;
  if (op == "sum") return {s};
  if (op == "mean") return {s / n};
  if (op == "min") return {*std::min_element(xs.begin(), xs.end())};
  if (op == "max") return {*std::max_element(xs.begin(), xs.end())};
  if (op == "median") {
    std::sort(xs.begin(), xs.end());
    const auto m = xs.size() / 2;
    return {xs.size() % 2 ? xs[m] : 0.5 * (xs[m - 1] + xs[m])};
  }
  const double ddof = unbiased ? 1.0 : 0.0;
  if (n - ddof <= 0.0) { *ok = false; return {0.0}; }
  double ss = 0.0;
  for (double x : xs) ss += (x - s / n) * (x - s / n);
  const double var = ss / (n - ddof);
  return {op == "std" ? std::sqrt(var) : var};
}

void test_stream_reduce_groups_and_expand() {
  using namespace pluss::kindle;
  const Stream values = dstream({1.0, 2.0, 3.0, 4.0, 5.0, 6.0});
  // Groups: {1,2,3}, {} (empty), {4,5}, {0}
  const std::vector<std::int64_t> source = {0, 1, 2, 3, 4, 0};
  const std::vector<std::int64_t> offsets = {0, 3, 3, 5, 6};
  const auto sum = values.reduce_groups(source, 0, offsets, GroupReduce::Sum);
  expect(stream_values(sum) == std::vector<double>({6.0, 0.0, 9.0, 1.0}) &&
             stream_valid(sum) == std::vector<bool>({true, false, true, true}),
         "an empty group has no sum: it is a null, not a zero");
  const auto count = values.reduce_groups(source, 0, offsets, GroupReduce::Count);
  expect(stream_values(count) == std::vector<double>({3.0, 0.0, 2.0, 1.0}) && stream_valid(count) == std::vector<bool>(4, true),
         "an empty group has a count of 0");
  expect(stream_values(values.reduce_groups(source, 0, offsets, GroupReduce::Mean)) == std::vector<double>({2.0, 0.0, 4.5, 1.0}),
         "group means");
  // A shift moves the record indices to stream positions: records {0,1} at shift 1 are positions {1,2}.
  expect(stream_values(values.reduce_groups({0, 1}, 1, {0, 2}, GroupReduce::Sum)) == std::vector<double>({5.0}),
         "shift maps record indices to stream positions");
  // Entries outside the stream and nulls are skipped, not errors.
  expect(stream_values(values.reduce_groups({0, 99, -1, 2}, 0, {0, 4}, GroupReduce::Sum)) == std::vector<double>({4.0}),
         "entries outside the stream are skipped");
  const Stream with_nulls = with_nulls_stream({1.0, 2.0, 3.0}, {true, false, true});
  expect(stream_values(with_nulls.reduce_groups({0, 1, 2}, 0, {0, 3}, GroupReduce::Count)) == std::vector<double>({2.0}) &&
             stream_values(with_nulls.reduce_groups({0, 1, 2}, 0, {0, 3}, GroupReduce::Sum)) == std::vector<double>({4.0}),
         "null values are skipped by every reduction");
  expect(std::isnan(stream_values(dstream({1.0, std::nan(""), 3.0}).reduce_groups({0, 1, 2}, 0, {0, 3}, GroupReduce::Mean))[0]),
         "NaN is a value: a mean over it is NaN, not the mean of the other values");
  const auto var = values.reduce_groups(source, 0, offsets, GroupReduce::Var);
  expect(stream_valid(var) == std::vector<bool>({true, false, true, false}) && near_all({stream_values(var)[0], stream_values(var)[2]}, {1.0, 0.5}),
         "unbiased variance needs two values");
  expect(stream_valid(values.reduce_groups(source, 0, offsets, GroupReduce::Var, false))[3], "population variance of one value is defined");

  // Count and Ndistinct work on text too; the rest refuse.
  const Stream words_s(pluss::make_note(std::vector<std::string>{"a", "b", "a", "c"}, {4}));
  expect(stream_values(words_s.reduce_groups({0, 1, 2, 3}, 0, {0, 4}, GroupReduce::Ndistinct)) == std::vector<double>({3.0}) &&
             stream_values(words_s.reduce_groups({0, 1, 2, 3}, 0, {0, 4}, GroupReduce::Count)) == std::vector<double>({4.0}),
         "counting reductions work on text");
  expect_throw([&] { (void)words_s.reduce_groups({0}, 0, {0, 1}, GroupReduce::Sum); }, "sum of text should be rejected");
  expect_throw([&] { (void)values.reduce_groups({0}, 0, {0, 2}, GroupReduce::Sum); }, "offsets must end at source.size()");
  expect_throw([&] { (void)values.reduce_groups({0, 1}, 0, {0, 2, 1, 2}, GroupReduce::Sum); }, "offsets must be non-decreasing");

  // Randomized comparison with a naive implementation, including a size that takes the parallel path.
  std::mt19937_64 rng(4242);
  const std::vector<std::string> ops = {"count", "ndistinct", "sum", "mean", "median", "min", "max", "std", "var"};
  const std::vector<GroupReduce> kinds = {GroupReduce::Count, GroupReduce::Ndistinct, GroupReduce::Sum, GroupReduce::Mean,
                                          GroupReduce::Median, GroupReduce::Min, GroupReduce::Max, GroupReduce::Std,
                                          GroupReduce::Var};
  for (int trial = 0; trial < 40; ++trial) {
    const std::size_t n = 1 + rng() % 200;
    std::vector<double> data(n);
    for (auto& x : data) x = (rng() % 9 == 0) ? std::nan("") : static_cast<double>(rng() % 20);
    const std::int64_t shift = static_cast<std::int64_t>(rng() % 5) - 2;
    const std::size_t groups = 1 + rng() % (trial == 39 ? 5000 : 12);
    std::vector<std::int64_t> src, offs{0};
    for (std::size_t g = 0; g < groups; ++g) {
      const std::size_t len = rng() % (trial == 39 ? 6 : 15);
      for (std::size_t e = 0; e < len; ++e) src.push_back(static_cast<std::int64_t>(rng() % (n + 6)) - 3);
      offs.push_back(static_cast<std::int64_t>(src.size()));
    }
    const Stream s = nan_marked_null_stream(data);
    for (std::size_t o = 0; o < ops.size(); ++o) {
      const bool unb = (rng() % 2) == 0;
      const auto got = s.reduce_groups(src, shift, offs, kinds[o], unb);
      const auto gv = stream_values(got);
      const auto gok = stream_valid(got);
      for (std::size_t g = 0; g < groups; ++g) {
        bool ok = true;
        const auto want = reduce_ref(data, src, shift, offs[g], offs[g + 1], ops[o], unb, &ok);
        expect(gok[g] == ok && (!ok || std::fabs(gv[g] - want[0]) < 1e-9 * (1.0 + std::fabs(want[0]))),
               "reduce_groups " + ops[o] + " should match the reference");
      }
    }
  }

  // expand composes two hops without a table in between.
  namespace rel = pluss::relational;
  rel::MatchResult hop2;                       // mid records 0..3 -> leaves
  hop2.left = {0, 0, 1, 3};
  hop2.right = {10, 11, 12, 13};               // mid 0 has leaves 10,11; mid 1 has 12; mid 3 has 13; mid 2 none
  const auto e = rel::expand({0, 1, 1}, {0, 1, 2}, hop2, 4, false);
  expect(e.root == std::vector<std::int64_t>({0, 0, 1}) && e.leaf == std::vector<std::int64_t>({10, 11, 12}),
         "expand fans a pair out to its partners and drops a pair with none");
  const auto kept = rel::expand({0, 1, 1}, {0, 1, 2}, hop2, 4, true);
  expect(kept.root == std::vector<std::int64_t>({0, 0, 1, 1}) && kept.leaf == std::vector<std::int64_t>({10, 11, 12, -1}),
         "keep_unmatched keeps a partnerless pair as (root, -1)");
  expect(rel::expand({5, 6}, {-1, 0}, hop2, 4, true).leaf == std::vector<std::int64_t>({-1, 10, 11}),
         "a missing mid record survives as -1 when unmatched pairs are kept");

  // match_keys is the matching half of join.
  const Catalog a(std::vector<std::pair<std::string, Stream>>{{"k", dstream({1.0, 2.0, 2.0, 5.0})}});
  const Catalog b(std::vector<std::pair<std::string, Stream>>{{"k", dstream({2.0, 5.0, 7.0})}});
  const auto m = a.match_keys(b, {"k"}, {"k"}, rel::JoinHow::Inner);
  expect(m.pairs.left == std::vector<std::int64_t>({1, 2, 3}) && m.pairs.right == std::vector<std::int64_t>({0, 0, 1}) &&
             m.left.domain() == 4 && m.right.domain() == 3 && m.left.shift_of("k") == 0,
         "match_keys returns the record pairs and both layouts");
}

void test_catalog_construction_and_selection() {
  const auto base = make_base_catalog();
  expect(base.nkeys() == base.nkeys(), "Catalog::size should match nkeys");
  expect(base.shape() == std::make_pair<std::int64_t, std::int64_t>(5, 6),
         "Catalog::shape should be (max record count, number of keys)");

  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"short", Stream(pluss::make_series(std::vector<double>{1.0, 2.0}, {2}))},
      {"long", Stream(pluss::make_note(std::vector<std::string>{"a", "b", "c"}, {3}))},
  });
  expect(ragged.shape() == std::make_pair<std::int64_t, std::int64_t>(3, 2),
         "Catalog::shape should support length-heterogeneous streams");
  expect(ragged.minentries() == 2, "Catalog::minrows should inspect ragged catalogs");
  expect(ragged.maxentries() == 3, "Catalog::maxrows should inspect ragged catalogs");
  expect_throw([&]() { (void)ragged.nentries(); }, "Catalog::nrows should throw for ragged catalogs");

  using namespace pluss::kindle::literals;
  const auto via_named = Catalog({
      "id"_k = base.keys("id"),
      "city"_k = base.keys("city"),
  });
  const auto via_pairs = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"id", base.keys("id")},
      {"city", base.keys("city")},
  });
  std::vector<std::pair<std::string, Stream>> vec_items{
      {"id", base.keys("id")},
      {"city", base.keys("city")},
  };
  const auto via_vector = Catalog(std::move(vec_items));
  expect(via_named.nkeys() == 2, "named constructor mismatch");
  expect(via_pairs.nkeys() == 2, "pair constructor mismatch");
  expect(via_vector.nkeys() == 2, "vector constructor mismatch");

  expect(base.keyaxis().series().nkeys() == 2, "series projection mismatch");
  expect(base.keyaxis().note().nkeys() == 2, "note projection mismatch");
  expect(base.keyaxis().timeline().nkeys() == 2,
         "timeline projection should include every canonical temporal stream");
  expect(base.keyaxis().like("time").nkeys() == 2, "keyaxis().like should select matching keys");
  expect(base.keyaxis().match("time_index").nkeys() == 1 && base.keyaxis().match("time_index").contains("time_index"),
         "keyaxis().match should regex-select keys");
  const auto prefixed = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"src_id", base.keys("id")},
      {"src_city", base.keys("city")},
      {"stamp", base.keys("timestamp")},
  });
  expect(prefixed.keyaxis().prefix("src_").nkeys() == 2, "keyaxis().prefix should filter matching keys");
  expect(prefixed.keyaxis().prefix("src_").contains("src_id"), "keyaxis().prefix should keep prefixed keys");
  expect(!prefixed.keyaxis().prefix("src_").contains("stamp"), "keyaxis().prefix should exclude non-matching keys");

  const auto suffixed = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"id_raw", base.keys("id")},
      {"city_raw", base.keys("city")},
      {"timestamp", base.keys("timestamp")},
  });
  expect(suffixed.keyaxis().suffix("_raw").nkeys() == 2, "keyaxis().suffix should filter matching keys");
  expect(suffixed.keyaxis().suffix("_raw").contains("id_raw"), "keyaxis().suffix should keep suffixed keys");
  expect(!suffixed.keyaxis().suffix("_raw").contains("timestamp"), "keyaxis().suffix should exclude non-matching keys");

  const auto h = base.head(2);
  const auto t = base.tail(2);
  const auto s = base.slice(1, 4);
  const auto i = base.slice(0, 3);
  expect(h.nentries() == 2, "head row count mismatch");
  expect(t.nentries() == 2, "tail row count mismatch");
  expect(s.nentries() == 3, "slice row count mismatch");
  expect(i.nentries() == 3, "iloc row count mismatch");

  const auto filt = base.filter(bool_mask({true, false, true, true, false}));
  const auto where = base.where(bool_mask({true, false, true, true, false}));
  expect(filt.nentries() == 3, "filter row count mismatch");
  expect(where.nentries() == 3, "where row count mismatch");

  const auto taken = base.take(std::vector<std::int64_t>{0, 2, 4});
  expect(taken.nentries() == 3, "take row count mismatch");

  const auto sampled_a = base.sample(2, 42);
  const auto sampled_b = base.sample(2, 42);
  expect(sampled_a.keys("id").as_series().host<std::int64_t>()
             == sampled_b.keys("id").as_series().host<std::int64_t>(),
         "sample with same seed should be deterministic");

  const auto queried = base.query([](const Catalog& c) {
    return (c.keys("id") > 2.0).as_series();
  });
  expect(queried.nentries() == 3, "query row count mismatch");

  const auto selected = base.keys({"id", "city"});
  const auto dropped = base.drop(std::vector<std::string>{"time_index"});
  const auto renamed = base.rename({{"metric", "distance"}});
  expect(selected.nkeys() == 2, "select key count mismatch");
  expect(dropped.nkeys() == base.nkeys() - 1, "drop key count mismatch");
  expect(renamed.contains("distance"), "rename should create distance key");

  expect_throw([&]() { (void)base.keys({"missing_key"}); }, "keys unknown key should throw");

  auto replaced = base;
  replaced.set("id") = base.keys("id") + 100.0;
  const auto chosen = Catalog::select(
      {pluss::table::Shelf(bool_mask({true, false, true, false, false}))},
      {replaced},
      base);
  expect(chosen.keys("id").as_series().host<std::int64_t>() == std::vector<std::int64_t>({103, 1, 102, 5, 4}),
         "Catalog::select should choose row-wise between catalogs");
  expect(note_values(chosen.keys("city").as_note()) == note_values(base.keys("city").as_note()),
         "Catalog::select should preserve untouched streams");
}

void test_catalog_label_alignment() {
  const auto left = labeled_series({1.0, 2.0, 3.0}, {"A", "B", "C"});
  const auto right = labeled_series({30.0, 10.0, 40.0}, {"C", "A", "D"});
  const auto labeled = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"left", left},
      {"right", right},
  });

  pluss::kindle::TabelizePolicy policy;
  policy.align_by = pluss::kindle::AlignBy::Label;
  policy.align = pluss::kindle::Align::Inner;
  const auto inner = labeled.tabelize(policy);
  expect(inner.ncases() == 2, "Catalog::tabelize(label, inner) should keep intersecting labels");
  expect(note_values(inner.labels().values().cast().note().as_note())
             == std::vector<std::string>({"A", "C"}),
         "Catalog::tabelize(label, inner) should preserve anchor label order");
  expect(inner.features("right").as_series().host<double>() == std::vector<double>({10.0, 30.0}),
         "Catalog::tabelize(label, inner) should align values by label");

  policy.align = pluss::kindle::Align::Outer;
  const auto outer = labeled.tabelize(policy);
  expect(outer.ncases() == 4, "Catalog::tabelize(label, outer) should take label union");
  expect(note_values(outer.labels().values().cast().note().as_note())
             == std::vector<std::string>({"A", "B", "C", "D"}),
         "Catalog::tabelize(label, outer) should keep anchor labels then append new labels");
  const auto right_values = outer.features("right").as_series().host<double>();
  expect(right_values[0] == 10.0 && right_values[2] == 30.0 && right_values[3] == 40.0,
         "Catalog::tabelize(label, outer) should gather present numeric values without text conversion");
  expect(pluss::table::detail::validity_mask(outer.features("right"))->host<bool>() ==
             std::vector<bool>({true, false, true, true}),
         "Catalog::tabelize(label, outer) should mask absent entries");

  constexpr std::uint64_t precise = (std::uint64_t{1} << 53) + 17;
  const auto wide_label = pluss::table::Shelf(pluss::make_note({"B", "A"}));
  const Catalog exact_labeled(std::vector<std::pair<std::string, Stream>>{
      {"anchor", labeled_series({1.0, 2.0}, {"A", "B"})},
      {"wide", Stream(pluss::make_series(std::vector<std::uint64_t>{precise, precise + 1}, {2}),
                      std::nullopt, wide_label)},
  });
  policy.align = pluss::kindle::Align::Inner;
  expect(exact_labeled.tabelize(policy).features("wide").as_series().host<std::uint64_t>() ==
             std::vector<std::uint64_t>({precise + 1, precise}),
         "Catalog::tabelize(label, inner) should preserve wide integers when reordering");

  policy.align = pluss::kindle::Align::Strict;
  expect_throw([&]() { (void)labeled.tabelize(policy); },
               "Catalog::tabelize(label, strict) should reject different label order");

  const auto unlabeled = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"long", Stream(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0}, {3}))},
      {"short", Stream(pluss::make_series(std::vector<double>{1.0, 2.0}, {2}))},
  });
  policy.align_by = pluss::kindle::AlignBy::Pos;
  policy.align = pluss::kindle::Align::Strict;
  expect_throw([&]() { (void)unlabeled.tabelize(policy); },
               "Catalog::tabelize(pos, strict) should reject length mismatch");

  const Catalog with_empty(std::vector<std::pair<std::string, Stream>>{
      {"full", Stream(pluss::make_series(std::vector<double>{1.0, 2.0}, {2}))},
      {"empty", Stream(pluss::make_series(std::vector<double>{}, {0}))},
  });
  policy.align = pluss::kindle::Align::Outer;
  const auto padded = with_empty.tabelize(policy);
  expect(padded.features("empty").size() == 2 &&
             pluss::table::detail::validity_mask(padded.features("empty"))->host<bool>() ==
                 std::vector<bool>({false, false}),
         "Catalog::tabelize should pad an empty typed stream with nulls");
}

void test_catalog_stream_math_parity() {
  const Catalog ragged(std::vector<std::pair<std::string, Stream>>{
      {"values", Stream(pluss::make_series(std::vector<double>{1.25, 2.5, 3.75}, {3}))},
      {"short", Stream(pluss::make_series(std::vector<double>{4.0, 5.0}, {2}))},
      {"text", Stream(pluss::make_note({"a", "b"}))},
  });
  const auto added = ragged.add(2.0);
  expect(added.keys("values").as_series().host<double>() ==
             std::vector<double>({3.25, 4.5, 5.75}),
         "Catalog scalar arithmetic should delegate to numeric streams");
  expect(added.keys("short").size() == 2 && added.keys("text").as_note().at(0) == "a",
         "Catalog scalar arithmetic should retain ragged lengths and text streams");
  expect(ragged.rsub(10.0).keys("short").as_series().host<double>() ==
             std::vector<double>({6.0, 5.0}),
         "Catalog reverse subtraction should use the stream's operand order");
  expect(ragged.round().keys("values").as_series().host<double>() ==
             ragged.keys("values").round().as_series().host<double>(),
         "Catalog round should delegate to Stream");
  expect(ragged.cumsum().keys("short").as_series().host<double>() ==
             std::vector<double>({4.0, 9.0}),
         "Catalog cumulative operations should preserve each stream's domain");
  const auto numeric = ragged.keys({"values", "short"});
  expect(numeric.lt(2.5).keys("values").as_series().host<bool>() ==
             std::vector<bool>({true, false, false}),
         "Catalog scalar comparisons should delegate to Stream");
  expect(numeric.lt(2.5, false).keys("values").as_series().host<bool>() ==
             std::vector<bool>({true, true, false}),
         "Catalog nonstrict comparison should include equality");
  expect(ragged.keys({"text"}).eq("a").keys("text").as_series().host<bool>() ==
             std::vector<bool>({true, false}),
         "Catalog text comparisons should delegate to Stream");
}

void test_catalog_observation_states() {
  const Catalog catalog(std::vector<std::pair<std::string, Stream>>{
      {"long", Stream(pluss::make_series(std::vector<double>{1.0, 99.0, 3.0}, {3}),
                      bool_mask({true, false, true}))},
      {"short", Stream(pluss::make_series(std::vector<double>{2.0}, {1}))},
  });
  expect(catalog.isabsent().keys("short").as_series().host<bool>() ==
             std::vector<bool>({false, true, true}),
         "Catalog::isabsent should mark positions beyond a stream's domain");
  expect(catalog.isnull(pluss::kindle::TabelizePolicy{.align = pluss::kindle::Align::Outer}).keys("long").as_series().host<bool>() ==
             std::vector<bool>({false, true, false}),
         "Catalog::isnull(policy) should mark existing null cells only");
  expect(catalog.isnull(pluss::kindle::TabelizePolicy{.align = pluss::kindle::Align::Outer}).keys("short").as_series().host<bool>() ==
             std::vector<bool>({false, false, false}),
         "Catalog::isnull(policy) should not classify absent cells as null");
  expect(catalog.notnull(pluss::kindle::TabelizePolicy{.align = pluss::kindle::Align::Outer}).keys("long").as_series().host<bool>() ==
             std::vector<bool>({true, false, true}),
         "Catalog::notnull(policy) should mark existing valid cells only");
  const auto filled = catalog.fillabsent(0.0);
  expect(filled.keys("short").as_series().host<double>() ==
             std::vector<double>({2.0, 0.0, 0.0}),
         "Catalog::fillabsent should extend and fill only missing positions");
  expect(filled.isnull(pluss::kindle::TabelizePolicy{.align = pluss::kindle::Align::Outer}).keys("long").as_series().host<bool>() ==
             std::vector<bool>({false, true, false}),
         "Catalog::fillabsent should preserve existing null cells");
  expect(filled.isabsent().keys("short").as_series().host<bool>() ==
             std::vector<bool>({false, false, false}),
         "Catalog::fillabsent should turn absent cells into values");

  const Catalog labeled(std::vector<std::pair<std::string, Stream>>{
      {"a", labeled_series({1.0, 2.0}, {"A", "B"})},
      {"b", labeled_series({3.0, 4.0}, {"B", "C"})},
  });
  expect(labeled.isabsent().keys("b").as_series().host<bool>() ==
             std::vector<bool>({true, false, false}),
         "Catalog::isabsent should locate interior gaps by label");
  const auto label_filled = labeled.fillabsent(0.0);
  expect(label_filled.keys("b").as_series().host<double>() ==
             std::vector<double>({0.0, 3.0, 4.0}),
         "Catalog::fillabsent should fill label gaps without retyping values");
}

void test_catalog_sort_group_missing() {
  const auto base = make_base_catalog();
  const auto sorted = base.sort("id", true);
  const auto id_sorted = sorted.keys("id").as_series().host<std::int64_t>();
  expect((id_sorted == std::vector<std::int64_t>{1, 2, 3, 4, 5}), "sort(id) order mismatch");

  const auto sorted_by = base.sort({"city", "id"}, {true, false});
  expect(sorted_by.nentries() == 5, "sort(keys) should preserve row count");

  const auto groups = base.group().by("city").split();
  expect(groups.size() == 3, "group_by(city) should produce 3 buckets");
  expect(groups.find("Accra") != groups.end(), "group_by(city) missing Accra");
  expect(groups.at("Accra").nentries() == 2, "Accra group row count mismatch");

  const auto filled = base.keys({"metric"}).fillnull(0.0);
  const auto dropped = base.keys({"metric"}).dropnull();
  const auto ffilled = base.keys({"metric"}).ffill();
  const auto bfilled = base.keys({"metric"}).bfill();
  const auto nulls = base.keys({"metric"}).isnull();
  const auto not_nulls = base.keys({"metric"}).notnull();
  const auto invalid = base.keys({"metric"}).invalid();
  expect(filled.nentries() == 5, "fillnull should not change row count");
  expect(filled.keys("metric").as_series().host<double>() == std::vector<double>({10.0, 0.0, 30.0, 40.0, 0.0}),
         "Catalog::fillnull(double, keys) should preserve valid values and replace only null rows");
  expect(dropped.nentries() == 3, "dropnull(metric) should drop null rows");
  expect(ffilled.nentries() == 5, "ffill should preserve row count");
  expect(bfilled.nentries() == 5, "bfill should preserve row count");
  expect(nulls.keys("metric").kind() == StreamKind::Series, "isnull should return Series stream");
  expect(not_nulls.keys("metric").kind() == StreamKind::Series, "notnull should return Series stream");
  expect(invalid.keys("metric").kind() == StreamKind::Series, "invalid should return Series stream");

  const std::array<std::int64_t, 1> shape4{4};
  const auto mixed_missing = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"note_col",
       Stream(pluss::make_note(std::vector<std::string>{"a", "", "c", ""}, shape4),
              bool_mask({true, false, true, false}))},
      {"ts_col",
       Stream(pluss::make_timeline({
                  "2024-01-01T00:00:00Z",
                  "2024-01-02T00:00:00Z",
                  "2024-01-03T00:00:00Z",
                  "2024-01-04T00:00:00Z",
              }),
              bool_mask({true, false, true, false}))},
      {"ti_col",
       Stream(pluss::make_timeline({
                  "2024-01-01T00:00:00Z",
                  "2024-01-02T00:00:00Z",
                  "2024-01-03T00:00:00Z",
                  "2024-01-04T00:00:00Z",
              }),
              bool_mask({true, false, true, false}))},
  });

  const auto note_filled = mixed_missing.keys({"note_col"}).fillnull("missing");
  expect(std::string(note_filled.keys("note_col").as_note().at(1)) == "missing",
         "Catalog::fillnull(string, keys) should replace null Note values");
  expect(!pluss::kindle::detail::has_mask(note_filled.keys("note_col")),
         "Catalog::fillnull(string, keys) should clear Note mask when fully resolved");
  const auto note_untouched_by_double = mixed_missing.keys({"note_col"}).fillnull(0.0);
  expect(pluss::kindle::detail::has_mask(note_untouched_by_double.keys("note_col")),
         "Catalog::fillnull(double, keys) should skip Note streams instead of throwing");
  expect(std::string(note_untouched_by_double.keys("note_col").as_note().at(0)) == "a",
         "Catalog::fillnull(double, keys) should leave Note payload untouched");

  const auto ts_fill = pluss::make_timeline("2024-01-31T00:00:00Z");
  const auto ts_filled = mixed_missing.keys({"ts_col"}).fillnull(ts_fill);
  const auto ts_ticks = ts_filled.keys("ts_col").as_timeline().ticks();
  const auto ts_fill_tick = ts_fill.ticks()[0];
  expect(ts_ticks[1] == ts_fill_tick && ts_ticks[3] == ts_fill_tick,
         "Catalog::fillnull(Timeline, keys) should replace null Timeline values");
  expect(!pluss::kindle::detail::has_mask(ts_filled.keys("ts_col")),
         "Catalog::fillnull(Timeline, keys) should clear Timeline mask when fully resolved");
  const auto ts_untouched_by_string = mixed_missing.keys({"ts_col"}).fillnull("missing");
  expect(pluss::kindle::detail::has_mask(ts_untouched_by_string.keys("ts_col")),
         "Catalog::fillnull(string, keys) should skip Timeline streams instead of throwing");

  const auto ti_fill = pluss::make_timeline("2024-02-01T00:00:00Z");
  const auto ti_filled = mixed_missing.keys({"ti_col"}).fillnull(ti_fill);
  const auto ti_ticks = ti_filled.keys("ti_col").as_timeline().ticks();
  const auto ti_fill_tick = ti_fill.ticks()[0];
  expect(ti_ticks[1] == ti_fill_tick && ti_ticks[3] == ti_fill_tick,
         "Catalog::fillnull(Timeline, keys) should replace null Timeline values");
  expect(!pluss::kindle::detail::has_mask(ti_filled.keys("ti_col")),
         "Catalog::fillnull(Timeline, keys) should clear Timeline mask when fully resolved");
  const auto ti_filled_by_timeline = mixed_missing.keys({"ti_col"}).fillnull(ts_fill);
  const auto ti_from_timeline_ticks = ti_filled_by_timeline.keys("ti_col").as_timeline().ticks();
  expect(ti_from_timeline_ticks[1] == ts_fill_tick && ti_from_timeline_ticks[3] == ts_fill_tick,
         "Catalog::fillnull(Timeline, keys) should fill selected Timeline streams");

  const auto id_as_note = base.keys({"id"}).cast().note();
  const auto ts_as_series = base.keys({"timestamp"}).cast(
      pluss::table::ShelfCastOptions{.series_dtype = pluss::codem::ScalarType::Int64}).series();
  const auto id_as_f64 = base.keys({"id"}).astype(pluss::codem::ScalarType::Float64);
  expect(id_as_note.keys("id").kind() == StreamKind::Note, "cast(Note) id kind mismatch");
  expect(ts_as_series.keys("timestamp").kind() == StreamKind::Series, "cast(Series) timestamp kind mismatch");
  expect(id_as_f64.keys("id").as_series().scalar_type() == pluss::codem::ScalarType::Float64,
         "astype(id,float64) scalar type mismatch");

  const auto city_distinct = base.keys("city").distinct();
  expect(city_distinct.size() == 3, "Catalog::distinct(key) should delegate to Stream::distinct");
  const auto selected_distinct = base.keys({"city"}).distinct();
  expect(selected_distinct.keys("city").size() == 3, "Catalog::distinct(keys) should transform selected key");
  expect(selected_distinct.nkeys() == 1 && selected_distinct.contains("city"),
         "Catalog::distinct(keys) should keep the projected key set");

  const auto city_freq = base.keys("city").freq();
  expect(city_freq.size() == 3, "Catalog::freq(key) should delegate to Stream::freq");
  expect(city_freq.has_label(), "Catalog::freq(key) result should carry value labels");
  const auto selected_freq = base.keys({"city"}).freq({.top = 2});
  expect(selected_freq.keys("city").size() == 2, "Catalog::freq(keys, top_n) should limit selected frequency");
  expect(selected_freq.nkeys() == 1 && selected_freq.contains("city"),
         "Catalog::freq(keys, top_n) should keep the projected key set");

  const auto city_ndistinct = base.keys("city").ndistinct();
  expect(static_cast<std::int64_t>(scalar_stream_to_double(city_ndistinct)) == 3,
         "Catalog::ndistinct(key) mismatch");
  const auto all_ndistinct = base.ndistinct();
  expect(all_ndistinct.nentries() == 1, "Catalog::ndistinct() should return scalar streams");
}

void test_catalog_and_archive_lvalue_name_ranges() {
  const auto base = make_base_catalog();
  const std::vector<std::string> keys{"id", "city"};
  const auto selected = base.keys(keys);
  expect(selected.nkeys() == 2, "Catalog lvalue select should accept reusable key vectors");

  const std::vector<std::string> metric{"metric"};
  const auto filled = base.keys(metric).fillnull(0.0);
  expect(filled.keys("metric").as_series().host<double>() == std::vector<double>({10.0, 0.0, 30.0, 40.0, 0.0}),
         "Catalog lvalue fillnull should delegate to selected keys");

  const auto casted = base.keys(keys).cast().note();
  expect(casted.keys("id").kind() == StreamKind::Note, "Catalog lvalue cast should delegate to selected keys");

  // An Atlas stacks frames over the same observations: both frames cover cases 0-2 (the checks below count keys only).
  const auto f0 = make_base_frame().slice(0, 3);
  const auto f1 = make_base_frame().slice(0, 3);
  const auto labels = pluss::table::Shelf(
      pluss::make_note(std::vector<std::string>{"batch_a", "batch_b"}, std::array<std::int64_t, 1>{2}));
  const pluss::table::Atlas atlas({f0, f1}, labels);
  const auto archive = atlas.kindelize();

  const auto archive_selected = archive.keys(keys);
  expect(archive_selected.catalog(0).nkeys() == 2, "Archive lvalue select should delegate to Catalog");

  const auto archive_freq = archive.keys(std::vector<std::string>{"city"}).freq({.top = 1});
  expect(archive_freq.catalog(0).keys("city").size() == 1,
         "Archive lvalue freq should delegate to Catalog");
}

void test_catalog_aggregates_apply_text_merge() {
  auto base = make_base_catalog();
  expect(std::fabs(scalar_stream_to_double(base.keys("id").sum()) - 15.0) < 1e-9, "sum(id) mismatch");
  expect(std::fabs(scalar_stream_to_double(base.keys("id").min()) - 1.0) < 1e-9, "min(id) mismatch");
  expect(std::fabs(scalar_stream_to_double(base.keys("id").max()) - 5.0) < 1e-9, "max(id) mismatch");
  expect(base.nentries() == 5, "catalog row count mismatch");

  const auto right = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"id", base.keys("id")},
      {"bonus", Stream(pluss::make_series(std::vector<double>{100, 200, 300, 400, 500}, {5}))},
  });
  const auto merged = base.merge(right, "id", "inner");
  expect(merged.contains("bonus"), "merge should include right-side feature");
  expect(merged.nentries() == 5, "merge row count mismatch");
  // merge supports left/right/outer too, and never drops a record silently.
  const auto first_two = right.head(2);
  expect(base.merge(first_two, "id", "inner").nentries() == 2, "inner merge keeps only matched records");
  const auto kept = base.merge(first_two, "id", "left");
  expect(kept.nentries() == 5 && kept.keys("bonus").size() == 5,
         "left merge keeps records that have no partner (as nulls)");
  expect(base.merge(first_two, "id", "outer").nentries() == 5, "outer merge keeps everything");
  expect_throw([&]() { (void)base.merge(right, "id", "sideways"); }, "merge should reject an unknown how");

  const auto applied = base.keys({"id"}).map([](const Stream& s) { return s + 10.0; });
  const auto applied_values = applied.keys("id").as_series().host<std::int64_t>();
  expect(applied_values[0] == 13, "keys().map should transform target field");

  const auto transformed_all = base.transform([](const Stream& s) { return s; });
  const auto transformed_one = base.keys({"id"}).map([](const Stream& s) { return s + 1.0; });
  expect(transformed_all.nentries() == base.nentries(), "transform(all) should preserve row count");
  expect(transformed_one.keys("id").as_series().host<std::int64_t>()[0] == 4,
         "keys().map should transform target field");

  const auto updated_id_only = base.keys({"id"}).map([](const Stream& s) { return s - 1.0; });
  expect(updated_id_only.keys("id").as_series().host<std::int64_t>()[0] == 2,
         "keys().map reassignment should update target field");

  expect_throw(
      [&]() {
        (void)base.keys({"id"}).map([](const Stream& s) { return s.head(2); });
      },
      "keys().map with size-changing fn should throw");

  const auto text_clean = base.clean("text");
  const auto keywords = base.keywords("text", 4);
  const auto similarity = base.similarity("text", "city", "cosine");
  const auto text_filtered = base.grep("text", "rain");
  const auto text_features = base.featurize("text");
  const auto text_stats = base.stats("text", "mean");
  const auto text_tfidf = base.tfidf("text");

  expect(text_clean.nentries() == 5, "clean should preserve row count");
  expect(keywords.contains("keyword") && keywords.contains("count"), "keywords should emit keyword/count");
  expect(similarity.contains("text__city_similarity"), "similarity key mismatch");
  expect(text_filtered.nentries() == 2, "grep('rain') row count mismatch");
  expect(text_features.contains("text_char_len"), "featurize missing text_char_len");
  expect(text_features.contains("text_word_count"), "featurize missing text_word_count");
  expect(text_stats.nentries() == 1, "stats should produce one row");
  expect(text_tfidf.contains("text_tfidf_norm"), "tfidf should add norm feature");
}

void test_catalog_mutation_tabelize_io() {
  using namespace pluss::kindle::literals;
  auto base = make_base_catalog();

  const DataFrame default_cases({
      {"city", pluss::make_note({"Accra", "Tema", "Kumasi"})},
      {"units", pluss::make_series({10.0, 7.0, 12.0})},
  });
  const auto default_cases_roundtrip = default_cases.kindelize().tabelize(kPadded);
  expect(default_cases_roundtrip.equals(default_cases),
         "kindelize/tabelize should preserve a numeric default case axis");

  base = base.assign("id_plus", base.keys("id") + 1.0);
  base.set("city_copy") = base.keys("city");
  base = base.assign({
      "ones"_k = Stream(pluss::make_series(std::vector<double>{1, 1, 1, 1, 1}, {5})),
  });
  base = base.assign({
      "flag"_k = Stream(pluss::make_series(std::vector<double>{0, 1, 0, 1, 0}, {5})),
  });
  base = base.drop({"flag"});
  expect(base.contains("id_plus"), "set should add id_plus");
  expect(base.contains("city_copy"), "set_ should add city_copy");
  expect(base.contains("ones"), "set should add ones");
  expect(!base.contains("flag"), "drop should remove flag");

  pluss::kindle::TabelizePolicy policy;
  policy.align = pluss::kindle::Align::Inner;
  policy.align_by = pluss::kindle::AlignBy::Label;
  policy.include_label_feature = true;
  policy.label_feature = "case";
  policy.collision = pluss::kindle::CollisionPolicy::Suffix;
  const auto frame = base.tabelize(policy);
  expect(frame.ncases() == 5, "tabelize row count mismatch");
  expect(frame.nfeatures() >= base.nkeys(), "tabelize feature count mismatch");
  expect(!base.to_string().empty(), "to_string should not be empty");
  expect(!base.to_json().empty(), "to_json should not be empty");
  expect(base.to_json().find("\"_type\": \"Catalog\"") != std::string::npos,
         "Catalog::to_json should emit a Catalog JSON object");
  expect(base.to_json().find("\"streams\"") != std::string::npos,
         "Catalog::to_json should include stream entries");
  expect(base.keys("id").to_json().find("\"_type\": \"Stream\"") != std::string::npos,
         "Stream::to_json should emit a Stream JSON object");
  expect(base.keys("id").to_json().find("\"values\"") != std::string::npos,
         "Stream::to_json should include values");

  std::int64_t iter_count = 0;
  for (const auto& key : base) {
    (void)key;
    ++iter_count;
  }
  expect(iter_count == base.nkeys(), "iterator should visit all keys");

  const auto out_path = temp_csv_path("catalog_save");
  base.save_csv(out_path.string());
  const auto reloaded = DataFrame::load_csv(out_path.string());
  expect(reloaded.ncases() == 5, "save_csv/load_csv roundtrip rows mismatch");

  auto txt_out = temp_csv_path("catalog_save_txt");
  txt_out.replace_extension(".txt");
  base.save_txt(txt_out.string(), pluss::loader::config_from({{"header", true}}));
  const auto txt_roundtrip = DataFrame::load_txt(txt_out.string(), {{"header", true}});
  expect(txt_roundtrip.ncases() == 5, "Catalog::save_txt roundtrip rows mismatch");

  auto json_out = temp_csv_path("catalog_save_json");
  json_out.replace_extension(".json");
  base.save_json(json_out.string());
  const auto json_roundtrip = DataFrame::load_json(json_out.string());
  expect(json_roundtrip.ncases() == 5, "Catalog::save_json roundtrip rows mismatch");

  auto save_as_json_out = temp_csv_path("catalog_save_as_json");
  save_as_json_out.replace_extension(".json");
  base.save_as("json", save_as_json_out.string(), pluss::loader::config_from({{"orient", "split"}}));
  const auto save_as_json_roundtrip = DataFrame::load_json(save_as_json_out.string());
  expect(save_as_json_roundtrip.ncases() == 5, "Catalog::save_as(json) roundtrip rows mismatch");

  const auto loaded_csv = Catalog::load_csv(data_file("messy_data.csv").string());
  expect(loaded_csv.nkeys() > 0, "load_csv should return non-empty catalog");

  const auto loaded_generic = Catalog::load(
      "csv",
      data_file("messy_data.csv").string(),
      pluss::loader::config_from({
          {"ncases", 8},
      }));
  expect(loaded_generic.nentries() == 8, "Catalog::load(csv, config) row count mismatch");

  pluss::loader::ReadCsvOptions opts;
  opts.ncases = 24;
  const auto keyed = Catalog::load_labeled(data_file("bank-full.csv").string(), "job", opts);
  expect(keyed.contains("_label"), "load_labeled should materialize _label key");

  const auto from_json = Catalog::from_json(
      R"([
  {"id": 1, "city": "Accra", "when": "2024-01-01T00:00:00Z"},
  {"id": 2, "city": "Kumasi"},
  {"id": 3, "city": "Tema", "when": "2024-01-03T00:00:00Z"}
])");
  expect(from_json.nkeys() == 3, "Catalog::from_json key count mismatch");
  expect(from_json.keys("id").kind() == StreamKind::Series, "Catalog::from_json id kind mismatch");
  expect(from_json.keys("city").kind() == StreamKind::Note, "Catalog::from_json city kind mismatch");
  expect(from_json.keys("when").kind() == StreamKind::Timeline, "Catalog::from_json when kind mismatch");

  auto json_path = temp_csv_path("catalog_json");
  json_path.replace_extension(".json");
  {
    std::ofstream out(json_path, std::ios::out | std::ios::trunc | std::ios::binary);
    expect(out.is_open(), "failed to create catalog json temp file");
    out << R"({"id":[1,2], "city":["Accra","Tema"]})";
  }
  const auto loaded_json = Catalog::load_json(json_path.string());
  expect(loaded_json.nkeys() == 2, "Catalog::load_json key count mismatch");
  expect(loaded_json.nentries() == 2, "Catalog::load_json row count mismatch");
  const auto loaded_json_generic = Catalog::load("json", json_path.string());
  expect(loaded_json_generic.nkeys() == loaded_json.nkeys(),
         "Catalog::load(json) should match Catalog::load_json");

  auto txt_path = temp_csv_path("catalog_txt");
  txt_path.replace_extension(".txt");
  {
    std::ofstream out(txt_path, std::ios::out | std::ios::trunc | std::ios::binary);
    expect(out.is_open(), "failed to create catalog txt temp file");
    out << "id city\n1 Accra\n2 Tema\n";
  }
  const auto loaded_txt = Catalog::load_txt(
      txt_path.string(),
      pluss::loader::config_from({
          {"txt_mode", "whitespace"},
          {"header", true},
      }));
  expect(loaded_txt.nkeys() == 2, "Catalog::load_txt key count mismatch");
  expect(loaded_txt.nentries() == 2, "Catalog::load_txt row count mismatch");
}

void test_archive_to_table_bridge() {
  const auto base = make_base_frame();
  // An Atlas stacks frames over the same observations: f0 and f1 hold different rows' values, both labelled as cases 0-2.
  const auto f0 = base.slice(0, 3).labels().reset(DataFrame::ResetLabelOptions{.drop = true});
  const auto f1 = base.slice(2, 5).labels().reset(DataFrame::ResetLabelOptions{.drop = true});
  const auto labels = pluss::table::Shelf(
      pluss::make_note(std::vector<std::string>{"batch_a", "batch_b"}, std::array<std::int64_t, 1>{2}));
  const pluss::table::Atlas atlas({f0, f1}, labels);

  const auto archive = atlas.kindelize();
  expect(archive.size() == archive.depth(), "Archive::size should match depth");
  expect(archive.nkeys() == 6, "Archive::nkeys mismatch");
  expect(archive.minkeys() == 6 && archive.maxkeys() == 6, "Archive key span mismatch");
  expect(archive.nrecords() == 3, "Archive::nrecords mismatch");
  expect(archive.minrecords() == 3 && archive.maxrecords() == 3, "Archive record span mismatch");
  expect(archive.shape() == std::make_tuple<std::int64_t, std::int64_t, std::int64_t>(2, 3, 6),
         "Archive::shape should be (depth, max records, max keys)");
  expect(archive.has("city") && !archive.has("missing"), "Archive::has should require key in every catalog");
  expect(archive.label().has(), "Archive::label().has should detect depth labels");
  expect(archive.label().values().size() == archive.depth(), "Archive::label().values size mismatch");
  expect(archive.dloc(0).nkeys() == 6, "Archive::dloc key count mismatch");
  expect(archive.loc("batch_b").nkeys() == 6, "Archive::loc(string) key count mismatch");
  expect(archive.head(1).depth() == 1, "Archive::head depth mismatch");
  expect(archive.tail(1).depth() == 1, "Archive::tail depth mismatch");
  expect(archive.slice_depth(0, 1).depth() == 1, "Archive::slice_depth mismatch");

  const auto sorted_desc = archive.label().sort(false);
  const auto sorted_labels = sorted_desc.label().values().to_shelf().cast().note().as_note();
  expect(std::string(sorted_labels.at(0)) == "batch_b", "Archive::sort_depth(desc) label mismatch");

  const auto relabeled = archive.label().set(
      Stream(pluss::make_note(std::vector<std::string>{"A", "B"}, std::array<std::int64_t, 1>{2})));
  expect(relabeled.label().has(), "Archive::label().set should set labels");

  const auto aligned = archive.label().align(
      Stream(pluss::make_note(std::vector<std::string>{"batch_b", "batch_a"}, std::array<std::int64_t, 1>{2})));
  const auto aligned_first = aligned.catalog(0).keys("id").as_series().host<std::int64_t>();
  expect(aligned_first == f1.features("id").as_series().host<std::int64_t>(),
         "Archive::label().align should reorder catalogs");
  expect(!relabeled.label().reset().label().has(), "Archive::label().reset should clear labels");

  const auto mapped = archive.map_catalogs([](const Catalog& c) { return c.keys({"id", "city"}); });
  expect(mapped.catalog(0).nkeys() == 2, "Archive::map_catalogs should transform each catalog");
  const auto reduced = archive.aggregate_depth([](const std::vector<Catalog>& cats) { return cats.front(); });
  expect(reduced.nkeys() == archive.catalog(0).nkeys(),
         "Archive::aggregate_depth should return reducer output");

  const auto selected = archive.keys({"id", "city"});
  const auto dropped = archive.drop({"time_index"});
  const auto renamed = archive.rename("city", "town");
  expect(selected.catalog(0).nkeys() == 2, "Archive::keys(names) should project each catalog");
  expect(dropped.catalog(0).nkeys() == 5, "Archive::drop should delegate to catalogs");
  expect(renamed.catalog(0).contains("town"), "Archive::rename should delegate to catalogs");
  expect(archive.keyaxis().series().catalog(0).nkeys() == 2, "Archive::keyaxis().series projection mismatch");
  expect(archive.keyaxis().like("time").catalog(0).nkeys() == 2, "Archive::keyaxis().like selection mismatch");
  const auto& cat0 = archive.catalog(0);
  const auto archive_prefixed = pluss::kindle::Archive({
      Catalog(std::vector<std::pair<std::string, Stream>>{
          {"src_id", cat0.keys("id")},
          {"src_city", cat0.keys("city")},
          {"stamp", cat0.keys("timestamp")},
      }),
      Catalog(std::vector<std::pair<std::string, Stream>>{
          {"src_id", cat0.keys("id")},
          {"src_city", cat0.keys("city")},
          {"stamp", cat0.keys("timestamp")},
      }),
  });
  expect(archive_prefixed.keyaxis().prefix("src_").catalog(0).nkeys() == 2,
         "Archive::keyaxis().prefix should filter matching keys");
  expect(!archive_prefixed.keyaxis().prefix("src_").catalog(0).contains("stamp"),
         "Archive::keyaxis().prefix should exclude non-matching keys");
  const auto archive_suffixed = pluss::kindle::Archive({
      Catalog(std::vector<std::pair<std::string, Stream>>{
          {"id_raw", cat0.keys("id")},
          {"city_raw", cat0.keys("city")},
          {"timestamp", cat0.keys("timestamp")},
      }),
      Catalog(std::vector<std::pair<std::string, Stream>>{
          {"id_raw", cat0.keys("id")},
          {"city_raw", cat0.keys("city")},
          {"timestamp", cat0.keys("timestamp")},
      }),
  });
  expect(archive_suffixed.keyaxis().suffix("_raw").catalog(0).nkeys() == 2,
         "Archive::keyaxis().suffix should filter matching keys");
  expect(!archive_suffixed.keyaxis().suffix("_raw").catalog(0).contains("timestamp"),
         "Archive::keyaxis().suffix should exclude non-matching keys");

  const auto filled = archive.keys({"metric"}).fillnull(0.0);
  const auto dropped_null = archive.keys({"metric"}).dropnull();
  const auto nulls = archive.keys({"metric"}).isnull();
  const auto notnulls = archive.keys({"metric"}).notnull();
  const auto invalid = archive.keys({"metric"}).invalid();
  expect(filled.catalog(0).keys("metric").as_series().host<double>()[1] == 0.0,
         "Archive::fillnull should delegate to catalogs");
  expect(dropped_null.catalog(0).nentries() == 2 && dropped_null.catalog(1).nentries() == 2,
         "Archive::dropnull should delegate to catalogs");
  expect(nulls.catalog(0).keys("metric").kind() == StreamKind::Series,
         "Archive::isnull should return boolean streams");
  expect(notnulls.catalog(0).keys("metric").kind() == StreamKind::Series,
         "Archive::notnull should return boolean streams");
  expect(invalid.catalog(0).keys("metric").kind() == StreamKind::Series,
         "Archive::invalid should return boolean streams");

  const auto casted = archive.keys({"id"}).cast().note();
  const auto typed = archive.keys({"id"}).astype(pluss::codem::ScalarType::Float64);
  expect(casted.catalog(0).keys("id").kind() == StreamKind::Note, "Archive::keys().cast should delegate to catalogs");
  expect(typed.catalog(0).keys("id").as_series().scalar_type() == pluss::codem::ScalarType::Float64,
         "Archive::keys().astype should delegate to catalogs");

  const auto distinct = archive.keys({"city"}).distinct();
  const auto freq = archive.keys({"city"}).freq({.top = 1});
  const auto ndistinct = archive.keys({"city"}).ndistinct();
  expect(distinct.catalog(0).keys("city").size() == 2, "Archive::keys().distinct should delegate to catalogs");
  expect(freq.catalog(0).keys("city").size() == 1, "Archive::keys().freq should delegate to catalogs");
  expect(ndistinct.catalog(0).keys("city").size() == 1,
         "Archive::keys().ndistinct should produce scalar streams for selected keys");

  const auto atlas_a = archive.tabelize(kPadded);
  const auto atlas_b = archive.tabelize(kPadded);
  expect(atlas_a.depth() == atlas_b.depth(), "Archive::tabelize depth mismatch");
  expect(atlas_a.ncases() == atlas_b.ncases(), "Archive::tabelize nrows mismatch");
  expect(atlas_a.nfeatures() == atlas_b.nfeatures(), "Archive::tabelize ncols mismatch");
}

void test_archive_plot_accessor() {
  const auto depth_labels =
      Stream(pluss::make_note(std::vector<std::string>{"d0", "d1", "d2"}, std::array<std::int64_t, 1>{3}));

  const auto ragged_labeled = pluss::kindle::Archive(
      {
          Catalog(std::vector<std::pair<std::string, Stream>>{
              {"x", labeled_series({1.0, 2.0, 3.0, 4.0}, {"a", "b", "c", "d"})},
              {"y", labeled_series({10.0, 20.0, 30.0, 40.0}, {"a", "b", "c", "d"})},
              {"z", labeled_series({100.0, 200.0, 300.0, 400.0}, {"a", "b", "c", "d"})},
              {"metric", labeled_series({5.0, 6.0, 7.0, 8.0}, {"a", "b", "c", "d"})},
              {"unrelated", Stream(pluss::make_series(std::vector<double>{9.0, 9.0}, {2}))},
          }),
          Catalog(std::vector<std::pair<std::string, Stream>>{
              {"x", labeled_series({1.5, 3.5}, {"a", "c"})},
              {"y", labeled_series({15.0, 35.0}, {"a", "c"})},
              {"z", labeled_series({150.0, 350.0}, {"a", "c"})},
              {"metric", labeled_series({5.5, 7.5}, {"a", "c"})},
              {"unrelated", Stream(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0}, {3}))},
          }),
          Catalog(std::vector<std::pair<std::string, Stream>>{
              {"x", labeled_series({2.5, 4.5, 5.5}, {"b", "d", "e"})},
              {"y", labeled_series({25.0, 45.0, 55.0}, {"b", "d", "e"})},
              {"z", labeled_series({250.0, 450.0, 550.0}, {"b", "d", "e"})},
              {"metric", labeled_series({6.5, 8.5, 9.5}, {"b", "d", "e"})},
              {"unrelated", Stream(pluss::make_series(std::vector<double>{4.0}, {1}))},
          }),
      },
      depth_labels);

  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot().surface("metric");
    expect(fig.panes().front().x_axis().ticks->labels ==
               std::vector<std::string>({"a", "b", "c", "d", "e"}),
           "outer cross-depth alignment should preserve the union of entry labels");
  }, "Archive::plot().surface should reconcile ragged labeled frames over depth");

  pluss::kindle::ArchivePlotOptions depth_inner;
  depth_inner.depth_alignment.domain = pluss::mic::Policy::PlotDepthDomain::Inner;
  expect_pluss_error([&] { (void)ragged_labeled.plot(depth_inner).surface("metric"); },
                     "cross-depth inner alignment should reject an empty common label domain");
  expect_no_throw([&] {
    const auto fig = ragged_labeled.slice_depth(0, 2).plot(depth_inner).surface("metric");
    expect(fig.panes().front().x_axis().ticks->labels == std::vector<std::string>({"a", "c"}),
           "inner cross-depth alignment should retain only shared labels");
  },
                  "cross-depth inner alignment should retain labels shared by selected catalogs");

  pluss::kindle::ArchivePlotOptions depth_left;
  depth_left.depth_alignment.domain = pluss::mic::Policy::PlotDepthDomain::Left;
  expect_no_throw([&] {
    const auto fig = ragged_labeled.plot(depth_left).wireframe("metric");
    expect(fig.panes().front().x_axis().ticks->labels ==
               std::vector<std::string>({"a", "b", "c", "d"}),
           "left cross-depth alignment should use the first Catalog's entry labels");
  },
                  "cross-depth left alignment should use the first catalog's label domain");
  depth_left.depth_alignment.domain = pluss::mic::Policy::PlotDepthDomain::Right;
  expect_no_throw([&] { (void)ragged_labeled.plot(depth_left).surface("metric"); },
                  "cross-depth right alignment should use the last catalog's label domain");
  depth_left.depth_alignment.domain = pluss::mic::Policy::PlotDepthDomain::Strict;
  expect_pluss_error([&] { (void)ragged_labeled.plot(depth_left).surface("metric"); },
                     "cross-depth strict alignment should reject differing labels");

  pluss::kindle::ArchivePlotOptions depth_position;
  depth_position.depth_alignment.matching = pluss::mic::Policy::PlotDepthMatching::Position;
  depth_position.depth_alignment.domain = pluss::mic::Policy::PlotDepthDomain::Inner;
  expect_no_throw([&] { (void)ragged_labeled.plot(depth_position).surface("metric"); },
                  "cross-depth positional inner alignment should use the shortest catalog");
  depth_position.depth_alignment.domain = pluss::mic::Policy::PlotDepthDomain::Strict;
  expect_pluss_error([&] { (void)ragged_labeled.plot(depth_position).surface("metric"); },
                     "cross-depth positional strict alignment should reject differing entry counts");

  pluss::kindle::ArchivePlotOptions strict_catalogs;
  strict_catalogs.catalog_alignment.align = pluss::kindle::Align::Strict;
  expect_pluss_error([&] { (void)ragged_labeled.plot(strict_catalogs).depth_compare({"metric", "unrelated"}); },
                     "Archive plotting ignored strict within-Catalog alignment");

  pluss::kindle::ArchivePlotOptions inner_catalogs;
  inner_catalogs.catalog_alignment.align = pluss::kindle::Align::Inner;
  expect_no_throw([&] { (void)ragged_labeled.plot(inner_catalogs).depth_compare({"metric", "unrelated"}); },
                  "Archive plotting rejected explicit inner within-Catalog alignment");

  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot().wireframe("metric");
    (void)fig;
  }, "Archive::plot().wireframe should reconcile ragged labeled frames over depth");

  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot().cloud3("x", "y", "z");
    (void)fig;
  }, "Archive::plot().cloud3 should allow each depth frame to keep its own row count");

  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot().depth("metric");
    (void)fig;
  }, "Archive::plot().depth should summarize ragged frames without forcing equal case counts");

  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot().depth_compare({"metric", "x"});
    (void)fig;
  }, "Archive::plot().depth_compare should summarize selected ragged features over depth");

  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot().depth_facet({"metric", "x"});
    (void)fig;
  }, "Archive::plot().depth_facet should summarize selected ragged features over depth");

  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot().depth_rolling("metric");
    (void)fig;
  }, "Archive::plot().depth_rolling should compute rolling depth statistics on ragged frames");

  expect_no_throw([&]() {
    auto fig = ragged_labeled.plot().triplot({"x", "y", "z"});
    (void)fig;
  }, "Archive::plot().triplot should flatten ragged frame columns without equal-length depth requirements");

  const auto ragged_positional = pluss::kindle::Archive(
      {
          Catalog(std::vector<std::pair<std::string, Stream>>{
              {"x", Stream(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0, 4.0}, {4}))},
              {"y", Stream(pluss::make_series(std::vector<double>{11.0, 12.0, 13.0, 14.0}, {4}))},
              {"z", Stream(pluss::make_series(std::vector<double>{21.0, 22.0, 23.0, 24.0}, {4}))},
              {"metric", Stream(pluss::make_series(std::vector<double>{31.0, 32.0, 33.0, 34.0}, {4}))},
          }),
          Catalog(std::vector<std::pair<std::string, Stream>>{
              {"x", Stream(pluss::make_series(std::vector<double>{1.5, 2.5}, {2}))},
              {"y", Stream(pluss::make_series(std::vector<double>{11.5, 12.5}, {2}))},
              {"z", Stream(pluss::make_series(std::vector<double>{21.5, 22.5}, {2}))},
              {"metric", Stream(pluss::make_series(std::vector<double>{31.5, 32.5}, {2}))},
          }),
      },
      Stream(pluss::make_note(std::vector<std::string>{"p0", "p1"}, std::array<std::int64_t, 1>{2})));

  expect_no_throw([&]() {
    auto fig = ragged_positional.plot().surface("metric");
    (void)fig;
  }, "Archive::plot().surface should fall back to positional outer alignment when case labels are unavailable");

  pluss::kindle::ArchivePlotOptions require_depth_labels;
  require_depth_labels.depth_alignment.matching = pluss::mic::Policy::PlotDepthMatching::Label;
  expect_pluss_error([&] { (void)ragged_positional.plot(require_depth_labels).surface("metric"); },
                     "explicit cross-depth label matching requires labels on every Catalog");

  expect_no_throw([&]() {
    auto fig = ragged_positional.plot().wireframe("metric");
    (void)fig;
  }, "Archive::plot().wireframe should fall back to positional outer alignment when case labels are unavailable");

  const auto sparse_keys = pluss::kindle::Archive(
      {
          Catalog(std::vector<std::pair<std::string, Stream>>{
              {"x", labeled_series({1.0, 2.0}, {"a", "b"})},
              {"y", labeled_series({3.0, 4.0}, {"a", "b"})},
              {"z", labeled_series({5.0, 6.0}, {"a", "b"})},
              {"metric", labeled_series({7.0, 8.0}, {"a", "b"})},
          }),
          Catalog(std::vector<std::pair<std::string, Stream>>{
              {"x", labeled_series({2.0}, {"a"})},
              {"y", labeled_series({4.0}, {"a"})},
          }),
          Catalog(std::vector<std::pair<std::string, Stream>>{
              {"x", labeled_series({3.0, 4.0}, {"a", "b"})},
              {"y", labeled_series({5.0, 6.0}, {"a", "b"})},
              {"z", labeled_series({7.0, 8.0}, {"a", "b"})},
              {"metric", labeled_series({9.0, 10.0}, {"a", "b"})},
          }),
      }, depth_labels);
  expect_pluss_error([&] { (void)sparse_keys.plot().surface("metric"); },
                     "missing whole keys must remain an error by default");

  pluss::kindle::ArchivePlotOptions key_gaps;
  key_gaps.depth_alignment.missing_key = pluss::mic::Policy::PlotMissingKey::Gap;
  expect_no_throw([&] {
    const auto fig = sparse_keys.plot(key_gaps).surface("metric");
    const auto& grid = std::get<pluss::pl::SurfaceData>(fig.panes().front().traces().front().payload());
    const auto values = grid.z.to(pluss::codem::ScalarType::Float64).host<double>();
    expect(std::vector<std::int64_t>(grid.z.sizes().begin(), grid.z.sizes().end()) ==
               std::vector<std::int64_t>({3, 2}) &&
               std::isnan(values[2]) && std::isnan(values[3]),
           "missing-key gaps must preserve the middle depth slice with empty plot values");
    expect(fig.panes().front().y_axis().ticks->labels == std::vector<std::string>({"d0", "d1", "d2"}),
           "missing-key gaps must preserve depth labels");
    expect(!fig.to_svg().empty(), "surface with a missing key must render");
  }, "surface should draw a gap for a key absent from one Catalog");
  expect_no_throw([&] { (void)sparse_keys.plot(key_gaps).wireframe("metric"); },
                  "wireframe should draw a gap for a missing key");
  expect_no_throw([&] {
    const auto fig = sparse_keys.plot(key_gaps).frames({0, 1, 2}, "metric");
    const auto middle = std::get<pluss::pl::TrendData>(fig.panes().front().traces()[1].payload()).y.host<double>();
    expect(middle.size() == 1 && std::isnan(middle[0]),
           "frames should leave an empty mark for the missing key");
  }, "frames should preserve original Catalog indices with a missing-key gap");
  expect_no_throw([&] {
    const auto fig = sparse_keys.plot(key_gaps).cloud3("x", "y", "z");
    const auto middle = std::get<pluss::pl::Cloud3Data>(fig.panes().front().traces()[1].payload()).z.host<double>();
    expect(middle.size() == 1 && std::isnan(middle[0]),
           "cloud3 should leave an empty mark for the missing z key");
    expect(!fig.to_svg().empty(), "cloud3 with a missing key must render");
  }, "cloud3 should leave out points with a missing z key");
  expect_no_throw([&] {
    const auto fig = sparse_keys.plot(key_gaps).depth("metric");
    const auto values = std::get<pluss::pl::TrendData>(fig.panes().front().traces().back().payload()).y.host<double>();
    expect(values.size() == 3 && values[0] == 7.5 && std::isnan(values[1]) && values[2] == 9.5,
           "depth should retain measured summaries on both sides of the gap");
    expect(!fig.to_svg().empty(), "depth summary with a missing key must render");
  }, "depth should preserve a gap in its series");
  expect_no_throw([&] { (void)sparse_keys.plot(key_gaps).depth_compare({"metric", "x"}); },
                  "depth_compare should preserve a missing-key gap");
  expect_no_throw([&] { (void)sparse_keys.plot(key_gaps).depth_facet({"metric", "x"}); },
                  "depth_facet should preserve a missing-key gap");
  expect_no_throw([&] { (void)sparse_keys.plot(key_gaps).depth_rolling("metric"); },
                  "depth_rolling should preserve a missing-key gap");
  expect_no_throw([&] { expect(!sparse_keys.plot(key_gaps).triplot({"x", "y", "z"}).to_svg().empty(),
                               "triplot with a missing key must render"); },
                  "triplot should skip nonfinite points from a missing-key gap");
  expect_pluss_error([&] { (void)sparse_keys.plot(key_gaps).surface("unknown"); },
                     "a key absent from every Catalog must still be an error");
}

void test_archive_plot_key_selection() {
  const auto labels = Stream(pluss::make_note(std::vector<std::string>{"d0", "d1", "d2"}, std::array<std::int64_t, 1>{3}));
  const auto make_catalog = [](double base) {
    return Catalog(std::vector<std::pair<std::string, Stream>>{
        {"alpha", labeled_series({1.0 + base, 2.0 + base, 3.0 + base}, {"a", "b", "c"})},
        {"beta", labeled_series({4.0 + base, 5.0 + base, 7.0 + base}, {"a", "b", "c"})},
        {"gamma", labeled_series({2.0 - base, 1.0 - base, 0.0 - base}, {"a", "b", "c"})},
        {"delta", labeled_series({9.0, 8.0 + base, 7.0}, {"a", "b", "c"})},
    });
  };
  const auto archive = pluss::kindle::Archive({make_catalog(0.0), make_catalog(1.0), make_catalog(2.0)}, labels);
  const auto traces = [](const pluss::pl::Studio& fig) { return fig.panes().front().trace_count(); };
  const auto message = [](auto&& fn) {
    try { fn(); } catch (const pluss::Error& e) { return e.message(); }
    return std::string{};
  };
  const auto has = [](const std::string& text, std::string_view needle) { return text.find(needle) != std::string::npos; };
  // Archive errors speak of keys and catalogs, never of features, frames or columns.
  const auto keys_only = [&](const std::string& text) {
    return !has(text, "feature") && !has(text, "frame") && !has(text, "column") && !has(text, "Atlas");
  };

  using pluss::kindle::ArchivePlotOptions;
  using pluss::kindle::KeySelection;

  // Shortcut: no keys named, no knob set -> every numeric key.
  expect(traces(archive.plot().depth_compare()) == 4, "Archive depth_compare() draws every numeric key");
  expect(archive.plot().depth_facet().panes().size() == 4, "Archive depth_facet() draws every numeric key");
  expect(archive.plot().triplot().panes().size() >= 1, "Archive triplot() uses every numeric key");
  // Every knob of depth_compare.
  expect(traces(archive.plot().depth_compare({.keys = {.all_keys = true}})) == 4, "Archive depth_compare all_keys");
  expect(traces(archive.plot().depth_compare({.keys = {.include_keys = {"gamma", "alpha"}}})) == 2, "Archive depth_compare include_keys");
  expect(traces(archive.plot().depth_compare({.keys = {.exclude_keys = {"delta"}}})) == 3, "Archive depth_compare exclude_keys");
  expect(traces(archive.plot().depth_compare({.max_keys = 2})) == 2, "Archive depth_compare max_keys");
  expect(traces(archive.plot().depth_compare({.statistic = pluss::table::AtlasDepthStatistic::Max, .show_grid = false, .line_width = 3.0F})) == 4,
         "Archive depth_compare statistic, show_grid, line_width");
  expect(traces(archive.plot().depth_compare({"alpha", "beta"}, {.statistic = pluss::table::AtlasDepthStatistic::Median})) == 2,
         "Archive depth_compare named keys with options");
  expect(traces(archive.plot().depth_compare({"alpha", "beta"})) == 2, "Archive depth_compare named keys");
  // Every knob of depth_facet.
  expect(archive.plot().depth_facet({.keys = {.all_keys = true}}).panes().size() == 4, "Archive depth_facet all_keys");
  expect(archive.plot().depth_facet({.keys = {.include_keys = {"beta"}}}).panes().size() == 1, "Archive depth_facet include_keys");
  expect(archive.plot().depth_facet({.keys = {.exclude_keys = {"alpha", "beta"}}}).panes().size() == 2, "Archive depth_facet exclude_keys");
  expect(archive.plot().depth_facet({.max_keys = 2}).panes().size() == 2, "Archive depth_facet max_keys");
  expect(archive.plot().depth_facet({.show_grid = false, .rows = 2, .cols = 2, .grid_gap_x = 8.0, .grid_gap_y = 8.0}).panes().size() == 4,
         "Archive depth_facet rows, cols, gaps, show_grid");
  expect(archive.plot().depth_facet({"alpha", "beta"}, {.statistic = pluss::table::AtlasDepthStatistic::Min}).panes().size() == 2,
         "Archive depth_facet named keys with options");
  // triplot selects keys too.
  expect(archive.plot().triplot({.keys = {.include_keys = {"alpha", "beta", "gamma"}}}).panes().size() >= 1, "Archive triplot include_keys");
  expect(archive.plot().triplot({.keys = {.exclude_keys = {"delta"}}}).panes().size() >= 1, "Archive triplot exclude_keys");
  expect(archive.plot().triplot({.keys = {.all_keys = true}}).panes().size() >= 1, "Archive triplot all_keys");
  expect(archive.plot().triplot({"alpha", "beta", "delta"}).panes().size() >= 1, "Archive triplot named keys");
  // Every knob of the triplot options.
  expect(archive.plot().triplot({.kind = pluss::pl::flash::TriplotKind::Cloud, .max_keys = 3, .max_panels = 3, .rows = 1, .cols = 3,
                                 .max_points = 50, .show_grid = false, .auto_size = false, .keys = {.all_keys = true}}).panes().size() >= 1,
         "Archive triplot options: style knobs, max_keys and keys");
  expect(archive.plot().triplot({"alpha", "beta", "gamma"}, {.max_points = 10}).panes().size() >= 1, "Archive triplot named keys with options");
  expect(archive.plot(KeySelection{.include_keys = {"alpha", "beta", "gamma"}}).triplot().panes().size() >= 1, "Archive triplot accessor-level keys");
  // Accessor-level selection, per-plot override, names override both.
  const auto narrowed = archive.plot(KeySelection{.include_keys = {"alpha", "beta"}});
  expect(traces(narrowed.depth_compare()) == 2 && narrowed.depth_facet().panes().size() == 2, "Archive accessor-level include_keys");
  expect(traces(narrowed.depth_compare({.keys = {.include_keys = {"delta"}}})) == 1, "Archive per-plot selection overrides the accessor");
  expect(traces(narrowed.depth_compare({"gamma"})) == 1, "Archive named keys override the accessor");
  ArchivePlotOptions styled;
  styled.keys.exclude_keys = {"delta"};
  styled.depth_compare.max_keys = 2;
  styled.figure.width = 640.0;
  expect(traces(archive.plot(styled).depth_compare()) == 2, "Archive ArchivePlotOptions: keys and per-plot defaults");
  // frames() hands back a Catalog accessor that speaks of keys.
  expect(archive.plot(KeySelection{.include_keys = {"alpha"}}).frames(1).line().panes().front().trace_count() == 1,
         "Archive frames(i) applies the accessor selection");

  // Misuse: every message speaks of keys.
  const auto both = message([&] { (void)archive.plot().depth_compare({.keys = {.all_keys = true, .exclude_keys = {"alpha"}}}); });
  expect(has(both, "Archive::plot().depth_compare: all_keys and exclude_keys cannot be combined") && has(both, "set exclude_keys instead") && keys_only(both),
         "Archive: " + both);
  const auto both_inc = message([&] { (void)archive.plot().depth_facet({.keys = {.all_keys = true, .include_keys = {"alpha"}}}); });
  expect(has(both_inc, "Archive::plot().depth_facet: all_keys and include_keys cannot be combined") && keys_only(both_inc), "Archive: " + both_inc);
  const auto inc_exc = message([&] { (void)archive.plot().triplot({.keys = {.include_keys = {"alpha"}, .exclude_keys = {"beta"}}}); });
  expect(has(inc_exc, "Archive::plot().triplot: include_keys and exclude_keys cannot both be set") && keys_only(inc_exc), "Archive: " + inc_exc);
  const auto unknown = message([&] { (void)archive.plot().depth_compare({.keys = {.include_keys = {"zz"}}}); });
  expect(has(unknown, "unknown key 'zz'") && has(unknown, "Available keys = [alpha, beta, gamma, delta]") && keys_only(unknown), "Archive: " + unknown);
  const auto typo = message([&] { (void)archive.plot().depth_compare({.keys = {.exclude_keys = {"betta"}}}); });
  expect(has(typo, "Did you mean 'beta'?") && has(typo, "Available keys = [") && keys_only(typo), "Archive: " + typo);
  const auto empty = message([&] { (void)archive.plot().depth_compare({.keys = {.exclude_keys = {"alpha", "beta", "gamma", "delta"}}}); });
  expect(has(empty, "leaves no numeric key to draw") && has(empty, "an archive") && keys_only(empty), "Archive: " + empty);
  const auto named_typo = message([&] { (void)archive.plot().depth_compare({"alpah"}); });
  expect(has(named_typo, "Archive::plot().depth_compare: unknown key 'alpah'") && has(named_typo, "Did you mean 'alpha'?") &&
             has(named_typo, "Available keys = [alpha, beta, gamma, delta]") && keys_only(named_typo),
         "Archive: " + named_typo);
  const auto facet_typo = message([&] { (void)archive.plot().depth_facet({"bta"}); });
  expect(has(facet_typo, "Archive::plot().depth_facet: unknown key 'bta'") && keys_only(facet_typo), "Archive: " + facet_typo);
  const auto tri_typo = message([&] { (void)archive.plot().triplot({"alpha", "beta", "gama"}); });
  expect(has(tri_typo, "Archive::plot().triplot: unknown key 'gama'") && has(tri_typo, "Did you mean 'gamma'?") && keys_only(tri_typo), "Archive: " + tri_typo);
  const auto tri_few = message([&] { (void)archive.plot().triplot({.keys = {.include_keys = {"alpha", "beta"}}}); });
  expect(has(tri_few, "requires at least three numeric keys; found 2") && keys_only(tri_few), "Archive: " + tri_few);
  for (const auto& where : {std::string("depth"), std::string("depth_rolling"), std::string("surface"), std::string("wireframe")}) {
    const auto single = message([&] {
      if (where == "depth") (void)archive.plot().depth("zz");
      else if (where == "depth_rolling") (void)archive.plot().depth_rolling("zz");
      else if (where == "surface") (void)archive.plot().surface("zz");
      else (void)archive.plot().wireframe("zz");
    });
    expect(has(single, "Archive::plot()." + where + ": unknown key 'zz'") && has(single, "Available keys = [") && !has(single, "feature") && !has(single, "Atlas"), "Archive: " + single);
  }
  const auto cloud = message([&] { (void)archive.plot().cloud3("alpha", "beta", "zz"); });
  expect(has(cloud, "Archive::plot().cloud3: unknown key 'zz'") && keys_only(cloud), "Archive: " + cloud);
  const auto frames_typo = message([&] { (void)archive.plot().frames({0, 1}, "alpha", "gama"); });
  expect(has(frames_typo, "unknown key 'gama'") && has(frames_typo, "Did you mean 'gamma'?") && !has(frames_typo, "feature") && !has(frames_typo, "Atlas"),
         "Archive: " + frames_typo);
  // The frame wording handed to an Archive is rejected with the key wording.
  const auto wrong = message([&] { ArchivePlotOptions bad; bad.figure.include_features = {"alpha"}; (void)archive.plot(bad); });
  expect(has(wrong, "an Archive selects keys, not features") && has(wrong, "include_keys"), "Archive: " + wrong);
  // Selection through frames(i) is the Catalog accessor, which words its errors with keys as well.
  const auto catalog_acc = message([&] { (void)archive.plot().frames(0).line({.keys = {.include_keys = {"zz"}}}); });
  expect(has(catalog_acc, "unknown key 'zz'") && keys_only(catalog_acc), "Archive frames(i): " + catalog_acc);
  const auto no_catalogs = message([&] { (void)pluss::kindle::Archive(std::vector<Catalog>{}).plot().depth_compare(); });
  expect(has(no_catalogs, "the archive has no catalogs") && keys_only(no_catalogs), "Archive: " + no_catalogs);
}

void test_archive_time_accessors() {
  const auto archive = pluss::kindle::Archive({
      Catalog(std::vector<std::pair<std::string, Stream>>{
          {"timestamp",
           Stream(pluss::make_timeline({
               "2024-01-01T00:00:00Z",
               "2024-01-02T00:00:00Z",
               "2024-01-03T00:00:00Z",
           }))},
          {"metric", Stream(pluss::make_series(std::vector<double>{10.0, 12.0, 11.0}, {3}))},
      }),
      Catalog(std::vector<std::pair<std::string, Stream>>{
          {"timestamp",
           Stream(pluss::make_timeline({
               "2024-02-01T00:00:00Z",
               "2024-02-02T00:00:00Z",
               "2024-02-03T00:00:00Z",
               "2024-02-04T00:00:00Z",
               "2024-02-05T00:00:00Z",
           }))},
          {"metric", Stream(pluss::make_series(std::vector<double>{20.0, 22.0, 24.0, 26.0, 28.0}, {5}))},
      }),
  });

  const auto years = archive.keys({"timestamp"}).tl().year();
  expect(years.catalog(0).keys("timestamp").kind() == StreamKind::Series,
         "Archive::keys(...).tl().year should convert selected timeline streams to Series");
  expect(years.catalog(0).keys("timestamp").as_series().host<std::int64_t>()
             == std::vector<std::int64_t>({2024, 2024, 2024}),
         "Archive::keys(...).tl().year should preserve first ragged catalog length");
  expect(years.catalog(1).keys("timestamp").as_series().host<std::int64_t>()
             == std::vector<std::int64_t>({2024, 2024, 2024, 2024, 2024}),
         "Archive::keys(...).tl().year should preserve second ragged catalog length");

  const auto month_start = archive.keys({"timestamp"}).tl().month_start();
  expect(month_start.catalog(0).keys("timestamp").kind() == StreamKind::Series,
         "Archive::keys(...).tl().month_start should yield boolean Series streams");
  expect(month_start.catalog(1).keys("timestamp").size() == 5,
         "Archive::keys(...).tl().month_start should preserve ragged per-catalog sizes");

  const auto lagged = archive.keys({"metric"}).ts().lag(1);
  expect(lagged.catalog(0).keys("metric").kind() == StreamKind::Series,
         "Archive::keys(...).ts().lag should keep Series kind");
  expect(lagged.catalog(0).keys("metric").size() == 3,
         "Archive::keys(...).ts().lag should preserve first ragged catalog length");
  expect(lagged.catalog(1).keys("metric").size() == 5,
         "Archive::keys(...).ts().lag should preserve second ragged catalog length");

  const auto rolled = archive.keys({"metric"}).ts().rolling(2, pluss::table::WindowStatistic::Mean);
  expect(rolled.catalog(0).keys("metric").size() == 3,
         "Archive::keys(...).ts().rolling should preserve first ragged catalog length");
  expect(rolled.catalog(1).keys("metric").size() == 5,
         "Archive::keys(...).ts().rolling should preserve second ragged catalog length");

  const auto expanded = archive.keys({"metric"}).ts().expanding();
  expect(expanded.catalog(0).keys("metric").size() == 3 &&
             expanded.catalog(1).keys("metric").size() == 5,
         "Archive::ts().expanding should retain each catalog's row domain");
  const auto weighted = archive.keys({"metric"}).ts().ewm(0.5);
  expect(weighted.catalog(0).keys("metric").size() == 3 &&
             weighted.catalog(1).keys("metric").size() == 5,
         "Archive::ts().ewm should retain each catalog's row domain");
}


void test_catalog_ragged_persistence() {
  namespace fs = std::filesystem;
  const auto root = fs::temp_directory_path() / "pluss_catalog_persist_test";
  fs::remove_all(root);

  for (const std::string kind : {"parquet", "csv"}) {
    std::vector<std::pair<std::string, Stream>> seed{{"a", dstream({0.0})}};
    Catalog cat(std::move(seed));
    cat.set("a") = Stream(pluss::make_series(std::vector<double>{1.5, 2.5, 3.5, 4.5, 5.5}, {5}),
                         bool_mask({true, false, true, true, true}));
    cat.set("weird,key \"q\"") = labeled_series({7.0, 8.0}, {"x", "y"});
    cat.set("n") = labeled_note({"p", "q", "r"}, {"l1", "l2", "l3"});
    cat.set("i") = Stream(pluss::make_series(std::vector<std::int64_t>{10, 20, 30, 40}, {4}));
    cat.set("t") = Stream(pluss::make_timeline({"2024-01-01T00:00:00Z", "2024-01-02T00:00:00Z"}));
    cat.set("empty") = Stream(pluss::make_series(std::vector<double>{}, {0}));

    const auto dir = (root / kind).string();
    cat.save_streams(dir, kind);
    const auto back = Catalog::load_streams(dir);

    expect(back.keys() == cat.keys(), kind + ": key order should round-trip");
    for (const auto& key : cat.keys()) {
      const auto a = cat.get(key).value(), b = back.get(key).value();
      expect(a.size() == b.size(), kind + ": length should round-trip for '" + key + "'");
      expect(a.kind() == b.kind(), kind + ": kind should round-trip for '" + key + "'");
      expect(a.has_label() == b.has_label(), kind + ": label presence should round-trip for '" + key + "'");
    }
    expect(back.get("a").value().size() == 5 && back.get("empty").value().size() == 0, kind + ": ragged extents are exact");
    auto av = stream_values(back.get("a").value());
    av[1] = 2.5;  // the payload under a null is unspecified; only validity matters there
    expect(near_all(av, {1.5, 2.5, 3.5, 4.5, 5.5}) &&
               stream_valid(back.get("a").value()) == std::vector<bool>({true, false, true, true, true}),
           kind + ": values and nulls round-trip");
    expect(note_values(back.get("n").value().as_note()) == std::vector<std::string>({"p", "q", "r"}),
           kind + ": note values round-trip");
    expect(note_values(back.get("n").value().label()->as_note()) == std::vector<std::string>({"l1", "l2", "l3"}),
           kind + ": labels round-trip");
    expect(near_all(stream_values(back.get("weird,key \"q\"").value()), {7.0, 8.0}), kind + ": awkward keys round-trip");
    expect(near_all(stream_values(back.get("i").value()), {10, 20, 30, 40}), kind + ": int values round-trip");
  }

  expect_throw([&] { (void)Catalog::load_streams((root / "nowhere").string()); },
               "load_streams should reject a directory with no manifest");
  expect_throw([&] { Catalog(std::vector<std::pair<std::string, Stream>>{{"a", dstream({1})}}).save_streams((root / "bad").string(), "xlsx"); },
               "save_streams should reject unknown store kinds");
  {  // a truncated stream file is caught by the manifest's record count
    const auto dir = (root / "parquet").string();
    Catalog cat(std::vector<std::pair<std::string, Stream>>{{"a", dstream({1, 2, 3})}});
    cat.save_streams((root / "trunc").string(), "csv");
    Catalog other(std::vector<std::pair<std::string, Stream>>{{"a", dstream({1, 2})}});
    other.save_streams((root / "trunc2").string(), "csv");
    fs::copy_file(root / "trunc2" / "stream_000000.csv", root / "trunc" / "stream_000000.csv",
                  fs::copy_options::overwrite_existing);
    expect_throw([&] { (void)Catalog::load_streams((root / "trunc").string()); },
                 "a record-count mismatch against the manifest should throw");
    (void)dir;
  }
  fs::remove_all(root);
}


pluss::Series mask_of(const std::vector<bool>& m) {
  std::vector<double> d(m.size());
  for (std::size_t i = 0; i < m.size(); ++i) d[i] = m[i] ? 1.0 : 0.0;
  return pluss::make_series(d, {static_cast<std::int64_t>(d.size())}).to(pluss::codem::ScalarType::Bool);
}

void test_catalog_fused_reductions() {
  std::mt19937 rng(20261008);
  std::uniform_int_distribution<int> len(0, 40), nstreams(1, 6);
  std::uniform_real_distribution<double> val(-5.0, 5.0);
  std::bernoulli_distribution nullp(0.2);
  const std::vector<std::string> all{"sum", "mean", "min", "max", "var", "std"};
  for (int trial = 0; trial < 60; ++trial) {
    std::vector<std::pair<std::string, Stream>> streams;
    std::vector<std::vector<double>> raw;
    std::vector<std::vector<bool>> ok;
    const int k = nstreams(rng);
    for (int c = 0; c < k; ++c) {
      std::vector<double> v(static_cast<std::size_t>(c == 0 ? 1 + len(rng) : len(rng)));
      std::vector<bool> m(v.size());
      for (std::size_t i = 0; i < v.size(); ++i) { v[i] = val(rng); m[i] = !nullp(rng); }
      auto st = Stream(pluss::make_series(v, {static_cast<std::int64_t>(v.size())}));
      if (!v.empty()) st = pluss::kindle::detail::with_mask(st, mask_of(m));
      streams.emplace_back("s" + std::to_string(c), st);
      raw.push_back(v);
      ok.push_back(m);
    }
    const Catalog cat(std::move(streams));

    CatalogReduceOptions opt;
    opt.unbiased = trial % 2 == 0;
    if (trial % 3 == 1) opt.ended = pluss::kindle::RaggedEnd::Null;
    if (trial % 5 == 2) opt.min_streams = 2;
    if (trial % 4 == 3) opt.align = pluss::kindle::Align::Inner;

    opt.axis = pluss::kindle::Axis::Key;
    const auto fused = cat.reduce(all, opt);
    expect(fused.keys() == all, "fused reduce returns one stream per op, in order");
    const Stream singles[] = {cat.sum(opt), cat.mean(opt), cat.min(opt), cat.max(opt), cat.var(opt), cat.std(opt)};
    for (std::size_t i = 0; i < all.size(); ++i) {
      const auto a = fused.get(all[i]).value();
      const auto& b = singles[i];
      expect(a.size() == b.size(), "fused '" + all[i] + "' has the single reduction's length");
      const auto va = stream_valid(a), vb = stream_valid(b);
      expect(va == vb, "fused '" + all[i] + "' has the single reduction's validity");
      auto xa = stream_values(a), xb = stream_values(b);
      for (std::size_t j = 0; j < xa.size(); ++j) if (!va[j]) xa[j] = xb[j] = 0.0;
      expect(near_all(xa, xb, 1e-12), "fused '" + all[i] + "' equals the single reduction");
    }

    // count = contributing streams per index (brute force; Head alignment, longest domain)
    if (opt.align == pluss::kindle::Align::Outer && opt.ended == pluss::kindle::RaggedEnd::Skip &&
        opt.min_streams == 1) {
      const auto cnt = stream_values(cat.reduce({"count"}, opt).get("count").value());
      std::size_t width = 0;
      for (const auto& r : raw) width = std::max(width, r.size());
      expect(cnt.size() == width, "count spans the longest stream");
      for (std::size_t j = 0; j < width; ++j) {
        double want = 0;
        for (std::size_t c = 0; c < raw.size(); ++c) want += j < raw[c].size() && ok[c][j];
        expect(cnt[j] == want, "count matches the brute-force contributor count");
      }
    }
  }

  const Catalog tiny(std::vector<std::pair<std::string, Stream>>{{"a", dstream({1, 2})}});
  expect_throw([&] { (void)tiny.reduce({"sum", "sum"}); }, "duplicate ops are rejected");
  expect_throw([&] { (void)tiny.reduce({"median"}); }, "unknown ops are rejected");
  expect_throw([&] { (void)tiny.reduce(std::vector<std::string>{}); }, "an empty op list is rejected");
}


void test_ragged_binary() {
  using pluss::kindle::OpClass;
  using pluss::kindle::RaggedAbsent;
  using pluss::kindle::RaggedAlignment;
  using pluss::kindle::RaggedDomain;
  using pluss::kindle::RaggedLoss;
  using pluss::kindle::RaggedPolicy;
  const auto a = dstream({1, 2, 3, 4, 5});
  const auto b = dstream({10, 20, 30});

  // Default: an operand absent at a position gives no result there (nothing padded).
  const auto sum = pluss::kindle::ragged_binary(a, b, "+");
  expect(sum.size() == 3 && near_all(stream_values(sum), {11, 22, 33}), "default: only the positions both operands have");
  const auto rsum = pluss::kindle::ragged_binary(b, a, "+");
  expect(rsum.size() == 3, "operand order does not change the shape");
  auto keep_skip = RaggedPolicy::defaults(OpClass::Elementwise);
  keep_skip.loss = RaggedLoss::Error;
  expect_throw([&] { (void)pluss::kindle::ragged_binary(a, b, "+", keep_skip); },
               "loss=Error refuses to leave out the entries without a partner");
  // Padding is opt-in: absent = Null pads with nulls over the longest extent.
  auto padded = RaggedPolicy::defaults(OpClass::Elementwise);
  padded.absent = RaggedAbsent::Null;
  const auto pad = pluss::kindle::ragged_binary(a, b, "+", padded);
  expect(pad.size() == 5 && stream_valid(pad) == std::vector<bool>({true, true, true, false, false}),
         "absent Null: the absent operand gives a null, present pairs stay valid");

  // Equal lengths equal the plain operator.
  const auto same = pluss::kindle::ragged_binary(a, dstream({1, 1, 1, 1, 1}), "-");
  expect(near_all(stream_values(same), {0, 1, 2, 3, 4}), "equal lengths take the plain path");

  auto policy = RaggedPolicy::defaults(OpClass::Elementwise);
  policy.domain = RaggedDomain::Shortest;
  const auto shortest = pluss::kindle::ragged_binary(a, b, "*", policy);
  expect(shortest.size() == 3 && near_all(stream_values(shortest), {10, 40, 90}), "Shortest keeps complete pairs");
  policy.loss = RaggedLoss::Error;
  expect_throw([&] { (void)pluss::kindle::ragged_binary(a, b, "*", policy); }, "loss=Error refuses to drop records");

  auto tail = RaggedPolicy::defaults(OpClass::Elementwise);
  tail.alignment = RaggedAlignment::Tail;
  expect(near_all(stream_values(pluss::kindle::ragged_binary(a, b, "+", tail)), {13, 24, 35}),
         "Tail alignment, default absent Skip: only the aligned positions");
  tail.absent = RaggedAbsent::Null;  // opt in to padding
  const auto tl = pluss::kindle::ragged_binary(a, b, "+", tail);  // b lines up with a[2..4]
  expect(stream_valid(tl) == std::vector<bool>({false, false, true, true, true}) &&
             near_all({stream_values(tl)[2], stream_values(tl)[3], stream_values(tl)[4]}, {13, 24, 35}),
         "Tail alignment lines the last records up");

  auto fill = RaggedPolicy::defaults(OpClass::Elementwise);
  fill.absent = RaggedAbsent::Fill;
  fill.fill = 100.0;
  const auto filled = pluss::kindle::ragged_binary(a, b, "+", fill);
  expect(near_all(stream_values(filled), {11, 22, 33, 104, 105}) && stream_valid(filled) == std::vector<bool>(5, true),
         "Fill substitutes the value for the absent operand");

  auto ff = RaggedPolicy::defaults(OpClass::Elementwise);
  ff.absent = RaggedAbsent::ForwardFill;
  const auto forward = pluss::kindle::ragged_binary(a, b, "+", ff);
  expect(near_all(stream_values(forward), {11, 22, 33, 34, 35}), "ForwardFill repeats the last record");

  auto exact = RaggedPolicy::defaults(OpClass::Elementwise);
  exact.domain = RaggedDomain::Exact;
  expect_throw([&] { (void)pluss::kindle::ragged_binary(a, b, "+", exact); }, "Exact rejects different lengths");
  auto err = RaggedPolicy::defaults(OpClass::Elementwise);
  err.absent = RaggedAbsent::Error;
  expect_throw([&] { (void)pluss::kindle::ragged_binary(a, b, "+", err); }, "absent=Error rejects different lengths");
  expect_throw([&] { (void)pluss::kindle::ragged_binary(a, b, "^"); }, "unknown operators are rejected");

  // Comparison of ragged streams, and nulls already in the data stay null.
  const auto cmp = pluss::kindle::ragged_binary(a, b, ">");
  expect(cmp.size() == 3, "comparisons are ragged-aware too: the positions both have");

  // Catalog level.
  const Catalog cat(std::vector<std::pair<std::string, Stream>>{{"x", a}, {"y", b}});
  const auto out = cat.derive("x", "y", "+");
  expect(out.contains("x+y") && out.get("x+y")->size() == 3 && out.get("x")->size() == 5 && out.get("y")->size() == 3,
         "combine adds the result (where both operands have entries) and leaves the operands ragged");
  expect_throw([&] { (void)cat.derive("x", "nope", "+"); }, "derive rejects unknown keys");
  {
    const std::vector<Catalog> others{cat, cat};
    const auto several = cat.corr_with(pluss::msharp::RangeView::Of<Catalog>(others));
    expect(several.keys() == std::vector<std::string>({"frame_0", "frame_1"}), "corr_with several: one key per catalog");
    expect(several.keys("frame_0").fingerprint() == cat.corr_with(cat).fingerprint(), "each is the single corr_with");
    expect_throw([&] { (void)cat.corr_with(pluss::msharp::RangeView::Of<Catalog>(std::vector<Catalog>{})); }, "corr_with needs a catalog");
  }
}


void test_join_build_side_cache() {
  using pluss::relational::JoinHow;
  std::mt19937 rng(77);
  const std::int64_t n = 20000;
  std::vector<std::int64_t> lk(n), rk(n / 2);
  std::vector<double> lv(n), rv(n / 2);
  for (std::int64_t i = 0; i < n; ++i) { lk[i] = static_cast<std::int64_t>(rng() % (n / 2 + 100)); lv[i] = double(i); }
  for (std::int64_t i = 0; i < n / 2; ++i) { rk[i] = i; rv[i] = i * 0.5; }
  auto ser = [](const std::vector<std::int64_t>& v) { return Stream(pluss::make_series(v, {static_cast<std::int64_t>(v.size())})); };
  Catalog L(std::vector<std::pair<std::string, Stream>>{{"k", ser(lk)}, {"a", dstream(lv)}});
  Catalog R(std::vector<std::pair<std::string, Stream>>{{"k", ser(rk)}, {"b", dstream(rv)}});
  pluss::kindle::CatalogJoinSpec spec;
  spec.how = JoinHow::Left;
  spec.left_keys = {"k"};
  spec.right_keys = {"k"};

  Catalog::clear_cache();
  const auto before = Catalog::cache_stats();
  const auto first = L.join_detailed(R, spec);
  const auto mid = Catalog::cache_stats();
  const auto second = L.join_detailed(R, spec);
  const auto after = Catalog::cache_stats();
  expect(mid.second == before.second + 1 && after.first == mid.first + 1,
         "the second join on the same right side is served from the cache");
  expect(first.report.summary() == second.report.summary(), "a cached join reports exactly like a fresh one");
  expect(near_all(stream_values(first.catalog.get("b").value()), stream_values(second.catalog.get("b").value())),
         "a cached join produces the same data");

  // Editing the right side in place must not serve stale results.
  Catalog::clear_cache();
  const auto fresh = L.join_detailed(R, spec);
  expect(first.report.summary() == fresh.report.summary(), "cache-free result matches the cached one");

  {  // An in-place edit of storage shared with the right side must never serve a stale table.
    spec.how = JoinHow::Left;
    auto shared_keys = pluss::make_series(rk, {static_cast<std::int64_t>(rk.size())});
    Catalog R3(std::vector<std::pair<std::string, Stream>>{{"k", Stream(shared_keys)}, {"b", dstream(rv)}});
    Catalog::clear_cache();
    const auto pre = L.join_detailed(R3, spec);
    shared_keys.add_(5);
    const auto post_cached = L.join_detailed(R3, spec);
    Catalog::clear_cache();
    const auto post_fresh = L.join_detailed(R3, spec);
    expect(post_cached.report.summary() == post_fresh.report.summary(),
           "an in-place edit of shared key storage is never answered from a stale cached table");
    (void)pre;
  }

  // A different key column (or data) is a different entry, and results follow the data.
  std::vector<std::int64_t> shifted(rk.size());
  for (std::size_t i = 0; i < rk.size(); ++i) shifted[i] = rk[i] + 5;
  Catalog R2(std::vector<std::pair<std::string, Stream>>{{"k", ser(shifted)}, {"b", dstream(rv)}});
  const auto other = L.join_detailed(R2, spec);
  expect(!near_all(stream_values(other.catalog.get("b").value()), stream_values(first.catalog.get("b").value())),
         "different right keys give a different join");

  // Every join kind agrees with and without the cache.
  for (const auto how : {JoinHow::Inner, JoinHow::Left, JoinHow::Right, JoinHow::Outer, JoinHow::LeftOnly,
                         JoinHow::RightOnly}) {
    spec.how = how;
    Catalog::clear_cache();
    const auto cold = L.join_detailed(R, spec);
    const auto warm = L.join_detailed(R, spec);
    expect(cold.report.summary() == warm.report.summary(), "cold and warm joins agree for every join kind");
  }
}

void test_stream_meta_and_fingerprint() {
  using pluss::kindle::Stream;
  Stream raw(pluss::make_series({1.0, 2.0, 300.0, 4.0}), pluss::make_series({true, false, true, true}));
  raw = raw.with_meta("unit", "celsius").with_meta("sensor", "roof-3");

  // Operations that keep the meaning of the values carry the metadata of their source.
  const auto keeps = [&](const char* name, const Stream& out) {
    expect(out.meta("unit").value_or("") == "celsius", std::string(name) + " should keep the unit metadata");
    expect(out.meta("sensor").value_or("") == "roof-3", std::string(name) + " should keep the sensor metadata");
  };
  keeps("clip", raw.clip(0.0, 60.0));
  keeps("ffill", raw.ffill());
  keeps("fillnull", raw.fillnull(0.0));
  keeps("dropnull", raw.dropnull());
  keeps("head", raw.head(2));
  keeps("filter", raw.filter(pluss::make_series({true, true, false, true})));
  keeps("astype", raw.astype(pluss::ScalarType::Float32));
  keeps("stream + number", raw + 1.0);
  keeps("number * stream", 2.0 * raw);
  // Flags and reductions describe something else and do not inherit it.
  expect(!raw.isnull().meta("unit").has_value(), "isnull is a flag and must not inherit the unit");
  expect(!(raw > 3.0).meta("unit").has_value(), "a comparison is a flag and must not inherit the unit");

  // fingerprint compares contents; stamp identifies shared storage (the cache token).
  Stream a(pluss::make_series({1.0, 2.0, 3.0}));
  Stream b(pluss::make_series({1.0, 2.0, 3.0}));
  Stream c(pluss::make_series({1.0, 2.0, 4.0}));
  expect(a.fingerprint() == b.fingerprint(), "equal contents must have equal fingerprints");
  expect(a.fingerprint() != c.fingerprint(), "different contents must have different fingerprints");
  expect(a.with_meta("k", "v").fingerprint() == a.fingerprint(), "metadata is not part of the content fingerprint");
  Stream masked1(pluss::make_series({1.0, 99.0, 3.0}), pluss::make_series({true, false, true}));
  Stream masked2(pluss::make_series({1.0, -5.0, 3.0}), pluss::make_series({true, false, true}));
  expect(masked1.fingerprint() == masked2.fingerprint(), "values under a missing entry are not part of the content");
  expect(a.stamp() == Stream(a).stamp(), "a copy shares its stamp");
  expect(a.stamp() != b.stamp(), "separately built streams have separate stamps");
  using namespace pluss::kindle::literals;
  pluss::kindle::Catalog x({"v"_k = a}), y({"v"_k = b}), z({"v"_k = c});
  expect(x.fingerprint() == y.fingerprint() && x.fingerprint() != z.fingerprint(), "catalog fingerprint follows the contents");
  expect(x.stamp() != y.stamp(), "separately built catalogs have separate stamps");
  expect(x.stamp() == pluss::kindle::Catalog(x).stamp(), "a copy of a catalog shares its stamp");
}

void test_fillnull_widens_for_fractions() {
  using pluss::table::Shelf;
  Shelf counts(pluss::make_series({4, 5, 0, 7}), pluss::make_series({true, true, false, true}));
  const auto whole = counts.fillnull(9.0);
  expect(whole.as_series().scalar_type() == pluss::ScalarType::Int64, "a whole-number fill keeps an integer column integer");
  expect(whole.as_series().items<std::int64_t>()[2] == 9, "whole-number fill value");
  const auto fractional = counts.fillnull(78.75);
  expect(fractional.as_series().scalar_type() == pluss::ScalarType::Float64, "a fractional fill widens an integer column to Float64");
  expect(std::abs(fractional.as_series().items<double>()[2] - 78.75) < 1e-12, "the fractional fill value must be stored exactly, not truncated");
  expect(std::abs(fractional.as_series().items<double>()[0] - 4.0) < 1e-12, "present values are unchanged by widening");
}

// tabelize fast paths (shared labels, runs of one stream's labels, positional
// padding blocks) must give the same frame as label-by-label alignment.
void test_tabelize_fast_paths() {
  using pluss::table::Shelf;
  std::vector<double> xs{0, 10, 20, 30, 40, 50, 60, 70};
  std::vector<double> ys{0, 1, 2, 3, 4, 5, 6, 7};
  pluss::table::DataFrame df({{"a", Shelf(pluss::make_series(xs))}, {"b", Shelf(pluss::make_series(ys))}});
  const auto full = df.kindelize();
  const auto value_at = [](const pluss::table::DataFrame& frame, std::string_view f, std::int64_t row) {
    const auto& col = frame.features(f);
    if (!pluss::table::detail::valid_at(col, row)) return std::optional<double>{};
    return std::optional<double>(col.as_series().to(pluss::codem::ScalarType::Float64).items<double>()[static_cast<std::size_t>(row)]);
  };
  const auto label_at = [](const pluss::table::DataFrame& frame, std::int64_t row) {
    return frame.labels().values().as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>()[static_cast<std::size_t>(row)];
  };

  // Shared labels: identity.
  const auto same = full.tabelize(kPadded);
  expect(same.ncases() == 8 && *value_at(same, "a", 7) == 70.0, "shared labels tabelize as identity");

  // b keeps only its last three rows (labels 5..7); a is complete.
  auto tailed = full.assign("b", full.keys("b").tail(3));
  const auto outer = tailed.tabelize(kPadded);
  expect(outer.ncases() == 8, "outer keeps every label");
  for (std::int64_t r = 0; r < 8; ++r) {
    expect(label_at(outer, r) == r, "outer label order follows the longest stream");
    expect(*value_at(outer, "a", r) == xs[static_cast<std::size_t>(r)], "a unchanged");
    const auto b = value_at(outer, "b", r);
    expect(r < 5 ? !b.has_value() : (b.has_value() && *b == ys[static_cast<std::size_t>(r)]),
           "b is null where it has no label, aligned by label elsewhere");
  }

  // Anchor first in the union: when the short stream comes first, the union
  // starts with its labels; the frame must follow that order, not the
  // longest stream's.
  auto tail_first = pluss::kindle::Catalog(std::vector<std::pair<std::string, pluss::kindle::Stream>>{{"b", full.keys("b").tail(3)}, {"a", full.keys("a")}});
  const auto ordered = tail_first.tabelize(kPadded);
  expect(ordered.ncases() == 8 && label_at(ordered, 0) == 5 && label_at(ordered, 3) == 0,
         "outer union keeps the anchor's labels first");
  expect(*value_at(ordered, "a", 0) == 50.0 && *value_at(ordered, "b", 0) == 5.0 && !value_at(ordered, "b", 3),
         "values follow their labels in the anchor-first order");

  // Head-shortened stream first: the union equals the longest stream's order.
  auto head_first = pluss::kindle::Catalog(std::vector<std::pair<std::string, pluss::kindle::Stream>>{{"b", full.keys("b").head(5)}, {"a", full.keys("a")}});
  const auto head_outer = head_first.tabelize(kPadded);
  expect(head_outer.ncases() == 8 && label_at(head_outer, 7) == 7 && !value_at(head_outer, "b", 6) &&
             *value_at(head_outer, "b", 4) == 4.0,
         "head-shortened anchor: union in the longest stream's order, padded");

  // Strict on a ragged catalog still raises.
  expect_pluss_error([&] { (void)tailed.tabelize(pluss::kindle::TabelizePolicy{.align = pluss::kindle::Align::Strict}); },
                     "strict alignment rejects unequal labels");
  // Repeated labels shared by every key are rows in order, as on a DataFrame.
  auto dup = pluss::kindle::Stream(pluss::make_series(std::vector<double>{1, 2}))
                 .with_label(Shelf(pluss::make_series(std::vector<std::int64_t>{3, 3})));
  const auto dup_frame =
      pluss::kindle::Catalog(std::vector<std::pair<std::string, pluss::kindle::Stream>>{{"x", dup}, {"y", dup}}).tabelize(kPadded);
  expect(dup_frame.ncases() == 2 && label_at(dup_frame, 0) == 3 && label_at(dup_frame, 1) == 3,
         "shared repeated labels keep their rows in order");
  // Repeated labels that must be matched across keys are ambiguous.
  auto dup_other = pluss::kindle::Stream(pluss::make_series(std::vector<double>{1, 2, 3}))
                       .with_label(Shelf(pluss::make_series(std::vector<std::int64_t>{3, 3, 4})));
  expect_pluss_error([&] { (void)pluss::kindle::Catalog(std::vector<std::pair<std::string, pluss::kindle::Stream>>{{"x", dup}, {"y", dup_other}}).tabelize(); },
                     "repeated labels matched across keys are rejected");
}

// F1 metadata: dtypes/ptypes per key, title, info_string, kindelize, and
// count_kinds returning a Catalog.
void test_catalog_metadata() {
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  const auto ct = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))},
      {"name", Stream(pluss::make_note({"a", "b"}))}});
  const auto pt = ct.ptypes();
  const auto dt = ct.dtypes();
  expect(pt.size() == 2 && pt.value().as_note().at(0) == std::string("Series") &&
             std::string(pt.value().as_note().at(1)) == "Note",
         "ptypes: one entry per key, in key order");
  expect(std::string(dt.as_note().at(0)) == ct.tabelize().dtypes().at("x"),
         "dtypes: payload type with element type, as DataFrame writes it");
  expect(std::string(pt.label()->as_note().at(1)) == "name", "ptypes are labelled by key");

  expect(ct.title().empty(), "title is empty until set");
  const auto titled = ct.title("Readings");
  expect(titled.title() == "Readings" && ct.title().empty(), "title() returns a titled copy");
  auto edited = titled;
  edited.title_("Edited");
  expect(edited.title() == "Edited" && titled.title() == "Readings", "title_ edits only its own copy");

  expect(!ct.info_string().empty(), "info_string describes the catalog");
  expect(ct.kindelize().fingerprint() == ct.fingerprint(), "kindelize is the identity");

  const auto kinds = ct.count_kinds();
  expect(kinds.nkeys() == 6 && kinds.keys("total").size() == 2, "count_kinds: one key per count, one entry per key");
  expect(kinds.keys("total").as_series().to(pluss::codem::ScalarType::Int64).host<std::int64_t>()[0] == 3,
         "count_kinds totals");
}

// F2: per-key elementwise methods match DataFrame on a rectangular catalog and
// keep each key's own length on a ragged one.
void test_catalog_elementwise_parity() {
  using pluss::table::Shelf;
  const double nan = std::numeric_limits<double>::quiet_NaN();
  pluss::table::DataFrame df({
      {"x", Shelf(pluss::make_series(std::vector<double>{4.0, -7.5, nan, 2.0, 9.0}),
                  pluss::make_series(std::vector<bool>{true, true, true, false, true}))},
      {"y", Shelf(pluss::make_series(std::vector<double>{1.0, 1.0, 3.0, 2.0, 5.0}))},
      {"t", Shelf(pluss::make_note({"a", "bb", "c", "a", "dd"}))},
  });
  const auto ct = df.kindelize();
  const auto same = [](const pluss::kindle::Catalog& c, const pluss::table::DataFrame& d, std::string_view what) {
    expect(c.tabelize(kPadded).equals(d), std::string("Catalog matches DataFrame: ") + std::string(what));
  };
  same(ct.truediv(2.0), df.truediv(2.0), "truediv");
  same(ct.rtruediv(2.0), df.rtruediv(2.0), "rtruediv");
  same(ct.floordiv(2.0), df.floordiv(2.0), "floordiv");
  same(ct.rfloordiv(2.0), df.rfloordiv(2.0), "rfloordiv");
  same(ct.mod(2.0), df.mod(2.0), "mod");
  same(ct.rmod(2.0), df.rmod(2.0), "rmod");
  same(ct.keys({"x", "y"}).ge(2.0), df.features({"x", "y"}).ge(2.0), "ge");
  same(ct.keys({"x", "y"}).le(2.0), df.features({"x", "y"}).le(2.0), "le");
  same(ct.keys({"x", "y"}).compare(1.0), df.features({"x", "y"}).compare(1.0), "compare");
  same(ct.keys({"t"}).ge("b"), df.features({"t"}).ge("b"), "ge text");
  same(ct.replace(1.0, 10.0), df.replace(1.0, 10.0), "replace");
  same(ct.replace(1.0, pluss::series::null), df.replace(1.0, pluss::series::null), "replace to null");
  same(ct.replace(pluss::series::null, 0.0), df.replace(pluss::series::null, 0.0), "replace null");
  same(ct.replace(1.0, 10.0, {"y"}), df.replace(1.0, 10.0, {"y"}), "replace in named keys");
  same(ct.interp(), df.interp(), "interp");
  same(ct.shift(2), df.shift(2), "shift");
  same(ct.rank(), df.rank(), "rank");
  same(ct.scan(pluss::table::ScanStatistic::Sum), df.scan(pluss::table::ScanStatistic::Sum), "scan");
  auto filled = ct;
  filled.fillnull_(0.0);
  same(filled, df.fillnull(0.0), "fillnull_");
  expect(ct.nkeys() == 3 && ct.maxentries() == 5, "size words");
  expect_pluss_error([&] { (void)ct.replace(1.0, 2.0, {"t"}); }, "replace refuses a text key by name");
  expect_pluss_error([&] { (void)ct.interp({"nope"}); }, "unknown key raises");

  // Ragged: each key keeps its own entries.
  auto ragged = ct.assign("y", ct.keys("y").head(3));
  const auto shifted = ragged.shift(1);
  expect(shifted.keys("y").size() == 3 && shifted.keys("x").size() == 5, "shift keeps each key's length");
  std::int64_t present = 0;
  for (const auto& key : ragged.keys()) present += ragged.keys(key).size();
  expect(present == 13 && ragged.maxentries() == 5, "only present entries are counted");
  const auto ranked = ragged.rank();
  expect(ranked.keys("y").size() == 3, "rank per key on a ragged catalog");
}

// F3: reductions and per-key statistics match DataFrame on a rectangular
// catalog; on a ragged one each key / position reduces only existing entries.
bool same_reduction(const pluss::kindle::Stream& got, const pluss::table::Shelf& want) {
  if (got.size() != want.size() || got.nnull() != want.nnull()) return false;
  if (pluss::table::detail::has_labels(want)) {
    if (!got.has_label()) return false;
    const auto a = got.label()->cast().note().as_note();
    const auto b = pluss::table::detail::display_labels(want).cast().note().as_note();
    for (std::int64_t i = 0; i < want.size(); ++i)
      if (std::string(a.at(i)) != std::string(b.at(i))) return false;
  }
  const auto g = got.to_shelf();
  for (std::int64_t i = 0; i < want.size(); ++i) {
    const bool gv = pluss::table::detail::valid_at(g, i), wv = pluss::table::detail::valid_at(want, i);
    if (gv != wv) return false;
    if (!gv) continue;
    if (want.kind() == pluss::table::ShelfKind::Note) {
      if (std::string(g.as_note().at(i)) != std::string(want.as_note().at(i))) return false;
      continue;
    }
    const auto a = g.as_series().to(pluss::codem::ScalarType::Float64).items<double>()[static_cast<std::size_t>(i)];
    const auto b = want.as_series().to(pluss::codem::ScalarType::Float64).items<double>()[static_cast<std::size_t>(i)];
    if (!(a == b || (std::isnan(a) && std::isnan(b)) || std::abs(a - b) < 1e-12)) return false;
  }
  return true;
}

void test_catalog_reduction_parity() {
  using pluss::table::Shelf;
  using pluss::kindle::Axis;
  namespace T = pluss::table;
  pluss::table::DataFrame df({
      {"x", Shelf(pluss::make_series(std::vector<double>{4.0, -7.5, 1.0, 2.0, 9.0, 3.0}),
                  pluss::make_series(std::vector<bool>{true, true, true, false, true, true}))},
      {"y", Shelf(pluss::make_series(std::vector<double>{1.0, 1.0, 3.0, 2.0, 5.0, 8.0}))},
      {"z", Shelf(pluss::make_series(std::vector<double>{0.5, 2.0, 2.0, 7.0, 1.0, 4.0}))},
  });
  const auto ct = df.kindelize();
  pluss::table::DataFrame bf({
      {"p", Shelf(pluss::make_series(std::vector<bool>{true, false, true, true, false, true}),
                  pluss::make_series(std::vector<bool>{true, true, false, true, true, true}))},
      {"q", Shelf(pluss::make_series(std::vector<bool>{true, true, true, true, true, true}))},
  });
  const auto bt = bf.kindelize();
  const auto check = [](bool ok, std::string_view what) { expect(ok, std::string("reduction matches DataFrame: ") + std::string(what)); };
  for (const auto axis : {Axis::Entry, Axis::Key}) {
    const auto ta = axis == Axis::Entry ? T::Axis::Case : T::Axis::Feature;
    check(same_reduction(ct.count(axis), df.count(ta)), "count");
    check(same_reduction(ct.median(axis), df.median(ta)), "median");
    check(same_reduction(ct.median(axis, false), df.median(ta, false)), "median skipnull=false");
    check(same_reduction(ct.prod(axis), df.prod(ta)), "prod");
    check(same_reduction(bt.any(axis), bf.any(ta)), "any");
    check(same_reduction(bt.all(axis), bf.all(ta)), "all");
    check(same_reduction(bt.any(axis, false), bf.any(ta, false)), "any skipnull=false");
    check(same_reduction(ct.csmin(axis), df.csmin(ta)), "csmin");
    check(same_reduction(ct.csmax(axis), df.csmax(ta)), "csmax");
    check(same_reduction(ct.skew(axis), df.skew(ta)), "skew");
    check(same_reduction(ct.kurtosis(axis), df.kurtosis(ta)), "kurtosis");
    check(same_reduction(ct.se(axis), df.se(ta)), "se");
  }
  expect(ct.percentiles().tabelize(kPadded).equals(df.percentiles()), "percentiles match DataFrame");
  expect(ct.describe().tabelize(kPadded).equals(pluss::table::DataFrame(df.describe())), "describe matches DataFrame");
  expect(ct.corr().tabelize(kPadded).equals(pluss::table::DataFrame(df.corr())), "corr matches DataFrame");
  expect(ct.covar().tabelize(kPadded).equals(pluss::table::DataFrame(df.covar())), "covar matches DataFrame");
  check(same_reduction(ct.corr_with(ct), df.corr_with(df)), "corr_with");
  const auto modes = ct.mode();
  for (const auto& key : ct.keys())
    expect(modes.keys(key).size() == ct.keys(key).mode().size(), "mode keeps each key's own modes");

  // Ragged: y keeps three entries; z has an existing null at position 1.
  auto ragged = ct.assign("y", ct.keys("y").head(3))
                    .assign("z", pluss::kindle::Stream(pluss::make_series(std::vector<double>{0.5, 2.0, 2.0, 7.0}),
                                                    pluss::make_series(std::vector<bool>{true, false, true, true})));
  expect(ragged.median().to_shelf().as_series().to(pluss::codem::ScalarType::Float64).items<double>()[1] ==
             ct.keys("y").head(3).median().to_dbl(),
         "per-key median uses only the key's own entries");
  const auto counts = ragged.count(Axis::Key).to_shelf().as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>();
  expect(counts.size() == 6 && counts[0] == 3 && counts[1] == 2 && counts[3] == 1 && counts[4] == 1,
         "cross-key count: absent entries and nulls do not count");
  const auto strict = ragged.median(Axis::Entry, false);
  expect(strict.nnull() == 2, "skipnull=false: keys with an existing null give null (x and z)");
  const auto per_pos = ragged.median(Axis::Key, false).to_shelf();
  expect(!pluss::table::detail::valid_at(per_pos, 1) && pluss::table::detail::valid_at(per_pos, 4),
         "skipnull=false across keys: an existing null nulls its position; absence does not");
}

// Every fill method takes any fill value: C++ numbers, text, or one Series,
// Note, Timeline or Duration value.
void test_fill_values() {
  using pluss::table::Shelf;
  const double inf = std::numeric_limits<double>::infinity();
  const auto col = Shelf(pluss::make_series(std::vector<double>{1.0, inf, 3.0}));
  expect(col.fillinf(0).as_series().items<double>()[1] == 0.0, "fillinf(int)");
  expect(std::abs(col.fillinf(pluss::make_series(0.2)).as_series().items<double>()[1] - 0.2) < 1e-6,
         "fillinf(Series of one value)");
  expect_pluss_error([&] { (void)col.fillinf("x"); }, "fillinf refuses text");
  expect_pluss_error([&] { (void)col.fillinf(pluss::make_series(std::vector<double>{1, 2})); },
                     "a fill Series must hold one value");

  pluss::table::DataFrame df({{"x", Shelf(pluss::make_series(std::vector<double>{1.0, inf}))},
                              {"t", Shelf(pluss::make_note({"a", "b"}), pluss::make_series(std::vector<bool>{true, false}))}});
  expect(df.fillinf(pluss::make_series(7.0), {"x"}).features("x").as_series().items<double>()[1] == 7.0,
         "DataFrame fillinf with a Series value and features");
  expect(std::string(df.fillnull(pluss::make_note("n/a")).features("t").as_note().at(1)) == "n/a",
         "DataFrame fillnull with a Note value");

  auto ct = df.kindelize();
  ct = ct.assign("x", pluss::kindle::Stream(pluss::make_series(std::vector<double>{1.0, inf, 5.0})));
  const auto padded_text = ct.fillabsent("n/a");
  expect(padded_text.keys("t").size() == 3 && std::string(padded_text.keys("t").as_note().at(2)) == "n/a",
         "fillabsent fills an absent text entry with text");
  expect(padded_text.keys("x").size() == 3, "a text fill leaves numeric keys as they are");
  const auto padded_num = ct.fillabsent(0);
  expect(padded_num.keys("t").size() == 2, "a number fill leaves text keys as they are");
  expect(ct.fillinf(pluss::make_series(9.0)).keys("x").as_series().items<double>()[1] == 9.0, "Catalog fillinf(Series)");

  const auto slot = pluss::scribble::Slot({pluss::make_series(inf), pluss::make_series(2.0)});
  expect(slot.fillinf(pluss::make_series(4.0)).head(1).value().to_dbl() == 4.0, "Slot fillinf(Series)");
}

// F4: Catalog with Catalog (D1) - DataFrame parity on rectangles, absence
// preserved by default on ragged catalogs.
void test_catalog_binary() {
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  using pluss::kindle::RaggedPolicy;
  pluss::table::DataFrame d1({{"x", Shelf(pluss::make_series(std::vector<double>{1, 2, 3, 4}))},
                              {"y", Shelf(pluss::make_series(std::vector<double>{5, 6, 7, 8}),
                                          pluss::make_series(std::vector<bool>{true, false, true, true}))}});
  pluss::table::DataFrame d2({{"x", Shelf(pluss::make_series(std::vector<double>{2, 2, 2, 2}))},
                              {"y", Shelf(pluss::make_series(std::vector<double>{1, 3, 7, 0}))}});
  const auto c1 = d1.kindelize(), c2 = d2.kindelize();
  const auto same = [](const Catalog& c, const pluss::table::DataFrame& d, std::string_view what) {
    expect(c.tabelize(kPadded).equals(d), std::string("Catalog with Catalog matches DataFrame: ") + std::string(what));
  };
  same(c1.add(c2), d1.add(d2), "add");
  same(c1.sub(c2), d1.sub(d2), "sub");
  same(c1.mul(c2), d1.mul(d2), "mul");
  same(c1.div(c2), d1.div(d2), "div");
  same(c1.truediv(c2), d1.truediv(d2), "truediv");
  same(c1.floordiv(c2), d1.floordiv(d2), "floordiv");
  same(c1.mod(c2), d1.mod(d2), "mod");
  same(c1.pow(c2), d1.pow(d2), "pow");
  same(c1.eq(c2), d1.eq(d2), "eq");
  same(c1.ne(c2), d1.ne(d2), "ne");
  same(c1.lt(c2), d1.lt(d2), "lt");
  same(c1.le(c2), d1.le(d2), "le");
  same(c1.gt(c2), d1.gt(d2), "gt");
  same(c1.ge(c2), d1.ge(d2), "ge");
  same(c1.compare(c2), d1.compare(d2), "compare");
  same(c1.update(c2), d1.update(d2), "update");
  same(c1.update(c2, false), d1.update(d2, false), "update without overwrite");
  expect(c1.equals(c1) && !c1.equals(c2), "equals");
  pluss::table::DataFrame b1({{"p", Shelf(pluss::make_series(std::vector<bool>{true, false, true, false}))}});
  pluss::table::DataFrame b2({{"p", Shelf(pluss::make_series(std::vector<bool>{true, true, false, false}))}});
  same(b1.kindelize().land(b2.kindelize()), b1.land(b2), "land");
  same(b1.kindelize().lxor(b2.kindelize()), b1.lxor(b2), "lxor");
  {
    // A policy on the logic family: the same default as none, and a longer-domain pad when asked.
    const auto base = pluss::mic::Policy::Ragged::defaults(pluss::mic::Policy::Operation::Elementwise);
    same(b1.kindelize().land(b2.kindelize(), base), b1.land(b2), "land with the default policy");
    pluss::table::DataFrame short_b({{"p", Shelf(pluss::make_series(std::vector<bool>{true, true}))}});
    auto wide = base;
    wide.domain = pluss::mic::Policy::Domain::Longest;
    wide.absent = pluss::mic::Policy::Absent::Null;
    wide.materialize = pluss::mic::Policy::Materialize::Pad;
    expect(b1.kindelize().lor(short_b.kindelize(), wide).keys("p").size() == 4, "lor with a Null pad keeps the longer length");
    expect(b1.kindelize().lor(short_b.kindelize(), base).keys("p").size() == 2, "lor by default keeps the shorter");
  }
  pluss::table::DataFrame m1({{"a", Shelf(pluss::make_series(std::vector<double>{1, 2}))},
                              {"b", Shelf(pluss::make_series(std::vector<double>{3, 4}))}});
  same(m1.kindelize().matmul(m1.kindelize()), m1.matmul(m1), "matmul");

  // Ragged, unlabelled: a has five entries, b three.
  const auto a = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"v", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4, 5}))}, {"only_left", Stream(pluss::make_series(std::vector<double>{9}))}});
  const auto b = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"v", Stream(pluss::make_series(std::vector<double>{10, 20, 30}))}, {"only_right", Stream(pluss::make_note({"r"}))}});
  const auto sum = a.add(b);
  expect(sum.keys() == std::vector<std::string>({"v", "only_left", "only_right"}), "keys: left in order, then right-only");
  expect(sum.keys("v").size() == 3 && sum.keys("v").as_series().items<double>()[2] == 33.0,
         "default: entries both sides have; the rest stay absent");
  auto nulls = RaggedPolicy::defaults(pluss::kindle::OpClass::Elementwise);
  nulls.absent = pluss::kindle::RaggedAbsent::Null;  // opt in to padding
  const auto outer = a.add(b, nulls);
  expect(outer.keys("v").size() == 5 && outer.keys("v").nnull() == 2, "absent = Null materializes the outer domain");
  auto fill = nulls;
  fill.absent = pluss::kindle::RaggedAbsent::Fill;
  fill.fill = 100.0;
  expect(a.add(b, fill).keys("v").as_series().items<double>()[4] == 105.0, "absent = Fill uses the fill value");
  auto tail = RaggedPolicy::defaults(pluss::kindle::OpClass::Elementwise);
  tail.absent = pluss::kindle::RaggedAbsent::Skip;
  tail.alignment = pluss::kindle::RaggedAlignment::Tail;
  const auto tailed = a.add(b, tail).keys("v").as_series().items<double>();
  expect(tailed.size() == 3 && tailed[0] == 13.0 && tailed[2] == 35.0, "tail alignment lines up the ends");
  auto exact = RaggedPolicy::defaults(pluss::kindle::OpClass::Elementwise);
  exact.domain = pluss::kindle::RaggedDomain::Exact;
  expect_pluss_error([&] { (void)a.add(b, exact); }, "Exact refuses different lengths");

  // Labelled: entries match by label; only shared labels stay.
  const auto la = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"v", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))
                .with_label(Shelf(pluss::make_series(std::vector<std::int64_t>{0, 1, 2})))}});
  const auto lb = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"v", Stream(pluss::make_series(std::vector<double>{10, 20, 30}))
                .with_label(Shelf(pluss::make_series(std::vector<std::int64_t>{2, 1, 7})))}});
  const auto lsum = la.add(lb).keys("v");
  expect(lsum.size() == 2, "label match keeps the shared labels");
  const auto lv = lsum.as_series().items<double>();
  expect(lv[0] == 22.0 && lv[1] == 13.0, "values pair up by label, in the left's order");
}

// F5: row-coherent operations (D2).
void test_catalog_rows() {
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  pluss::table::DataFrame df({
      {"a", Shelf(pluss::make_series(std::vector<double>{3, 1, 2, 1, 5}))},
      {"b", Shelf(pluss::make_series(std::vector<double>{30, 10, 20, 10, 50}),
                  pluss::make_series(std::vector<bool>{true, true, false, true, true}))},
  });
  const auto ct = df.kindelize();
  const auto same = [](const Catalog& c, const pluss::table::DataFrame& d, std::string_view what) {
    expect(c.tabelize(kPadded).equals(d), std::string("row operation matches DataFrame: ") + std::string(what));
  };
  same(ct.arrange({"a"}), df.arrange({"a"}), "arrange");
  // bucketize and encode are DataFrame's, key by key.
  {
    const std::vector<double> bins{0, 2, 4, 6};
    same(ct.bucketize(bins), df.bucketize(bins), "bucketize");
    same(ct.bucketize(bins, {}, false, false), df.bucketize(bins, {}, false, false), "bucketize, left-closed");
    pluss::table::DataFrame coded({
        {"g", Shelf(pluss::make_note(std::vector<std::string>{"x", "y", "x", "z"}))},
        {"v", Shelf(pluss::make_series(std::vector<double>{1, 2, 3, 4}))}});
    const auto cc = coded.kindelize();
    same(cc.encode("g"), coded.encode("g"), "encode one-hot");
    pluss::table::EncodeOptions options;
    options.prefix = "is_";
    options.drop_first = true;
    same(cc.encode("g", pluss::table::EncodeMode::OneHot, options), coded.encode("g", pluss::table::EncodeMode::OneHot, options),
         "encode one-hot with a prefix, dropping the first level");
    same(cc.encode("g", pluss::table::EncodeMode::Ordinal), coded.encode("g", pluss::table::EncodeMode::Ordinal), "encode ordinal");
    {
      std::string seen;
      for (const auto& k : cc.encode("g").keys()) seen += k + ",";
      std::string df_seen;
      for (const auto& k : coded.encode("g").features()) df_seen += k + ",";
      expect(seen == df_seen, "the keys come in DataFrame's order: " + seen + " against " + df_seen);
    }
    expect_pluss_error([&] { (void)cc.encode("zzz"); }, "encode refuses an unknown key");
    expect_pluss_error([&] { (void)cc.keys({"g"}).bucketize(bins); }, "bucketize needs a numeric key");
    // The named forms bin only the keys asked for, which must be numeric; a ragged key keeps its own entries.
    same(cc.bucketize("v", bins).keys({"v"}), pluss::table::DataFrame({{"v", Shelf(pluss::make_series(std::vector<double>{1, 2, 3, 4}))}}).bucketize(bins), "bucketize one key");
    expect(cc.bucketize("v", bins).keys("g").fingerprint() == cc.keys("g").fingerprint(), "the other keys are untouched");
    expect_pluss_error([&] { (void)cc.bucketize("g", bins); }, "a named key must be numeric");
    expect_pluss_error([&] { (void)cc.bucketize("zzz", bins); }, "a named key must exist");
    {
      const std::vector<std::string_view> both{"v", "w"};
      const Catalog two(std::vector<std::pair<std::string, pluss::kindle::Stream>>{
          {"v", pluss::kindle::Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4}))},
          {"w", pluss::kindle::Stream(pluss::make_series(std::vector<double>{5, 1}))},
          {"u", pluss::kindle::Stream(pluss::make_series(std::vector<double>{9, 9}))}});
      const auto binned = two.bucketize(pluss::msharp::RangeView::Of<std::string_view>(both), bins);
      expect(binned.keys("v").size() == 4 && binned.keys("w").size() == 2, "named keys keep their own entries");
      expect(binned.keys("u").fingerprint() == two.keys("u").fingerprint(), "a key not named stays as it was");
    }
  }
  // join(other, suffix) and combine are DataFrame's: the other's keys beside this one's, each on its own entries.
  {
    const auto labels = [](std::vector<std::string> v) { return Shelf(pluss::make_note(std::move(v))); };
    DataFrame one({{"x", Shelf(pluss::make_series(std::vector<double>{1, 2, 3}))}, {"y", Shelf(pluss::make_series(std::vector<double>{4, 5, 6}))}},
                  labels({"r1", "r2", "r3"}));
    DataFrame two({{"y", Shelf(pluss::make_series(std::vector<double>{7, 8, 9}))}, {"z", Shelf(pluss::make_series(std::vector<double>{1, 1, 1}))}},
                  labels({"r2", "r3", "r4"}));
    const auto left = one.kindelize(), right = two.kindelize();
    same(left.join(right), one.join(two), "join");
    same(left.join(right, "_b"), one.join(two, "_b"), "join with a suffix");
    same(left.combine(right), one.combine(two), "combine");
    DataFrame::CombineSpec update;
    update.op = DataFrame::CombineOp::Update;
    expect(left.combine(right, update).equals(left.update(right)), "combine with CombineOp::Update is update");
    expect(left.join(right).keys() == std::vector<std::string>({"x", "y", "y_right", "z"}), "a key both have takes the suffix on the other's copy");
    expect_pluss_error([&] { (void)left.join(right, ""); }, "an empty suffix refuses a key both have");
  }
  // match puts two catalogs on the same rows and keys, as DataFrame's does.
  {
    const auto labels = [](std::vector<std::string> v) { return Shelf(pluss::make_note(std::move(v))); };
    DataFrame one({{"x", Shelf(pluss::make_series(std::vector<double>{1, 2, 3}))}, {"y", Shelf(pluss::make_series(std::vector<double>{4, 5, 6}))}},
                  labels({"r1", "r2", "r3"}));
    DataFrame two({{"y", Shelf(pluss::make_series(std::vector<double>{7, 8, 9}))}, {"z", Shelf(pluss::make_series(std::vector<double>{1, 1, 1}))}},
                  labels({"r2", "r3", "r4"}));
    const auto left = one.kindelize(), right = two.kindelize();
    for (const auto rule : {pluss::table::FrameMatchRule::Unite, pluss::table::FrameMatchRule::Common,
                            pluss::table::FrameMatchRule::KeepLeft, pluss::table::FrameMatchRule::KeepRight}) {
      pluss::table::FrameMatchOptions options;
      options.cases = rule;
      options.features = rule;
      const auto mine = left.match(right, options);
      const auto theirs = one.match(two, options);
      // A row only the other side has is no row of this side (DataFrame pads it with nulls), so compare on the rows this
      // side had.
      const auto restricted = [&](const DataFrame& side, const Catalog& source) {
        const auto had = source.labels().values().to_shelf().cast().note().as_note();
        const auto now = side.labels().values().cast().note().as_note();
        std::vector<std::string> keep;
        for (std::int64_t i = 0; i < now.numel(); ++i) {
          for (std::int64_t k = 0; k < had.numel(); ++k)
            if (now.at(i) == had.at(k)) { keep.emplace_back(now.at(i)); break; }
        }
        const std::vector<std::string_view> views(keep.begin(), keep.end());
        return side.case_study().labels(pluss::RangeView<std::string_view>(views));
      };
      same(mine.left, restricted(theirs.left, left), "match, left side");
      same(mine.right, restricted(theirs.right, right), "match, right side");
    }
    // An entry a side never had is absent, not a null.
    const auto both = left.match(right);
    expect(both.left.keys("z").size() == 0 && both.right.keys("x").size() == 0, "a key only the other side has is absent on this side");
    expect(both.left.keys("x").size() == 3 && both.left.keys("y").size() == 3, "this side keeps its own entries");
  }
  // astype with per-key dtypes is DataFrame's.
  same(ct.astype({{"a", pluss::codem::ScalarType::Float32}}), df.astype({{"a", pluss::codem::ScalarType::Float32}}), "astype one key");
  expect_pluss_error([&] { (void)ct.astype({{"zzz", pluss::codem::ScalarType::Float32}}); }, "astype refuses an unknown key");
  // has(value) is DataFrame's: per-cell flags (field presence is contains).
  same(ct.has(1.0), df.has(1.0), "has a number");
  same(ct.has(Stream(pluss::make_series(std::vector<double>{1, 5}))), df.has(Shelf(pluss::make_series(std::vector<double>{1, 5}))),
       "has any of several values");
  expect(ct.contains("a") && !ct.contains("zzz"), "contains is field presence");
  {
    // The drop family is DataFrame's: rows with a flagged cell leave (any of the targets, or all of them), a
    // threshold keeps rows with enough unflagged targets, and the key axis drops keys.
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    constexpr double inf = std::numeric_limits<double>::infinity();
    pluss::table::DataFrame flawed({
        {"a", Shelf(pluss::make_series(std::vector<double>{1, nan, 3, inf, 5, -inf}))},
        {"b", Shelf(pluss::make_series(std::vector<double>{10, 20, 30, 40, 50, 60}),
                    pluss::make_series(std::vector<bool>{true, true, false, true, true, true}))},
        {"c", Shelf(pluss::make_series(std::vector<double>{nan, nan, 7, 8, 9, 10}))},
    });
    const auto fc = flawed.kindelize();
    same(fc.dropnull(), flawed.dropnull(), "dropnull");
    same(fc.dropnull({"b"}), flawed.dropnull({"b"}), "dropnull one key");
    same(fc.dropnull({"a", "b"}, true), flawed.dropnull({"a", "b"}, true), "dropnull, all");
    same(fc.dropnan(), flawed.dropnan(), "dropnan");
    same(fc.dropnan({"c"}), flawed.dropnan({"c"}), "dropnan one key");
    same(fc.dropnan({"a", "c"}, true), flawed.dropnan({"a", "c"}, true), "dropnan, all");
    same(fc.dropinf(), flawed.dropinf(), "dropinf");
    same(fc.dropposinf(), flawed.dropposinf(), "dropposinf");
    same(fc.dropneginf(), flawed.dropneginf(), "dropneginf");
    same(fc.dropinvalid(), flawed.dropinvalid(), "dropinvalid");
    same(fc.dropinvalid({"a", "c"}, true), flawed.dropinvalid({"a", "c"}, true), "dropinvalid, all");
    pluss::table::DataFrame::DropOptions by_count;
    by_count.threshold = 2;
    same(fc.dropnull(by_count), flawed.dropnull(by_count), "dropnull with a threshold");
    pluss::table::DataFrame::DropOptions by_feature;
    by_feature.axis = pluss::table::Axis::Feature;
    same(fc.dropnull(by_feature), flawed.dropnull(by_feature), "dropnull along the keys");
    by_feature.all = true;
    same(fc.dropnull(by_feature), flawed.dropnull(by_feature), "dropnull along the keys, all");
  }
  {
    // Ragged: an entry a key does not have is absent, never flagged; only existing flagged entries drop their row.
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    const Catalog jag(std::vector<std::pair<std::string, Stream>>{
        {"long", Stream(pluss::make_series(std::vector<double>{1, nan, 3, 4}))},
        {"short", Stream(pluss::make_series(std::vector<double>{5, 6}))}});
    const auto kept = jag.dropnan();
    expect(kept.keys("long").size() == 3 && kept.keys("short").size() == 1, "dropnan on a ragged catalog drops the NaN row from every key that has it");
    expect(jag.dropnan({"short"}).keys("long").size() == 4, "a target without a flagged entry drops nothing");
    expect(jag.dropnan({"long", "short"}, true).keys("long").size() == 4, "all: a row goes only when every target is flagged there");
    expect(jag.dropinf().keys("long").size() == 4, "nothing flagged, nothing dropped");
    const Catalog holes(std::vector<std::pair<std::string, Stream>>{
        {"x", Stream(pluss::make_series(std::vector<double>{1, 2, 3}), pluss::make_series(std::vector<bool>{true, false, true}))},
        {"y", Stream(pluss::make_series(std::vector<double>{4}))}});
    const auto dropped = holes.dropnull();
    expect(dropped.keys("x").size() == 2 && dropped.keys("y").size() == 1,
           "a null drops its row; an absent entry (y has one entry) does not");
  }
  {
    // set(name) is DataFrame's assignment proxy (in place); assign is the copying form.
    auto edited = ct;
    edited.set("c") = Stream(pluss::make_series(std::vector<double>{9, 8, 7}));
    expect(edited.contains("c") && edited.keys("c").size() == 3 && !ct.contains("c"), "set(name) = stream adds a key in place");
    edited.set("a") = Stream(pluss::make_series(std::vector<double>{0}));
    expect(edited.keys("a").size() == 1 && edited.keys()[0] == "a", "set(name) replaces a key where it stands");
    edited.set({"p", "q"}) = {Stream(pluss::make_series(std::vector<double>{1})), Stream(pluss::make_series(std::vector<double>{2, 3}))};
    expect(edited.keys("p").size() == 1 && edited.keys("q").size() == 2, "set(names) = streams assigns each name its own stream");
    edited.set("one") = ct.keys({"b"});
    expect(edited.contains("one") && edited.keys("one").size() == ct.keys("b").size(), "set(name) = a one-key catalog");
    expect_pluss_error([&] { edited.set("two") = ct; }, "assigning a catalog with several keys to one name raises");
    const auto copied = ct.assign("z", Stream(pluss::make_series(std::vector<double>{4})));
    expect(copied.contains("z") && !ct.contains("z"), "assign leaves the receiver as it was");
  }
  same(ct.arrange({"a", "b"}, false), df.arrange({"a", "b"}, false), "arrange descending, two keys");
  same(ct.top("a", 2), df.top("a", 2), "top");
  same(ct.bottom("a", 2), df.bottom("a", 2), "bottom");
  same(ct.drop_duplicates(), df.drop_duplicates(), "drop_duplicates");
  same(ct.drop_duplicates(std::vector<std::string_view>{"a"}), df.drop_duplicates(std::vector<std::string_view>{"a"}), "drop_duplicates by key");
  same(ct.shuffle(7), df.shuffle(7), "shuffle with a seed");
  same(ct.view(1, 4), pluss::table::DataFrame(df.view(1, 4)), "view");
  same(ct.zoom(1, 3, 0, 1), df.zoom(1, 3, 0, 1), "zoom");
  same(ct.observe(2), pluss::table::DataFrame(df.observe(2)), "observe");
  {
    // observe describes a row, so a key with no entry there shows as absent (it used to raise on ragged keys).
    const Catalog ragged(std::vector<std::pair<std::string, Stream>>{
        {"long", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))},
        {"short", Stream(pluss::make_series(std::vector<double>{4}))}});
    const auto seen = ragged.observe(2);
    expect(seen.nkeys() == 2 && seen.keys("value").size() == 2, "ragged observe: a dtype and a value per key");
    expect(seen.keys("value").to_shelf().cast().note().as_note().at(1) == "<absent>", "ragged observe: the short key has no row 2");
  }
  same(ct.split(0.6).first, df.split(0.6).first, "split, first part");
  same(ct.split(0.6).second, df.split(0.6).second, "split, second part");
  const auto rowmask = Stream(pluss::make_series(std::vector<bool>{true, false, false, true, false}));
  same(ct.mask(rowmask), df.mask(Shelf(pluss::make_series(std::vector<bool>{true, false, false, true, false}))), "mask");
  same(ct.put(rowmask, 0.0), df.put(Shelf(pluss::make_series(std::vector<bool>{true, false, false, true, false})), 0.0), "put");
  same(ct.shownull(), df.shownull(), "shownull");
  same(ct.copy(), df, "copy");
  expect(same_reduction(ct.duplicated(), df.duplicated()), "duplicated matches DataFrame");
  expect(same_reduction(ct.repeated(), df.repeated()), "repeated matches DataFrame");
  expect(!ct.arrange({"a"}).keys("a").has_label() || ct.keys("a").has_label(),
         "a rectangular catalog keeps its label state");

  // Ragged, unlabelled: b has only rows 0 and 1.
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{3, 1, 2, 5}))},
      {"b", Stream(pluss::make_series(std::vector<double>{30, 10}))}});
  const auto sorted = ragged.arrange({"a"});
  const auto a_vals = sorted.keys("a").as_series().items<double>();
  const auto b_vals = sorted.keys("b").as_series().items<double>();
  const auto b_rows = sorted.keys("b").label()->as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>();
  expect(a_vals == std::vector<double>({1, 2, 3, 5}), "the sort key is ordered");
  expect(b_vals == std::vector<double>({10, 30}) && b_rows == std::vector<std::int64_t>({1, 0}),
         "a shorter key keeps only its entries, labelled by row, in the new order");
  const auto realigned = sorted.tabelize(kPadded);
  expect(realigned.ncases() == 4, "the keys line up again by row label");

  // An absent entry and a null entry are not duplicates.
  const auto edge = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, 1}))},
      {"b", Stream(pluss::make_series(std::vector<double>{0}), pluss::make_series(std::vector<bool>{false}))}});
  const auto dup = edge.duplicated().as_series().items<bool>();
  expect(dup == std::vector<bool>({false, false}), "(1, null) and (1, absent) are different rows");
  expect(edge.drop_duplicates().keys("a").size() == 2, "drop_duplicates keeps both");
  const auto nulls = edge.shownull();
  expect(nulls.keys("a").size() == 1, "shownull: only the row with a real null");
  const auto written = ragged.put(Stream(pluss::make_series(std::vector<bool>{false, false, false, true})), 9.0);
  expect(written.keys("b").size() == 2 && written.keys("a").as_series().items<double>()[3] == 9.0,
         "put never writes into an absent entry");
}

pluss::Note text_note(std::vector<std::string> values) {
  const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(values.size())};
  return pluss::make_note(std::move(values), shape);
}

void test_catalog_labels() {
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  const auto plain = pluss::table::DataFrame({
      {"a", Shelf(pluss::make_series(std::vector<double>{3, 1, 2}))},
      {"b", Shelf(pluss::make_series(std::vector<double>{30, 10, 20}))},
  });
  const auto df = plain.labels().set(text_note({"z", "x", "y"}));
  const auto ct = df.kindelize();
  const auto same = [](const Catalog& c, const pluss::table::DataFrame& d, std::string_view what) {
    expect(c.tabelize(kPadded).equals(d), std::string("labels() matches DataFrame: ") + std::string(what));
  };
  expect(ct.labels().has(), "labels().has: every key carries entry labels");
  const auto multi_ct = ct.labels().set(std::vector<std::string_view>{"a", "b"}, false, "|");
  const auto multi_df = df.labels().set(std::vector<std::string_view>{"a", "b"}, false, "|");
  same(multi_ct, multi_df, "set from two keys");
  expect(note_values(ct.labels().values().as_note()) == std::vector<std::string>({"z", "x", "y"}),
         "labels().values");
  expect(ct.labels().codes().as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>() ==
             std::vector<std::int64_t>({0, 1, 2}),
         "labels().codes: first-occurrence integer codes");
  expect(ct.labels().monotonic() == df.labels().monotonic(), "labels().monotonic");
  same(ct.labels().sort(), df.labels().sort(), "sort");
  same(ct.labels().reset(), df.labels().reset(), "reset");
  same(ct.labels().reset("id"), df.labels().reset("id"), "reset into a key");
  same(ct.labels().set("a", true), df.labels().set("a", true), "set from a key");
  const auto picked = Shelf(text_note({"y", "q", "z"}));
  same(ct.labels().align(Stream(text_note({"y", "z"}))),
       df.labels().align(Shelf(text_note({"y", "z"}))), "align to known labels");
  same(ct.labels().align(Stream(text_note({"y", "q", "z"})), 0.0),
       df.labels().align(picked, 0.0), "align with a fill");
  expect(ct.labels().pos(std::string_view("y")).size() == 1, "labels().pos");
  expect(ct.labels().has(std::string_view("x")).as_series().items<bool>() == std::vector<bool>({false, true, false}), "labels().has(value)");
  expect(!ct.labels().reset().labels().has(), "reset clears the entry labels");

  // Ragged: the shorter key keeps its own entries under the new labels.
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{3, 1, 2}))},
      {"b", Stream(pluss::make_series(std::vector<double>{30, 10}))}});
  expect(!ragged.labels().has(), "an unlabelled catalog has no entry labels");
  const auto named = ragged.labels().set(Stream(text_note({"r0", "r1", "r2"})));
  expect(named.labels().has() && named.keys("b").size() == 2, "set keeps a shorter key short");
  expect(note_values(named.keys("b").label()->as_note()) == std::vector<std::string>({"r0", "r1"}),
         "the shorter key takes the labels of its own rows");
  const auto back = named.labels().sort(false);
  expect(back.keys("a").as_series().items<double>() == std::vector<double>({2, 1, 3}) &&
             back.keys("b").as_series().items<double>() == std::vector<double>({10, 30}),
         "sort moves each key's own entries");
}

void test_catalog_reshape() {
  using pluss::table::DataFrame;
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  using Names = std::vector<std::string_view>;
  const auto df = DataFrame({
      {"a", Shelf(pluss::make_series(std::vector<double>{3, 1, 3}))},
      {"b", Shelf(pluss::make_series(std::vector<double>{30, 10, 20}))},
      {"c", Shelf(text_note({"x", "y", "x"}))},
  });
  const auto ct = df.kindelize();
  const auto same = [](const Catalog& c, const DataFrame& d, std::string_view what) {
    const auto got = c.tabelize(kPadded);
    const bool ok = got.features() == d.features() && got.ncases() == d.ncases() &&
                    [&] {
                      for (const auto& key : d.features())
                        if (!DataFrame({{key, pluss::table::detail::clear_labels(got.features(key))}})
                                 .equals(DataFrame({{key, pluss::table::detail::clear_labels(d.features(key))}})))
                          return false;
                      return true;
                    }();
    if (!ok) std::cerr << "catalog:\n" << got << "\nframe:\n" << d << "\n";
    expect(ok, std::string("reshape matches DataFrame: ") + std::string(what));
  };
  const auto ab = Names{"a", "b"};
  const auto extra = Stream(pluss::make_series(std::vector<double>{7, 8, 9}));
  same(ct.assign("d", extra), df.assign("d", Shelf(pluss::make_series(std::vector<double>{7, 8, 9}))), "assign");
  same(ct.assign("d", [](const Catalog& c) { return c.keys("a").add(1.0); }),
       df.assign("d", Shelf(pluss::make_series(std::vector<double>{4, 2, 4}))), "assign from an expression");
  same(ct.insert(1, "d", extra), df.insert(1, "d", Shelf(pluss::make_series(std::vector<double>{7, 8, 9}))), "insert");
  same(ct.place("d", extra, "a", true),
       df.place("d", Shelf(pluss::make_series(std::vector<double>{7, 8, 9})), "a", true), "place a new key");
  same(ct.place("c", "a"), df.place("c", "a"), "place an existing key");
  same(ct.reorder(Names{"c", "a"}), df.reorder(Names{"c", "a"}), "reorder");
  same(ct.extend(ct), df.extend(df), "extend");
  same(ct.keys(ab).stack(), df.features(ab).stack(), "stack");
  same(ct.lengthen(Names{"c"}, ab), df.lengthen(Names{"c"}, ab), "lengthen");
  const auto flipped = ct.keys(ab).transpose();
  expect(flipped.keys() == std::vector<std::string>({"0", "1", "2"}) &&
             flipped.keys("1").as_series().items<double>() == std::vector<double>({1, 10}) &&
             note_values(flipped.keys("1").label()->as_note()) == std::vector<std::string>({"a", "b"}),
         "transpose: entries become keys, keys become entry labels, values keep their kind");
  same(ct.pivot_table("c", "a", "b"), DataFrame(df.pivot_table("c", "a", "b")), "pivot_table");
  same(ct.contingency("c", "a"), df.contingency("c", "a").to_frame(), "contingency");
  const auto counted = ct.tally();
  expect(counted.keys("count").as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>() ==
             std::vector<std::int64_t>({1, 1, 1}) &&
             counted.keys("a").as_series().items<double>() == std::vector<double>({1, 3, 3}),
         "tally: DataFrame's order, counted values keep their kind");
  const auto by_c = ct.tally(Names{"c"});
  expect(note_values(by_c.keys("c").as_note()) == std::vector<std::string>({"x", "y"}) &&
             by_c.keys("count").as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>() ==
                 std::vector<std::int64_t>({2, 1}),
         "tally of one key: most frequent first");
  same(ct.unify("c", ct.keys(Names{"c", "b"}).rename("b", "e")),
       df.unify("c", df.features(Names{"c", "b"}).rename({{"b", "e"}})), "unify");
  const std::vector<DataFrame::SummarySpec> specs{{"am", "a", DataFrame::SummaryOp::Mean},
                                                  {"bs", "b", DataFrame::SummaryOp::Sum}};
  same(ct.aggregate(specs), DataFrame(df.aggregate(specs)), "aggregate");
  expect(ct.pivot_table("c", "a", "b").keys("3").kind() == pluss::kindle::StreamKind::Series &&
             ct.aggregate(specs).keys("am").kind() == pluss::kindle::StreamKind::Series &&
             ct.contingency("c", "a").keys("1").kind() == pluss::kindle::StreamKind::Series,
         "pivot, aggregate and contingency keep numbers as numbers");
  const auto factored = ct.factor("c");
  expect(factored.keys("codes").size() == 3 && factored.keys("levels").size() == 2,
         "factor: one code per entry, one level per distinct value");
  expect(ct.flow([](const Catalog& c) { return c.keys(Names{"a"}); }).nkeys() == 1, "flow");
  expect(ct.fold([](const Catalog& c) { return c.keys("a").head(1); }).size() == 1, "fold");
  expect(ct.unsqueeze().depth() == 1, "unsqueeze gives a one-deep Archive");

  // Ragged: b lacks row 2.
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{3, 1, 3}))},
      {"b", Stream(pluss::make_series(std::vector<double>{30, 10}))},
      {"c", Stream(text_note({"x", "y", "x"}))}});
  expect(ragged.keys(ab).stack().keys("value").size() == 5, "stack: an absent entry makes no long row");
  const auto t = ragged.keys(ab).transpose();
  expect(t.keys("0").size() == 2 && t.keys("2").size() == 1, "transpose: an absent entry stays absent");
  expect(ragged.pivot_table("c", "a", "b").keys("3").size() == 1,
         "pivot: a cell no observed row fed is absent, not null");
  const auto tallied = ragged.tally(ab, 0, false);
  expect(tallied.keys("a").size() == 3 && tallied.keys("b").size() == 2,
         "tally: a row missing a key counts on its own, with that key absent");
  const auto grown = ragged.extend(Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{5}))}}));
  expect(grown.keys("a").size() == 4 && grown.keys("b").size() == 2,
         "extend: a key the other side lacks is absent there, not null");
  bool threw = false;
  try {
    (void)ragged.transpose();
  } catch (const pluss::Error&) {
    threw = true;
  }
  expect(threw, "transpose of mixed kinds raises");
}

// A ragged catalog written to a rectangular file marks the cells a shorter stream does not have, and reading the file gives the
// streams their own lengths again; a missing record (a null) inside a stream stays a null.
void test_catalog_ragged_files() {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  (void)nan;
  const pluss::kindle::Catalog ragged(std::vector<std::pair<std::string, pluss::kindle::Stream>>{
      {"calls", pluss::kindle::Stream(pluss::make_series({1.5, 2.5, 3.5}), pluss::make_series(std::vector<bool>{true, false, true}))},
      {"puts", pluss::kindle::Stream(pluss::make_series({10.0, 20.0, 30.0, 40.0, 50.0}))},
      {"tag", pluss::kindle::Stream(pluss::make_note({"a", "b"}))}});
  const auto dir = std::filesystem::temp_directory_path();
  const auto check_back = [&](const pluss::kindle::Catalog& back, const char* what) {
    expect(back.nkeys() == 3, std::string(what) + ": three streams");
    expect(back.keys("calls").size() == 3 && back.keys("puts").size() == 5 && back.keys("tag").size() == 2,
           std::string(what) + ": every stream has its own length again");
    expect(back.keys("calls").nnull() == 1, std::string(what) + ": the missing record is still a null, not an absent one");
    expect(back.keys("puts").nnull() == 0, std::string(what) + ": nothing is missing in the longest stream");
  };
  const auto csv = (dir / "pluss_ragged_catalog.csv").string();
  ragged.save_csv(csv);
  std::ifstream in(csv);
  std::stringstream text;
  text << in.rdbuf();
  expect(text.str().find("<pluss:absent>") != std::string::npos, "the file shows which cells are absent");
  check_back(pluss::kindle::Catalog::load_csv(csv), "csv");
  const auto json = (dir / "pluss_ragged_catalog.json").string();
  ragged.save_json(json);
  check_back(pluss::kindle::Catalog::load_json(json), "json");
  const auto txt = (dir / "pluss_ragged_catalog.txt").string();
  ragged.save_txt(txt);
  check_back(pluss::kindle::Catalog::load_txt(txt), "txt");
  const auto parquet = (dir / "pluss_ragged_catalog.parquet").string();
  ragged.save_parquet(parquet);
  check_back(pluss::kindle::Catalog::load_parquet(parquet), "parquet");
  // A catalog that is not ragged is written as before: no token in the file.
  const pluss::kindle::Catalog even(std::vector<std::pair<std::string, pluss::kindle::Stream>>{
      {"a", pluss::kindle::Stream(pluss::make_series({1.0, 2.0}))}, {"b", pluss::kindle::Stream(pluss::make_series({3.0, 4.0}))}});
  const auto even_csv = (dir / "pluss_even_catalog.csv").string();
  even.save_csv(even_csv);
  std::ifstream in2(even_csv);
  std::stringstream text2;
  text2 << in2.rdbuf();
  expect(text2.str().find("<pluss:absent>") == std::string::npos, "a catalog whose streams have one length has no absent cells");
  expect(pluss::kindle::Catalog::load_csv(even_csv).keys("a").size() == 2, "and reads back whole");
  // A file made by hand with columns of different lengths: read as a rectangle it is a rectangle (empty cells are nulls, as a
  // DataFrame reads it); with ragged = true the empty cells at the end of each column are not records.
  const auto by_hand = (dir / "pluss_by_hand_ragged.csv").string();
  {
    std::ofstream out(by_hand);
    out << "left,right\n1,10\n2,20\n3,\n,\n";
  }
  const auto rectangle = pluss::kindle::Catalog::load_csv(by_hand);
  expect(rectangle.keys("left").size() == 4 && rectangle.keys("right").size() == 4, "no knob: read as a rectangle");
  expect(rectangle.keys("right").nnull() == 2, "no knob: the empty cells are nulls");
  pluss::loader::ReadCsvOptions as_ragged;
  as_ragged.ragged = true;
  const auto trimmed = pluss::kindle::Catalog::load_csv(by_hand, as_ragged);
  expect(trimmed.keys("left").size() == 3 && trimmed.keys("right").size() == 2, "ragged = true: each column has its own length");
  expect(trimmed.keys("left").nnull() == 0 && trimmed.keys("right").nnull() == 0, "ragged = true: no null stands for an absent record");
  // ragged = false: the tag is only text, so the file reads as a rectangle even when a catalog wrote it.
  pluss::loader::ReadCsvOptions as_text;
  as_text.ragged = false;
  const auto as_rectangle = pluss::kindle::Catalog::load_csv(csv, as_text);
  expect(as_rectangle.keys("puts").size() == 5 && as_rectangle.keys("calls").size() == 5, "ragged = false: the file is read as a rectangle");
  // A Registry reads and writes ragged files through the same code: fields of different numbers of states come back with their own.
  const pluss::scribble::Registry ragged_registry({
      {"calls", pluss::scribble::Slot({pluss::make_series({1.5}), pluss::series::null, pluss::make_series({3.5})})},
      {"puts", pluss::scribble::Slot({pluss::make_series({10.0}), pluss::make_series({20.0}), pluss::make_series({30.0}),
                                      pluss::make_series({40.0}), pluss::make_series({50.0})})},
      {"tag", pluss::scribble::Slot({pluss::make_note({"a"}), pluss::make_note({"b"})})}});
  const auto registry_csv = (dir / "pluss_ragged_registry.csv").string();
  ragged_registry.save_csv(registry_csv);
  const auto registry_back = pluss::scribble::Registry::load_csv(registry_csv);
  expect(registry_back.fields("calls").size() == 3 && registry_back.fields("puts").size() == 5 && registry_back.fields("tag").size() == 2,
         "registry csv: every field has its own number of states again");
  expect(registry_back.fields("calls").nnull() == 1, "registry csv: the missing cell is still a null");
  const auto registry_json = (dir / "pluss_ragged_registry.json").string();
  ragged_registry.save_json(registry_json);
  const auto registry_json_back = pluss::scribble::Registry::load_json(registry_json);
  expect(registry_json_back.fields("calls").size() == 3 && registry_json_back.fields("puts").size() == 5, "registry json: own lengths again");
  pluss::loader::ReadCsvOptions registry_text;
  registry_text.ragged = false;
  expect(pluss::scribble::Registry::load_csv(registry_csv, registry_text).fields("tag").size() == 5, "registry ragged = false: read as a rectangle");
  // The description of a ragged catalog does not throw.
  expect(ragged.to_json().find("min_records") != std::string::npos, "to_json describes a ragged catalog");
}

void test_catalog_sql() {
  using pluss::table::DataFrame;
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  const auto df = DataFrame({
      {"city", Shelf(text_note({"Accra", "Tema", "Accra", "Kumasi"}))},
      {"sales", Shelf(pluss::make_series(std::vector<double>{10, 20, 30, 40}))},
      {"units", Shelf(pluss::make_series(std::vector<std::int64_t>{1, 2, 3, 4}))},
  });
  const auto ct = df.kindelize();
  const auto same = [](const Catalog& c, const DataFrame& d, std::string_view what) {
    const auto got = c.tabelize(kPadded);
    bool ok = got.features() == d.features() && got.ncases() == d.ncases();
    for (const auto& key : d.features())
      ok = ok && DataFrame({{key, pluss::table::detail::clear_labels(got.features(key))}})
                     .equals(DataFrame({{key, pluss::table::detail::clear_labels(d.features(key))}}));
    if (!ok) std::cerr << "catalog:\n" << got << "\nframe:\n" << d << "\n";
    expect(ok, std::string("sql matches DataFrame: ") + std::string(what));
  };
  const std::string q1 = "SELECT city, sales FROM df WHERE sales > 15 ORDER BY sales DESC";
  same(ct.sql().execute(q1), df.sql().execute(q1), "filter and order");
  same(ct.sql().execute("SELECT city, sales FROM ct WHERE sales > 15 ORDER BY sales DESC"), df.sql().execute(q1),
       "the calling Catalog is also `ct`");
  const std::string q2 = "SELECT city, SUM(sales) AS total FROM df GROUP BY city ORDER BY city";
  same(ct.sql().execute(q2), df.sql().execute(q2), "group by");

  const auto regions_df = DataFrame({{"city", Shelf(text_note({"Accra", "Tema", "Kumasi"}))},
                                     {"region", Shelf(text_note({"Greater Accra", "Greater Accra", "Ashanti"}))}});
  const auto regions = regions_df.kindelize();
  pluss::kindle::CatalogSqlOptions joined;
  joined.sources = {{"regions", &regions}};
  DataFrame::SqlOptions joined_df;
  joined_df.sources = {{"regions", &regions_df}};
  const std::string q3 = "SELECT df.city, regions.region, df.sales FROM df JOIN regions ON df.city = regions.city ORDER BY df.sales";
  same(ct.sql(joined).execute(q3), df.sql(joined_df).execute(q3), "join with a Catalog source");

  const std::string q4 = "SELECT city, sales FROM df WHERE sales >= {low} ORDER BY sales";
  pluss::kindle::CatalogSqlPrepared prepared = [&] {
    const auto temporary = df.kindelize();
    return temporary.sql().prepare(q4);  // outlives the Catalog it was prepared from
  }();
  const auto df_prepared = df.sql().prepare(q4);
  same(prepared.execute({{"low", 25.0}}), df_prepared.execute({{"low", 25.0}}), "prepared, first run");
  same(prepared.execute({{"low", 15.0}}), df_prepared.execute({{"low", 15.0}}), "prepared, second run");

  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))},
      {"b", Stream(pluss::make_series(std::vector<double>{10, 20}))}});
  bool raised = false;
  try {
    (void)ragged.sql().execute("SELECT a FROM df");
  } catch (const pluss::Error&) {
    raised = true;
  }
  expect(raised, "a ragged Catalog raises under the default Strict policy");
  try {
    (void)ragged.sql().execute("SELECT a FROM df");
  } catch (const pluss::Error& e) {
    expect(e.message().find("Query its keys as tables") != std::string::npos, "the error points to the key tables");
  }

  // Each key as its own table: only the entries it has, aligned by the query.
  const auto counts = ragged.sql().execute("SELECT (SELECT COUNT(*) FROM a) AS na, (SELECT COUNT(*) FROM b) AS nb");
  expect(counts.keys("na").as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>()[0] == 3 &&
             counts.keys("nb").as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>()[0] == 2,
         "a key table holds that key's entries, nothing padded");
  const auto inner = ragged.sql().execute("SELECT a.entry, a.value AS a, b.value AS b FROM a JOIN b ON a.entry = b.entry ORDER BY a.entry");
  expect(inner.keys("a").as_series().items<double>() == std::vector<double>({1, 2}) &&
             inner.keys("b").as_series().items<double>() == std::vector<double>({10, 20}),
         "an inner join on entry keeps the rows both keys have");
  const auto left = ragged.sql().execute("SELECT a.value AS a, b.value AS b FROM a LEFT JOIN b ON a.entry = b.entry ORDER BY a.entry");
  expect(left.keys("a").size() == 3 && left.keys("b").isnull().as_series().items<bool>()[2],
         "a left join is the outer alignment: the missing entry is a null of the result");
  const auto labelled = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1, 2, 3})).with_label(Shelf(text_note({"p", "q", "r"})))},
      {"y", Stream(pluss::make_series(std::vector<double>{20, 30})).with_label(Shelf(text_note({"q", "r"})))}});
  const auto by_label = labelled.sql().execute("SELECT x.entry AS entry, x.value + y.value AS s FROM x JOIN y ON x.entry = y.entry ORDER BY x.entry");
  expect(note_values(by_label.keys("entry").as_note()) == std::vector<std::string>({"q", "r"}) &&
             by_label.keys("s").as_series().items<double>() == std::vector<double>({22, 33}),
         "labelled keys join by their labels");
  pluss::kindle::CatalogSqlOptions blueprint;
  blueprint.ragged = pluss::kindle::RaggedPolicy::defaults(pluss::mic::Policy::Operation::Rectangular);
  blueprint.ragged->absent = pluss::mic::Policy::Absent::Null;  // padding is opt-in
  expect(ragged.sql(blueprint).execute("SELECT a, b FROM df").keys("a").size() == 3,
         "the blueprint's ragged policy builds the one-table view");
  const auto prepared_keys = ragged.sql().prepare("SELECT COUNT(*) AS n FROM {@key}");
  expect(prepared_keys.execute({}, {{"key", "b"}}).keys("n").as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>()[0] == 2,
         "a prepared statement can name a key through an identifier parameter");
  pluss::kindle::CatalogSqlOptions outer;
  outer.tabelize.align = pluss::kindle::Align::Outer;
  outer.tabelize.align_by = pluss::kindle::AlignBy::Pos;
  const auto padded = ragged.sql(outer).execute("SELECT a, b FROM df WHERE b IS NULL");
  expect(padded.keys("a").as_series().items<double>() == std::vector<double>({3}), "an Outer policy queries the padded rows");
}

void test_catalog_grouping() {
  using pluss::table::DataFrame;
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::RaggedPolicy;
  using pluss::kindle::Stream;
  namespace pol = pluss::mic::Policy;
  using Names = std::vector<std::string_view>;
  const auto df = DataFrame({
      {"city", Shelf(text_note({"Accra", "Tema", "Accra", "Kumasi", "Tema", "Accra"}))},
      {"sales", Shelf(pluss::make_series(std::vector<double>{10, 20, 30, 40, 50, 60}),
                      pluss::make_series(std::vector<bool>{true, true, false, true, true, true}))},
      {"units", Shelf(pluss::make_series(std::vector<double>{1, 2, 3, 4, 2, 1}))},
  });
  const auto ct = df.kindelize();
  const auto same = [](const Catalog& c, const DataFrame& d, std::string_view what) {
    const auto got = c.tabelize(kPadded);
    bool ok = got.features() == d.features() && got.ncases() == d.ncases();
    for (const auto& key : d.features())
      ok = ok && DataFrame({{key, pluss::table::detail::clear_labels(got.features(key))}})
                     .equals(DataFrame({{key, pluss::table::detail::clear_labels(d.features(key))}}));
    if (!ok) std::cerr << "catalog:\n" << got << "\nframe:\n" << d << "\n";
    expect(ok, std::string("grouping matches DataFrame: ") + std::string(what));
  };
  const auto g = ct.group().by("city");
  const auto dg = df.group().by({"city"});
  same(g.sum(), dg.sum(), "sum");
  same(g.mean(), dg.mean(), "mean");
  same(g.count(), dg.count(), "count");
  same(g.count("sales"), dg.count({"sales"}), "count of one key");
  same(g.median(), dg.median(), "median");
  same(g.std(), dg.std(), "std");
  same(g.ndistinct(), dg.ndistinct(), "ndistinct");
  same(g.min(Names{"units"}), dg.min(Names{"units"}), "min of a list");
  same(g.agg({{"total", "sales", pluss::table::GroupOp::Sum}, {"n", "units", pluss::table::GroupOp::Count}}),
       dg.agg({{"total", "sales", pluss::table::GroupOp::Sum}, {"n", "units", pluss::table::GroupOp::Count}}), "agg");
  same(g.transform({{"avg", "units", pluss::table::GroupOp::Mean}}),
       dg.transform({{"avg", "units", pluss::table::GroupOp::Mean}}), "transform");
  same(g.filter(pluss::make_series(std::vector<bool>{true, false, true})),
       dg.filter(pluss::make_series(std::vector<bool>{true, false, true})), "filter");
  same(g.yield(), dg.yield(), "yield");
  same(g.mode_ties("units"), dg.mode_ties("units"), "mode_ties");
  pluss::table::DataFrame::GroupOptions sorted;
  sorted.sort = true;
  same(ct.group(sorted).by("city").sum(), df.group(sorted).by({"city"}).sum(), "sorted groups");
  expect(g.split().size() == 3 && g.split().at("Accra").keys("units").size() == 3, "split: one Catalog per group");

  // Ragged: city has 5 rows, sales 6, units 4 (head alignment).
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"city", Stream(text_note({"A", "B", "A", "B", "A"}))},
      {"sales", Stream(pluss::make_series(std::vector<double>{10, 20, 30, 40, 50, 60}))},
      {"units", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4}))}});
  const auto values = [](const Catalog& c, const std::string& key) { return c.keys(key).as_series().to(pluss::codem::ScalarType::Float64).items<double>(); };
  const auto rg = ragged.group().by("city");
  const auto sums = rg.sum();
  expect(values(sums, "sales_sum") == std::vector<double>({90, 60}), "row 5 has no city, so its sale is in no group");
  expect(values(sums, "units_sum") == std::vector<double>({4, 6}), "units: A has rows 0 and 2 (row 4 is absent), B rows 1 and 3");
  const auto counts = rg.count();
  expect(values(counts, "sales_count") == std::vector<double>({3, 2}) && values(counts, "units_count") == std::vector<double>({2, 2}),
         "count counts each key's own entries: an absent entry is not counted");

  auto policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.absent = pol::Absent::Fill;
  policy.fill = 100.0;
  expect(values(ragged.group({}, policy).by("city").sum(), "units_sum") == std::vector<double>({104, 6}),
         "absent Fill: the missing unit of row 4 counts as 100");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.absent = pol::Absent::ForwardFill;
  expect(values(ragged.group({}, policy).by("city").sum(), "units_sum") == std::vector<double>({8, 6}),
         "absent ForwardFill: row 4 takes the last unit, 4");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.absent = pol::Absent::Null;
  expect(values(ragged.group({}, policy).by("city").count(), "units_count") == std::vector<double>({2, 2}),
         "absent Null: the entry is a null, still not counted");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.absent = pol::Absent::Error;
  expect_pluss_error([&] { (void)ragged.group({}, policy).by("city").sum(); }, "absent Error refuses a missing entry");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.domain = pol::Domain::Shortest;
  expect(values(ragged.group({}, policy).by("city").sum(), "sales_sum") == std::vector<double>({40, 60}),
         "domain Shortest: only rows 0-3, which every key has");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.domain = pol::Domain::Exact;
  expect_pluss_error([&] { (void)ragged.group({}, policy).by("city").sum(); }, "domain Exact refuses ragged keys");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.loss = pol::Loss::Error;
  expect_pluss_error([&] { (void)ragged.group({}, policy).by("city").sum(); }, "loss Error refuses the sale in a row without a city");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.min_support = 3;
  const auto supported = ragged.group({}, policy).by("city").sum();
  expect(supported.keys("sales_sum").isnull().as_series().items<bool>() == std::vector<bool>({false, true}),
         "min_support 3: group B has two sales, so its sum is null");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.alignment = pol::Matching::Tail;
  // Tail: city fills rows 1-5 of 6, units rows 2-5; sales has every row.
  expect(values(ragged.group({}, policy).by("city").sum(), "sales_sum") == std::vector<double>({20 + 40 + 60, 30 + 50}),
         "alignment Tail: rows are counted from the last entry");

  const auto with_nulls = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"city", Stream(text_note({"A", "A", "B"}))},
      {"v", Stream(pluss::make_series(std::vector<double>{1, 0, 3}), pluss::make_series(std::vector<bool>{true, false, true}))}});
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.nulls = pol::Nulls::Propagate;
  expect(with_nulls.group({}, policy).by("city").sum().keys("v_sum").isnull().as_series().items<bool>() == std::vector<bool>({true, false}),
         "nulls Propagate: a null in group A makes its sum null");

  // A key with entries in only some groups: Preserve keeps only those, Pad all.
  const auto partial = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"city", Stream(text_note({"A", "B", "C"}))},
      {"v", Stream(pluss::make_series(std::vector<double>{5, 7}))}});
  const auto kept = partial.group().by("city").sum();
  expect(kept.keys("city").size() == 3 && kept.keys("v_sum").size() == 2, "Preserve: v has no entry for group C");
  const auto aligned = kept.tabelize(kPadded);
  expect(aligned.ncases() == 3, "the result keys line up by group");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.materialize = pol::Materialize::Pad;
  const auto padded = partial.group({}, policy).by("city").sum();
  expect(padded.keys("v_sum").size() == 3 && padded.keys("v_sum").isnull().as_series().items<bool>()[2], "Pad: group C gets a null");
  const auto parts = ragged.group().by("city").split();
  expect(parts.at("A").keys("units").size() == 2 && parts.at("A").keys("sales").size() == 3, "split keeps each key's own entries");
}

void test_catalog_sort_builder() {
  using pluss::table::DataFrame;
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::RaggedPolicy;
  using pluss::kindle::Stream;
  namespace pol = pluss::mic::Policy;
  const auto df = DataFrame({
      {"city", Shelf(text_note({"Tema", "Accra", "Tema", "Accra", "Kumasi"}))},
      {"sales", Shelf(pluss::make_series(std::vector<double>{20, 10, 50, 30, 40}),
                      pluss::make_series(std::vector<bool>{true, true, true, false, true}))},
      {"units", Shelf(pluss::make_series(std::vector<double>{2, 1, 2, 3, 1}))},
  });
  const auto ct = df.kindelize();
  const auto same = [](const Catalog& c, const DataFrame& d, std::string_view what) {
    const auto got = c.tabelize(kPadded);
    bool ok = got.features() == d.features() && got.ncases() == d.ncases();
    for (const auto& key : d.features())
      ok = ok && DataFrame({{key, pluss::table::detail::clear_labels(got.features(key))}})
                     .equals(DataFrame({{key, pluss::table::detail::clear_labels(d.features(key))}}));
    if (!ok) std::cerr << "catalog:\n" << got << "\nframe:\n" << d << "\n";
    expect(ok, std::string("sort builder matches DataFrame: ") + std::string(what));
  };
  same(ct.sort().by("sales").yield(), df.sort().by("sales").yield(), "by one key");
  same(ct.sort().by("sales").desc().yield(), df.sort().by("sales").desc().yield(), "desc");
  same(ct.sort().by("sales").nulls_first().yield(), df.sort().by("sales").nulls_first().yield(), "nulls_first");
  same(ct.sort().by("units").then("sales").desc().yield(), df.sort().by("units").then("sales").desc().yield(), "then");
  same(ct.sort().by({"city", "units"}).yield(), df.sort().by({"city", "units"}).yield(), "two keys");
  same(ct.sort().by("units").within("city").yield(), df.sort().by("units").within("city").yield(), "within");
  same(ct.sort(false).by("units").yield(), df.sort(false).by("units").yield(), "descending builder");
  const std::vector<DataFrame::ArrangeSpec> specs{{"city", true, true}, {"sales", false, true}};
  same(ct.sort().by(pluss::msharp::RangeView::Of<DataFrame::ArrangeSpec>(specs)).yield(),
       df.sort().by(pluss::msharp::RangeView::Of<DataFrame::ArrangeSpec>(specs)).yield(), "arrange specs");
  same(ct.sort().by("sales").head(2), df.sort().by("sales").head(2), "head");
  same(ct.sort().by("sales").tail(2), df.sort().by("sales").tail(2), "tail");
  expect(ct.sort().by("sales").order().as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>() ==
             df.sort().by("sales").order().as_series().to(pluss::codem::ScalarType::Int64).items<std::int64_t>(),
         "order matches DataFrame");
  expect(ct.sort("units").keys("units").size() == 5, "the legacy sort(key) still sorts by a key");

  // Ragged: v has rows 0-4, w rows 0-2.
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"v", Stream(pluss::make_series(std::vector<double>{5, 1, 4, 2, 3}))},
      {"w", Stream(pluss::make_series(std::vector<double>{30, 10, 20}))}});
  const auto values = [](const Catalog& c, const std::string& key) { return c.keys(key).as_series().items<double>(); };
  const auto by_w = ragged.sort().by("w").yield();
  expect(values(by_w, "w") == std::vector<double>({10, 20, 30}) && values(by_w, "v") == std::vector<double>({1, 4, 5, 2, 3}),
         "Skip: rows 3 and 4 have no w, so they follow in their own order");
  expect(values(ragged.sort().by("v").yield(), "w") == std::vector<double>({10, 20, 30}),
         "sorting by v moves each w entry with its row: rows 1, 2, 0 by v (1, 4, 5)");
  auto policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.absent = pol::Absent::Null;
  expect(values(ragged.sort(policy).by("w").nulls_first().yield(), "v") == std::vector<double>({2, 3, 1, 4, 5}),
         "Null: a missing w sorts as a null, here first");
  policy.absent = pol::Absent::Fill;
  policy.fill = 15.0;
  expect(values(ragged.sort(policy).by("w").yield(), "v") == std::vector<double>({1, 2, 3, 4, 5}),
         "Fill 15: rows 3 and 4 sort between w = 10 and w = 20");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.absent = pol::Absent::Error;
  expect_pluss_error([&] { (void)ragged.sort(policy).by("w").yield(); }, "Error refuses a missing sort-key entry");
  policy = RaggedPolicy::defaults(pol::Operation::Reduce);
  policy.domain = pol::Domain::Shortest;
  const auto shortest = ragged.sort(policy).by("v").yield();
  expect(values(shortest, "v") == std::vector<double>({1, 4, 5}) && shortest.keys("w").size() == 3,
         "Shortest: only the rows both keys have take part");
  expect(ragged.sort().by("w").head(2).keys("v").size() == 2, "head takes the first rows of the order");
}

pluss::Timeline days(std::vector<std::string_view> iso) {
  const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(iso.size())};
  return pluss::codeh::ops_internal::timeline_from_utf8(std::span<const std::string_view>(iso.data(), iso.size()),
                                                        std::span<const std::int64_t>(shape.data(), shape.size()));
}

void test_catalog_time_series() {
  using pluss::table::DataFrame;
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  using WS = pluss::table::WindowStatistic;
  const std::vector<std::string_view> iso{"2024-01-01T00:00:00Z", "2024-01-02T00:00:00Z", "2024-01-03T00:00:00Z",
                                          "2024-01-04T00:00:00Z", "2024-01-05T00:00:00Z", "2024-01-06T00:00:00Z"};
  const auto axis = Shelf(days(iso));
  const auto df = DataFrame({
      {"a", Shelf(pluss::make_series(std::vector<double>{1, 3, 2, 5, 4, 6}))},
      {"b", Shelf(pluss::make_series(std::vector<double>{10, 0, 30, 40, 0, 60}),
                  pluss::make_series(std::vector<bool>{true, false, true, true, false, true}))},
      {"g", Shelf(text_note({"x", "y", "x", "y", "x", "y"}))},
  }, axis);
  const auto ct = df.kindelize();
  const auto same = [](const Catalog& c, const DataFrame& d, std::string_view what) {
    const auto got = c.tabelize(kPadded);
    bool ok = got.ncases() == d.ncases();
    for (const auto& key : d.features())
      ok = ok && got.get(key).has_value() &&
           DataFrame({{key, pluss::table::detail::clear_labels(got.features(key))}})
               .equals(DataFrame({{key, pluss::table::detail::clear_labels(d.features(key))}}));
    ok = ok && got.features().size() == d.features().size();
    if (!ok) std::cerr << "catalog:\n" << got << "\nframe:\n" << d << "\n";
    expect(ok, std::string("time series match DataFrame: ") + std::string(what));
  };
  const auto ab = std::vector<std::string_view>{"a", "b"};
  const auto cts = ct.keys(ab).ts();
  const auto dts = df.features(ab).ts();
  same(cts.returns(), dts.returns(), "returns");
  same(cts.lag(2), dts.lag(2), "lag");
  same(cts.rolling(3), dts.rolling(3), "rolling by count");
  same(cts.rolling("2D", WS::Sum), dts.rolling("2D", WS::Sum), "rolling by duration");
  same(cts.expanding(WS::Std), dts.expanding(WS::Std), "expanding");
  same(cts.ewm(0.5), dts.ewm(0.5), "ewm");
  same(cts.weigh(std::vector<double>{0.25, 0.75}), dts.weigh(std::vector<double>{0.25, 0.75}), "weigh");
  same(cts.zscore_rolling(3), dts.zscore_rolling(3), "zscore_rolling");
  same(cts.fill_gaps(), dts.fill_gaps(), "fill_gaps");
  same(cts.lag_block(std::vector<std::int64_t>{1, 2}), dts.lag_block(std::vector<std::int64_t>{1, 2}), "lag_block");
  same(cts.rolling_block(std::vector<std::int64_t>{2, 3}), dts.rolling_block(std::vector<std::int64_t>{2, 3}), "rolling_block");
  same(ct.ts().grouped("g", 2, WS::Sum), df.ts().grouped("g", 2, WS::Sum), "grouped by a key");
  same(ct.ts({.group = "g"}).window("2D").sum("a"),
       df.ts(pluss::table::TsOptions{.group = pluss::table::TsGroup(df.features("g"))}).window("2D").sum("a"),
       "grouped time window");
  same(cts.resample("2D").sum(), dts.resample("2D").sum(), "resample on the axis");
  same(cts.asfreq("12H"), dts.asfreq("12H"), "asfreq");
  same(cts.sort(false), dts.sort(false), "sort");
  same(cts.calendar(), dts.calendar(), "calendar");
  same(cts.add(ct.keys(ab)), dts.add(df.features(ab)), "add");
  const std::vector<DataFrame::WindowSpec> specs{{"a_mean", "a", pluss::table::ShelfWindowOp::RollingMean, 2, 1}};
  same(cts.window(specs), dts.window(specs), "window specs");

  // Ragged: b has only the 1st, 3rd, 4th and 6th days; each key runs on its own.
  const auto b_days = Shelf(days({iso[0], iso[2], iso[3], iso[5]}));
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, 3, 2, 5, 4, 6})).with_label(axis)},
      {"b", Stream(pluss::make_series(std::vector<double>{10, 30, 40, 60})).with_label(b_days)}});
  const auto values = [](const Catalog& c, const std::string& key) { return c.keys(key).as_series().items<double>(); };
  const auto rolled = ragged.ts().rolling(2, WS::Sum);
  expect(rolled.keys("b").size() == 4 && values(rolled, "b")[1] == 40 && values(rolled, "b")[3] == 100,
         "rolling by count runs over b's own four entries (10+30, 40+60)");
  const auto by_time = ragged.ts().rolling("2D", WS::Sum);
  expect(values(by_time, "b") == std::vector<double>({10, 30, 70, 60}),
         "rolling 2 days follows b's own dates: 3rd+4th = 70, the 6th has no neighbour within two days");
  const auto bins = ragged.ts().resample("2D").sum();
  expect(values(bins, "b") == std::vector<double>({10, 70, 60}) && values(bins, "a") == std::vector<double>({4, 7, 10}),
         "resample: each key fills the two-day bins from its own entries");
  const std::vector<DataFrame::WindowSpec> b_specs{{"b_mean", "b", pluss::table::ShelfWindowOp::RollingMean, 2, 1}};
  const auto spec_out = ragged.ts().window(b_specs);
  expect(values(spec_out, "b_mean") == std::vector<double>({10, 20, 35, 50}) && spec_out.keys("a").size() == 6 &&
             values(spec_out, "a") == std::vector<double>({1, 3, 2, 5, 4, 6}),
         "window specs: b's spec runs on b's entries, a has none and is kept as it is");
  const auto diffs = ragged.ts().diff();
  expect(diffs.keys("b").size() == 4 && values(diffs, "b")[2] == 10, "diff of b steps over its own entries (40 - 30)");
}

void test_catalog_extract_and_span() {
  using pluss::table::DataFrame;
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  const auto same = [](const Catalog& c, const DataFrame& d, std::string_view what) {
    const auto got = c.tabelize(kPadded);
    bool ok = got.ncases() == d.ncases() && got.features().size() == d.features().size();
    for (const auto& key : d.features())
      ok = ok && got.get(key).has_value() &&
           DataFrame({{key, pluss::table::detail::clear_labels(got.features(key))}})
               .equals(DataFrame({{key, pluss::table::detail::clear_labels(d.features(key))}}));
    if (!ok) std::cerr << "catalog:\n" << got << "\nframe:\n" << d << "\n";
    expect(ok, std::string("matches DataFrame: ") + std::string(what));
  };
  const auto df = DataFrame({{"code", Shelf(text_note({"AB-12", "CD-34", "EF-56"}))},
                             {"when", Shelf(days({"2024-01-01T00:00:00Z", "2024-01-03T00:00:00Z", "2024-01-06T00:00:00Z"}))}});
  const auto ct = df.kindelize();
  const std::vector<std::string_view> names{"letters", "digits"};
  same(ct.keys({"code"}).nt().extract("([A-Z]+)-([0-9]+)", names),
       df.features({"code"}).nt().extract("([A-Z]+)-([0-9]+)", names), "nt().extract");
  expect_pluss_error([&] { (void)ct.nt().extract("(.)"); }, "extract needs exactly one key");
  const auto start = days({"2024-01-01T00:00:00Z"});
  same(ct.keys({"when"}).tl().span(start, pluss::table::TimeUnit::Days),
       df.features({"when"}).tl().span(start, pluss::table::TimeUnit::Days), "tl().span to one time");

  // Ragged: each key's span is over its own entries.
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"start", Stream(days({"2024-01-02T00:00:00Z", "2024-01-04T00:00:00Z"}))},
      {"stop", Stream(days({"2024-01-05T00:00:00Z", "2024-01-05T00:00:00Z", "2024-01-09T00:00:00Z"}))}});
  const auto spans = ragged.tl().span(start, pluss::table::TimeUnit::Days);
  expect(spans.keys("start").size() == 2 && spans.keys("stop").size() == 3 &&
             spans.keys("stop").as_series().to(pluss::codem::ScalarType::Float64).items<double>() == std::vector<double>({-4, -4, -8}),
         "span: each key on its own entries (from each stop back to the 1st: 4, 4 and 8 days, signed)");
}

void test_catalog_loc() {
  using pluss::table::DataFrame;
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  const auto df = DataFrame({{"v", Shelf(pluss::make_series(std::vector<double>{1, 2, 3, 4}))},
                             {"w", Shelf(pluss::make_series(std::vector<double>{10, 20, 30, 40}))}})
                      .labels().set(text_note({"p", "q", "r", "s"}));
  const auto ct = df.kindelize();
  const auto same = [](const Catalog& c, const DataFrame& d, std::string_view what) {
    const auto got = c.tabelize(kPadded);
    bool ok = got.ncases() == d.ncases() && got.features() == d.features();
    for (const auto& key : d.features())
      ok = ok && DataFrame({{key, pluss::table::detail::clear_labels(got.features(key))}})
                     .equals(DataFrame({{key, pluss::table::detail::clear_labels(d.features(key))}}));
    if (!ok) std::cerr << "catalog:\n" << got << "\nframe:\n" << d << "\n";
    expect(ok, std::string("loc matches DataFrame's case selection: ") + std::string(what));
  };
  same(ct.search().labels("q"), df.case_study().labels("q"), "one label");
  same(ct.search().labels({"s", "p"}), df.case_study().labels({"s", "p"}), "several labels");
  same(ct.search().span("q", "s"), df.case_study().span("q", "s"), "from one label to another");
  same(ct.search().labels(Stream(text_note({"r"}))), df.case_study().labels(Shelf(text_note({"r"}))), "labels as a stream");
  const auto unlabelled = DataFrame({{"v", Shelf(pluss::make_series(std::vector<double>{5, 6, 7}))}}).kindelize();
  expect(unlabelled.search().labels(1).keys("v").as_series().items<double>() == std::vector<double>({6}),
         "an integer label (a default position label) selects that row");

  // Ragged, labelled: w has only q and s.
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"v", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4})).with_label(Shelf(text_note({"p", "q", "r", "s"})))},
      {"w", Stream(pluss::make_series(std::vector<double>{20, 40})).with_label(Shelf(text_note({"q", "s"})))}});
  const auto at_r = ragged.search().labels("r");
  expect(at_r.keys("v").size() == 1 && at_r.keys("w").size() == 0, "row r: v has an entry, w has none");
  const auto from_q = ragged.search().span("q", "s");
  expect(from_q.keys("v").as_series().items<double>() == std::vector<double>({2, 3, 4}) &&
             from_q.keys("w").as_series().items<double>() == std::vector<double>({20, 40}),
         "rows q to s: each key keeps its own entries in them");
}

void test_catalog_row_selection_audit() {
  using pluss::table::DataFrame;
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  const auto values = [](const Catalog& c, const std::string& key) { return c.keys(key).as_series().items<double>(); };
  // Labelled ragged: v has rows p q r s, w only q and s.
  const auto ragged = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"v", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4})).with_label(Shelf(text_note({"p", "q", "r", "s"})))},
      {"w", Stream(pluss::make_series(std::vector<double>{20, 40})).with_label(Shelf(text_note({"q", "s"})))}});
  const auto first = ragged.slice(0, 0 + 1);
  expect(values(first, "v") == std::vector<double>({1}) && first.keys("w").size() == 0,
         "eloc(0) is row p: w has no entry there (it used to give w's first entry, q)");
  const auto rows13 = ragged.take(std::vector<std::int64_t>{1, 3});
  expect(values(rows13, "v") == std::vector<double>({2, 4}) && values(rows13, "w") == std::vector<double>({20, 40}),
         "take rows 1 and 3 (q, s): both keys have them");
  expect(values(ragged.head(2), "w") == std::vector<double>({20}), "head(2) is rows p, q: w has q only");
  expect(values(ragged.tail(2), "w") == std::vector<double>({40}) && values(ragged.tail(2), "v") == std::vector<double>({3, 4}),
         "tail(2) is rows r, s");
  const auto kept = ragged.filter(pluss::make_series(std::vector<bool>{false, true, true, false}));
  expect(values(kept, "v") == std::vector<double>({2, 3}) && values(kept, "w") == std::vector<double>({20}),
         "filter takes one flag per row (it used to refuse a ragged Catalog)");
  expect(ragged.sample(4, 7).keys("v").size() == 4 && ragged.sample(4, 7).keys("w").size() == 2,
         "sample draws rows; each key keeps its own entries in them");
  // Unlabelled ragged: rows are positions from the head, so tail is the last rows.
  const auto heads = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4}))},
      {"b", Stream(pluss::make_series(std::vector<double>{10, 20}))}});
  expect(heads.tail(2).keys("b").size() == 0 && values(heads.tail(2), "a") == std::vector<double>({3, 4}),
         "tail(2) is rows 2 and 3, which b does not reach");
  expect(values(heads.slice(1, 1 + 1), "b") == std::vector<double>({20}), "eloc on positional rows is unchanged");

  // Text expansions return a Catalog for one key and keep its raggedness.
  const auto text = Catalog(std::vector<std::pair<std::string, Stream>>{{"s", Stream(text_note({"a1b22", "c333"}))}});
  const auto found = text.nt().findall("[0-9]+", {.regex = true});
  expect(found.nkeys() > 0, "findall returns a Catalog");
  const auto two = Catalog(std::vector<std::pair<std::string, Stream>>{{"s", Stream(text_note({"a"}))}, {"t", Stream(text_note({"b"}))}});
  expect_pluss_error([&] { (void)two.nt().split("-"); }, "a text expansion needs exactly one key");

  // split: DataFrame's four forms, the seeded one reproducibly.
  const auto df = DataFrame({{"x", Shelf(pluss::make_series(std::vector<double>{1, 2, 3, 4, 5, 6, 7, 8}))}});
  const auto ct = df.kindelize();
  const auto seeded = ct.split(0.5, std::uint64_t{11});
  const auto df_seeded = df.split(0.5, std::uint64_t{11});
  expect(values(seeded.first, "x") == df_seeded.first.features("x").as_series().items<double>() &&
             values(seeded.second, "x") == df_seeded.second.features("x").as_series().items<double>(),
         "split with a seed draws DataFrame's rows");
  const auto by_options = ct.split(0.5, DataFrame::SplitOptions{.shuffle = true, .random_state = 11});
  expect(values(by_options.first, "x") == values(seeded.first, "x"), "split with options is the same split");
}

void test_catalog_policy_system() {
  using pluss::kindle::Catalog;
  using pluss::kindle::RaggedPolicy;
  using pluss::kindle::Stream;
  namespace pol = pluss::mic::Policy;
  const auto values = [](const Catalog& c, const std::string& key) {
    return c.keys(key).as_series().to(pluss::codem::ScalarType::Float64).items<double>();
  };
  // a has rows 0-3, b rows 0-1.
  const auto ct = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4}))},
      {"b", Stream(pluss::make_series(std::vector<double>{10, 20}))}});
  expect(!ct.ragged().has_value(), "a new Catalog carries no policy");

  // No policy: the Rows defaults keep absence (nothing padded).
  expect(ct.head(10).keys("b").size() == 2 && ct.head(10).keys("a").size() == 4, "default: absence stays absence");

  // Carried domain Shortest: only rows every key has.
  auto shortest = RaggedPolicy::defaults(pol::Operation::Rows);
  shortest.domain = pol::Domain::Shortest;
  const auto narrow = ct.ragged(shortest);
  expect(narrow.ragged().has_value() && narrow.ragged()->domain == pol::Domain::Shortest, "ragged(p) carries p");
  expect(values(narrow.head(10), "a") == std::vector<double>({1, 2}), "head under Shortest: rows 0-1 only");
  expect(values(narrow.sort().by("a").desc().yield(), "a") == std::vector<double>({2, 1}), "sort under Shortest");
  expect(narrow.head(10).ragged().has_value() && narrow.keys({"a"}).ragged().has_value(),
         "results and selections carry the policy on");
  shortest.loss = pol::Loss::Error;
  expect_pluss_error([&] { (void)ct.ragged(shortest).head(10); }, "loss Error refuses to leave a's rows 2-3 out");

  // Carried padding (opt-in): absent Null, Fill, ForwardFill.
  auto nulls = RaggedPolicy::defaults(pol::Operation::Rows);
  nulls.absent = pol::Absent::Null;
  const auto pad_null = ct.ragged(nulls).head(10);
  expect(pad_null.keys("b").size() == 4 && pad_null.keys("b").isnull().as_series().items<bool>() ==
                                                std::vector<bool>({false, false, true, true}),
         "absent Null pads b with nulls");
  auto fill = RaggedPolicy::defaults(pol::Operation::Rows);
  fill.absent = pol::Absent::Fill;
  fill.fill = 0.0;
  expect(values(ct.ragged(fill).head(10), "b") == std::vector<double>({10, 20, 0, 0}), "absent Fill pads with the value");
  auto ffill = RaggedPolicy::defaults(pol::Operation::Rows);
  ffill.absent = pol::Absent::ForwardFill;
  expect(values(ct.ragged(ffill).head(10), "b") == std::vector<double>({10, 20, 20, 20}), "absent ForwardFill pads with the neighbour");
  auto refuse = RaggedPolicy::defaults(pol::Operation::Rows);
  refuse.absent = pol::Absent::Error;
  expect_pluss_error([&] { (void)ct.ragged(refuse).head(10); }, "absent Error refuses a ragged Catalog");

  // Carried alignment Tail: b lines up with a's last rows.
  auto tail = RaggedPolicy::defaults(pol::Operation::Rows);
  tail.alignment = pol::Matching::Tail;
  const auto last = ct.ragged(tail).tail(1);
  expect(values(last, "a") == std::vector<double>({4}) && values(last, "b") == std::vector<double>({20}),
         "Tail alignment: the last row holds a's 4 and b's 20");

  // Grouping, binary operations, reductions across keys, tabelize and SQL use the carried policy.
  const auto groups = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"g", Stream(text_note({"x", "y", "x", "y"}))}, {"v", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))}});
  auto g_short = RaggedPolicy::defaults(pol::Operation::Reduce);
  g_short.domain = pol::Domain::Shortest;
  expect(values(groups.ragged(g_short).group().by("g").sum(), "v_sum") == std::vector<double>({4, 2}),
         "grouping reads the carried policy");
  auto explicit_default = RaggedPolicy::defaults(pol::Operation::Reduce);
  expect(values(groups.ragged(nulls).group({}, explicit_default).by("g").sum(), "v_sum") == std::vector<double>({4, 2}),
         "a policy passed to the call wins over the carried one");
  auto bin_null = RaggedPolicy::defaults(pol::Operation::Elementwise);
  bin_null.absent = pol::Absent::Null;
  const auto sum_padded = ct.ragged(bin_null).add(ct.keys({"b"}).rename("b", "a"));
  expect(sum_padded.keys("a").size() == 4, "binary operations read the carried policy (absent Null pads)");
  auto red_short = RaggedPolicy::defaults(pol::Operation::Reduce);
  red_short.domain = pol::Domain::Shortest;
  expect(values(Catalog(ct.ragged(red_short)), "a").size() == 4 &&
             ct.ragged(red_short).sum(pluss::kindle::CatalogReduceOptions{.axis = pluss::kindle::Axis::Key}).size() == 2,
         "a reduction across keys reads the carried policy (Shortest: rows 0-1)");
  expect(ct.sum(pluss::kindle::CatalogReduceOptions{.axis = pluss::kindle::Axis::Key, .ragged = red_short}).size() == 2,
         "or the policy given in the options");
  expect(ct.tabelize().ncases() == 4, "tabelize without a policy pads (the user asked for a table)");
  expect(ct.ragged(nulls).tabelize().ncases() == 4, "tabelize reads the carried policy (absent Null pads)");
  expect(ct.ragged(nulls).sql().execute("SELECT a, b FROM df").keys("a").size() == 4, "SQL's table reads the carried policy");
}

void test_catalog_padding_values() {
  using pluss::table::Shelf;
  using pluss::kindle::Catalog;
  using pluss::kindle::RaggedPolicy;
  using pluss::kindle::Stream;
  using pluss::kindle::TabelizePolicy;
  namespace pol = pluss::mic::Policy;
  const auto doubles = [](const Shelf& s) { return s.as_series().to(pluss::codem::ScalarType::Float64).items<double>(); };
  const auto valid = [](const Shelf& s) { return s.notnull().as_series().items<bool>(); };
  // a: four rows, a null in the data at row 1; b: two rows; t: one text row.
  const auto ct = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, 0, 3, 4}), pluss::make_series(std::vector<bool>{true, false, true, true}))},
      {"b", Stream(pluss::make_series(std::vector<double>{10, 20}))},
      {"t", Stream(text_note({"x"}))}});
  // One value for every key: a text key is of another kind and is refused by name.
  expect_pluss_error([&] { (void)ct.tabelize(0); }, "a number cannot pad the text key t");
  const auto numbers = ct.keys({"a", "b"}).tabelize(0);
  expect(doubles(numbers.features("b")) == std::vector<double>({10, 20, 0, 0}), "tabelize(0) pads b's rows 2-3 with 0");
  expect(valid(numbers.features("a")) == std::vector<bool>({true, false, true, true}),
         "a null that is in the data stays null (only absent rows are padded)");
  // A value per key, of each key's kind.
  const auto per_key = ct.tabelize({{"b", 0}, {"t", "n/a"}});
  expect(doubles(per_key.features("b")) == std::vector<double>({10, 20, 0, 0}) &&
             std::string(per_key.features("t").as_note().at(3)) == "n/a",
         "fills per key: b with 0, t with \"n/a\"");
  expect_pluss_error([&] { (void)ct.tabelize({{"t", 0}}); }, "a fill of the wrong kind for its key is refused");
  // ForwardFill pads from the previous present entry, never over a data null.
  const auto forward = ct.keys({"a", "b"}).tabelize(TabelizePolicy{.fill = pluss::kindle::FillPolicy::ForwardFill});
  expect(doubles(forward.features("b")) == std::vector<double>({10, 20, 20, 20}) &&
             valid(forward.features("a"))[1] == false,
         "ForwardFill pads b and leaves a's data null alone");

  // Interpolate, by position (text labels) and by the labels' values (numbers).
  const auto by_text = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"v", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4})).with_label(Shelf(text_note({"p", "q", "r", "s"})))},
      {"w", Stream(pluss::make_series(std::vector<double>{10, 40})).with_label(Shelf(text_note({"p", "s"})))}});
  const auto lined = by_text.tabelize(TabelizePolicy{.fill = pluss::kindle::FillPolicy::Interpolate});
  expect(doubles(lined.features("w")) == std::vector<double>({10, 20, 30, 40}), "Interpolate by position: q = 20, r = 30");
  const auto by_number = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"v", Stream(pluss::make_series(std::vector<double>{0, 0, 0, 0})).with_label(Shelf(pluss::make_series(std::vector<std::int64_t>{0, 1, 3, 4})))},
      {"w", Stream(pluss::make_series(std::vector<double>{0, 40})).with_label(Shelf(pluss::make_series(std::vector<std::int64_t>{0, 4})))}});
  const auto by_label = by_number.tabelize(TabelizePolicy{.fill = pluss::kindle::FillPolicy::Interpolate});
  expect(doubles(by_label.features("w")) == std::vector<double>({0, 10, 30, 40}), "Interpolate by numeric labels: at 1 -> 10, at 3 -> 30");
  expect_pluss_error([&] { (void)ct.tabelize(TabelizePolicy{.fill = pluss::kindle::FillPolicy::Interpolate}); },
                     "Interpolate refuses a text key that needs padding");

  // The same through a carried policy: per-key fills and Interpolate.
  auto fills = RaggedPolicy::defaults(pol::Operation::Rows);
  fills.absent = pol::Absent::Fill;
  fills.fills = {{"b", pluss::mic::FillValue(0)}, {"t", pluss::mic::FillValue("n/a")}};
  const auto rows = ct.ragged(fills).head(10);
  expect(rows.keys("b").as_series().items<double>() == std::vector<double>({10, 20, 0, 0}) &&
             note_values(rows.keys("t").as_note()) == std::vector<std::string>({"x", "n/a", "n/a", "n/a"}),
         "a carried Fill pads each key with its own value");
  auto interp = RaggedPolicy::defaults(pol::Operation::Rows);
  interp.absent = pol::Absent::Interpolate;
  interp.alignment = pol::Matching::Label;  // a carried policy is literal: say how keys line up
  expect(by_text.ragged(interp).search().labels("q").keys("w").as_series().items<double>() == std::vector<double>({20}),
         "a carried Interpolate pads w at q with 20");
  auto group_interp = RaggedPolicy::defaults(pol::Operation::Reduce);
  group_interp.absent = pol::Absent::Interpolate;
  group_interp.alignment = pol::Matching::Label;
  const auto grouped = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"g", Stream(text_note({"x", "x", "x", "x"})).with_label(Shelf(text_note({"p", "q", "r", "s"})))},
      {"w", Stream(pluss::make_series(std::vector<double>{10, 40})).with_label(Shelf(text_note({"p", "s"})))}});
  expect(grouped.group({}, group_interp).by("g").sum().keys("w_sum").as_series().items<double>() == std::vector<double>({100}),
         "grouping with Interpolate sums 10 + 20 + 30 + 40");
}

void test_catalog_policy_lifetime() {
  using pluss::kindle::Catalog;
  using pluss::kindle::RaggedPolicy;
  using pluss::kindle::Stream;
  namespace pol = pluss::mic::Policy;
  const auto ct = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, -2, 3, 4}))},
      {"b", Stream(pluss::make_series(std::vector<double>{10, 20}))}});
  auto p = RaggedPolicy::defaults(pol::Operation::Rows);
  p.domain = pol::Domain::Shortest;
  const auto carried = ct.ragged(p);
  // The policy lives with the Catalog through every kind of result until changed.
  const auto chained = carried.add(1.0).abs().fillnull(0.0).rename("a", "x").keys({"x", "b"}).sort("b").head(10);
  expect(chained.ragged().has_value() && chained.ragged()->domain == pol::Domain::Shortest,
         "a chain of ordinary methods keeps the carried policy");
  expect(carried.group().by("b").sum().ragged().has_value() && carried.labels().reset().ragged().has_value(),
         "grouping and label edits keep it too");
  expect(!ct.ragged().has_value(), "the original Catalog is untouched");
  const auto texts = Catalog(std::vector<std::pair<std::string, Stream>>{
      {"q", Stream(text_note({"red apple", "blue sky", "green"}))}, {"d", Stream(text_note({"red apple", "grey sky"}))}});
  const auto sim = texts.similarity("q", "d").keys("q__d_similarity").as_series().items<double>();
  expect(sim.size() == 2 && std::abs(sim[0] - 1.0) < 1e-12 && std::abs(sim[1] - 0.5) < 1e-12,
         "similarity compares the rows both keys have (pairwise default): 1 and 1/2");
  auto pad_rows = RaggedPolicy::defaults(pol::Operation::Pairwise);
  pad_rows.domain = pol::Domain::Longest;
  pad_rows.absent = pol::Absent::Null;
  expect(texts.ragged(pad_rows).similarity("q", "d").keys("q__d_similarity").size() == 3,
         "a carried policy that pads compares every row");
  const auto cleared = chained.ragged(std::nullopt);
  expect(!cleared.ragged().has_value() && cleared.head(10).keys("x").size() == 2,
         "ragged(std::nullopt) returns to no policy (the chain's data is what Shortest left)");
}

// Plots line keys up through the policy-aware row engine (CatalogPlotRows.inc): the policy passed in the options, the
// catalog's carried policy, the older align options, Tail, fills, Null; stacked plots match DataFrame's; Stream's
// plots match Shelf's.
void test_catalog_plot_policy() {
  namespace P = pluss::mic::Policy;
  using pluss::kindle::RaggedPolicy;
  // A line's or an area's x or y values (the two trace payloads these plots draw).
  const auto trend = [](const pluss::pl::Studio& fig, std::size_t i, bool y) {
    return std::visit(
        [&](const auto& data) -> std::vector<double> {
          if constexpr (requires { data.x; data.y; }) {
            return (y ? data.y : data.x).to(pluss::codem::ScalarType::Float64).template items<double>();
          } else {
            fail("plot test: the trace has no x/y payload");
          }
        },
        fig.panes().front().traces()[i].payload());
  };
  const Catalog ragged(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4}))},
      {"y", Stream(pluss::make_series(std::vector<double>{10, 20, 30}))},
  });
  expect_throw([&] { (void)ragged.plot().line("x", "y"); }, "plot: the default (Strict) refuses ragged x/y");

  RaggedPolicy inner = RaggedPolicy::defaults(P::Operation::Pairwise);
  inner.domain = P::Domain::Shortest;
  const auto carried = ragged.ragged(inner).plot().line("x", "y");
  expect(trend(carried, 0, true) == std::vector<double>({10, 20, 30}) &&
             trend(carried, 0, false) == std::vector<double>({1, 2, 3}),
         "plot: the carried policy lines x and y up");

  pluss::kindle::CatalogLinePlotOptions tail;
  tail.ragged = RaggedPolicy::defaults(P::Operation::Pairwise);
  tail.ragged->alignment = P::Matching::Tail;
  const auto tailed = ragged.plot().line("x", "y", tail);
  expect(trend(tailed, 0, false) == std::vector<double>({2, 3, 4}) && trend(tailed, 0, true) == std::vector<double>({10, 20, 30}),
         "plot: Tail lines the ends up");

  pluss::kindle::CatalogLinePlotOptions fill;
  fill.ragged = RaggedPolicy::defaults(P::Operation::Pairwise);
  fill.ragged->domain = P::Domain::Longest;  // Pairwise's default domain is Shortest
  fill.ragged->absent = P::Absent::Fill;
  fill.ragged->materialize = P::Materialize::Pad;
  fill.ragged->fills = {{"y", pluss::mic::FillValue(-1)}, {"x", pluss::mic::FillValue(0)}};
  expect(trend(ragged.plot().line("x", "y", fill), 0, true) == std::vector<double>({10, 20, 30, -1}),
         "plot: a per-key fill pads y");

  pluss::kindle::CatalogLinePlotOptions nulls = fill;
  nulls.ragged->absent = P::Absent::Null;
  nulls.ragged->fills.clear();
  const auto with_gap = trend(ragged.plot().line("x", "y", nulls), 0, true);
  expect(with_gap.size() == 4 && std::isnan(with_gap[3]), "plot: absent Null draws nothing there");

  // The older options still work (mapped onto the policy) and win over a carried policy.
  pluss::kindle::CatalogLinePlotOptions pad;
  pad.align.mode = pluss::table::XYAlignMode::PadScalar;
  pad.align.pad_scalar = 7.0;
  expect(trend(ragged.ragged(inner).plot().line("x", "y", pad), 0, true) == std::vector<double>({10, 20, 30, 7}),
         "plot: PadScalar pads against the x anchor");

  // scatter: the hue is a third key on the same rows.
  const Catalog hued(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))},
      {"y", Stream(pluss::make_series(std::vector<double>{4, 5, 6}))},
      {"g", Stream(pluss::make_note({"a", "b"}))},
  });
  pluss::kindle::CatalogScatterPlotOptions sc;
  sc.ragged = inner;
  expect(hued.plot().scatter("x", "y", "g", sc).panes().front().trace_count() == 2,
         "scatter: one trace per hue group on the shared rows");

  // Stacked plots: DataFrame's drawing on the rows.
  const Catalog rect(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))},
      {"a", Stream(pluss::make_series(std::vector<double>{1, 1, 1}))},
      {"b", Stream(pluss::make_series(std::vector<double>{2, 2, 2}))},
  });
  const auto mine = rect.plot().area_stacked("x", {"a", "b"});
  const auto theirs = rect.tabelize().plot().area_stacked("x", {"a", "b"});
  expect(mine.panes().front().trace_count() == theirs.panes().front().trace_count() &&
             trend(mine, 1, true) == trend(theirs, 1, true),
         "area_stacked: the same stack as DataFrame's");
  expect(rect.plot().bar_stacked("x", {"a", "b"}).panes().front().trace_count() ==
             rect.tabelize().plot().bar_stacked("x", {"a", "b"}).panes().front().trace_count(),
         "bar_stacked: the same bars as DataFrame's");
  expect_throw([&] { (void)ragged.plot().area_stacked("x", {"y"}); }, "stacked: ragged keys need a policy");
  pluss::kindle::CatalogAreaStackedPlotOptions st;
  st.ragged = inner;
  expect(ragged.plot().area_stacked("x", {"y"}, st).panes().front().trace_count() == 1, "stacked: with a policy");

  // 3D: the carried policy applies.
  const Catalog three(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4}))},
      {"y", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))},
      {"z", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))},
  });
  const auto fig3 = three.ragged(inner).plot3d().line("x", "y", "z");
  const auto& path = std::get<pluss::pl::Path3Data>(fig3.panes().front().traces().front().payload());
  expect(path.x.numel() == 3, "plot3d: the carried policy chooses the rows");

  // Stream: every Shelf plot, by delegation.
  const Stream s(pluss::make_series(std::vector<double>{1, 3, 2, 5, 4, 6}));
  const auto shelf = s.to_shelf();
  const auto same = [](const pluss::pl::Studio& a, const pluss::pl::Studio& b) { return a.pane_count() == b.pane_count(); };
  expect(same(s.plot().step(), shelf.plot().step()) && same(s.plot().area(), shelf.plot().area()) &&
             same(s.plot().box(), shelf.plot().box()) && same(s.plot().violin(), shelf.plot().violin()) &&
             same(s.plot().lag(), shelf.plot().lag()) && same(s.plot().act(), shelf.plot().act()) &&
             same(s.plot().bootstrap(), shelf.plot().bootstrap()) && same(s.plot().brief(), shelf.plot().brief()),
         "Stream plots are Shelf's");
  const Stream parts(pluss::make_series(std::vector<double>{1, 2, 3}));
  expect(same(parts.plot().pie(), parts.to_shelf().plot().pie()), "Stream pie is Shelf's");
}


// Catalog-with-Catalog on many keys runs the keys side by side (common/FanOut.h); the answers and the errors are those
// of one key at a time.
void test_catalog_binary_wide() {
  namespace P = pluss::mic::Policy;
  constexpr std::int64_t kKeys = 64, kEntries = 40000;
  const auto make = [&](double shift, std::int64_t cut) {
    std::vector<std::pair<std::string, Stream>> keys;
    for (std::int64_t k = 0; k < kKeys; ++k) {
      std::vector<double> v(static_cast<std::size_t>(kEntries - (k % 2 ? cut : 0)));
      for (std::size_t i = 0; i < v.size(); ++i) v[i] = static_cast<double>((static_cast<std::int64_t>(i) * (k + 3)) % 97) + shift;
      keys.emplace_back("k" + std::to_string(k), Stream(pluss::make_series(std::move(v))));
    }
    return Catalog(std::move(keys));
  };
  const auto a = make(0.0, 0), b = make(1.0, 0), c = make(1.0, 100);
  const auto sum = a.add(b);
  bool agrees = sum.nkeys() == kKeys;
  for (std::int64_t k = 0; k < kKeys && agrees; ++k) {
    const auto key = "k" + std::to_string(k);
    agrees = sum.keys(key).fingerprint() == a.keys(key).add(b.keys(key)).fingerprint();
  }
  expect(agrees, "many keys side by side: each key is its own pair's answer");
  expect(a.add(b).keys("k1").fingerprint() == sum.keys("k1").fingerprint(), "and the same on every run");
  auto fill = P::Ragged::defaults(P::Operation::Elementwise);
  fill.domain = P::Domain::Longest;
  fill.absent = P::Absent::Fill;
  fill.materialize = P::Materialize::Pad;
  try {
    (void)a.add(c, fill);
    expect(false, "a fill policy with no fill value must raise");
  } catch (const pluss::Error& e) {
    expect(std::string(e.what()).find("key 'k0'") != std::string::npos, "the error names the first key, as when run one at a time");
  }
}
} // namespace

// Named levels of the entry labels: DataFrame's label-level operations, run on Catalog's row frame.
void test_catalog_label_levels() {
  using pluss::table::Shelf;
  using pluss::table::DataFrame;
  using pluss::kindle::Catalog;
  DataFrame df({
      {"region", Shelf(pluss::make_note(std::vector<std::string>{"n", "n", "s", "s", "n"}))},
      {"city", Shelf(pluss::make_note(std::vector<std::string>{"a", "b", "a", "c", "a"}))},
      {"v", Shelf(pluss::make_series(std::vector<double>{1, 2, 3, 4, 5}))},
      {"w", Shelf(pluss::make_series(std::vector<double>{10, 20, 30, 40, 50}))},
  });
  const auto dl = df.labels().set({"region", "city"});
  const auto ct = df.kindelize().labels().set({"region", "city"});
  const auto same = [&](const Catalog& c, const DataFrame& d, std::string_view what) {
    expect(c.tabelize(kPadded).equals(d), std::string("label levels match DataFrame: ") + std::string(what));
  };
  expect(ct.labels().depth() == dl.labels().depth(), "depth is DataFrame's (how many leading levels are in order)");
  expect(ct.labels().names() == dl.labels().names(), "names");
  {
    // search().pick is DataFrame's composite selection, on the levels the labels carry.
    DataFrame::CasePick by_level;
    by_level.label = "region";
    by_level.value = "n";
    same(ct.search().pick(by_level), dl.case_study().pick(by_level), "pick by a level's value");
  }
  expect(ct.labels().names() == std::vector<std::string>({"region", "city"}), "the level names are the keys' names");
  expect(ct.labels().part("city").fingerprint() == Catalog(std::vector<std::pair<std::string, pluss::kindle::Stream>>{
                                                    {"p", pluss::kindle::Stream::from_shelf(dl.labels().part("city"))}})
                                                    .keys("p").fingerprint(),
         "part by name");
  expect(ct.labels().part(std::int64_t{0}).size() == 5, "part by position");
  expect(ct.labels().levels().tabelize(kPadded).equals(dl.labels().levels()), "levels");
  same(ct.labels().swap("region", "city"), dl.labels().swap("region", "city"), "swap");
  same(ct.labels().order({"city", "region"}), dl.labels().order({"city", "region"}), "order");
  same(ct.labels().rename({{"region", "area"}}), dl.labels().rename({{"region", "area"}}), "rename");
  same(ct.labels().names({"r", "c"}), dl.labels().names({"r", "c"}), "names(new)");
  same(ct.labels().drop({"city"}), dl.labels().drop({"city"}), "drop a level");
  DataFrame::LabelDropOptions repeats;
  repeats.names = {"region"};
  repeats.duplicated = true;
  same(ct.labels().drop(repeats), dl.labels().drop(repeats), "drop duplicated labels");
  expect(ct.labels().swap("region", "city").labels().names() == std::vector<std::string>({"city", "region"}),
         "the swapped catalog carries the new level order");
  expect(ct.labels().drop({"city"}).labels().names() == std::vector<std::string>({"region"}), "a dropped level leaves one level");
  expect(ct.labels().rename({{"region", "area"}}).labels().names() == std::vector<std::string>({"area", "city"}),
         "renamed levels are carried");
  expect_pluss_error([&] { (void)ct.labels().swap("region", "zzz"); }, "an unknown level raises");
  // unstack spreads a level of the labels into keys, as DataFrame's does.
  DataFrame unique({
      {"region", Shelf(pluss::make_note(std::vector<std::string>{"n", "n", "s", "s"}))},
      {"city", Shelf(pluss::make_note(std::vector<std::string>{"a", "b", "a", "b"}))},
      {"v", Shelf(pluss::make_series(std::vector<double>{1, 2, 3, 4}))}});
  const auto ul = unique.labels().set({"region", "city"});
  const auto uc = unique.kindelize().labels().set({"region", "city"});
  same(uc.unstack("city"), ul.unstack("city"), "unstack a level");
  DataFrame::UnstackOptions unstacked;
  unstacked.label = "region";
  unstacked.separator = "|";
  same(uc.unstack(unstacked), ul.unstack(unstacked), "unstack with a separator");
  {
    std::string mine, theirs;
    for (const auto& n : uc.unstack("city").labels().names()) mine += n + ",";
    for (const auto& n : ul.unstack("city").labels().names()) theirs += n + ",";
    expect(mine == theirs, "the labels that remain keep their levels: [" + mine + "] against [" + theirs + "]");
  }
  expect_pluss_error([&] { (void)uc.unstack("zzz"); }, "unstack of an unknown level raises");
  {
    // A ragged catalog unstacks each key on its own entries.
    const auto jag = uc.assign("w", uc.keys("v").head(2));
    expect(pluss::kindle::detail::CatalogLevels::get(jag).has_value(), "an edit keeps the named levels");
    const auto spread = jag.unstack("city");
    const auto from_v = uc.unstack("city");
    const auto from_w = jag.drop("v").unstack("city");
    for (const auto& name : from_v.keys())
      expect(spread.contains("v_" + name) && spread.keys("v_" + name).fingerprint() == from_v.keys(name).fingerprint(), "ragged unstack: v's keys, " + name);
    for (const auto& name : from_w.keys())
      expect(spread.contains("w_" + name) && spread.keys("w_" + name).fingerprint() == from_w.keys(name).fingerprint(), "ragged unstack: w's keys, " + name);
    expect(spread.keys().size() == from_v.keys().size() + from_w.keys().size(), "the ragged keys stay apart");
  }
  const std::vector<std::string_view> region{"region"}, city{"city"};
  expect(ct.labels().duplicated(pluss::msharp::RangeView::Of<std::string_view>(region)).size() ==
             dl.labels().duplicated(pluss::msharp::RangeView::Of<std::string_view>(region)).size(),
         "duplicated by level");
  expect(ct.labels().repeated(pluss::msharp::RangeView::Of<std::string_view>(city)).size() == 5, "repeated by level");
  // map is a plain label transform, refused on structured labels as DataFrame refuses it.
  expect_pluss_error([&] { (void)ct.labels().map([](const pluss::table::ShelfValue& v) { return v; }); },
                     "map refuses structured labels");
  const auto plain = df.kindelize().labels().set(
      pluss::kindle::Stream::from_shelf(Shelf(pluss::make_note(std::vector<std::string>{"a", "b", "c", "d", "e"}))));
  const auto mapped = plain.labels().map([](const pluss::table::ShelfValue& v) { return v; });
  expect(mapped.labels().values().size() == 5, "map on plain labels");
  expect_pluss_error([&] { (void)df.kindelize().labels().set("region").labels().map([](const pluss::table::ShelfValue& v) { return v; }); },
                     "a one-level label is structured too");
  // A catalog whose labels were replaced has no levels.
  expect(ct.labels().set(pluss::kindle::Stream::from_shelf(Shelf(pluss::make_note(std::vector<std::string>{"a", "b", "c", "d", "e"}))))
                 .labels().names().empty(),
         "plain labels have no named levels");
}

// search(): DataFrame's case_study() for keys that need not have the same rows, plus what raggedness adds.
void test_catalog_search() {
  using pluss::kindle::Catalog;
  using pluss::kindle::Stream;
  const Catalog ragged(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4, 5}))},
      {"b", Stream(pluss::make_series(std::vector<double>{10, 20, 30}))}});
  const auto search = ragged.search();
  expect(search.at(1).keys("a").as_series().items<double>() == std::vector<double>({2}) &&
             search.at(1).keys("b").as_series().items<double>() == std::vector<double>({20}),
         "at takes one row of every key that has it");
  expect(search.at(4).keys("b").size() == 0 && search.at(4).keys("a").size() == 1, "a key that does not reach the row has nothing there");
  expect(search.at(-1).keys("a").as_series().items<double>() == std::vector<double>({5}), "at counts from the end");
  expect_pluss_error([&] { (void)search.at(9); }, "at refuses a row that does not exist");
  expect(search.take({0, 2}).keys("a").as_series().items<double>() == std::vector<double>({1, 3}), "take by a list");
  expect(search.slice(1, 3).keys("a").size() == 2 && search.slice(1, 3).keys("b").size() == 2, "slice offers Catalog's own");
  expect(search.where(Stream(pluss::make_series(std::vector<bool>{true, false, true, false, true}))).keys("a").size() == 3,
         "where by flags");

  // What ragged keys add: which rows a key reaches.
  const auto reached = search.present({"b"});
  expect(reached.keys("a").size() == 3 && reached.keys("b").size() == 3, "present: the rows b reaches");
  const auto missed = search.absent({"b"});
  expect(missed.keys("a").size() == 2 && missed.keys("b").size() == 0, "absent: the rows b does not reach");
  expect(search.present({"a", "b"}, false).keys("a").size() == 5, "present, any: the rows at least one of them reaches");
  expect(search.absent({"a", "b"}, false).keys("a").size() == 2, "absent, any: the rows at least one does not reach");
  expect(search.absent({"a", "b"}).keys("a").size() == 0, "absent, all: no row is outside both");
  expect_pluss_error([&] { (void)search.present({"zzz"}); }, "an unknown key raises");
  // An absent entry is not a null: a null entry is still reached.
  const Catalog holes(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{1, 2, 3}), pluss::make_series(std::vector<bool>{true, false, true}))},
      {"y", Stream(pluss::make_series(std::vector<double>{4}))}});
  expect(holes.search().present({"x"}).keys("x").size() == 3, "a null entry is present");
  expect(holes.search().absent({"y"}).keys("x").size() == 2, "y reaches only the first row");
}

int main(int argc, char** argv) {
  ::setenv("PLUSS_ERROR_NATIVE_TRACE", "0", 0);
  try {
    if (argc > 1 && std::string_view(argv[1]) == "reductions") {
      test_stream_methods();
      test_catalog_reductions();
      test_catalog_jagged_reductions();
      test_catalog_fused_reductions();
      std::cout << "[kindle_catalog_tests] reduction checks passed\n";
      return 0;
    }
    if (argc > 1 && std::string_view(argv[1]) == "archive") {
      test_archive_to_table_bridge();
      test_archive_plot_accessor();
      test_archive_plot_key_selection();
      test_archive_time_accessors();
      std::cout << "[kindle_catalog_tests] archive checks passed\n";
      return 0;
    }
    test_stream_methods();
    test_stream_meta_and_fingerprint();
    test_fillnull_widens_for_fractions();
    test_stream_accessors();
    test_catalog_plot_accessor();
    test_catalog_plot_feature_selection();
    test_catalog_plot3d_accessor();
    test_catalog_plot_policy();
    test_catalog_accessors();
    test_catalog_reductions();
    test_catalog_jagged_reductions();
    test_catalog_fused_reductions();
    test_ragged_binary();
    test_join_build_side_cache();
    test_ragged_policy_and_layout();
    test_observation_domains();
    test_catalog_join_policy();
    test_stream_reduce_groups_and_expand();
    test_catalog_ragged_persistence();
    test_catalog_construction_and_selection();
    test_catalog_label_alignment();
    test_tabelize_fast_paths();
    test_catalog_metadata();
    test_catalog_elementwise_parity();
    test_catalog_reduction_parity();
    test_fill_values();
    test_catalog_binary();
    test_catalog_binary_wide();
    test_catalog_rows();
    test_catalog_label_levels();
    test_catalog_search();
    test_catalog_labels();
    test_catalog_reshape();
    test_catalog_sql();
    test_catalog_ragged_files();
    test_catalog_grouping();
    test_catalog_sort_builder();
    test_catalog_time_series();
    test_catalog_extract_and_span();
    test_catalog_loc();
    test_catalog_row_selection_audit();
    test_catalog_policy_system();
    test_catalog_padding_values();
    test_catalog_policy_lifetime();
    test_catalog_stream_math_parity();
    test_catalog_observation_states();
    test_catalog_sort_group_missing();
    test_catalog_and_archive_lvalue_name_ranges();
    test_catalog_aggregates_apply_text_merge();
    test_catalog_mutation_tabelize_io();
    test_archive_to_table_bridge();
    test_archive_plot_accessor();
    test_archive_plot_key_selection();
    test_archive_time_accessors();
  } catch (const std::exception& e) {
    std::cerr << "[kindle_catalog_tests] failure: " << e.what() << "\n";
    return 1;
  }

  std::cout << "[kindle_catalog_tests] all checks passed\n";
  return 0;
}
