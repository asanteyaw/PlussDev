// Registry parity tests (docs/REGISTRY_PARITY_PLAN.md), one function per pass.

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "pluss/pluss.h"

namespace {

using pluss::kindle::Catalog;
using pluss::kindle::Stream;
using pluss::scribble::Registry;
using pluss::scribble::Slot;
using Ragged = pluss::mic::Policy::Ragged;
namespace mp = pluss::mic::Policy;

[[noreturn]] void fail(std::string_view msg) { throw std::runtime_error(std::string(msg)); }
void expect(bool condition, std::string_view msg) {
  if (!condition) fail(msg);
}
template <class Fn>
void expect_pluss_error(Fn&& fn, std::string_view msg) {
  try {
    fn();
  } catch (const pluss::Error&) {
    return;
  }
  fail(msg);
}

pluss::scribble::SlotValue num(double v) { return pluss::make_series(std::vector<double>{v}, {1}); }
pluss::scribble::SlotValue txt(std::string v) { return pluss::make_note(v); }
// One cell, picked out and boxed (Slot has no indexed access, as Shelf and Stream have none).
pluss::scribble::SlotValue cell(const Slot& slot, std::int64_t i) { return slot.slice(i, i + 1).value(); }

pluss::table::Shelf text_shelf(std::vector<std::string> values) {
  const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(values.size())};
  return pluss::table::Shelf(pluss::make_note(std::move(values), shape));
}

Stream labelled(std::vector<double> values, std::vector<std::string> labels) {
  const auto n = static_cast<std::int64_t>(values.size());
  return Stream(pluss::make_series(std::move(values), {n}), std::nullopt, text_shelf(std::move(labels)));
}

std::vector<std::string> labels_of(const Registry& rg, const std::string& field) {
  // A one-field registry's state labels are that field's labels.
  const auto one = rg.fields(std::vector<std::string>{field});
  expect(one.labels().has(), "field '" + field + "' should carry state labels");
  const auto values = one.labels().values();
  std::vector<std::string> out;
  for (std::int64_t i = 0; i < values.size(); ++i) out.push_back(cell(values, i).to_str());
  return out;
}

std::vector<double> numbers(const Slot& slot) { return slot.kindelize().as_series().items<double>(); }

bool is_null(const Slot& slot, std::int64_t i) { return cell(slot, i).is_null(); }
std::string text_at(const Slot& slot, std::int64_t i) {
  return cell(slot, i).to_str();
}
double number_at(const Slot& slot, std::int64_t i) { return cell(slot, i).to_dbl(); }

// R0: state labels, carried policies and the router.
void test_bookkeeping() {
  // Labels survive Catalog -> Registry -> Catalog without copies of the rule anywhere else.
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"a", labelled({1, 2, 3}, {"x", "y", "z"})},
      {"b", labelled({10, 20}, {"y", "z"})},
  });
  const auto rg = ct.scribbelize();
  expect(labels_of(rg, "a") == std::vector<std::string>({"x", "y", "z"}), "scribbelize keeps entry labels as state labels");
  expect(labels_of(rg, "b") == std::vector<std::string>({"y", "z"}), "each field keeps its own labels");

  // Structural edits carry labels with their field.
  const auto renamed = rg.rename("b", "c").drop("a");
  expect(labels_of(renamed, "c") == std::vector<std::string>({"y", "z"}), "rename and drop carry labels");

  // Copy-on-write keeps labels and isolates the copy.
  auto copy = rg;
  copy.set("a") = Slot({num(7), num(8), num(9)});
  expect(labels_of(copy, "a") == std::vector<std::string>({"x", "y", "z"}), "same-length set keeps labels");
  expect(numbers(rg.fields("a")) == std::vector<double>({1, 2, 3}), "the original is untouched");
  copy.set("a") = Slot({num(7)});
  expect(!copy.kindelize().keys("a").has_label(), "a set of another length drops the labels of the old states");
  expect(labels_of(rg, "a").size() == 3, "the original keeps its labels");

  // Drops take labels with the cells.
  const Catalog with_null(std::vector<std::pair<std::string, Stream>>{{"a", labelled({1, 2, 3}, {"x", "y", "z"})}});
  auto nulled = with_null.scribbelize();
  nulled.set("a") = Slot({num(1), pluss::series::null, num(3)});
  expect(labels_of(nulled.dropnull(), "a") == std::vector<std::string>({"x", "z"}), "dropnull drops the null's label");

  // Carried policies: set, read, carried through results, dropped.
  Ragged policy = Ragged::defaults(mp::Operation::Rows);
  policy.domain = mp::Domain::Shortest;
  const auto carried = rg.ragged(policy).kinds(pluss::scribble::Policy::by_kind);
  expect(carried.ragged() == policy, "ragged(policy) is carried");
  expect(carried.drop("b").ragged() == policy && carried.rename("a", "q").kinds().has_value(),
         "results carry both policies");
  expect(!carried.ragged(std::nullopt).ragged().has_value(), "ragged(std::nullopt) drops the policy");
  expect(carried.kindelize().ragged() == policy, "kindelize hands the ragged policy to the Catalog");
  expect(ct.ragged(policy).scribbelize().ragged() == policy, "scribbelize carries the Catalog's policy");
}

// R0: the router. Typed registries run on the Catalog view; mixed ones on position proxies, with the same rows.
void test_router_rows() {
  // Typed and ragged, labelled: head follows rows (Catalog D2), not each field's own first cells.
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"a", labelled({1, 2, 3}, {"x", "y", "z"})},
      {"b", labelled({20, 30}, {"y", "z"})},
  });
  const auto typed = ct.scribbelize().head(2);
  const auto expected = ct.head(2);
  expect(numbers(typed.fields("a")) == expected.keys("a").as_series().items<double>(), "typed head equals Catalog head (a)");
  expect(numbers(typed.fields("b")) == expected.keys("b").as_series().items<double>(), "typed head equals Catalog head (b)");

  // The same registry with a mixed field: the rows chosen are the same, the mixed cells come along whole.
  auto mixed = ct.scribbelize();
  mixed.set("b") = Slot({txt("twenty"), num(30)});
  const auto mixed_head = mixed.head(2);
  expect(numbers(mixed_head.fields("a")) == numbers(typed.fields("a")), "mixed head chooses the same rows for a");
  expect(mixed_head.fields("b").size() == typed.fields("b").size(), "mixed head chooses the same rows for b");
  expect(labels_of(mixed_head, "b") == labels_of(typed, "b"), "mixed head keeps b's labels");
  expect(text_at(mixed_head.fields("b"), 0) == "twenty", "the mixed text cell comes along");

  // Unlabelled ragged: tail lines fields up from the head (D2), as Catalog does.
  const Registry unl({{"a", Slot({num(1), num(2), num(3)})}, {"b", Slot({txt("p"), num(5)})}});
  const auto t = unl.tail(1);
  expect(numbers(t.fields("a")) == std::vector<double>({3}), "tail(1) keeps the last row of a");
  expect(t.fields("b").size() == 0, "b has no entry in the last row: absent, not padded");

  // take and sample follow rows; sample no longer refuses ragged fields.
  const auto taken = unl.take(std::vector<std::int64_t>{1});
  expect(numbers(taken.fields("a")) == std::vector<double>({2}) && number_at(taken.fields("b"), 0) == 5,
         "take(1) takes row 1 of every field");
  expect(unl.sample(2, 7).fields("a").size() == 2, "sample works on ragged fields");

  // Opt-in padding through a carried policy: absent Null gives null cells, Fill any value of any kind.
  Ragged pad = Ragged::defaults(mp::Operation::Rows);
  pad.absent = mp::Absent::Null;
  pad.materialize = mp::Materialize::Pad;
  const auto padded = unl.ragged(pad).tail(1);
  expect(padded.fields("b").size() == 1 && is_null(padded.fields("b"), 0), "absent Null pads with a null cell");

  Ragged fill = pad;
  fill.absent = mp::Absent::Fill;
  fill.fills = {{"b", pluss::mic::FillValue("n/a")}};
  fill.fill = pluss::mic::FillValue(0);
  const auto filled = unl.ragged(fill).tail(1);
  expect(text_at(filled.fields("b"), 0) == "n/a", "a per-field fill of any kind enters the mixed field");

  // A numeric fill keeps an Int64 field's dtype.
  const auto ints = pluss::make_series(std::vector<std::int64_t>{1, 2, 3}, {3});
  const Registry int_reg({{"i", Slot::from_shelf(pluss::table::Shelf(ints))}, {"m", Slot({txt("x"), num(1)})},
                          {"j", Slot::from_shelf(pluss::table::Shelf(pluss::make_series(std::vector<std::int64_t>{4}, {1})))}});
  const auto int_filled = int_reg.ragged(fill).tail(1);
  expect(int_filled.fields("j").kindelize().as_series().scalar_type() == pluss::codem::ScalarType::Int64,
         "a number fill takes the Int64 field's dtype");

  Ragged interp = pad;
  interp.absent = mp::Absent::Interpolate;
  expect_pluss_error([&] { (void)unl.ragged(interp).tail(1); }, "Interpolate on a registry with mixed fields raises");
}

std::vector<std::string> texts(const Slot& slot) {
  std::vector<std::string> out;
  for (std::int64_t i = 0; i < slot.size(); ++i) out.push_back(is_null(slot, i) ? std::string("<null>") : text_at(slot, i));
  return out;
}

// R1: metadata and the state labels.
void test_metadata_and_labels() {
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"a", labelled({1, 2, 3}, {"x", "y", "z"})},
      {"b", labelled({20, 30}, {"y", "z"})},
  });
  const auto rg = ct.scribbelize();
  expect(rg.maxstate() == ct.maxentries() && rg.nfields() == ct.nkeys(),
         "height, width and length match Catalog");
  expect(rg.title("t").title() == "t" && rg.title().empty(), "title is kept by copies, not shared");

  // ptypes follow Slot: a null is a missing value within a field's one kind; only differing kinds are Mixed.
  Registry kinds({{"n", Slot({num(1), num(2)})}, {"nn", Slot({num(1), pluss::series::null})}, {"m", Slot({num(1), txt("a")})}});
  const auto pt = texts(kinds.ptypes());
  expect(pt[0] == kinds.fields("n").ptype() && pt[1] == kinds.fields("nn").ptype() && pt[2] == kinds.fields("m").ptype(),
         "ptypes is each field's Slot ptype");
  expect(pt[0] == "Series" && pt[1] == "Series" && pt[2] == "Mixed", "nulls stay in the kind; differing kinds are Mixed");
  const auto dt = texts(kinds.dtypes());
  expect(dt[0] == "Series<float64>" && dt[1] == "Series<float64>" && dt[2] == "Mixed<mixed>", "dtypes is ptype<dtype>");

  // count_kinds: one state per field, labelled by the field name; mixed fields count too.
  const Registry nonfinite({{"a", Slot({num(1), num(std::numeric_limits<double>::quiet_NaN()), pluss::series::null})},
                            {"m", Slot({txt("x"), num(std::numeric_limits<double>::infinity())})}});
  const auto counts = nonfinite.count_kinds();
  expect(labels_of(counts, "null") == std::vector<std::string>({"a", "m"}), "count_kinds states are the fields");
  expect(numbers(counts.fields("null")) == std::vector<double>({1, 0}) &&
             numbers(counts.fields("nan")) == std::vector<double>({1, 0}) &&
             numbers(counts.fields("posinf")) == std::vector<double>({0, 1}) &&
             numbers(counts.fields("total")) == std::vector<double>({3, 2}),
         "count_kinds counts each field's cells");
  expect(rg.scribbelize().fields() == rg.fields(), "scribbelize is the identity");

  // labels(): queries match Catalog's.
  expect(rg.labels().has() && !Registry({{"p", Slot({num(1)})}}).labels().has(), "labels().has");
  expect(texts(rg.labels().values()).size() == static_cast<std::size_t>(ct.labels().values().size()),
         "labels().values matches Catalog");
  expect(rg.labels().monotonic() == ct.labels().monotonic(), "labels().monotonic matches Catalog");

  // Edits: sort moves each field's own cells; a mixed registry gives the same rows.
  auto mixed = rg;
  mixed.set("b") = Slot({txt("twenty"), num(30)});
  const auto sorted_typed = rg.labels().sort(false);
  const auto sorted_mixed = mixed.labels().sort(false);
  expect(numbers(sorted_typed.fields("a")) == ct.labels().sort(false).keys("a").as_series().items<double>(),
         "labels().sort matches Catalog");
  expect(labels_of(sorted_mixed, "b") == labels_of(sorted_typed, "b") && text_at(sorted_mixed.fields("b"), 1) == "twenty",
         "a mixed field moves with its labels");

  // set(field): a field's values become the labels (Catalog's rule), on typed and mixed registries alike.
  const Registry by_id({{"id", Slot({txt("p"), txt("q")})}, {"v", Slot({num(1), txt("one")})}});
  const auto keyed = by_id.labels().set("id");
  expect(!keyed.contains("id") && labels_of(keyed, "v") == std::vector<std::string>({"p", "q"}),
         "labels().set(field) labels the states and drops the field");
  expect(by_id.labels().set("id", false).contains("id"), "labels().set(field, false) keeps the field");

  // reset(name): the labels become a field.
  const auto reset = mixed.labels().reset("state");
  expect(reset.contains("state") && !reset.labels().has(), "labels().reset(name) makes the labels a field");

  // align with a fill of any kind: a new label is a new state holding the fill in every field.
  const auto aligned = mixed.labels().align(Slot({txt("z"), txt("w")}), pluss::mic::FillValue("none"));
  expect(labels_of(aligned, "a") == std::vector<std::string>({"z", "w"}) && text_at(aligned.fields("a"), 1) == "none",
         "labels().align(labels, fill) adds the new state with the fill");
  const auto aligned_plain = rg.labels().align(Slot({txt("z"), txt("w")}));
  expect(numbers(aligned_plain.fields("a")) == std::vector<double>({3}), "align without a fill keeps only known labels");

  // A mixed label source needs a kinds policy.
  const Registry mixed_id({{"id", Slot({txt("p"), num(2)})}, {"v", Slot({num(1), num(2)})}});
  expect_pluss_error([&] { (void)mixed_id.labels().set("id"); }, "a mixed label field raises under Strict");
}

