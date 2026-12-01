// Registry parity tests (docs/REGISTRY_PARITY_PLAN.md), one function per pass.

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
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

Slot::Value num(double v) { return pluss::make_series(std::vector<double>{v}, {1}); }
Slot::Value txt(std::string v) { return pluss::make_note(std::vector<std::string>{std::move(v)}); }

pluss::table::Shelf text_shelf(std::vector<std::string> values) {
  const std::array<std::int64_t, 1> shape{static_cast<std::int64_t>(values.size())};
  return pluss::table::Shelf(pluss::make_note(std::move(values), shape));
}

Stream labelled(std::vector<double> values, std::vector<std::string> labels) {
  const auto n = static_cast<std::int64_t>(values.size());
  return Stream(pluss::make_series(std::move(values), {n}), std::nullopt, text_shelf(std::move(labels)));
}

std::vector<std::string> labels_of(const Registry& rg, const std::string& field) {
  const auto stream = rg.kindelize().keys(field);
  expect(stream.has_label(), "field '" + field + "' should carry state labels");
  const auto note = stream.label()->as_note();
  std::vector<std::string> out;
  for (std::int64_t i = 0; i < note.numel(); ++i) out.emplace_back(note.at(i));
  return out;
}

std::vector<double> numbers(const Slot& slot) { return slot.kindelize().as_series().items<double>(); }

bool is_null(const Slot& slot, std::int64_t i) { return std::holds_alternative<std::monostate>(slot.at(i)); }
std::string text_at(const Slot& slot, std::int64_t i) {
  return std::string(std::get<pluss::Note>(slot.at(i)).at(0));
}
double number_at(const Slot& slot, std::int64_t i) { return std::get<pluss::Series>(slot.at(i)).items<double>().at(0); }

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
  nulled.set_("a", Slot({num(1), std::monostate{}, num(3)}));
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

}  // namespace

int main() {
  ::setenv("PLUSS_ERROR_NATIVE_TRACE", "0", 0);
  try {
    test_bookkeeping();
    test_router_rows();
  } catch (const std::exception& e) {
    std::cerr << "[scribble_registry_tests] failure: " << e.what() << "\n";
    return 1;
  }
  std::cout << "[scribble_registry_tests] all checks passed\n";
  return 0;
}
