#include <cctype>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "pluss/pluss.h"

// One Slot cell, picked out and boxed (Slot has no indexed access, as Shelf and Stream have none).
[[maybe_unused]] static pluss::scribble::SlotValue slot_cell(const pluss::scribble::Slot& s, std::int64_t i) {
  return s.slice(i, i + 1).value();
}

namespace {

using pluss::scribble::Axel;
using pluss::scribble::Registry;
using pluss::scribble::Slot;

pluss::scribble::SlotValue as_series_i64(std::int64_t v) {
  return pluss::make_series(v, pluss::codem::ScalarType::Int64);
}

pluss::scribble::SlotValue as_series_f64(double v) {
  return pluss::make_series(v, pluss::codem::ScalarType::Float64);
}

pluss::scribble::SlotValue as_series_bool(bool v) {
  return pluss::make_series(v, pluss::codem::ScalarType::Bool);
}

pluss::scribble::SlotValue as_note(std::string_view v) {
  return pluss::make_note(v);
}

bool is_series(const pluss::scribble::SlotValue& v) {
  return v.kind() == pluss::scribble::SlotKind::Series;
}

bool is_note(const pluss::scribble::SlotValue& v) {
  return v.kind() == pluss::scribble::SlotKind::Note;
}

std::int64_t to_i64(const pluss::scribble::SlotValue& v) { return v.to_int(); }

double to_f64(const pluss::scribble::SlotValue& v) { return v.to_dbl(); }

std::string to_string_value(const pluss::scribble::SlotValue& v) { return v.to_str(); }

void demo_slot_methods() {
  std::cout << "\n=== Slot Methods ===\n";

  Slot ids({
      as_series_i64(1),
      as_series_i64(2),
      as_series_i64(3),
      as_series_i64(4),
      as_series_i64(5),
  });
  ids.push_(as_series_i64(6));

  const auto head = ids.head(3);
  const auto tail = ids.tail(2);
  const auto sliced = ids.slice(1, 5);
  const auto taken = ids.take(std::vector<std::int64_t>{0, 2, 4});
  const auto filtered = ids.filter([](const pluss::scribble::SlotValue& v) {
    return is_series(v) && (to_i64(v) % 2 == 0);
  });
  const auto transformed = ids.transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
    if (is_series(v)) return as_series_i64(to_i64(v) * 10);
    return v;
  });
  const auto concatenated = head.concat(tail);
  const auto type_counts = ids.type_counts();

  std::cout << "ids size: " << ids.size()
            << ", head size: " << head.size()
            << ", tail size: " << tail.size()
            << ", slice size: " << sliced.size()
            << ", take size: " << taken.size()
            << ", filter size: " << filtered.size()
            << ", transform size: " << transformed.size()
            << ", concat size: " << concatenated.size() << "\n";
  std::cout << "type_counts[Series]: " << type_counts.at("Series") << "\n";

  const auto stream = ids.kindelize();
  const auto back_slot = stream.scribbelize();
  std::cout << "slot -> stream -> field size: " << back_slot.size() << "\n";

  const Slot hetero({
      as_series_i64(7),
      as_note("mixed"),
  });
  try {
    (void)hetero.kindelize();
  } catch (const std::exception& e) {
    std::cout << "expected heterogeneous kindelize failure: " << e.what() << "\n";
  }

  std::cout << "slot json:\n" << ids.to_json() << "\n";
}