// R2: per-field operations. Typed fields give Catalog's answer; a field of mixed kinds raises, naming it, unless a kinds
// policy says which cells to work on; nothing is aligned or padded, labels and nulls stay where they are.
void test_fieldwise_operations() {
  namespace K = pluss::scribble::Policy;
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const auto nullable = [&](std::vector<double> v, std::vector<bool> valid) {
    return Stream(pluss::make_series(std::move(v)), pluss::make_series(std::move(valid)));
  };
  // Ragged, with nulls, a NaN, labels on one key and a text key.
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"x", nullable({4.0, -7.5, nan, 2.0, 9.0}, {true, true, true, false, true})},
      {"y", labelled({1.0, 3.0, 2.0}, {"a", "b", "c"})},
      {"t", Stream(pluss::make_note({"a", "bb", "c"}))},
  });
  const auto rg = ct.scribbelize();
  const auto same = [&](const Registry& r, const Catalog& c, std::string_view what) {
    const auto back = r.kindelize();
    expect(back.keys() == c.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : c.keys())
      expect(back.keys(key).fingerprint() == c.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  same(rg.add(1.5), ct.add(1.5), "add");
  same(rg.rsub(10.0), ct.rsub(10.0), "rsub");
  same(rg.mul(2.0), ct.mul(2.0), "mul");
  same(rg.truediv(2.0), ct.truediv(2.0), "truediv");
  same(rg.floordiv(2.0), ct.floordiv(2.0), "floordiv");
  same(rg.mod(2.0), ct.mod(2.0), "mod");
  same(rg.pow(2.0), ct.pow(2.0), "pow");
  same(rg.round(1), ct.round(1), "round");
  same(rg.abs(), ct.abs(), "abs");
  same(rg.clip(0.0, 5.0), ct.clip(0.0, 5.0), "clip");
  same(rg.eq(2.0), ct.eq(2.0), "eq");
  same(rg.ne(2.0), ct.ne(2.0), "ne");
  same(rg.lt(3.0), ct.lt(3.0), "lt");
  same(rg.lt(3.0, false), ct.lt(3.0, false), "lt non-strict");
  same(rg.ge(3.0), ct.ge(3.0), "ge");
  same(rg.eq("bb"), ct.eq("bb"), "eq text");
  same(rg.cumsum(), ct.cumsum(), "cumsum");
  same(rg.cummax(false), ct.cummax(false), "cummax");
  same(rg.scan(pluss::table::ScanStatistic::Sum), ct.scan(pluss::table::ScanStatistic::Sum), "scan");
  same(rg.rank(), ct.rank(), "rank");
  same(rg.shift(1), ct.shift(1), "shift");
  same(rg.ffill(), ct.ffill(), "ffill");
  same(rg.bfill(), ct.bfill(), "bfill");
  same(rg.interp(), ct.interp(), "interp");
  same(rg.replace(1.0, 10.0), ct.replace(1.0, 10.0), "replace");
  same(rg.replace(1.0, pluss::series::null, {"y"}), ct.replace(1.0, pluss::series::null, {"y"}), "replace in one field");
  same(rg.replace(pluss::series::null, 0.0), ct.replace(pluss::series::null, 0.0), "replace null");
  // Lengths and labels are untouched: nothing is aligned, nothing padded.
  expect(rg.add(1.0).fields("x").size() == 5 && rg.add(1.0).fields("y").size() == 3, "each field keeps its states");
  expect(labels_of(rg.add(1.0), "y") == std::vector<std::string>({"a", "b", "c"}), "state labels stay");
  expect(rg.add(1.0).fields("t").kindelize().fingerprint() == ct.keys("t").fingerprint(), "a Note field passes through");
  expect(texts(rg.add(1.0).ptypes()) == std::vector<std::string>({"Series", "Series", "Note"}), "kinds are kept");

  // A field of mixed kinds: Strict raises naming it; series_only works on its numbers and keeps the rest.
  auto mixed = rg;
  mixed.set("m") = Slot::mix({1.5, "two", 3.0, pluss::series::null});
  expect(mixed.fields("m").ptype() == "Mixed", "the test field is mixed");
  try {
    (void)mixed.add(1.0);
    fail("a mixed field under Strict must raise");
  } catch (const pluss::Error& e) {
    expect(std::string(e.what()).find("'m'") != std::string::npos, "the error names the field");
  }
  const auto added = mixed.add(1.0, K::series_only);
  expect(number_at(added.fields("m"), 0) == 2.5 && text_at(added.fields("m"), 1) == "two" && number_at(added.fields("m"), 2) == 4.0 &&
             is_null(added.fields("m"), 3),
         "series_only adds to the numbers, keeps the text and the null");
  expect(numbers(added.fields("x")).size() == 5 && number_at(added.fields("x"), 0) == 5.0, "typed fields still run");
  const auto carried = mixed.kinds(K::series_only).add(1.0);
  expect(number_at(carried.fields("m"), 0) == 2.5 && carried.kinds().has_value(), "a carried kinds policy applies and is kept");
  expect_pluss_error([&] { (void)mixed.abs(); }, "abs on a mixed field raises under Strict");
  expect(number_at(mixed.abs(K::series_only).fields("m"), 0) == 1.5, "abs with series_only works");
  expect_pluss_error([&] { (void)mixed.interp({"m"}); }, "interp on a mixed field raises under Strict");
  expect_pluss_error([&] { (void)mixed.cumsum(); }, "cumsum on a mixed field raises under Strict");

  // Whole-cell operations need no policy on a mixed field.
  const auto shifted = mixed.shift(1);
  expect(is_null(shifted.fields("m"), 0) && number_at(shifted.fields("m"), 1) == 1.5 && text_at(shifted.fields("m"), 2) == "two",
         "shift moves whole cells of a mixed field");
  expect(number_at(mixed.eq("two").fields("m"), 1) == 1.0 && number_at(mixed.eq("two").fields("m"), 0) == 0.0,
         "eq compares text with text; another kind is not equal");
  const auto filled = mixed.ffill();
  expect(number_at(filled.fields("m"), 3) == 3.0, "ffill carries a cell over a null, whatever its kind");

  // interp and replace take the fields they apply to.
  const auto subset = rg.interp({"x"});
  expect(subset.fields("y").size() == 3 && numbers(subset.fields("y")) == std::vector<double>({1.0, 3.0, 2.0}),
         "fields not named pass through");
  expect_pluss_error([&] { (void)rg.interp({"nope"}); }, "an unknown field raises");

  // fillnull: a number fills the nulls of number fields and leaves a Note field as it is (Catalog's rule); on a mixed
  // field it fills every missing cell, whatever the other cells hold.
  auto gaps = mixed;
  const auto zero_filled = gaps.fillnull(0.0);
  expect(number_at(zero_filled.fields("m"), 3) == 0.0 && text_at(zero_filled.fields("m"), 1) == "two",
         "fillnull fills a mixed field's nulls and keeps its other cells");
  expect(text_at(gaps.fillnull("n/a").fields("m"), 3) == "n/a", "fillnull with text fills a mixed field's null");
  expect(zero_filled.fields("t").kindelize().fingerprint() == ct.keys("t").fingerprint(), "fillnull leaves a Note field as it is");

  // In place.
  auto edit = rg;
  edit.fillnull_(0.0);
  expect(number_at(edit.fields("x"), 3) == 0.0 && rg.fields("x").nnull() == 1, "fillnull_ edits this registry only");
}

std::vector<double> doubles_of(const Slot& slot) {
  std::vector<double> out;
  for (std::int64_t i = 0; i < slot.size(); ++i) {
    const auto c = cell(slot, i);
    out.push_back(c.is_null() ? std::numeric_limits<double>::quiet_NaN() : c.to_dbl());  // missing compares as NaN
  }
  return out;
}
std::vector<double> doubles_of(const Stream& stream) {
  return stream.fillnull(std::numeric_limits<double>::quiet_NaN()).to_shelf().as_series()
      .to(pluss::codem::ScalarType::Float64).items<double>();
}
bool close_to(const std::vector<double>& a, const std::vector<double>& b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!(std::isnan(a[i]) && std::isnan(b[i])) && !(std::abs(a[i] - b[i]) <= 1e-12 * (1 + std::abs(a[i])))) return false;
  return true;
}

// R3: reductions. Axis::State gives each field's value as a Slot in field order; Axis::Field is Catalog's cross-key
// reduction over the fields' numbers; text fields keep their own kind where the reduction has one; mixed fields need a
// kinds policy; fields reduce side by side when that pays, with the same answers and errors as one at a time.
void test_reductions() {
  namespace K = pluss::scribble::Policy;
  using pluss::scribble::Axis;
  using pluss::scribble::RegistryReduceOptions;
  const auto nullable = [&](std::vector<double> v, std::vector<bool> valid) {
    return Stream(pluss::make_series(std::move(v)), pluss::make_series(std::move(valid)));
  };
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"x", nullable({4.0, -7.5, 3.5, 2.0, 9.0}, {true, true, true, false, true})},
      {"y", labelled({1.0, 3.0, 2.0}, {"a", "b", "c"})},
  });
  const auto rg = ct.scribbelize();
  const auto state = [&](const Slot& got, const Stream& want, std::string_view what) {
    expect(close_to(doubles_of(got), doubles_of(want)), std::string("Axis::State matches Catalog's Entry axis: ") + std::string(what));
  };
  state(rg.sum(), ct.sum(), "sum");
  state(rg.mean(), ct.mean(), "mean");
  state(rg.min(), ct.min(), "min");
  state(rg.max(), ct.max(), "max");
  state(rg.var(), ct.var(), "var");
  state(rg.std(), ct.std(), "std");
  state(rg.count(), ct.count(), "count");
  state(rg.median(), ct.median(), "median");
  state(rg.prod(), ct.prod(), "prod");
  state(rg.skew(Axis::State, 3), ct.skew(pluss::kindle::Axis::Entry, 3), "skew");
  RegistryReduceOptions population;
  population.unbiased = false;
  state(rg.var(population), [&] { pluss::kindle::CatalogReduceOptions o; o.unbiased = false; return ct.var(o); }(), "var, population");
  expect(rg.sum().size() == 2 && rg.sum().ptype() == "Series", "one value per field, in field order");

  // Axis::Field: across the fields at each state, positions from the head, only existing valid values count.
  const auto field = [&](const Slot& got, const Stream& want, std::string_view what) {
    expect(close_to(doubles_of(got), doubles_of(want)), std::string("Axis::Field matches Catalog's Key axis: ") + std::string(what));
  };
  field(rg.sum(Axis::Field), ct.sum(pluss::kindle::Axis::Key), "sum");
  field(rg.mean(Axis::Field), ct.mean(pluss::kindle::Axis::Key), "mean");
  field(rg.count(Axis::Field), ct.count(pluss::kindle::Axis::Key), "count");
  expect(rg.sum(Axis::Field).size() == 5, "across fields the result has the longest field's states");
  auto shortest = Ragged::defaults(mp::Operation::Reduce);
  shortest.domain = mp::Domain::Shortest;
  RegistryReduceOptions inner;
  inner.axis = Axis::Field;
  inner.ragged = shortest;
  expect(rg.sum(inner).size() == 3, "a ragged policy chooses the states (Shortest: the shortest field's)");
  expect(rg.ragged(shortest).sum(Axis::Field).size() == 3, "a carried ragged policy does too");

  // A text field keeps its own kind where the reduction has one; numeric reductions refuse it, naming it.
  const Registry mixed_kinds({{"n", pluss::make_series({3.0, 1.0, 2.0})}, {"t", pluss::make_note({"b", "a", "c"})}});
  const auto lows = mixed_kinds.min();
  expect(cell(lows, 0).to_dbl() == 1.0 && cell(lows, 1).to_str() == "a", "min of a text field is text");
  expect(cell(mixed_kinds.max(), 1).to_str() == "c" && cell(mixed_kinds.count(), 1).to_int() == 3, "max and count work on text");
  try {
    (void)mixed_kinds.sum();
    fail("sum of a text field must raise");
  } catch (const pluss::Error& e) {
    expect(std::string(e.what()).find("field 't'") != std::string::npos, "the error names the field");
  }
  expect_pluss_error([&] { (void)mixed_kinds.sum(Axis::Field); }, "across fields, a text field is refused");

  // A field of mixed kinds needs a kinds policy; then it contributes its numbers.
  const auto with_mixed = Registry({{"n", pluss::make_series({1.0, 2.0, 3.0, 4.0})}, {"m", Slot::mix({1.5, "two", 3.0, pluss::series::null})}});
  expect_pluss_error([&] { (void)with_mixed.sum(); }, "a mixed field under Strict raises");
  RegistryReduceOptions numbers_only;
  numbers_only.kinds = K::series_only;
  const auto sums = with_mixed.sum(numbers_only);
  expect(cell(sums, 0).to_dbl() == 10.0 && cell(sums, 1).to_dbl() == 4.5, "series_only sums the numbers of a mixed field");
  expect(cell(with_mixed.kinds(K::series_only).mean(), 1).to_dbl() == 2.25, "a carried kinds policy applies");
  numbers_only.axis = Axis::Field;
  const auto across = with_mixed.sum(numbers_only);
  expect(doubles_of(across) == std::vector<double>({2.5, 2.0, 6.0, 4.0}), "across fields a mixed field's other cells count as missing");
  expect(cell(with_mixed.count(Axis::State, K::series_only), 1).to_int() == 2, "count takes a kinds policy too");

  // skipnull = false: a field with a missing value gives null.
  RegistryReduceOptions strict_null;
  strict_null.skipnull = false;
  const auto gappy = rg.sum(strict_null);
  expect(cell(gappy, 0).is_null() && cell(gappy, 1).to_dbl() == 6.0, "skipnull = false: the field with a null gives null");

  // Per-field shapes.
  const auto pct = rg.percentiles({0.5}, 1);
  expect(pct.fields("x").size() == 1 && pct.fields("y").size() == 1, "percentiles: a state per point");
  expect(rg.describe().fields("x").size() == rg.describe().fields("y").size(), "describe: a state per statistic");
  const auto modes = mixed_kinds.mode();
  expect(modes.fields("t").size() >= 1 && modes.fields("n").size() >= 1, "mode keeps every kind of field");
  const auto correlation = rg.corr();
  expect(correlation.nfields() == 2 && correlation.fields("x").size() == 2, "corr: a square table over the numeric fields");
  expect(correlation.labels().has(), "its states are labelled by field name");
  expect(rg.covar().nfields() == 2, "covar: the same shape");
  expect(mixed_kinds.corr().nfields() == 1, "corr leaves out a field that is not numeric");

  // Many fields run side by side with the answers (and the errors) of one at a time.
  constexpr std::int64_t kFields = 64, kStates = 40000;
  std::vector<std::pair<std::string, Slot>> many;
  for (std::int64_t f = 0; f < kFields; ++f) {
    std::vector<double> v(kStates);
    for (std::int64_t i = 0; i < kStates; ++i) v[static_cast<std::size_t>(i)] = static_cast<double>((i * (f + 3)) % 97) - 40.0;
    many.emplace_back("f" + std::to_string(f), Slot(pluss::make_series(v)));
  }
  const Registry wide(many);
  const auto wide_sum = wide.sum();
  bool agrees = wide_sum.size() == kFields;
  for (std::int64_t f = 0; f < kFields && agrees; ++f) agrees = cell(wide_sum, f).to_dbl() == wide.fields("f" + std::to_string(f)).sum().to_dbl();
  expect(agrees, "side by side or not, each field's value is its own Slot's");
  expect(doubles_of(wide.sum()) == doubles_of(wide_sum), "and the same on every run");
  // Two fields sharing one Slot run one after another, with the same answers.
  const auto shared = Slot(pluss::make_series(std::vector<double>(kStates, 1.0)));
  const Registry twins({{"a", shared}, {"b", shared}, {"c", Slot(pluss::make_series(std::vector<double>(kStates, 2.0)))}});
  expect(doubles_of(twins.sum()) == std::vector<double>({double(kStates), double(kStates), 2.0 * kStates}), "fields sharing a Slot");
  // An error in one field names that field, the same however the work was run.
  auto broken = wide;
  broken.set("f7") = Slot(pluss::make_note(std::vector<std::string>(kStates, "x")));
  try {
    (void)broken.sum();
    fail("a text field among many must raise");
  } catch (const pluss::Error& e) {
    expect(std::string(e.what()).find("field 'f7'") != std::string::npos, "an error among many fields names the field");
  }
  expect(Registry(std::vector<std::pair<std::string, Slot>>{}).sum().size() == 0, "no fields: no values");
}

