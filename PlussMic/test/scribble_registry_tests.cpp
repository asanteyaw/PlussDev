// Registry parity tests (docs/REGISTRY_PARITY_PLAN.md), one function per pass.

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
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
  copy.set_("a", Slot({num(7), num(8), num(9)}));
  expect(labels_of(copy, "a") == std::vector<std::string>({"x", "y", "z"}), "same-length set keeps labels");
  expect(numbers(rg.fields("a")) == std::vector<double>({1, 2, 3}), "the original is untouched");
  copy.set_("a", Slot({num(7)}));
  expect(!copy.kindelize().keys("a").has_label(), "a set of another length drops the labels of the old states");
  expect(labels_of(rg, "a").size() == 3, "the original keeps its labels");

  // Growing a labelled field refuses (the new state has no label); an unlabelled one grows.
  expect_pluss_error([&] { (void)rg.push("a", num(4)); }, "push onto a labelled field raises");
  const Registry plain({{"p", Slot({num(1)})}});
  expect(plain.push("p", num(2)).fields("p").size() == 2, "push onto an unlabelled field grows it");

  // Drops take labels with the cells.
  const Catalog with_null(std::vector<std::pair<std::string, Stream>>{{"a", labelled({1, 2, 3}, {"x", "y", "z"})}});
  auto nulled = with_null.scribbelize();
  nulled.set_("a", Slot({num(1), pluss::series::null, num(3)}));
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
  mixed.set_("b", Slot({txt("twenty"), num(30)}));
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
  expect(rg.height() == ct.height() && rg.width() == ct.width() && rg.length() == ct.length(),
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
  mixed.set_("b", Slot({txt("twenty"), num(30)}));
  const auto sorted_typed = rg.labels().sort(false);
  const auto sorted_mixed = mixed.labels().sort(false);
  expect(numbers(sorted_typed.fields("a")) == ct.labels().sort(false).keys("a").as_series().items<double>(),
         "labels().sort matches Catalog");
  expect(labels_of(sorted_mixed, "b") == labels_of(sorted_typed, "b") && text_at(sorted_mixed.fields("b"), 1) == "twenty",
         "a mixed field moves with its labels");

  // set(field): a field's values become the labels (Catalog's rule), on typed and mixed registries alike.
  const Registry by_id({{"id", Slot({txt("p"), txt("q")})}, {"v", Slot({num(1), txt("one")})}});
  const auto keyed = by_id.labels().set("id");
  expect(!keyed.has("id") && labels_of(keyed, "v") == std::vector<std::string>({"p", "q"}),
         "labels().set(field) labels the states and drops the field");
  expect(by_id.labels().set("id", false).has("id"), "labels().set(field, false) keeps the field");

  // reset(name): the labels become a field.
  const auto reset = mixed.labels().reset("state");
  expect(reset.has("state") && !reset.labels().has(), "labels().reset(name) makes the labels a field");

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

}  // namespace

int main() {
  ::setenv("PLUSS_ERROR_NATIVE_TRACE", "0", 0);
  try {
    test_bookkeeping();
    test_router_rows();
    test_metadata_and_labels();
  } catch (const std::exception& e) {
    std::cerr << "[scribble_registry_tests] failure: " << e.what() << "\n";
    return 1;
  }
  std::cout << "[scribble_registry_tests] all checks passed\n";
  return 0;
}