void demo_registry_methods() {
  std::cout << "\n=== Registry Methods ===\n";

  const Slot ids({
      as_series_i64(1),
      as_series_i64(2),
      as_series_i64(3),
      as_series_i64(4),
  });
  const Slot cities({
      as_note("Accra"),
      as_note("Kumasi"),
      as_note("Tema"),
      as_note("Tamale"),
  });
  const Slot scores({
      as_series_f64(10.5),
      as_series_f64(20.5),
      as_series_f64(30.5),
      as_series_f64(40.5),
  });

  auto registry = Registry({
      {"ids", ids},
      {"city", cities},
      {"score", scores},
  });

  const auto head = registry.head(2);
  const auto tail = registry.tail(2);
  const auto slice = registry.slice(1, 3);
  const auto select = registry.fields({"ids", "city"});
  const auto drop = registry.drop({"score"});
  const auto rename = registry.rename({{"city", "location"}});
  const auto applied = registry.assign("ids", registry.fields("ids").transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
    if (is_series(v)) return as_series_i64(to_i64(v) + 100);
    return v;
  }));
  registry.set("score") = registry.fields("score").transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
    if (is_series(v)) return as_series_f64(to_f64(v) * 2.0);
    return v;
  });
  const auto all_upper = registry.map([](const Slot& s) {
    return s.transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
      if (is_note(v)) {
        auto out = to_string_value(v);
        for (auto& ch : out) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        return as_note(out);
      }
      return v;
    });
  });

  const auto other = Registry({
      {"ids", Slot({as_series_i64(9), as_series_i64(8)})},
      {"flag", Slot({as_series_bool(true), as_series_bool(false)})},
  });
  const auto combined = registry.combine(other, "_rhs");
  const auto with_status = registry.assign("status", Slot({as_note("ok"), as_note("ok")}));
  registry.set("city_copy") = cities;

  std::cout << "registry nfields: " << registry.nfields()
            << ", head(ids) size: " << head.fields("ids").size()
            << ", tail(ids) size: " << tail.fields("ids").size()
            << ", slice(ids) size: " << slice.fields("ids").size()
            << ", select nfields: " << select.nfields()
            << ", drop nfields: " << drop.nfields()
            << ", rename has(location): " << rename.contains("location")
            << ", applied ids[0] updated: " << to_i64(slot_cell(applied.fields("ids"), 0))
            << ", map city[0]: " << to_string_value(slot_cell(all_upper.fields("city"), 0))
            << ", combined nfields: " << combined.nfields()
            << ", with_status has(status): " << with_status.contains("status")
            << ", has(city_copy): " << registry.contains("city_copy") << "\n";

  for (const auto& k : registry.fields()) {
    std::cout << "sizes[" << k << "] = " << registry.fields(k).size() << "\n";
  }

  const auto catalog = Registry({
                           {"ids", ids},
                           {"city", cities},
                       })
                           .kindelize();
  const auto from_catalog = catalog.scribbelize();
  std::cout << "registry -> catalog -> registry nfields: " << from_catalog.nfields() << "\n";
  std::cout << "registry display:\n" << registry << "\n";
  std::cout << "registry json:\n" << registry.to_json() << "\n";
}

void demo_axel_methods() {
  std::cout << "\n=== Axel Methods ===\n";

  const auto r0 = Registry({
      {"ids", Slot({as_series_i64(1), as_series_i64(2), as_series_i64(3)})},
      {"city", Slot({as_note("Accra"), as_note("Kumasi"), as_note("Tema")})},
  });
  const auto r1 = Registry({
      {"ids", Slot({as_series_i64(10), as_series_i64(20), as_series_i64(30)})},
      {"city", Slot({as_note("Accra"), as_note("Kumasi"), as_note("Tema")})},
  });
  const auto labels = Slot({as_note("train"), as_note("test")});
  const Axel axel({r0, r1}, labels);

  const auto head = axel.head(1);
  const auto tail = axel.tail(1);
  const auto slice = axel.slice(0, 2);
  const auto mapped = axel.map_registries([](const Registry& r) {
    return r.assign("source", Slot({as_note("demo"), as_note("demo"), as_note("demo")}));
  });
  const auto selected = axel.fields({"ids"});
  const auto applied_slot = axel.map_registries([](const Registry& r) {
    if (!r.contains("ids")) return r;
    return r.assign("ids", r.fields("ids").transform([](const pluss::scribble::SlotValue& v) -> pluss::scribble::SlotValue {
      if (is_series(v)) return as_series_i64(to_i64(v) * 3);
      return v;
    }));
  });
  const auto concatenated = axel.concat_depth(axel);

  std::cout << "axel depth: " << axel.depth()
            << ", head depth: " << head.depth()
            << ", tail depth: " << tail.depth()
            << ", slice depth: " << slice.depth()
            << ", mapped depth: " << mapped.depth()
            << ", selected depth: " << selected.depth()
            << ", applied depth: " << applied_slot.depth()
            << ", concat depth: " << concatenated.depth() << "\n";

  const auto archive = axel.kindelize();
  const auto back = archive.scribbelize();
  std::cout << "axel -> archive -> axel depth: " << back.depth()
            << ", labels: " << (back.labels().has_value() ? "yes" : "no") << "\n";
  std::cout << "axel display:\n" << axel << "\n";
  std::cout << "axel json:\n" << axel.to_json() << "\n";
}

} // namespace

int main() {
  try {
    demo_slot_methods();
    demo_registry_methods();
    demo_axel_methods();
  } catch (const std::exception& e) {
    std::cerr << "scribble_model_demo failed: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