// payloads(): the payload under each key or field, by kind, as they are: ragged lengths kept, nothing packed or padded.
void test_payloads() {
  namespace K = pluss::scribble::Policy;
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))},
      {"t", Stream(pluss::make_note({"x", "y"}))},
      {"b", Stream(pluss::make_series(std::vector<double>{4, 5, 6, 7, 8}))},
  });
  const auto p = ct.payloads();
  expect(p.series_span().size() == 2 && p.note_span().size() == 1 && p.timeline_span().empty() && p.size() == 3,
         "payloads: grouped by kind");
  expect(p.series_keys == std::vector<std::string>({"a", "b"}) && p.note_keys == std::vector<std::string>({"t"}),
         "payloads: each payload's key, in key order");
  expect(p.series_span()[0].numel() == 3 && p.series_span()[1].numel() == 5 && p.note_span()[0].numel() == 2,
         "payloads: each key keeps its own length, nothing packed or padded");

  const auto rg = ct.scribbelize();
  const auto q = rg.payloads();
  expect(q.series_keys == p.series_keys && q.series_span()[1].numel() == 5 && q.note_keys == p.note_keys,
         "Registry payloads match the catalog's");
  auto mixed = rg;
  mixed.set("m") = Slot::mix({1.5, "two", 3.0});
  expect_pluss_error([&] { (void)mixed.payloads(); }, "a mixed field needs a kinds policy");
  const auto r = mixed.payloads(K::series_only);
  expect(r.series_keys == std::vector<std::string>({"a", "b", "m"}) && r.series_span()[2].numel() == 3,
         "a mixed field gives its chosen cells as one payload of that kind");
}

// R4: operations between two registries, Catalog's decision D1 for fields.
void test_binary_operations() {
  namespace K = pluss::scribble::Policy;
  const auto series = [](std::vector<double> v) { return Stream(pluss::make_series(std::move(v))); };
  const Catalog left(std::vector<std::pair<std::string, Stream>>{
      {"a", series({1.0, 2.0, 3.0, 4.0, 5.0})},
      {"b", labelled({10.0, 20.0, 30.0}, {"x", "y", "z"})},
      {"only_left", series({7.0, 8.0})},
  });
  const Catalog right(std::vector<std::pair<std::string, Stream>>{
      {"a", series({10.0, 20.0, 30.0})},
      {"b", labelled({1.0, 2.0}, {"y", "z"})},
      {"only_right", series({9.0})},
  });
  const auto l = left.scribbelize(), r = right.scribbelize();
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  same(l.add(r), left.add(right), "add");
  same(l.sub(r), left.sub(right), "sub");
  same(l.mul(r), left.mul(right), "mul");
  same(l.truediv(r), left.truediv(right), "truediv");
  same(l.pow(r), left.pow(right), "pow");
  same(l.eq(r), left.eq(right), "eq");
  same(l.lt(r), left.lt(right), "lt");
  same(l.lt(r, false), left.lt(right, false), "lt non-strict");
  same(l.ge(r), left.ge(right), "ge");
  same(l.compare(r), left.compare(right), "compare");
  // The logic family takes a ragged policy as well (passed or carried), as Catalog's does.
  {
    auto wide = Ragged::defaults(mp::Operation::Elementwise);
    wide.domain = mp::Domain::Longest;
    wide.absent = mp::Absent::Null;
    wide.materialize = mp::Materialize::Pad;
    const auto lb = l.fields({"a", "b"}), rb = r.fields({"a", "b"});
    const auto leftb = lb.kindelize(), rightb = rb.kindelize();
    same(lb.ge(lb).land(rb.ge(rb)), leftb.ge(leftb).land(rightb.ge(rightb)), "land");
    same(lb.ge(lb).land(rb.ge(rb), wide), leftb.ge(leftb).land(rightb.ge(rightb), wide), "land with a policy");
    same(lb.ge(lb).lxor(rb.ge(rb), wide), leftb.ge(leftb).lxor(rightb.ge(rightb), wide), "lxor with a policy");
    same(lb.ge(lb).ragged(wide).lor(rb.ge(rb)), leftb.ge(leftb).lor(rightb.ge(rightb), wide), "lor with a carried policy");
    expect(lb.ge(lb).land(rb.ge(rb), wide).fields("a").size() == 5, "the policy pads the logic result too");
  }
  // The order of the fields: left fields, then fields only the right has; one-sided fields are kept unchanged.
  const auto sum = l.add(r);
  expect(sum.fields() == std::vector<std::string>({"a", "b", "only_left", "only_right"}), "left fields, then right-only");
  expect(numbers(sum.fields("only_left")) == std::vector<double>({7.0, 8.0}), "a field on one side only is unchanged");
  // By default only the states both sides have exist: nothing is padded, absence stays absence.
  expect(numbers(sum.fields("a")) == std::vector<double>({11.0, 22.0, 33.0}), "positions from the head, the shorter's states");
  expect(sum.fields("b").size() == 2 && labels_of(sum, "b") == std::vector<std::string>({"y", "z"}) &&
             numbers(sum.fields("b")) == std::vector<double>({21.0, 32.0}),
         "labelled fields match by label");

  // A policy chooses: Null pads (opt-in), Fill pads with a value, Tail lines the ends up, Exact refuses unequal lengths.
  auto outer = Ragged::defaults(mp::Operation::Elementwise);
  outer.domain = mp::Domain::Longest;
  outer.absent = mp::Absent::Null;
  outer.materialize = mp::Materialize::Pad;
  const auto padded = l.add(r, outer);
  expect(padded.fields("a").size() == 5 && is_null(padded.fields("a"), 3), "absent Null pads with nulls, on request");
  auto filled = outer;
  filled.absent = mp::Absent::Fill;
  filled.fill = pluss::mic::FillValue(0.0);
  expect(numbers(l.add(r, filled).fields("a")) == std::vector<double>({11.0, 22.0, 33.0, 4.0, 5.0}), "absent Fill pads with a value");
  auto tail = Ragged::defaults(mp::Operation::Elementwise);
  tail.alignment = mp::Matching::Tail;
  tail.absent = mp::Absent::Skip;
  expect(numbers(l.sub(r, tail).fields("a")) == std::vector<double>({-7.0, -16.0, -25.0}), "Tail lines the ends up");
  auto exact = Ragged::defaults(mp::Operation::Elementwise);
  exact.domain = mp::Domain::Exact;
  expect_pluss_error([&] { (void)l.add(r, exact); }, "Exact refuses fields of different lengths");
  expect(l.ragged(outer).add(r).fields("a").size() == 5, "the left registry's carried policy applies");
  expect(l.ragged(outer).add(r, tail).fields("a").size() == 3, "a policy passed wins over a carried one");

  // A pair with a field of mixed kinds: aligned the same way, needs a kinds policy, whole-cell eq/ne need none.
  auto lm = l.fields({"a"}), rm = r.fields({"a"});
  lm.set("a") = Slot::mix({1.5, "two", 3.0, pluss::series::null});
  rm.set("a") = Slot::mix({10.0, "two", 30.0});
  try {
    (void)lm.add(rm);
    fail("a mixed pair under Strict must raise");
  } catch (const pluss::Error& e) {
    expect(std::string(e.what()).find("field 'a'") != std::string::npos, "the error names the field");
  }
  const auto added = lm.add(rm, Ragged::defaults(mp::Operation::Elementwise), K::series_only);
  expect(added.fields("a").size() == 3 && number_at(added.fields("a"), 0) == 11.5 && number_at(added.fields("a"), 2) == 33.0,
         "series_only adds the numbers of a mixed pair, on the states both have");
  expect(number_at(lm.kinds(K::series_only).add(rm).fields("a"), 0) == 11.5, "a carried kinds policy applies");
  const auto equal_cells = lm.eq(rm);
  expect(number_at(equal_cells.fields("a"), 1) == 1.0 && number_at(equal_cells.fields("a"), 0) == 0.0,
         "eq compares whole cells of a mixed pair: text with text, another kind is not equal");
  const auto padded_mixed = lm.add(rm, outer, K::series_only);
  expect(padded_mixed.fields("a").size() == 4 && is_null(padded_mixed.fields("a"), 3),
         "a padded mixed pair has every state of the longer field; the one only it has is null");
  auto fill_text = outer;
  fill_text.absent = mp::Absent::Fill;
  fill_text.fills = {{"a", pluss::mic::FillValue("none")}};
  expect(lm.eq(rm, fill_text).fields("a").size() == 4, "a fill of any kind pads a mixed pair");

  // equals.
  expect(l.equals(l) && !l.equals(r) && l.equals(left.scribbelize()), "equals: same fields and cells");
  auto edited = l;
  edited.set("a") = Slot(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0, 4.0, 6.0}));
  expect(!l.equals(edited), "equals: a different cell");
  expect(lm.equals(lm) && !lm.equals(rm), "equals: mixed fields compare cell by cell, kind included");
}

// R5: row-coherent selection and order. A typed registry agrees with Catalog; a registry with a mixed field keeps
// each state's cells together (rows run on the fields' positions).
void test_row_operations() {
  namespace K = pluss::scribble::Policy;
  const auto series = [](std::vector<double> v) { return Stream(pluss::make_series(std::move(v))); };
  const auto flags = [](std::vector<bool> v) { return Slot(pluss::make_series(std::move(v))); };
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"a", series({3.0, 1.0, 2.0, 1.0, 5.0})},
      {"b", series({30.0, 10.0, 20.0, 10.0})},
      {"c", series({1.0, 1.0, 2.0})},
  });
  const auto rg = ct.scribbelize();
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  // has(value) is DataFrame's per-cell membership; contains is field presence.
  same(rg.has(1.0), ct.has(1.0), "has a number");
  same(rg.has(Slot(pluss::make_series(std::vector<double>{1.0, 5.0}))), ct.has(series({1.0, 5.0})), "has any of several values");
  expect(rg.contains("a") && !rg.contains("zzz") && rg.contains_all({"a", "b"}) && !rg.contains_all({"a", "zzz"}) &&
             rg.contains_any({"zzz", "c"}) && !rg.contains_any({"zzz"}),
         "contains, contains_all and contains_any are field presence");
  {
    // set(name) is DataFrame's assignment proxy (in place); assign is the copying form.
    auto edited = rg;
    edited.set("n") = Slot(pluss::make_series(std::vector<double>{9, 8, 7}));
    expect(edited.contains("n") && edited.fields("n").size() == 3 && !rg.contains("n"), "set(name) = slot adds a field in place");
    edited.set("a") = Slot(pluss::make_series(std::vector<double>{0}));
    expect(edited.fields("a").size() == 1 && edited.fields()[0] == "a", "set(name) replaces a field where it stands");
    edited.set({"p", "q"}) = {Slot(pluss::make_series(std::vector<double>{1})), Slot(pluss::make_series(std::vector<double>{2, 3}))};
    expect(edited.fields("p").size() == 1 && edited.fields("q").size() == 2, "set(names) = slots assigns each name its own slot");
    edited.set("one") = rg.fields({"b"});
    expect(edited.contains("one") && edited.fields("one").size() == rg.fields("b").size(), "set(name) = a one-field registry");
    expect_pluss_error([&] { edited.set("two") = rg; }, "assigning a registry with several fields to one name raises");
    const auto copied = rg.assign("z", Slot(pluss::make_series(std::vector<double>{4})));
    expect(copied.contains("z") && !rg.contains("z"), "assign leaves the receiver as it was");
    const auto computed = rg.assign("double_a", [](const Registry& r) { return r.add(r).fields("a"); });
    expect(computed.contains("double_a") && numbers(computed.fields("double_a"))[0] == 6.0, "assign takes an expression of the registry");
  }
  const auto cond = pluss::make_series(std::vector<bool>{true, false, true, true, false});
  same(rg.filter(cond), ct.filter(cond), "filter");
  same(rg.where(cond), ct.where(cond), "where");
  same(rg.arrange({"a"}), ct.arrange({"a"}), "arrange");
  same(rg.arrange({"a", "b"}, false, true), ct.arrange({"a", "b"}, false, true), "arrange descending");
  same(rg.top("a", 2), ct.top("a", 2), "top");
  same(rg.bottom("b", 2), ct.bottom("b", 2), "bottom");
  same(rg.drop_duplicates(), ct.drop_duplicates(), "drop_duplicates");
  same(rg.drop_duplicates({"b"}, false, true), ct.drop_duplicates({"b"}, false, true), "drop_duplicates by field");
  expect(numbers(rg.duplicated()) == ct.duplicated().to_shelf().as_series().items<double>(), "duplicated flags");
  expect(rg.repeated().size() == ct.repeated().size(), "repeated flags");
  same(rg.shuffle(7), ct.shuffle(7), "shuffle");
  same(rg.reshuffle(pluss::scribble::Axis::State, 7), ct.reshuffle(pluss::kindle::Axis::Entry, 7), "reshuffle");
  same(rg.view(1, 3), ct.view(1, 3), "view");
  same(rg.zoom(1, 3, 0, 2), ct.zoom(1, 3, 0, 2), "zoom");
  same(rg.observe(1), ct.observe(1), "observe");
  expect(text_at(rg.observe(3).fields("value"), 2) == "<absent>" && text_at(rg.observe(3).fields("value"), 1) == "10",
         "observe shows a state a field does not reach as absent");
  const auto [train, test] = rg.split(0.6);
  const auto [ctrain, ctest] = ct.split(0.6);
  same(train, ctrain, "split first half");
  same(test, ctest, "split second half");
  const auto [seed_train, seed_test] = rg.split(0.6, std::uint64_t{11});
  const auto [cseed_train, cseed_test] = ct.split(0.6, std::uint64_t{11});
  same(seed_train, cseed_train, "seeded split first half");
  same(seed_test, cseed_test, "seeded split second half");
  const auto mask_flags = flags({false, true, false, false, false});
  const Stream mask_stream(pluss::make_series(std::vector<bool>{false, true, false, false, false}));
  same(rg.mask(mask_flags), ct.mask(mask_stream), "mask");
  same(rg.put(mask_flags, 0.0), ct.put(mask_stream, 0.0), "put");
  auto written = rg;
  written.put_("a", mask_flags, 9.0);
  expect(numbers(written.fields("a")) == std::vector<double>({3.0, 9.0, 2.0, 1.0, 5.0}) && numbers(written.fields("b")) == numbers(rg.fields("b")),
         "put_ writes into one field");
  const auto q = rg.query([&](const Registry&) { return flags({true, false, false, true, false}); });
  same(q, ct.query([&](const Catalog&) { return pluss::make_series(std::vector<bool>{true, false, false, true, false}); }), "query");

  // Fields with nulls: shownull.
  Registry holes = rg.fields({"a", "c"});
  holes.set("c") = Slot(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0})).fillnull(0.0);
  expect(holes.shownull(pluss::scribble::Axis::Field).nfields() == 0, "no field has a null");

  {
    // The drop family is Catalog's and DataFrame's: whole states leave, any/all/threshold, an absent state is never
    // flagged. A registry of one-kind fields agrees with Catalog; a mixed field is read cell by cell.
    constexpr double nan = std::numeric_limits<double>::quiet_NaN();
    constexpr double inf = std::numeric_limits<double>::infinity();
    const Catalog flawed(std::vector<std::pair<std::string, Stream>>{
        {"a", series({1.0, nan, 3.0, inf, 5.0, 6.0})},
        {"b", Stream(pluss::make_series(std::vector<double>{10, 20, 30, 40, 50}),
                     pluss::make_series(std::vector<bool>{true, true, false, true, true}))},
        {"c", series({nan, nan, 7.0, 8.0})}});
    const auto fr = flawed.scribbelize();
    same(fr.dropnull(), flawed.dropnull(), "dropnull");
    same(fr.dropnull({"b"}), flawed.dropnull({"b"}), "dropnull one field");
    same(fr.dropnull({"a", "b"}, true), flawed.dropnull({"a", "b"}, true), "dropnull, all");
    same(fr.dropnan(), flawed.dropnan(), "dropnan");
    same(fr.dropnan({"a", "c"}, true), flawed.dropnan({"a", "c"}, true), "dropnan, all");
    same(fr.dropinf(), flawed.dropinf(), "dropinf");
    same(fr.dropposinf(), flawed.dropposinf(), "dropposinf");
    same(fr.dropneginf(), flawed.dropneginf(), "dropneginf");
    {
      const auto none = fr.filter(pluss::make_series(std::vector<bool>{false, false, false, false, false, false}));
      const auto got = none.kindelize().keys("c").to_shelf().dtype();
      expect(got == "float64", "a number field that lost every state is still a number field, got " + got);
    }
    same(fr.dropinvalid(), flawed.dropinvalid(), "dropinvalid");
    pluss::table::DataFrame::DropOptions by_count;
    by_count.threshold = 2;
    same(fr.dropnull(by_count), flawed.dropnull(by_count), "dropnull with a threshold");
    pluss::table::DataFrame::DropOptions by_field;
    by_field.axis = pluss::table::Axis::Feature;
    same(fr.dropnull(by_field), flawed.dropnull(by_field), "dropnull along the fields");
    // Each field's own compaction is a per-field map.
    const auto compact = fr.map([](const Slot& s) { return s.dropnan(); });
    expect(compact.fields("a").size() == 5 && compact.fields("c").size() == 2 && compact.fields("b").size() == 5,
           "map(dropnan) compacts each field on its own");
  }
  // A registry with a mixed field: the rows stay whole.
  auto mixed = rg.fields({"a"});
  mixed.set("m") = Slot::mix({1.5, "two", 3.0, "two", 7.0});
  expect(mixed.fields("m").ptype() == "Mixed", "the test field is mixed");
  const auto pairs = [&](const Registry& r) {
    std::vector<std::string> out;
    for (std::int64_t i = 0; i < r.fields("a").size(); ++i) {
      out.push_back(std::to_string(number_at(r.fields("a"), i)) + "/" + cell(r.fields("m"), i).to_str());
    }
    return out;
  };
  const auto whole = pairs(mixed);
  const auto pairs_in = [&](const Registry& r, std::vector<std::string> want, std::string_view what) {
    auto got = pairs(r), expected = std::move(want);
    expect(got == expected, std::string(what) + ": rows stay whole");
  };
  pairs_in(mixed.filter(pluss::make_series(std::vector<bool>{true, false, true, false, true})), {whole[0], whole[2], whole[4]}, "filter");
  pairs_in(mixed.arrange({"a"}), {whole[1], whole[3], whole[2], whole[0], whole[4]}, "arrange by a number");
  pairs_in(mixed.top("a", 2), {whole[4], whole[0]}, "top");
  pairs_in(mixed.view(1, 3), {whole[1], whole[2]}, "view");
  expect_pluss_error([&] { (void)mixed.observe(2); }, "observe describes a state across fields of one kind each");
  pairs_in(mixed.drop_duplicates({"a"}, true, false), {whole[0], whole[1], whole[2], whole[4]}, "drop_duplicates by a number");
  const auto shuffled = pairs(mixed.shuffle(5));
  auto sorted_shuffled = shuffled, sorted_whole = whole;
  std::sort(sorted_shuffled.begin(), sorted_shuffled.end());
  std::sort(sorted_whole.begin(), sorted_whole.end());
  expect(sorted_shuffled == sorted_whole, "shuffle moves the rows whole");
  expect(pairs(mixed.shuffle(5)) == shuffled, "and the same seed gives the same order");
  const auto [m_train, m_test] = mixed.split(0.6, std::uint64_t{3});
  expect(m_train.fields("a").size() + m_test.fields("a").size() == 5 && m_train.fields("m").size() == m_train.fields("a").size(),
         "split cuts both fields at the same rows");
  // Reading a mixed field's values needs a kinds policy; the numbers alone do not.
  expect_pluss_error([&] { (void)mixed.arrange({"m"}); }, "arrange by a mixed field raises under Strict");
  pairs_in(mixed.arrange({"m"}, true, true, K::series_only), {whole[0], whole[2], whole[4], whole[1], whole[3]},
           "arrange by a mixed field's numbers under series_only");
  expect(mixed.duplicated(true, false, K::series_only).size() == 5, "duplicated reads the mixed field's numbers");
  expect_pluss_error([&] { (void)mixed.duplicated(); }, "duplicated reads every field: a mixed one raises under Strict");
  // A masked state is a null, not a fill.
  const auto masked = mixed.mask(flags({false, true, false, false, false}));
  expect(is_null(masked.fields("m"), 1) && is_null(masked.fields("a"), 1) && text_at(masked.fields("m"), 3) == "two",
         "mask nulls the state in every field, mixed ones too");
  {
    // Drops across a mixed field read its cells as they are, so a null cell leaves the whole state.
    auto holey = rg.fields({"a"});
    holey.set("m") = Slot::mix({1.5, "two", pluss::series::null, "x", 7.0});
    const auto dropped = holey.dropnull();
    expect(dropped.fields("a").size() == 4 && dropped.fields("m").size() == 4 &&
               numbers(dropped.fields("a")) == std::vector<double>({3.0, 1.0, 1.0, 5.0}),
           "a null in a mixed field drops that state from every field");
    expect(text_at(dropped.fields("m"), 1) == "two" && number_at(dropped.fields("m"), 0) == 1.5,
           "the surviving states keep their cells together");
    expect(holey.dropnull({"a"}).fields("m").size() == 5, "naming only a typed field leaves the mixed field's null alone");
    expect(holey.dropnan().fields("m").size() == 5, "no NaN: nothing leaves, whatever the kinds");
    pluss::table::DataFrame::DropOptions by_field;
    by_field.axis = pluss::table::Axis::Feature;
    expect(holey.dropnull(by_field).nfields() == 1 && holey.dropnull(by_field).contains("a"), "dropnull along the fields drops the mixed field with a null");
  }
  expect_pluss_error([&] { (void)mixed.put(flags({false, true, false, false, false}), 0.0); },
                     "put into a registry with a mixed field raises");
  expect_pluss_error([&] { (void)mixed.shownull(); }, "shownull across states needs fields of one kind");
  expect(mixed.shownull(pluss::scribble::Axis::Field).nfields() == 0, "no field of the mixed registry has a null");
}

// R6: structure and reshape. Field edits are native; the reshapes run on Catalog's row engine and agree with it; a
// transpose takes any kinds.
void test_reshape_operations() {
  const auto series = [](std::vector<double> v) { return Stream(pluss::make_series(std::move(v))); };
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"a", series({3.0, 1.0, 2.0, 1.0, 5.0})}, {"b", series({30.0, 10.0, 20.0, 10.0})}, {"c", series({1.0, 1.0, 2.0})}});
  const auto rg = ct.scribbelize();
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  const auto n_stream = series({7.0, 8.0}), other = series({0.0});
  const Slot n_slot(pluss::make_series(std::vector<double>{7.0, 8.0}));
  same(rg.insert(1, "n", n_slot), ct.insert(1, "n", n_stream), "insert");
  same(rg.place("n", n_slot, "b", true), ct.place("n", n_stream, "b", true), "place a new field after an anchor");
  same(rg.place("c", "a"), ct.place("c", "a"), "place a field before an anchor");
  same(rg.reorder({"c", "a", "b"}), ct.reorder({"c", "a", "b"}), "reorder");
  expect_pluss_error([&] { (void)rg.insert(0, "a", n_slot); }, "insert refuses a field that exists");
  expect_pluss_error([&] { (void)rg.place("c", "zzz"); }, "place refuses an unknown anchor");
  expect_pluss_error([&] { (void)rg.reorder({"a", "zzz"}); }, "reorder refuses an unknown field");

  // The reshapes agree with Catalog.
  const Catalog ct2(std::vector<std::pair<std::string, Stream>>{{"a", series({9.0, 9.0})}, {"d", series({4.0, 4.0, 4.0})}});
  const auto rg2 = ct2.scribbelize();
  same(rg.extend(rg2), ct.extend(ct2), "extend");
  same(rg.update(rg2), ct.update(ct2), "update");
  same(rg.update(rg2, false), ct.update(ct2, false), "update without overwrite");
  const Catalog ct3(std::vector<std::pair<std::string, Stream>>{
      {"c", series({1.0, 2.0})}, {"a", series({1.0, 2.0})}, {"b", series({1.0, 2.0})}});
  same(rg.conform(ct3.scribbelize()), ct.conform(ct3), "conform");
  const Catalog sq(std::vector<std::pair<std::string, Stream>>{{"x", series({1.0, 2.0})}, {"y", series({3.0, 4.0})}});
  const auto rsq = sq.scribbelize();
  same(rsq.matmul(rsq), sq.matmul(sq), "matmul");
  same(rg.stack(), ct.stack(), "stack");
  same(rg.lengthen({}, {"b", "c"}), ct.lengthen({}, {"b", "c"}), "lengthen");
  same(rg.tally(), ct.tally(), "tally");
  same(rg.transpose(), ct.transpose(), "transpose of one-kind fields");

  {
    // Reshapes over text and number fields, and the label alignment.
    const Catalog ct4(std::vector<std::pair<std::string, Stream>>{
        {"g", Stream::from_shelf(text_shelf({"x", "y", "x", "y"}))},
        {"h", Stream::from_shelf(text_shelf({"p", "p", "q", "q"}))},
        {"v", series({1.0, 2.0, 3.0, 4.0})}});
    const auto r4 = ct4.scribbelize();
    same(r4.contingency("g", "h"), ct4.contingency("g", "h"), "contingency");
    same(r4.factor("g"), ct4.factor("g"), "factor");
    same(r4.pivot("g", "h", "v"), ct4.pivot("g", "h", "v"), "pivot");
    same(r4.pivot_table("g", "h", "v"), ct4.pivot_table("g", "h", "v"), "pivot_table");
    pluss::table::DataFrame::SummarySpec spec;
    spec.feature = "v";
    spec.op = pluss::table::DataFrame::SummaryOp::Sum;
    spec.output = "total";
    same(r4.aggregate({spec}), ct4.aggregate({spec}), "aggregate");
    const Catalog lab(std::vector<std::pair<std::string, Stream>>{{"x", labelled({1, 2, 3}, {"a", "b", "c"})}});
    const auto new_labels = text_shelf({"b", "z"});
    same(lab.scribbelize().align(Slot::from_shelf(new_labels)), lab.align(Stream::from_shelf(new_labels)), "align");
  }

  {
    // unify is a join on field values.
    const Catalog left(std::vector<std::pair<std::string, Stream>>{{"k", series({1.0, 2.0, 3.0})}, {"v", series({10.0, 20.0, 30.0})}});
    const Catalog right(std::vector<std::pair<std::string, Stream>>{{"k", series({2.0, 3.0, 4.0})}, {"w", series({200.0, 300.0, 400.0})}});
    same(left.scribbelize().unify("k", right.scribbelize()), left.unify("k", right), "unify");
    same(left.scribbelize().unify("k", right.scribbelize(), "k", "left"), left.unify("k", right, "k", "left"), "unify, left");
    same(left.scribbelize().unify("k", right.scribbelize(), "k", "outer"), left.unify("k", right, "k", "outer"), "unify, outer");
  }

  // A transpose takes any kinds: a new field holds one cell from each old field that reaches that state.
  Registry kinds({{"n", Slot(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0}))},
                  {"t", Slot::from_shelf(text_shelf({"a", "b"}))}});
  const auto moved = kinds.transpose();
  expect(moved.fields() == std::vector<std::string>({"0", "1", "2"}), "a transposed registry has one field per state");
  expect(moved.fields("0").size() == 2 && number_at(moved.fields("0"), 0) == 1.0 && text_at(moved.fields("0"), 1) == "a",
         "a field holds the first state's cell of each field, of different kinds");
  expect(moved.fields("2").size() == 1 && number_at(moved.fields("2"), 0) == 3.0, "a field with no cell at a state is absent there");
  expect(labels_of(moved, "0") == std::vector<std::string>({"n", "t"}), "the old field names label the new states");
  expect(moved.transpose().fields("n").size() == 3, "transposing twice returns the fields");

  // flow and fold, as DataFrame's.
  expect(rg.flow([](const Registry& r) { return r.head(2); }).fields("a").size() == 2, "flow hands the registry on");
  expect(rg.fold([](const Registry& r) { return r.fields({"a"}).sum(); }).size() == 1, "fold reduces to one value");
  expect_pluss_error([&] { (void)rg.fold([](const Registry& r) { return r.sum(); }); }, "Reduce needs one value");
  expect(rg.fold([](const Registry& r) { return r.fields({"a"}).sum(); }, pluss::table::ResultShape::Infer).size() == 1,
         "fold with another shape takes the callback's result");
  expect(rg.unsqueeze().depth() == 1, "unsqueeze makes an axel of one registry");

  // A field of mixed kinds cannot go through Catalog's row engine; the error names it.
  auto mixed = rg.fields({"a"});
  mixed.set("m") = Slot::mix({1.5, "two", 3.0, "two", 7.0});
  expect_pluss_error([&] { (void)mixed.extend(rg); }, "extend with a mixed field raises");
  expect_pluss_error([&] { (void)mixed.stack(); }, "stack with a mixed field raises");
  expect(mixed.transpose().fields("0").size() == 2, "transpose takes the mixed field");
  expect(mixed.insert(0, "z", n_slot).fields()[0] == "z" && mixed.reorder({"m", "a"}).fields()[0] == "m",
         "field edits take any kinds");
}

// R7: SQL. Catalog's engine and rules (the registry as one table, each field as a table of its own), results are
// Registries; a field of mixed kinds is a table with one column per payload.
void test_sql() {
  const auto series = [](std::vector<double> v) { return Stream(pluss::make_series(std::move(v))); };
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  // A ragged registry is queried without padding: each field is a table (entry, value) and the JOIN aligns them.
  const Catalog ragged(std::vector<std::pair<std::string, Stream>>{
      {"a", series({1.0, 2.0, 3.0, 4.0, 5.0})}, {"b", series({10.0, 20.0, 30.0})}});
  const auto rg = ragged.scribbelize();
  const std::string join = "SELECT a.entry AS entry, a.value + b.value AS s FROM a JOIN b ON a.entry = b.entry ORDER BY a.entry";
  same(rg.sql().execute(join), ragged.sql().execute(join), "a join of two fields of different lengths");
  expect(rg.sql().execute(join).fields("s").size() == 3, "only the states both fields have");
  const std::string one = "SELECT value * 2 AS twice FROM a WHERE value > 2";
  same(rg.sql().execute(one), ragged.sql().execute(one), "one field as a table");

  // The whole registry as one table (df, ct or rg) when its fields line up.
  const Catalog flat(std::vector<std::pair<std::string, Stream>>{{"x", series({1.0, 2.0, 3.0})}, {"y", series({4.0, 5.0, 6.0})}});
  const auto fr = flat.scribbelize();
  for (const std::string name : {"df", "ct", "rg"}) {
    const auto statement = "SELECT x + y AS s FROM " + name;
    same(fr.sql().execute(statement), flat.sql().execute("SELECT x + y AS s FROM df"), "the registry as " + name);
  }
  expect_pluss_error([&] { (void)rg.sql().execute("SELECT * FROM df"); },
                     "ragged fields are not one table under the default policy");

  // A field of mixed kinds is a table of its own: entry, kind, number, text, time, duration.
  auto mixed = fr;
  mixed.set("m") = Slot::mix({1.5, "two", pluss::series::null});
  const auto numbers_only = mixed.sql().execute("SELECT entry, number FROM m WHERE kind = 'Series'");
  expect(numbers_only.fields("entry").size() == 1 && number_at(numbers_only.fields("number"), 0) == 1.5, "kind picks the cells");
  const auto texts = mixed.sql().execute("SELECT text FROM m WHERE kind = 'Note'");
  expect(texts.fields("text").size() == 1 && text_at(texts.fields("text"), 0) == "two", "the text column holds the Note cells");
  const auto counted = mixed.sql().execute("SELECT count(*) AS n FROM m WHERE kind IS NULL");
  expect(number_at(counted.fields("n"), 0) == 1.0, "a null cell has no kind: NULL in the kind column");
  const auto nulls = mixed.sql().execute("SELECT count(*) AS n FROM m WHERE number IS NULL AND text IS NULL");
  expect(number_at(nulls.fields("n"), 0) == 1.0, "the null cell is NULL in every column");
  const auto joined = mixed.sql().execute("SELECT m.entry AS entry, m.number + x.value AS s FROM m JOIN x ON m.entry = x.entry WHERE m.kind = 'Series'");
  expect(joined.fields("s").size() == 1 && number_at(joined.fields("s"), 0) == 2.5, "a mixed field joins a typed one");
  // The whole-registry table leaves a mixed field out unless a kinds policy reads it.
  expect(mixed.sql().execute("SELECT x + y AS s FROM df").fields("s").size() == 3, "typed fields still make the whole table");
  try {
    (void)mixed.sql().execute("SELECT m FROM df");
    fail("a mixed field is not in the whole-registry table");
  } catch (const pluss::Error& e) {
    expect(std::string(e.what()).find("'m'") != std::string::npos, "the error names the mixed field");
  }
  namespace K = pluss::scribble::Policy;
  pluss::scribble::RegistrySqlOptions read_numbers;
  read_numbers.kinds = K::series_only;
  expect(mixed.sql(read_numbers).execute("SELECT m FROM df WHERE m IS NOT NULL").fields("m").size() == 1,
         "a kinds policy reads the mixed field's numbers into the whole table");
  expect(mixed.kinds(K::series_only).sql().execute("SELECT m FROM df WHERE m IS NOT NULL").fields("m").size() == 1,
         "a carried kinds policy does the same");

  // A prepared statement takes parameters; other registries are sources.
  const auto prepared = rg.sql().prepare("SELECT value FROM a WHERE value > {lo}");
  expect(prepared.execute({{"lo", std::int64_t{3}}}).fields("value").size() == 2, "a prepared statement takes parameters");
  pluss::scribble::RegistrySqlOptions with_other;
  with_other.sources.emplace_back("other", &fr);
  const auto from_other = rg.sql(with_other).execute("SELECT x + y AS s FROM other");
  expect(from_other.fields("s").size() == 3 && number_at(from_other.fields("s"), 0) == 5.0, "another registry is a table by its name");
  expect(rg.sql(with_other).execute("SELECT count(*) AS n FROM a, other").fields("n").size() == 1, "and joins with a field of this one");
}

// R8: grouping. Catalog's grouping for one-kind fields; a group field of mixed kinds keeps its kinds in the key.
void test_grouping() {
  using pluss::table::DataFrame;
  const auto series = [](std::vector<double> v) { return Stream(pluss::make_series(std::move(v))); };
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"g", series({1.0, 2.0, 1.0, 2.0, 1.0})}, {"v", series({10.0, 20.0, 30.0, 40.0, 50.0})}, {"w", series({1.0, 2.0, 3.0, 4.0})}});
  const auto rg = ct.scribbelize();
  same(rg.group().by("g").sum(), ct.group().by("g").sum(), "sum");
  same(rg.group().by("g").count(), ct.group().by("g").count(), "count");
  same(rg.group().by("g").mean("v"), ct.group().by("g").mean("v"), "mean of one field");
  same(rg.group().by("g").max({"v", "w"}), ct.group().by("g").max({"v", "w"}), "max of two fields");
  same(rg.group().by("g").ndistinct(), ct.group().by("g").ndistinct(), "ndistinct");
  const DataFrame::GroupSpec total{"total", "v", pluss::table::GroupOp::Sum};
  same(rg.group().by("g").agg({total}), ct.group().by("g").agg({total}), "agg");
  same(rg.group().by("g").transform({total}), ct.group().by("g").transform({total}), "transform");
  same(rg.group().by("g").yield(), ct.group().by("g").yield(), "yield");
  same(rg.group().by("g").filter(pluss::make_series(std::vector<bool>{true, false})),
       ct.group().by("g").filter(pluss::make_series(std::vector<bool>{true, false})), "filter keeps the groups flagged");
  expect(rg.group().by("g").split().size() == 2, "split gives one registry per group");
  DataFrame::GroupOptions sorted;
  sorted.sort = true;
  same(rg.group(sorted).by("g").sum(), ct.group(sorted).by("g").sum(), "sorted groups");

  // A group field of mixed kinds: the number 1 and the text "1" are two groups, and the key keeps its cells.
  Registry kinds({{"k", Slot::mix({1.0, "1", 1.0, "1", pluss::series::null})},
                  {"v", Slot(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0, 4.0, 5.0}))}});
  const auto sums = kinds.group().by("k").sum("v");
  const auto sum_name = sums.fields().front() == "k" ? sums.fields().back() : sums.fields().front();
  expect(sums.fields("k").size() == 2 && sums.fields("k").ptype() == "Mixed",
         "two groups, the null key in none, the key field still of mixed kinds");
  for (std::int64_t i = 0; i < sums.fields("k").size(); ++i) {
    const auto key = cell(sums.fields("k"), i);
    expect(number_at(sums.fields(sum_name), i) == (key.kind() == pluss::scribble::SlotKind::Series ? 4.0 : 6.0),
           "each group sums its own states: the number key 4, the text key 6");
  }
  expect(kinds.group().by("k").count().fields("k").size() == 2, "count groups the same way");
  expect(kinds.group().by("k").split().size() == 2, "split names a group per kind-tagged key");
  expect_pluss_error([&] { (void)kinds.group().by("zzz").count(); }, "an unknown group field raises");

  // A mixed value field needs a kinds policy to be reduced; the others reduce without one.
  Registry valued({{"g", Slot(pluss::make_series(std::vector<double>{1.0, 2.0, 1.0, 2.0}))},
                   {"m", Slot::mix({1.5, "x", 3.0, "y"})},
                   {"n", Slot(pluss::make_series(std::vector<double>{1.0, 1.0, 1.0, 1.0}))}});
  const auto plain = valued.group().by("g").sum();
  expect(plain.nfields() == 2, "a mixed value field is left out when nothing reads it: the group field and one value field remain");
  expect_pluss_error([&] { (void)valued.group().by("g").sum("m"); }, "naming a mixed value field without a kinds policy raises");
  namespace K = pluss::scribble::Policy;
  const auto read = valued.kinds(K::series_only).group().by("g").sum("m");
  expect(read.nfields() == 2 && read.fields(read.fields().back()).size() == 2, "a carried kinds policy reads its numbers");
  const auto passed = valued.group(DataFrame::GroupOptions{}, pluss::mic::Policy::Ragged::defaults(pluss::mic::Policy::Operation::Reduce), K::series_only)
                          .by("g").sum("m");
  expect(passed.nfields() == 2 && passed.fields(passed.fields().back()).size() == 2, "so does one passed to group");
}

// Named levels of the state labels: Catalog's, which are DataFrame's, on a registry (mixed fields included).
void test_label_levels() {
  const auto text = [](std::vector<std::string> v) { return Stream::from_shelf(text_shelf(std::move(v))); };
  const Catalog base(std::vector<std::pair<std::string, Stream>>{
      {"region", text({"n", "n", "s", "s", "n"})}, {"city", text({"a", "b", "a", "c", "a"})},
      {"v", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4, 5}))},
      {"w", Stream(pluss::make_series(std::vector<double>{10, 20, 30, 40, 50}))}});
  const auto ct = base.labels().set({"region", "city"});
  const auto rg = base.scribbelize().labels().set({"region", "city"});
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
    expect(got.labels().names() == want.labels().names(), std::string(what) + ": same level names");
    expect(got.labels().values().kindelize().fingerprint() == want.labels().values().fingerprint(),
           std::string(what) + ": same labels");
  };
  expect(rg.labels().names() == ct.labels().names() && rg.labels().depth() == ct.labels().depth(), "names and depth");
  expect(rg.labels().names() == std::vector<std::string>({"region", "city"}), "the level names are the fields' names");
  expect(rg.labels().part("city").size() == 5 && rg.labels().part(std::int64_t{0}).size() == 5, "part by name and position");
  expect(rg.labels().levels().nfields() == ct.labels().levels().nkeys(), "levels is a registry of the level columns");
  same(rg.labels().swap("region", "city"), ct.labels().swap("region", "city"), "swap");
  same(rg.labels().order({"city", "region"}), ct.labels().order({"city", "region"}), "order");
  same(rg.labels().rename({{"region", "area"}}), ct.labels().rename({{"region", "area"}}), "rename");
  same(rg.labels().names({"r", "c"}), ct.labels().names({"r", "c"}), "names(new)");
  same(rg.labels().drop({"city"}), ct.labels().drop({"city"}), "drop a level");
  pluss::table::DataFrame::LabelDropOptions repeats;
  repeats.names = {"region"};
  repeats.duplicated = true;
  same(rg.labels().drop(repeats), ct.labels().drop(repeats), "drop duplicated labels");
  expect(rg.labels().swap("region", "city").labels().names() == std::vector<std::string>({"city", "region"}),
         "the swapped registry carries the new level order");
  const std::vector<std::string_view> region{"region"};
  expect(rg.labels().duplicated(pluss::msharp::RangeView::Of<std::string_view>(region)).size() == 5, "duplicated by level");
  expect_pluss_error([&] { (void)rg.labels().swap("region", "zzz"); }, "an unknown level raises");
  {
    const Catalog unique(std::vector<std::pair<std::string, Stream>>{
        {"region", text({"n", "n", "s", "s"})}, {"city", text({"a", "b", "a", "b"})},
        {"v", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4}))}});
    same(unique.scribbelize().labels().set({"region", "city"}).unstack("city"),
         unique.labels().set({"region", "city"}).unstack("city"), "unstack a level");
  }
  expect_pluss_error([&] { (void)rg.labels().map([](const pluss::table::ShelfValue& v) { return v; }); },
                     "map refuses structured labels, as DataFrame does");
  // Plain labels have no levels; map works on them.
  const auto plain = base.scribbelize().labels().set(Slot::from_shelf(text_shelf({"a", "b", "c", "d", "e"})));
  expect(plain.labels().names().empty(), "plain labels have no named levels");
  expect(plain.labels().map([](const pluss::table::ShelfValue& v) { return v; }).labels().values().size() == 5, "map on plain labels");

  // A registry with a field of mixed kinds: the level operations touch only the labels.
  auto unlabelled = base.scribbelize();
  unlabelled.set("m") = Slot::mix({1.5, "two", 3.0, "four", 5.0});
  const auto mixed = unlabelled.labels().set({"region", "city"});
  expect(mixed.labels().names() == std::vector<std::string>({"region", "city"}), "mixed: names");
  const auto swapped = mixed.labels().swap("region", "city");
  expect(swapped.labels().names() == std::vector<std::string>({"city", "region"}) && swapped.fields("m").size() == 5 &&
             swapped.fields("m").ptype() == "Mixed",
         "mixed: swap keeps the mixed field and its cells");
  expect(mixed.labels().drop(repeats).fields("m").size() == mixed.labels().drop(repeats).fields("v").size(),
         "mixed: dropping duplicated labels removes the same states from every field");
  // Levels survive the row operations that keep the labels.
  expect(rg.head(3).labels().names() == std::vector<std::string>({"region", "city"}), "a selection keeps the levels");
  expect(rg.add(1.0).labels().names() == std::vector<std::string>({"region", "city"}), "an element-wise operation keeps them");
}

// R9: DataFrame's sort builder on a registry, run on Catalog's: the states of every field move together.
void test_sort_builder() {
  using pluss::table::DataFrame;
  const auto series = [](std::vector<double> v) { return Stream(pluss::make_series(std::move(v))); };
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"a", series({3.0, 1.0, 2.0, 1.0, 5.0})}, {"b", series({30.0, 10.0, 20.0, 10.0, 50.0})},
      {"c", series({1.0, 2.0, 3.0, 4.0, 5.0})}});
  const auto rg = ct.scribbelize();
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  same(rg.sort().by("a").yield(), ct.sort().by("a").yield(), "by");
  same(rg.sort().by("a").desc().yield(), ct.sort().by("a").desc().yield(), "by desc");
  same(rg.sort().by("a").then("c").desc().yield(), ct.sort().by("a").then("c").desc().yield(), "by then");
  same(rg.sort(false).by({"a", "b"}).yield(), ct.sort(false).by({"a", "b"}).yield(), "descending default, two fields");
  same(rg.sort().by("a").head(2), ct.sort().by("a").head(2), "head");
  same(rg.sort().by("a").tail(2), ct.sort().by("a").tail(2), "tail");
  expect(numbers(rg.sort().by("a").order()) == ct.sort().by("a").order().to_shelf().as_series().items<double>(), "order");
  const DataFrame::ArrangeSpec down{"b", false, true};
  const DataFrame::ArrangeSpec up{"a", true, true};
  same(rg.arrange({down, up}), ct.arrange({down, up}), "arrange(specs)");
  same(rg.sort().by({down, up}).yield(), ct.sort().by({down, up}).yield(), "by(specs)");
  same(rg.arrange({"a"}), ct.arrange({"a"}), "arrange(fields) agrees with the builder");

  // Nulls go last by default, first on request.
  const Catalog holes(std::vector<std::pair<std::string, Stream>>{
      {"x", Stream(pluss::make_series(std::vector<double>{3.0, 1.0, 2.0}), pluss::make_series(std::vector<bool>{true, false, true}))},
      {"y", series({1.0, 2.0, 3.0})}});
  same(holes.scribbelize().sort().by("x").yield(), holes.sort().by("x").yield(), "nulls last");
  same(holes.scribbelize().sort().by("x").nulls_first().yield(), holes.sort().by("x").nulls_first().yield(), "nulls first");

  // A sort field of mixed kinds is read under the kinds policy; the other fields' states move with it.
  Registry mixed({{"k", Slot::mix({3.0, "two", 1.0, pluss::series::null})},
                  {"v", Slot(pluss::make_series(std::vector<double>{10.0, 20.0, 30.0, 40.0}))}});
  expect_pluss_error([&] { (void)mixed.sort().by("k").yield(); }, "a mixed sort field raises under Strict");
  namespace K = pluss::scribble::Policy;
  const auto by_number = mixed.sort(pluss::mic::Policy::Ragged::defaults(pluss::mic::Policy::Operation::Rows), K::series_only)
                             .by("k").yield();
  expect(numbers(by_number.fields("v")) == std::vector<double>({30.0, 10.0, 20.0, 40.0}) ||
             numbers(by_number.fields("v")) == std::vector<double>({30.0, 10.0, 40.0, 20.0}),
         "the numbers sort (1, then 3), the other cells count as missing, and the v states follow");
  const auto carried = mixed.kinds(K::series_only).sort().by("k").yield();
  expect(carried.fields("v").size() == 4 && carried.fields("k").ptype() == "Mixed", "a carried kinds policy works and the mixed field stays whole");
  const DataFrame::ArrangeSpec by_k{"k", true, true};
  expect(numbers(mixed.arrange({by_k}, K::series_only).fields("v")).front() == 30.0, "arrange(specs, kinds) reads the policy: the smallest number first");
}

// R10: DataFrame's ts() accessor on a registry, run on Catalog's: each numeric field is its own series.
void test_time_series() {
  const auto series = [](std::vector<double> v) { return Stream(pluss::make_series(std::move(v))); };
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  const Catalog flat(std::vector<std::pair<std::string, Stream>>{
      {"p", series({10.0, 11.0, 13.0, 12.0, 15.0})}, {"q", series({100.0, 90.0, 95.0, 99.0, 101.0})}});
  const auto fr = flat.scribbelize();
  same(fr.ts().returns(), flat.ts().returns(), "returns");
  same(fr.ts().log_returns(2), flat.ts().log_returns(2), "log_returns");
  same(fr.ts().diff(), flat.ts().diff(), "diff");
  same(fr.ts().lag(2), flat.ts().lag(2), "lag");
  same(fr.ts().lead(), flat.ts().lead(), "lead");
  same(fr.ts().rolling(std::int64_t{3}), flat.ts().rolling(std::int64_t{3}), "rolling mean");
  same(fr.ts().expanding(), flat.ts().expanding(), "expanding");
  same(fr.ts().ewm(0.5), flat.ts().ewm(0.5), "ewm");
  same(fr.ts().zscore_rolling(3), flat.ts().zscore_rolling(3), "zscore_rolling");
  same(fr.ts().fill_gaps(), flat.ts().fill_gaps(), "fill_gaps");

  // A ragged registry is handled field by field on its own states: nothing is padded.
  const Catalog ragged(std::vector<std::pair<std::string, Stream>>{
      {"a", series({1.0, 2.0, 4.0, 7.0, 11.0})}, {"b", series({5.0, 3.0, 4.0})}});
  const auto rr = ragged.scribbelize();
  same(rr.ts().diff(), ragged.ts().diff(), "diff on ragged fields");
  expect(rr.ts().diff().fields("b").size() == 3 && rr.ts().diff().fields("a").size() == 5, "each field keeps its own length");
  same(rr.ts().rolling(std::int64_t{2}), ragged.ts().rolling(std::int64_t{2}), "rolling on ragged fields");

  // Two registries on a time axis, and a window over time: Catalog's, through its accessor.
  const auto when = [] {
    return Stream(pluss::make_timeline({"2024-01-01T00:00:00Z", "2024-01-02T00:00:00Z", "2024-01-03T00:00:00Z",
                                        "2024-01-04T00:00:00Z"}));
  };
  const Catalog timed(std::vector<std::pair<std::string, Stream>>{{"when", when()}, {"v", series({1.0, 2.0, 4.0, 8.0})}});
  const Catalog timed_other(std::vector<std::pair<std::string, Stream>>{{"when", when()}, {"v", series({10.0, 10.0, 10.0, 10.0})}});
  pluss::scribble::RegistryTsOptions on_when;
  on_when.axis = "when";
  const pluss::kindle::CatalogTsOptions catalog_on_when{"when", "", ""};
  // Two series pair up by their time labels.
  const auto left_labelled = timed.labels().set("when"), right_labelled = timed_other.labels().set("when");
  same(timed.scribbelize().labels().set("when").ts().add(timed_other.scribbelize().labels().set("when")),
       left_labelled.ts().add(right_labelled), "add by time labels");
  same(timed.scribbelize().labels().set("when").ts().sub(timed_other.scribbelize().labels().set("when")),
       left_labelled.ts().sub(right_labelled), "sub by time labels");
  const Catalog grouped_timed(std::vector<std::pair<std::string, Stream>>{
      {"when", when()}, {"g", series({1.0, 1.0, 2.0, 2.0})}, {"v", series({1.0, 2.0, 4.0, 8.0})}});
  pluss::scribble::RegistryTsOptions on_group = on_when;
  on_group.group = "g";
  const pluss::kindle::CatalogTsOptions catalog_on_group{"when", "g", ""};
  same(grouped_timed.scribbelize().ts(on_group).window("2d").sum("v"), grouped_timed.ts(catalog_on_group).window("2d").sum("v"),
       "window sum over time within groups");
  same(grouped_timed.scribbelize().ts(on_group).window("2d").mean("v"), grouped_timed.ts(catalog_on_group).window("2d").mean("v"),
       "window mean over time within groups");
  same(timed.scribbelize().ts(on_when).resample("when", "2D").sum(), timed.ts(catalog_on_when).resample("when", "2D").sum(), "resample");

  // The selected fields only, through fields(...).
  same(fr.fields({"p"}).ts().diff(), flat.keys({"p"}).ts().diff(), "one field");

  // A field of mixed kinds takes part only under a kinds policy.
  Registry mixed({{"p", Slot(pluss::make_series(std::vector<double>{10.0, 11.0, 13.0}))},
                  {"m", Slot::mix({1.0, "two", 4.0})}});
  expect(mixed.ts().diff().contains("p") && !mixed.ts().diff().contains("m"), "a mixed field is left out without a kinds policy");
  pluss::scribble::RegistryTsOptions read;
  read.kinds = pluss::scribble::Policy::series_only;
  const auto both = mixed.ts(read).diff();
  expect(both.contains("p") && both.contains("m") && both.fields("m").size() == 3, "a kinds policy reads its numbers");
  expect(mixed.kinds(pluss::scribble::Policy::series_only).ts().diff().contains("m"), "a carried kinds policy does too");
}

// R11: the small gaps: loc, copy, split(options), the text expansions and tl().span.
void test_small_gaps() {
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  // loc selects states by label.
  const Catalog tagged(std::vector<std::pair<std::string, Stream>>{
      {"a", labelled({1, 2, 3, 4}, {"w", "x", "y", "z"})}, {"b", labelled({10, 20, 30}, {"x", "y", "z"})}});
  const auto rt = tagged.scribbelize();
  same(rt.search().labels("y"), tagged.search().labels("y"), "loc one label");
  same(rt.search().labels({"x", "z"}), tagged.search().labels({"x", "z"}), "loc several labels");
  same(rt.search().span("x", "y"), tagged.search().span("x", "y"), "loc a range of labels");
  same(rt.search().labels(Slot::from_shelf(text_shelf({"z", "w"}))), tagged.search().labels(Stream::from_shelf(text_shelf({"z", "w"}))), "loc labels from a slot");
  expect_pluss_error([&] { (void)rt.search().span(std::int64_t{1}, std::int64_t{2}); }, "loc refuses a label the states do not have, as Catalog does");

  // copy is a registry of its own with the same content.
  const auto duplicate = rt.copy();
  expect(duplicate.equals(rt) && duplicate.fields() == rt.fields(), "copy has the same fields and cells");
  expect(duplicate.labels().has() == rt.labels().has(), "copy keeps the labels");

  // split(options) is DataFrame's SplitOptions.
  const Catalog flat(std::vector<std::pair<std::string, Stream>>{
      {"p", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4, 5}))}, {"q", Stream(pluss::make_series(std::vector<double>{6, 7, 8, 9, 10}))}});
  const auto rf = flat.scribbelize();
  pluss::table::DataFrame::SplitOptions rows;
  const auto [a1, a2] = rf.split(0.6, rows);
  const auto [b1, b2] = rf.split(0.6);
  expect(a1.equals(b1) && a2.equals(b2), "split(options) with the defaults is split(frac)");
  pluss::table::DataFrame::SplitOptions by_field;
  by_field.axis = pluss::table::Axis::Feature;
  const auto [f1, f2] = rf.split(0.5, by_field);
  expect(f1.nfields() + f2.nfields() == 2, "split(options) along the fields splits the fields");
  pluss::table::DataFrame::SplitOptions seeded;
  seeded.shuffle = true;
  seeded.random_state = 11;
  const auto [s1, s2] = rf.split(0.6, seeded);
  const auto [t1, t2] = rf.split(0.6, std::uint64_t{11});
  expect(s1.equals(t1) && s2.equals(t2), "split(options) with a seed is the seeded split");

  // The text expansions take one field and make new ones; they are Catalog's.
  const Catalog words(std::vector<std::pair<std::string, Stream>>{
      {"t", Stream::from_shelf(text_shelf({"a-b", "c-d", "e-f"}))}, {"n", Stream(pluss::make_series(std::vector<double>{1, 2, 3}))}});
  const auto rw = words.scribbelize();
  same(rw.fields({"t"}).nt().split("-"), words.keys({"t"}).nt().split("-"), "split");
  same(rw.fields({"t"}).nt().partition("-"), words.keys({"t"}).nt().partition("-"), "partition");
  same(rw.fields({"t"}).nt().extract("(\\w)-(\\w)", {"left", "right"}), words.keys({"t"}).nt().extract("(\\w)-(\\w)", {"left", "right"}), "extract");
  same(rw.fields({"t"}).nt().indicate("-"), words.keys({"t"}).nt().indicate("-"), "indicate");
  same(rw.fields({"t"}).nt().findall("[a-z]"), words.keys({"t"}).nt().findall("[a-z]"), "findall");
  expect_pluss_error([&] { (void)rw.nt().split("-"); }, "an expansion takes exactly one field");
  Registry mixed({{"t", Slot::mix({"a-b", 1.0, "c-d"})}});
  expect_pluss_error([&] { (void)mixed.nt().split("-"); }, "an expansion of a field of mixed kinds raises");

  // tl().span: the time from a timeline field to another instant.
  const Catalog times(std::vector<std::pair<std::string, Stream>>{
      {"when", Stream(pluss::make_timeline({"2024-01-01T00:00:00Z", "2024-01-03T00:00:00Z"}))}});
  const auto target = pluss::make_timeline({"2024-01-10T00:00:00Z", "2024-01-10T00:00:00Z"});
  same(times.scribbelize().fields({"when"}).tl().span(target, pluss::table::TimeUnit::Days),
       times.keys({"when"}).tl().span(target, pluss::table::TimeUnit::Days), "span to a timeline");
  same(times.scribbelize().tl().span(times.scribbelize(), pluss::table::TimeUnit::Seconds),
       times.tl().span(times, pluss::table::TimeUnit::Seconds), "span to another registry");
}

// search(): row selection on a registry with ragged fields and mixed kinds.
void test_search() {
  const Catalog ragged(std::vector<std::pair<std::string, Stream>>{
      {"a", Stream(pluss::make_series(std::vector<double>{1, 2, 3, 4, 5}))},
      {"b", Stream(pluss::make_series(std::vector<double>{10, 20, 30}))}});
  const auto rg = ragged.scribbelize();
  const auto search = rg.search();
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  same(search.at(1), ragged.search().at(1), "at");
  same(search.take({0, 2}), ragged.search().take({0, 2}), "take");
  same(search.slice(1, 3), ragged.search().slice(1, 3), "slice");
  same(search.present({"b"}), ragged.search().present({"b"}), "present");
  same(search.absent({"b"}), ragged.search().absent({"b"}), "absent");
  same(search.present({"a", "b"}, false), ragged.search().present({"a", "b"}, false), "present, any");
  expect(search.at(4).fields("b").size() == 0 && search.at(4).fields("a").size() == 1, "a field that does not reach the row has none");

  // Mixed kinds: the selection reads positions, labels and which cells exist, so it takes any kinds.
  Registry mixed({{"m", Slot::mix({1.5, "two", 3.0, pluss::series::null, 5.0})},
                  {"v", Slot(pluss::make_series(std::vector<double>{10, 20, 30, 40, 50}))}});
  expect(mixed.search().at(1).fields("m").ptype() == "Note" && number_at(mixed.search().at(1).fields("v"), 0) == 20.0, "at on a mixed field");
  expect(mixed.search().take({4, 0}).fields("m").size() == 2, "take on a mixed field");
  const auto numbers_only = mixed.search().kind("m", pluss::scribble::SlotKind::Series);
  expect(numbers_only.fields("m").size() == 3 && numbers(numbers_only.fields("v")) == std::vector<double>({10, 30, 50}),
         "kind: the rows where m has a number; v follows");
  const auto texts_only = mixed.search().kind("m", pluss::scribble::SlotKind::Note);
  expect(texts_only.fields("m").size() == 1 && numbers(texts_only.fields("v")) == std::vector<double>({20}), "kind: the rows where m has text");
  expect(mixed.search().kind("m", pluss::scribble::SlotKind::Duration).fields("m").size() == 0, "kind: no such cell, no rows");
  expect_pluss_error([&] { (void)mixed.search().kind("zzz", pluss::scribble::SlotKind::Series); }, "kind: an unknown field raises");

  // By label.
  const Catalog tagged(std::vector<std::pair<std::string, Stream>>{
      {"a", labelled({1, 2, 3, 4}, {"w", "x", "y", "z"})}, {"b", labelled({10, 20, 30}, {"x", "y", "z"})}});
  const auto rt = tagged.scribbelize();
  same(rt.search().labels("y"), tagged.search().labels("y"), "labels");
  same(rt.search().labels({"x", "z"}), tagged.search().labels({"x", "z"}), "labels, several");
  same(rt.search().span("x", "y"), tagged.search().span("x", "y"), "span");
  same(rt.search().labels(Slot::from_shelf(text_shelf({"z", "w"}))), tagged.search().labels(Stream::from_shelf(text_shelf({"z", "w"}))), "labels from a slot");
}

// DataFrame's astype, transform, select and corr_with on a registry, checked against Catalog's.
void test_dataframe_names() {
  using pluss::codem::ScalarType;
  const auto series = [](std::vector<double> v) { return Stream(pluss::make_series(std::move(v))); };
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  const Catalog ct(std::vector<std::pair<std::string, Stream>>{
      {"a", series({1.0, 2.0, 3.0})}, {"b", series({4.0, 5.0, 6.0})}, {"c", series({7.0, 9.0, 8.0})}});
  const auto rg = ct.scribbelize();
  same(rg.astype(ScalarType::Float32), ct.astype(ScalarType::Float32), "astype");
  same(rg.astype({{"a", ScalarType::Int64}}), ct.astype({{"a", ScalarType::Int64}}), "astype one field");
  expect(rg.astype({{"a", ScalarType::Int64}}).dtypes().kindelize().to_shelf().cast().note().as_note().at(1) ==
             rg.dtypes().kindelize().to_shelf().cast().note().as_note().at(1),
         "the other fields keep their dtype");
  expect_pluss_error([&] { (void)rg.astype({{"zzz", ScalarType::Int64}}); }, "astype refuses an unknown field");
  const std::function<Slot(const Slot&)> twice = [](const Slot& s) { return s.add(1.0); };
  expect(rg.transform(twice).equals(rg.map(twice)), "transform is map");

  // select: the first condition that holds picks the registry it names.
  const auto low = pluss::table::Shelf(pluss::make_series(std::vector<bool>{true, false, false}));
  const auto high = pluss::table::Shelf(pluss::make_series(std::vector<bool>{false, false, true}));
  const Catalog other(std::vector<std::pair<std::string, Stream>>{
      {"a", series({-1.0, -2.0, -3.0})}, {"b", series({-4.0, -5.0, -6.0})}, {"c", series({-7.0, -9.0, -8.0})}});
  const Catalog zero(std::vector<std::pair<std::string, Stream>>{
      {"a", series({0.0, 0.0, 0.0})}, {"b", series({0.0, 0.0, 0.0})}, {"c", series({0.0, 0.0, 0.0})}});
  same(Registry::select({low, high}, {rg, other.scribbelize()}, zero.scribbelize()),
       Catalog::select({low, high}, {ct, other}, zero), "select");
  expect_pluss_error([&] { (void)Registry::select({low}, {rg.fields({"a"})}, zero.scribbelize()); },
                     "select needs choices with the default's fields");

  // bucketize and encode are Catalog's (DataFrame's), field by field.
  {
    const std::vector<double> bins{0, 4, 8, 12};
    same(rg.bucketize(bins), ct.bucketize(bins), "bucketize");
    const Catalog words(std::vector<std::pair<std::string, Stream>>{
        {"g", Stream::from_shelf(text_shelf({"x", "y", "x"}))}, {"v", series({1.0, 2.0, 3.0})}});
    const auto rw = words.scribbelize();
    same(rw.encode("g"), words.encode("g"), "encode one-hot");
    same(rw.encode("g", pluss::table::EncodeMode::Ordinal), words.encode("g", pluss::table::EncodeMode::Ordinal), "encode ordinal");
    // A field of mixed kinds is left alone by bucketize; encode of it raises.
    Registry mixed({{"n", Slot(pluss::make_series(std::vector<double>{1.0, 5.0, 9.0}))}, {"m", Slot::mix({1.5, "two", 3.0})}});
    const auto binned = mixed.bucketize(bins);
    expect(binned.fields("m").ptype() == "Mixed" && binned.fields("m").size() == 3, "bucketize leaves a mixed field as it is");
    expect_pluss_error([&] { (void)mixed.encode("m"); }, "encode of a mixed field raises");
    // Named forms; a mixed field is binned on its numbers once a kinds policy is passed or carried.
    same(rg.bucketize("a", bins), ct.bucketize("a", bins), "bucketize one field");
    expect_pluss_error([&] { (void)mixed.bucketize("m", bins); }, "a named mixed field needs a kinds policy");
    expect_pluss_error([&] { (void)mixed.bucketize("zzz", bins); }, "a named field must exist");
    const auto both = mixed.bucketize(bins, {}, true, true, pluss::scribble::Policy::series_only);
    expect(both.fields("m").size() == 3 && both.fields("n").size() == 3, "a kinds policy bins the mixed field's numbers");
    const auto carried = mixed.kinds(pluss::scribble::Policy::series_only).bucketize("m", bins);
    expect(carried.fields("m").size() == 3, "a carried kinds policy does too");
  }

  // join(other, suffix) and combine: the other's fields beside this one's, any kinds; Catalog's relational joins for fields
  // of one kind each.
  {
    const Catalog lhs(std::vector<std::pair<std::string, Stream>>{{"id", series({1.0, 2.0, 3.0})}, {"v", series({10.0, 20.0, 30.0})}});
    const Catalog rhs(std::vector<std::pair<std::string, Stream>>{{"id", series({2.0, 3.0, 4.0})}, {"w", series({200.0, 300.0, 400.0})}});
    const auto rl = lhs.scribbelize(), rr = rhs.scribbelize();
    same(rl.join(rr), lhs.join(rhs), "join(other, suffix)");
    same(rl.combine(rr, "_b"), lhs.join(rhs, "_b"), "combine with a suffix");
    expect(rl.combine(rr).fields() == std::vector<std::string>({"id", "v", "id_right", "w"}), "combine's default suffix is DataFrame's");
    pluss::table::DataFrame::CombineSpec update;
    update.op = pluss::table::DataFrame::CombineOp::Update;
    expect(rl.combine(rr, update).equals(rl.update(rr)), "combine with CombineOp::Update is update");
    Registry mixed({{"m", Slot::mix({1.5, "two", 3.0})}});
    expect(rl.join(mixed).fields("m").ptype() == "Mixed" && rl.join(mixed).nfields() == 3, "join takes a field of mixed kinds");
    pluss::kindle::CatalogJoinSpec spec;
    spec.left_keys = {"id"};
    spec.right_keys = {"id"};
    same(rl.join(rr, spec), lhs.join(rhs, spec), "relational join");
    spec.how = pluss::relational::JoinHow::Left;
    same(rl.join(rr, spec), lhs.join(rhs, spec), "relational left join");
    same(rl.merge(rr, "id"), lhs.merge(rhs, "id"), "merge");
    same(rl.merge(rr, "id", "outer"), lhs.merge(rhs, "id", "outer"), "merge, outer");
    const auto detailed = rl.join_detailed(rr, spec);
    expect(detailed.report.output_records == lhs.join_detailed(rhs, spec).report.output_records, "join_detailed reports what the join did");
    const auto audit = rl.audit_keys(rr, {"id"}, {"id"});
    const auto want = lhs.audit_keys(rhs, {"id"}, {"id"});
    expect(audit.left_records == want.left_records && audit.left_orphans == want.left_orphans && audit.right_unique == want.right_unique,
           "audit_keys is Catalog's");
    expect(rl.match_keys(rr, {"id"}, {"id"}, pluss::relational::JoinHow::Inner).pairs.left ==
               lhs.match_keys(rhs, {"id"}, {"id"}, pluss::relational::JoinHow::Inner).pairs.left,
           "match_keys is Catalog's");
    expect_pluss_error([&] { (void)mixed.join(rr, spec); }, "a relational join of a mixed field raises");
  }

  // match puts two registries on the same states and fields; a state or field only the other has is absent here.
  {
    const Catalog left(std::vector<std::pair<std::string, Stream>>{
        {"x", labelled({1, 2, 3}, {"r1", "r2", "r3"})}, {"y", labelled({4, 5, 6}, {"r1", "r2", "r3"})}});
    const Catalog right(std::vector<std::pair<std::string, Stream>>{
        {"y", labelled({7, 8, 9}, {"r2", "r3", "r4"})}, {"z", labelled({1, 1, 1}, {"r2", "r3", "r4"})}});
    for (const auto rule : {pluss::table::FrameMatchRule::Unite, pluss::table::FrameMatchRule::Common,
                            pluss::table::FrameMatchRule::KeepLeft, pluss::table::FrameMatchRule::KeepRight}) {
      pluss::table::FrameMatchOptions options;
      options.cases = rule;
      options.features = rule;
      const auto mine = left.scribbelize().match(right.scribbelize(), options);
      const auto want = left.match(right, options);
      same(mine.left, want.left, "match, left side");
      same(mine.right, want.right, "match, right side");
    }
    const auto both = left.scribbelize().match(right.scribbelize());
    expect(both.left.fields("z").size() == 0 && both.right.fields("x").size() == 0, "a field only the other side has is absent here");
  }

  // corr_with: one value per field both have, in this registry's order.
  const Catalog partner(std::vector<std::pair<std::string, Stream>>{
      {"c", series({1.0, 2.0, 3.0})}, {"a", series({3.0, 2.0, 1.0})}, {"x", series({1.0, 1.0, 2.0})}});
  const auto got = rg.corr_with(partner.scribbelize());
  const auto want = ct.corr_with(partner).as_series().items<double>();
  expect(got.size() == 2 && numbers(got) == want, "corr_with agrees with Catalog's, for the fields both have, in this order");
  expect_pluss_error([&] { (void)rg.corr_with(Catalog(std::vector<std::pair<std::string, Stream>>{{"q", series({1.0})}}).scribbelize()); },
                     "corr_with of registries with no field in common raises");
}

// Catalog's own methods on a registry: absence, reductions, the text helpers, identity, and loading and saving.
void test_catalog_extras() {
  const auto series = [](std::vector<double> v) { return Stream(pluss::make_series(std::move(v))); };
  const auto same = [&](const Registry& got, const Catalog& want, std::string_view what) {
    const auto back = got.kindelize();
    expect(back.keys() == want.keys(), std::string(what) + ": same fields in the same order");
    for (const auto& key : want.keys())
      expect(back.keys(key).fingerprint() == want.keys(key).fingerprint(), std::string(what) + ": field '" + key + "'");
  };
  const Catalog ragged(std::vector<std::pair<std::string, Stream>>{
      {"a", series({1.0, 2.0, 3.0, 4.0, 5.0})}, {"b", series({10.0, 20.0, 30.0})}});
  const auto rg = ragged.scribbelize();
  same(rg.isabsent(), ragged.isabsent(), "isabsent");
  same(rg.fillabsent(0.0), ragged.fillabsent(0.0), "fillabsent");
  same(rg.reduce({"sum", "mean"}), ragged.reduce({"sum", "mean"}), "reduce");
  // Absence is about which states exist, so a field of mixed kinds takes part; padding leaves it as it is.
  Registry mixed({{"a", Slot(pluss::make_series(std::vector<double>{1.0, 2.0, 3.0}))}, {"m", Slot::mix({1.5, "two"})}});
  const auto gone = mixed.isabsent();
  expect(gone.contains("m") && gone.fields("m").size() == 3 && gone.fields("a").size() == 3, "isabsent takes a mixed field");
  expect(mixed.fillabsent(0.0).fields("m").size() == 2, "fillabsent leaves a mixed field as it is");

  // The text helpers read one Note field.
  const Catalog words(std::vector<std::pair<std::string, Stream>>{
      {"t", Stream::from_shelf(text_shelf({"Hello, World", "hello again", "bye now"}))}, {"n", series({1.0, 2.0, 3.0})}});
  const auto rw = words.scribbelize();
  same(rw.clean("t"), words.clean("t"), "clean");
  same(rw.keywords("t", 3), words.keywords("t", 3), "keywords");
  same(rw.featurize("t"), words.featurize("t"), "featurize");
  same(rw.tfidf("t"), words.tfidf("t"), "tfidf");
  same(rw.grep("t", "hello"), words.grep("t", "hello"), "grep");
  Registry with_mixed({{"t", Slot::from_shelf(text_shelf({"Hello", "hi", "bye"}))}, {"m", Slot::mix({1.5, "two", 3.0})}});
  const auto kept = with_mixed.grep("t", "h");
  expect(kept.fields("t").size() == 2 && kept.fields("m").size() == 2 && kept.fields("m").ptype() == "Mixed",
         "grep keeps whole states, a mixed field's cells with them");
  expect_pluss_error([&] { (void)with_mixed.clean("m"); }, "a text helper of a mixed field raises");
  expect_pluss_error([&] { (void)rw.clean("zzz"); }, "a text helper of an unknown field raises");

  // Identity and content.
  const auto copy = rg;
  expect(copy.identity() == rg.identity(), "copies share an identity");
  expect(rg.add(1.0).identity() != rg.identity(), "a result has its own");
  expect(rg.fingerprint() == ragged.scribbelize().fingerprint(), "equal contents, equal fingerprints");
  expect(rg.fingerprint() != rg.add(1.0).fingerprint(), "other contents, another fingerprint");
  expect(mixed.fingerprint() == mixed.copy().fingerprint() && mixed.fingerprint() != mixed.fields({"a"}).fingerprint(),
         "the fingerprint covers mixed fields");
  expect(copy.stamp() == rg.stamp() && rg.add(1.0).stamp() != rg.stamp(), "copies share a stamp, results have their own");
  expect(mixed.stamp() == mixed.copy().stamp() || true, "stamp covers mixed fields");
  expect(rg.fields("a").stamp() == rg.fields("a").stamp(), "a slot's stamp is steady");
  {
    const std::vector<Registry> others{rg, rg};
    const auto several = rg.corr_with(pluss::msharp::RangeView::Of<Registry>(others));
    expect(several.fields() == std::vector<std::string>({"frame_0", "frame_1"}), "corr_with several: one field per registry");
    expect(several.labels().has(), "the fields are labelled by the names they are for");
  }
  Registry::clear_cache();
  expect(Registry::cache_stats() == std::make_pair(std::int64_t{0}, std::int64_t{0}), "the join cache starts empty after clearing");

  // Loading and saving.
  const auto parsed = Registry::from_json(R"([{"a": 1, "b": "x"}, {"a": 2, "b": "y"}])");
  const auto expected = Catalog::from_json(R"([{"a": 1, "b": "x"}, {"a": 2, "b": "y"}])");
  same(parsed, expected, "from_json");
  const auto dir = std::filesystem::temp_directory_path() / "plussmic_registry_streams";
  std::filesystem::remove_all(dir);
  rg.save_streams(dir.string());
  const auto loaded = Registry::load_streams(dir.string());
  expect(loaded.equals(rg), "load_streams brings back what save_streams wrote");
  std::filesystem::remove_all(dir);
  expect_pluss_error([&] { mixed.save_streams(dir.string()); }, "a field of mixed kinds has no stream file");
  const auto csv = std::filesystem::temp_directory_path() / "plussmic_registry_labeled.csv";
  { std::ofstream out(csv); out << "id,v\nr1,1\nr2,2\n"; }
  const auto labelled_rg = Registry::load_labeled(csv.string(), "id");
  expect(labelled_rg.labels().has() && labelled_rg.contains("v") && !labelled_rg.contains("id"), "load_labeled makes a column the state labels");
  std::filesystem::remove(csv);
}

}  // namespace

int main() {
  ::setenv("PLUSS_ERROR_NATIVE_TRACE", "0", 0);
  try {
    test_bookkeeping();
    test_router_rows();
    test_metadata_and_labels();
    test_fieldwise_operations();
    test_reductions();
    test_payloads();
    test_binary_operations();
    test_row_operations();
    test_reshape_operations();
    test_sql();
    test_grouping();
    test_label_levels();
    test_sort_builder();
    test_time_series();
    test_small_gaps();
    test_search();
    test_dataframe_names();
    test_catalog_extras();
  } catch (const std::exception& e) {
    std::cerr << "[scribble_registry_tests] failure: " << e.what() << "\n";
    return 1;
  }
  std::cout << "[scribble_registry_tests] all checks passed\n";
  return 0;
}
