#include "scribble/Slot.h"
#include "scribble/SlotDisplay.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iostream>
#include <memory>
#include <numeric>
#include <optional>
#include <ostream>
#include <random>
#include <regex>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>


#include "CodeM/core/Errors.h"
#include "pluss/codem/series_factory.h"
#include "pluss/coden/note_factory.h"
#include "pluss/codeh/timeline_factory.h"
#include "kindle/Stream.h"
#include "scribble/registry.h"
#include "table/DataFrame.h"
#include "table/NonFinite.h"
#include "table/Shelf.h"
#include "table/display/Display.h"
#include <pluss/tils/kit/output.h>

namespace pluss::scribble {

using detail::CellKind;  // internal cell states; the public payload is SlotKind


namespace {

template <typename T>
bool all_type(const std::vector<detail::SlotCell>& values) {
  return std::all_of(values.begin(), values.end(), [](const auto& v) { return std::holds_alternative<T>(v); });
}

struct SlotProfile {
  CellKind kind{CellKind::Empty};
  bool has_null{false};
  bool stream_compatible{false};
};

CellKind slot_kind_of_value(const detail::SlotCell& value) {
  return std::visit(
      [](const auto& v) -> CellKind {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) return CellKind::Null;
        if constexpr (std::is_same_v<T, pluss::Series>) return CellKind::Series;
        if constexpr (std::is_same_v<T, pluss::Note>) return CellKind::Note;
        if constexpr (std::is_same_v<T, pluss::Timeline>) return CellKind::Timeline;
        if constexpr (std::is_same_v<T, pluss::Duration>) return CellKind::Duration;
        return CellKind::Mixed;
      },
      value);
}

bool slot_value_scalar_like(const detail::SlotCell& value) {
  return std::visit(
      [](const auto& v) -> bool {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) return false;
        if constexpr (std::is_same_v<T, pluss::Series>) return v.numel() == 1;
        if constexpr (std::is_same_v<T, pluss::Note>) return v.numel() == 1;
        if constexpr (std::is_same_v<T, pluss::Timeline>) return v.numel() == 1;
        if constexpr (std::is_same_v<T, pluss::Duration>) return v.numel() == 1;
        return false;
      },
      value);
}

// A one-value Timeline or Duration cell as a rank-1 payload: a cell made from a scalar (pluss::duration::nanos(0))
// is rank 0, but every column a Slot becomes is rank 1, so cells are normalised once, where they are made.
detail::SlotCell slot_cell_rank1(detail::SlotCell value) {
  if (auto* d = std::get_if<pluss::Duration>(&value); d != nullptr && d->dim() == 0) {
    return pluss::duration::nanos(std::vector<std::int64_t>{d->host()[0]}, {1});
  }
  if (auto* ts = std::get_if<pluss::Timeline>(&value); ts != nullptr && ts->dim() == 0) {
    return pluss::timeline::from_epoch(std::vector<std::int64_t>{ts->ticks()[0]}, {1}, std::string(ts->tz()));
  }
  return value;
}

void validate_slot_cell(const detail::SlotCell& value, std::int64_t index) {
  if (std::holds_alternative<std::monostate>(value)) return;
  PLUSS_CHECK(slot_value_scalar_like(value),
              "Slot: cell " + std::to_string(index) + " must contain exactly one value");
}

SlotProfile analyze_slot(const std::vector<detail::SlotCell>& values) {
  if (values.empty()) {
    return SlotProfile{.kind = CellKind::Empty, .has_null = false, .stream_compatible = true};
  }

  std::optional<CellKind> seen_kind;
  std::optional<pluss::codem::ScalarType> series_dtype;
  bool has_null = false;
  bool scalar_like = true;
  bool one_dtype = true;  // number cells of differing dtypes are one kind but not one Stream

  for (const auto& value : values) {
    const auto value_kind = slot_kind_of_value(value);
    if (value_kind == CellKind::Null) {
      has_null = true;
      continue;
    }
    if (!seen_kind.has_value()) {
      seen_kind = value_kind;
    } else if (*seen_kind != value_kind) {
      return SlotProfile{.kind = CellKind::Mixed, .has_null = has_null, .stream_compatible = false};
    }

    scalar_like = scalar_like && slot_value_scalar_like(value);
    if (value_kind == CellKind::Series) {
      const auto& s = std::get<pluss::Series>(value);
      if (!series_dtype.has_value()) {
        series_dtype = s.scalar_type();
      } else if (*series_dtype != s.scalar_type()) {
        one_dtype = false;  // keep scanning: a later cell of another kind still makes the slot Mixed
      }
    }
  }

  if (!seen_kind.has_value()) {
    return SlotProfile{.kind = CellKind::Null, .has_null = true, .stream_compatible = false};
  }

  return SlotProfile{
      .kind = *seen_kind,
      .has_null = has_null,
      .stream_compatible = scalar_like && one_dtype};  // nulls are a Stream's validity mask
}

// The payload a cell state names; Empty and Null name none.
std::optional<SlotKind> slot_payload(CellKind kind) {
  switch (kind) {
    case CellKind::Series: return SlotKind::Series;
    case CellKind::Note: return SlotKind::Note;
    case CellKind::Timeline: return SlotKind::Timeline;
    case CellKind::Duration: return SlotKind::Duration;
    case CellKind::Mixed: return SlotKind::Mixed;
    case CellKind::Empty:
    case CellKind::Null: return std::nullopt;
  }
  return std::nullopt;
}

std::string slot_payload_name(SlotKind kind) {
  switch (kind) {
    case SlotKind::Series: return "Series";
    case SlotKind::Note: return "Note";
    case SlotKind::Timeline: return "Timeline";
    case SlotKind::Duration: return "Duration";
    case SlotKind::Mixed: return "Mixed";
  }
  return "Mixed";
}

std::optional<SlotKind> slot_payload_of_shelf(const pluss::table::Shelf& shelf) {
  switch (shelf.kind()) {
    case pluss::table::ShelfKind::Series: return SlotKind::Series;
    case pluss::table::ShelfKind::Note: return SlotKind::Note;
    case pluss::table::ShelfKind::Timeline: return SlotKind::Timeline;
    case pluss::table::ShelfKind::Duration: return SlotKind::Duration;
  }
  return std::nullopt;
}

std::string slot_kind_name(CellKind kind) {
  switch (kind) {
    case CellKind::Empty: return "Empty";
    case CellKind::Null: return "Null";
    case CellKind::Series: return "Series";
    case CellKind::Note: return "Note";
    case CellKind::Timeline: return "Timeline";
    case CellKind::Duration: return "Duration";
    case CellKind::Mixed: return "Mixed";
  }
  return "Unknown";
}

CellKind slot_kind_from_stream_kind(pluss::kindle::StreamKind kind) {
  switch (kind) {
    case pluss::kindle::StreamKind::Series: return CellKind::Series;
    case pluss::kindle::StreamKind::Note: return CellKind::Note;
    case pluss::kindle::StreamKind::Timeline: return CellKind::Timeline;
    case pluss::kindle::StreamKind::Duration: return CellKind::Duration;
  }
  return CellKind::Mixed;
}

std::pair<std::int64_t, std::int64_t> normalize_slice(std::int64_t start, std::int64_t stop, std::int64_t size) {
  std::int64_t s = start < 0 ? start + size : start;
  std::int64_t e = stop < 0 ? stop + size : stop;
  s = std::clamp<std::int64_t>(s, 0, size);
  e = std::clamp<std::int64_t>(e, 0, size);
  if (e < s) e = s;
  return {s, e};
}

std::string json_escape(std::string_view in) {
  std::string out;
  out.reserve(in.size() + 8);
  for (char c : in) {
    switch (c) {
      case '\\': out += "\\\\"; break;
      case '"': out += "\\\""; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default: out.push_back(c); break;
    }
  }
  return out;
}

std::string value_to_json(const detail::SlotCell& value) {
  return std::visit(
      [](const auto& v) -> std::string {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) return "null";
        if constexpr (std::is_same_v<T, pluss::Series>) return pluss::tils::OutputEngine::format("\"Series[{}]\"", v.dtype().name);
        if constexpr (std::is_same_v<T, pluss::Note>) return pluss::tils::OutputEngine::format("\"Note[numel={}]\"", v.numel());
        if constexpr (std::is_same_v<T, pluss::Timeline>) return pluss::tils::OutputEngine::format("\"Timeline[numel={}]\"", v.numel());
        if constexpr (std::is_same_v<T, pluss::Duration>) return pluss::tils::OutputEngine::format("\"Duration[numel={}]\"", v.numel());
        return "\"unknown\"";
      },
      value);
}

std::string value_type_name(const detail::SlotCell& value) {
  return std::visit(
      [](const auto& v) -> std::string {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) return "null";
        if constexpr (std::is_same_v<T, pluss::Series>) return "Series";
        if constexpr (std::is_same_v<T, pluss::Note>) return "Note";
        if constexpr (std::is_same_v<T, pluss::Timeline>) return "Timeline";
        if constexpr (std::is_same_v<T, pluss::Duration>) return "Duration";
        return "unknown";
      },
      value);
}

detail::SlotCell bool_slot_value(bool value) {
  static const pluss::Series* false_scalar = [] {
    auto s = pluss::series::zeros({1}, pluss::codem::ScalarType::Bool);
    reinterpret_cast<bool*>(s.raw_data())[0] = false;
    return new pluss::Series(std::move(s));
  }();
  static const pluss::Series* true_scalar = [] {
    auto s = pluss::series::zeros({1}, pluss::codem::ScalarType::Bool);
    reinterpret_cast<bool*>(s.raw_data())[0] = true;
    return new pluss::Series(std::move(s));
  }();
  return value ? *true_scalar : *false_scalar;
}

pluss::Series validity_mask_from_valid(const std::vector<bool>& valid) {
  const auto n = static_cast<std::int64_t>(valid.size());
  auto mask = pluss::series::zeros({n}, pluss::codem::ScalarType::Bool);
  auto* out = reinterpret_cast<bool*>(mask.raw_data());
  for (std::int64_t i = 0; i < n; ++i) out[i] = valid[static_cast<std::size_t>(i)];
  return mask;
}

pluss::table::Shelf slot_family_shelf(const Slot& slot,
                                     CellKind required_kind,
                                     std::string_view where);

pluss::table::Shelf slot_family_shelf_raw(const Slot& slot,
                                         CellKind required_kind,
                                         std::string_view where) {
  PLUSS_CHECK(slot.defined(), "Slot: undefined handle");
  PLUSS_CHECK(required_kind == CellKind::Series ||
                  required_kind == CellKind::Note ||
                  required_kind == CellKind::Timeline ||
                  required_kind == CellKind::Duration,
              "Slot accessor: unsupported required family");
  PLUSS_CHECK(detail::slot_state(slot) == required_kind,
              std::string(where) + ": slot kind must be " + slot_kind_name(required_kind));

  const auto n = slot.size();
  std::vector<bool> valid(static_cast<std::size_t>(n), true);
  bool has_null = false;

  switch (required_kind) {
    case CellKind::Series: {
      const auto first_it = std::find_if(detail::slot_cells(slot).begin(), detail::slot_cells(slot).end(), [](const auto& value) {
        return std::holds_alternative<pluss::Series>(value);
      });
      PLUSS_CHECK(first_it != detail::slot_cells(slot).end(),
                  std::string(where) + ": Series slot has no concrete Series values");
      const auto& first = std::get<pluss::Series>(*first_it);
      const auto dtype = first.scalar_type();
      const auto width = pluss::codem::dtype_of(dtype).itemsize;
      auto out = pluss::series::zeros({n}, dtype);
      auto* destination = out.raw_data();
      for (std::int64_t i = 0; i < n; ++i) {
        const auto& value = detail::slot_at(slot, i);
        if (std::holds_alternative<std::monostate>(value)) {
          has_null = true;
          valid[static_cast<std::size_t>(i)] = false;
          continue;
        }
        const auto& s = std::get<pluss::Series>(value);
        PLUSS_CHECK(s.numel() == 1, std::string(where) + ": Series values must be scalar-like");
        PLUSS_CHECK(s.scalar_type() == dtype,
                    std::string(where) + ": numeric cells must share one dtype");
        const auto cpu = s.to(pluss::codem::Platform::CPU).contiguous();
        std::memcpy(destination + static_cast<std::size_t>(i) * width, cpu.raw_data(), width);
      }
      return pluss::table::Shelf(
          out,
          has_null ? std::optional<pluss::Series>(validity_mask_from_valid(valid)) : std::nullopt);
    }
    case CellKind::Note: {
      std::vector<std::string> out(static_cast<std::size_t>(n));
      for (std::int64_t i = 0; i < n; ++i) {
        const auto& value = detail::slot_at(slot, i);
        if (std::holds_alternative<std::monostate>(value)) {
          has_null = true;
          valid[static_cast<std::size_t>(i)] = false;
          continue;
        }
        const auto& note = std::get<pluss::Note>(value);
        PLUSS_CHECK(note.numel() == 1, std::string(where) + ": Note values must be scalar-like");
        out[static_cast<std::size_t>(i)] = std::string(note.at(0));
      }
      return pluss::table::Shelf(
          pluss::make_note(out),
          has_null ? std::optional<pluss::Series>(validity_mask_from_valid(valid)) : std::nullopt);
    }
    case CellKind::Timeline: {
      std::vector<std::int64_t> ticks(static_cast<std::size_t>(n), 0);
      std::optional<std::string> tz_name;
      for (std::int64_t i = 0; i < n; ++i) {
        const auto& value = detail::slot_at(slot, i);
        if (std::holds_alternative<std::monostate>(value)) {
          has_null = true;
          valid[static_cast<std::size_t>(i)] = false;
          continue;
        }
        const auto& ts = std::get<pluss::Timeline>(value);
        PLUSS_CHECK(ts.numel() == 1, std::string(where) + ": Timeline values must be scalar-like");
        ticks[static_cast<std::size_t>(i)] = ts.ticks()[0];
        std::string value_tz(ts.tz());
        if (!tz_name.has_value()) {
          tz_name = std::move(value_tz);
        } else {
          PLUSS_CHECK(*tz_name == value_tz,
                      std::string(where) + ": Timeline slot values carry mismatched timezones ('" +
                          *tz_name + "' vs '" + value_tz +
                          "'); a Stream's Timeline column has one shared tz, so relabel with tz() "
                          "(or localize()) to a common zone before combining");
        }
      }
      // A kindle::Stream's Timeline column carries exactly one shared tz label
      // (mirroring Shelf/DataFrame). An all-null slot has nothing to derive a
      // tz from, so it falls back to "UTC" -- same default every other
      // tz-less Timeline factory in this codebase already uses.
      return pluss::table::Shelf(
          pluss::timeline::from_epoch(ticks, {n}, tz_name.value_or("UTC")),
          has_null ? std::optional<pluss::Series>(validity_mask_from_valid(valid)) : std::nullopt);
    }
    case CellKind::Duration: {
      std::vector<std::int64_t> nanos(static_cast<std::size_t>(n), 0);
      for (std::int64_t i = 0; i < n; ++i) {
        const auto& value = detail::slot_at(slot, i);
        if (std::holds_alternative<std::monostate>(value)) {
          has_null = true;
          valid[static_cast<std::size_t>(i)] = false;
          continue;
        }
        const auto& duration = std::get<pluss::Duration>(value);
        PLUSS_CHECK(duration.numel() == 1,
                    std::string(where) + ": Duration values must be scalar-like");
        nanos[static_cast<std::size_t>(i)] = duration.host()[0];
      }
      return pluss::table::Shelf(
          pluss::duration::nanos(nanos, {n}),
          has_null ? std::optional<pluss::Series>(validity_mask_from_valid(valid)) : std::nullopt);
    }
    case CellKind::Empty:
    case CellKind::Null:
    case CellKind::Mixed:
      break;
  }
  PLUSS_FAIL("Slot accessor: unsupported slot family");
}

pluss::table::Shelf slot_numeric_shelf(const Slot& slot, std::string_view where) {
  PLUSS_CHECK(slot.defined(), "Slot: undefined handle");
  // An empty or all-null Slot has no kind conflict: it reduces and transforms like
  // an empty or all-null Float64 Shelf, so it follows Shelf's rules (and errors).
  if (detail::slot_state(slot) == CellKind::Null || detail::slot_state(slot) == CellKind::Empty) {
    const auto n = slot.size();
    return pluss::table::Shelf(pluss::series::zeros({n}, pluss::codem::ScalarType::Float64),
                               pluss::series::zeros({n}, pluss::codem::ScalarType::Bool));
  }
  PLUSS_CHECK(detail::slot_state(slot) == CellKind::Series,
              std::string(where) + ": every non-null cell must be numeric Series "
              "(pass pluss::scribble::Policy::series_only to use only the number cells of a mixed Slot)");
  return slot_family_shelf(slot, CellKind::Series, where);
}

pluss::table::Shelf shelf_from_slot_value(const detail::SlotCell& value) {
  return std::visit(
      [](const auto& v) -> pluss::table::Shelf {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
          PLUSS_FAIL("Slot: null value has no Shelf payload");
        } else if constexpr (std::is_same_v<T, pluss::Series>) {
          return pluss::table::Shelf(v);
        } else if constexpr (std::is_same_v<T, pluss::Note>) {
          PLUSS_CHECK(v.numel() == 1, "Slot: Note value must be scalar-like for Shelf delegation");
          return pluss::table::Shelf(pluss::make_note(std::vector<std::string>{std::string(v.at(0))}));
        } else if constexpr (std::is_same_v<T, pluss::Timeline>) {
          PLUSS_CHECK(v.numel() == 1, "Slot: Timeline value must be scalar-like for Shelf delegation");
          const auto ticks = v.ticks();
          return pluss::table::Shelf(pluss::timeline::from_epoch(
              std::vector<std::int64_t>{ticks[0]},
              std::vector<std::int64_t>{1}));
        } else if constexpr (std::is_same_v<T, pluss::Duration>) {
          PLUSS_CHECK(v.numel() == 1, "Slot: Duration value must be scalar-like for Shelf delegation");
          return pluss::table::Shelf(pluss::duration::nanos(
              std::vector<std::int64_t>{v.host()[0]}));
        }
      },
      value);
}

detail::SlotCell slot_value_from_shelf_payload(const pluss::table::Shelf& shelf) {
  switch (shelf.kind()) {
    case pluss::table::ShelfKind::Series:
      return shelf.as_series();
    case pluss::table::ShelfKind::Note:
      return shelf.as_note();
    case pluss::table::ShelfKind::Timeline:
      return shelf.as_timeline();
    case pluss::table::ShelfKind::Duration:
      return shelf.as_duration();
  }
  return std::monostate{};
}

Slot slot_from_numeric_shelf_raw(const pluss::table::Shelf& shelf) {
  PLUSS_CHECK(shelf.kind() == pluss::table::ShelfKind::Series,
              "Slot: numeric Shelf result must contain Series values");
  const auto series = shelf.as_series().to(pluss::codem::Platform::CPU).contiguous();
  const auto n = shelf.size();
  const auto valid = pluss::table::detail::has_mask(shelf) ? pluss::table::detail::validity_mask(shelf)->host<bool>() : std::vector<bool>{};
  std::vector<detail::SlotCell> cells;
  cells.reserve(static_cast<std::size_t>(n));
  const auto dtype = series.scalar_type();
  const auto width = pluss::codem::dtype_of(dtype).itemsize;
  const auto* source = series.raw_data();
  for (std::int64_t i = 0; i < n; ++i) {
    if (pluss::table::detail::has_mask(shelf) && !valid[static_cast<std::size_t>(i)]) {
      cells.emplace_back(std::monostate{});
    } else {
      auto scalar = pluss::series::zeros({1}, dtype);
      std::memcpy(scalar.raw_data(), source + static_cast<std::size_t>(i) * width, width);
      cells.emplace_back(std::move(scalar));
    }
  }
  return detail::make_slot(std::move(cells));
}

Slot slot_from_shelf_raw(const pluss::table::Shelf& shelf) {
  PLUSS_CHECK(shelf.defined(), "Slot: cannot convert an undefined Shelf");
  if (shelf.kind() == pluss::table::ShelfKind::Series) {
    return slot_from_numeric_shelf_raw(shelf);
  }

  const auto n = shelf.size();
  const auto* mask = pluss::table::detail::has_mask(shelf)
                         ? &*pluss::table::detail::validity_mask(shelf)
                         : nullptr;
  const auto valid = mask != nullptr ? mask->host<bool>() : std::vector<bool>{};
  std::vector<detail::SlotCell> cells;
  cells.reserve(static_cast<std::size_t>(n));
  switch (shelf.kind()) {
    case pluss::table::ShelfKind::Note: {
      const auto note = shelf.as_note();
      for (std::int64_t i = 0; i < n; ++i) {
        if (mask != nullptr && !valid[static_cast<std::size_t>(i)]) {
          cells.emplace_back(std::monostate{});
        } else {
          cells.emplace_back(pluss::make_note(std::vector<std::string>{std::string(note.at(i))}));
        }
      }
      break;
    }
    case pluss::table::ShelfKind::Timeline: {
      const auto timeline = shelf.as_timeline();
      const auto ticks = timeline.ticks();
      const auto zone = std::string(timeline.tz());
      for (std::int64_t i = 0; i < n; ++i) {
        if (mask != nullptr && !valid[static_cast<std::size_t>(i)]) {
          cells.emplace_back(std::monostate{});
        } else {
          cells.emplace_back(pluss::timeline::from_epoch(
              std::vector<std::int64_t>{ticks[static_cast<std::size_t>(i)]}, {1}, zone));
        }
      }
      break;
    }
    case pluss::table::ShelfKind::Duration: {
      const auto nanos = shelf.as_duration().host();
      for (std::int64_t i = 0; i < n; ++i) {
        if (mask != nullptr && !valid[static_cast<std::size_t>(i)]) {
          cells.emplace_back(std::monostate{});
        } else {
          cells.emplace_back(pluss::duration::nanos(
              std::vector<std::int64_t>{nanos[static_cast<std::size_t>(i)]}, {1}));
        }
      }
      break;
    }
    case pluss::table::ShelfKind::Series:
      break;
  }
  return detail::make_slot(std::move(cells));
}

pluss::table::Shelf cast_shelf(const pluss::table::Shelf& shelf,
                              pluss::table::ShelfCastTarget target,
                              const pluss::table::ShelfCastOptions& options) {
  switch (target) {
    case pluss::table::ShelfCastTarget::Series:
      return shelf.cast(options).series();
    case pluss::table::ShelfCastTarget::Note:
      return shelf.cast(options).note();
    case pluss::table::ShelfCastTarget::Timeline:
      return shelf.cast(options).timeline();
    case pluss::table::ShelfCastTarget::Duration:
      return shelf.cast(options).duration();
  }
  PLUSS_FAIL("Slot::cast: unsupported target kind");
}

std::string series_scalar_to_string(const pluss::Series& series) {
  PLUSS_CHECK(series.numel() == 1, "Slot::cast(Note): Series value must be scalar-like");
  switch (series.scalar_type()) {
    case pluss::codem::ScalarType::Bool:
      return series.host<bool>()[0] ? "true" : "false";
    case pluss::codem::ScalarType::Int64:
      return std::to_string(series.host<std::int64_t>()[0]);
    case pluss::codem::ScalarType::UInt64:
      return std::to_string(series.host<std::uint64_t>()[0]);
    case pluss::codem::ScalarType::Float32: {
      std::ostringstream os;
      os << series.to(pluss::codem::ScalarType::Float32).host<float>()[0];
      return os.str();
    }
    case pluss::codem::ScalarType::Float64: {
      std::ostringstream os;
      os << series.to(pluss::codem::ScalarType::Float64).host<double>()[0];
      return os.str();
    }
    default: {
      std::ostringstream os;
      os << series.to(pluss::codem::ScalarType::Float64).host<double>()[0];
      return os.str();
    }
  }
}

detail::SlotCell slot_value_to_note(const detail::SlotCell& value) {
  return std::visit(
      [](const auto& v) -> detail::SlotCell {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
          return std::monostate{};
        } else if constexpr (std::is_same_v<T, pluss::Series>) {
          return pluss::make_note(std::vector<std::string>{series_scalar_to_string(v)});
        } else if constexpr (std::is_same_v<T, pluss::Note>) {
          PLUSS_CHECK(v.numel() == 1, "Slot::cast(Note): Note value must be scalar-like");
          return pluss::make_note(std::vector<std::string>{std::string(v.at(0))});
        } else if constexpr (std::is_same_v<T, pluss::Timeline>) {
          PLUSS_CHECK(v.numel() == 1, "Slot::cast(Note): Timeline value must be scalar-like");
          const auto ticks = v.ticks();
          return pluss::make_note(std::vector<std::string>{std::to_string(ticks[0])});
        } else if constexpr (std::is_same_v<T, pluss::Duration>) {
          PLUSS_CHECK(v.numel() == 1, "Slot::cast(Note): Duration value must be scalar-like");
          return pluss::make_note(std::vector<std::string>{std::string(v.to_note_iso().scalar())});
        }
      },
      value);
}

bool slot_value_matches_target(const detail::SlotCell& value,
                               pluss::table::ShelfCastTarget target) {
  return std::visit(
      [&](const auto& v) -> bool {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
          return true;
        } else if constexpr (std::is_same_v<T, pluss::Series>) {
          return target == pluss::table::ShelfCastTarget::Series;
        } else if constexpr (std::is_same_v<T, pluss::Note>) {
          return target == pluss::table::ShelfCastTarget::Note;
        } else if constexpr (std::is_same_v<T, pluss::Timeline>) {
          return target == pluss::table::ShelfCastTarget::Timeline;
        } else if constexpr (std::is_same_v<T, pluss::Duration>) {
          return target == pluss::table::ShelfCastTarget::Duration;
        }
      },
      value);
}

detail::SlotCell scalar_fill_value_for_target(pluss::table::ShelfCastTarget target,
                                         double numeric,
                                         std::string_view text,
                                         const pluss::Timeline* timeline,
                                         const pluss::Duration* duration) {
  switch (target) {
    case pluss::table::ShelfCastTarget::Series:
      return pluss::make_series(numeric, pluss::codem::ScalarType::Float64);
    case pluss::table::ShelfCastTarget::Note:
      return pluss::make_note(text);
    case pluss::table::ShelfCastTarget::Timeline:
      PLUSS_CHECK(timeline != nullptr, "Slot::fillnull(Timeline): fill value missing");
      PLUSS_CHECK(timeline->numel() == 1, "Slot::fillnull(Timeline): fill value must be scalar-like");
      return slot_cell_rank1(*timeline);
    case pluss::table::ShelfCastTarget::Duration:
      PLUSS_CHECK(duration != nullptr, "Slot::fillnull(Duration): fill value missing");
      PLUSS_CHECK(duration->numel() == 1,
                  "Slot::fillnull(Duration): fill value must be scalar-like");
      return slot_cell_rank1(*duration);
  }
  PLUSS_FAIL("Slot::fillnull: unsupported target");
}

Slot fill_slot_nulls(const Slot& slot,
                     pluss::table::ShelfCastTarget target,
                     std::string_view where,
                     detail::SlotCell monostate_fill) {
  PLUSS_CHECK(slot.defined(), "Slot: undefined handle");
  std::vector<detail::SlotCell> out;
  out.reserve(detail::slot_cells(slot).size());
  for (const auto& value : detail::slot_cells(slot)) {
    if (!slot_value_matches_target(value, target)) {
      throw pluss::Error(std::string(where) + ": non-null Slot values must match fill payload type");
    }
    if (std::holds_alternative<std::monostate>(value)) {
      out.push_back(monostate_fill);
    } else {
      out.push_back(value);
    }
  }
  return detail::make_slot(std::move(out));
}

bool slot_value_invalid(const detail::SlotCell& value) {
  return std::visit(
      [](const auto& v) -> bool {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
          return true;
        } else if constexpr (std::is_same_v<T, pluss::Series>) {
          const auto dtype = v.scalar_type();
          if (dtype == pluss::codem::ScalarType::Float32) {
            const auto x = v.to(pluss::codem::ScalarType::Float32).template host<float>();
            return std::any_of(x.begin(), x.end(), [](float z) { return !std::isfinite(z); });
          }
          if (dtype == pluss::codem::ScalarType::Float64) {
            const auto x = v.to(pluss::codem::ScalarType::Float64).template host<double>();
            return std::any_of(x.begin(), x.end(), [](double z) { return !std::isfinite(z); });
          }
          return false;
        } else {
          try {
            return pluss::table::Shelf(v).invalid().any(false).to_int() != 0;
          } catch (const std::exception&) {
            return false;
          }
        }
      },
      value);
}

bool slot_value_isnull(const detail::SlotCell& value) {
  return std::visit(
      [](const auto& v) -> bool {
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) {
          return true;
        } else if constexpr (std::is_same_v<T, pluss::Series>) {
          // A Series carries no validity mask: only an empty slot is null. A NaN or +-inf inside it is a value
          // (see invalid() for "null or not finite").
          return false;
        } else {
          return false;
        }
      },
      value);
}


// Whether a Slot cell holds at least one NaN (or +-inf). Only a floating Series can; everything else holds none.
bool slot_value_has_nonfinite(const detail::SlotCell& value, pluss::table::nonfinite::Kind kind) {
  if (const auto* series = std::get_if<pluss::Series>(&value)) {
    if (!pluss::table::nonfinite::can_hold(*series) || series->numel() == 0) {
      return false;
    }
    const auto flags = pluss::table::nonfinite::flags(*series, kind, std::nullopt);
    return flags.any().template item<bool>();
  }
  return false;
}

// The cell with every NaN (or +-inf) inside it replaced by `fill`.
detail::SlotCell slot_value_fill_nonfinite(const detail::SlotCell& value, pluss::table::nonfinite::Kind kind, double fill) {
  if (const auto* series = std::get_if<pluss::Series>(&value)) {
    if (!pluss::table::nonfinite::can_hold(*series)) {
      return value;
    }
    const auto flags = pluss::table::nonfinite::flags(*series, kind, std::nullopt);
    return pluss::table::nonfinite::fill(*series, flags, fill);
  }
  return value;
}

} // namespace

namespace detail {
// A value buffer shared between packed Slots until one of them writes to it.
// Copying a PackedSlotData (copy-on-write Slots, write-back of a result) then
// copies only the cell references, not the values the result leaves alone.
template <typename T>
class SharedBuffer {
public:
  using value_type = typename T::value_type;
  SharedBuffer() : data_(std::make_shared<T>()) {}
  std::size_t size() const noexcept { return data_->size(); }
  bool empty() const noexcept { return data_->empty(); }
  const value_type& operator[](std::size_t i) const { return (*data_)[i]; }
  const value_type* data() const noexcept { return data_->data(); }
  auto end() { return mut().end(); }
  template <typename... A> void push_back(A&&... a) { mut().push_back(std::forward<A>(a)...); }
  template <typename... A> void emplace_back(A&&... a) { mut().emplace_back(std::forward<A>(a)...); }
  template <typename It, typename... A> void insert(It pos, A&&... a) { mut().insert(pos, std::forward<A>(a)...); }
  template <typename... A> void assign(A&&... a) { mut().assign(std::forward<A>(a)...); }
  void reserve(std::size_t n) { mut().reserve(n); }
  void take(T&& data) { data_ = std::make_shared<T>(std::move(data)); }

private:
  T& mut() {
    if (data_.use_count() > 1) data_ = std::make_shared<T>(*data_);
    return *data_;
  }
  std::shared_ptr<T> data_;
};

struct PackedSlotData {
  std::vector<std::uint64_t> refs;
  std::array<SharedBuffer<std::vector<std::byte>>, 17> numeric;
  SharedBuffer<std::vector<std::string>> text;
  SharedBuffer<std::vector<std::pair<std::int64_t, std::string>>> timestamps;
  SharedBuffer<std::vector<std::int64_t>> durations;
  SharedBuffer<std::vector<detail::SlotCell>> fallback;
};

class SlotImpl final : public pluss::msharp::RefCounted {
public:
  SlotImpl() = default;
  explicit SlotImpl(const SlotImpl& other)
      : packed_((other.ensure_packed(), other.packed_) ? std::make_unique<PackedSlotData>(*other.packed_) : nullptr),
        values_cache_(other.values_cache_),
        profile_cache_(other.profile_cache_),
        declared_(other.declared_) {}
  explicit SlotImpl(std::vector<detail::SlotCell> values) {
    for (std::size_t i = 0; i < values.size(); ++i) {
      validate_slot_cell(values[i], static_cast<std::int64_t>(i));
    }
    profile_cache_ = analyze_slot(values);
    if (values.size() < 32) {
      values_cache_ = std::move(values);
    } else {
      packed_ = std::make_unique<PackedSlotData>();
      packed_->refs.reserve(values.size());
      for (auto& cell : values) pack(std::move(cell));
    }
  }

  explicit SlotImpl(detail::PackedSlotSnapshot snapshot) {
    packed_ = std::make_unique<PackedSlotData>();
    packed_->refs = std::move(snapshot.refs);
    for (std::size_t i = 0; i < snapshot.numeric.size(); ++i)
      packed_->numeric[i].take(std::move(snapshot.numeric[i]));
    packed_->text.take(std::move(snapshot.text));
    packed_->timestamps.take(std::move(snapshot.timestamps));
    packed_->durations.take(std::move(snapshot.durations));
    packed_->fallback.take(std::move(snapshot.fallback));
    for (const auto ref : packed_->refs) {
      const auto tag = static_cast<std::uint8_t>(ref >> 56);
      const auto offset = static_cast<std::size_t>(ref & kOffsetMask);
      if (tag < 17) {
        const auto width = pluss::codem::dtype_of(static_cast<pluss::codem::ScalarType>(tag)).itemsize;
        PLUSS_CHECK(offset < packed_->numeric[tag].size() / width, "Slot: invalid packed numeric offset");
      } else if (tag == 17) {
        PLUSS_CHECK(offset < packed_->text.size(), "Slot: invalid packed text offset");
      } else if (tag == 18) {
        PLUSS_CHECK(offset < packed_->timestamps.size(), "Slot: invalid packed timeline offset");
      } else if (tag == 19) {
        PLUSS_CHECK(offset < packed_->durations.size(), "Slot: invalid packed duration offset");
      } else if (tag == kNullTag) {
        continue;
      } else if (tag == 21) {
        PLUSS_CHECK(offset < packed_->fallback.size(), "Slot: invalid packed fallback offset");
        validate_slot_cell(packed_->fallback[offset], static_cast<std::int64_t>(offset));
      } else {
        PLUSS_FAIL("Slot: invalid packed kind tag");
      }
    }
    refresh_profile();
  }

  detail::PackedSlotView packed_view() const {
    ensure_packed();
    detail::PackedSlotView view{.refs = packed_->refs};
    for (std::size_t i = 0; i < view.numeric.size(); ++i)
      view.numeric[i] = {packed_->numeric[i].data(), packed_->numeric[i].size()};
    view.text = {packed_->text.data(), packed_->text.size()};
    view.timestamps = {packed_->timestamps.data(), packed_->timestamps.size()};
    view.durations = {packed_->durations.data(), packed_->durations.size()};
    view.fallback = {packed_->fallback.data(), packed_->fallback.size()};
    return view;
  }

  explicit SlotImpl(const pluss::table::Shelf& shelf) {
    const auto n = shelf.size();
    PLUSS_CHECK(n >= 32, "Slot: packed Shelf construction needs at least 32 cells");
    const auto has_mask = pluss::table::detail::has_mask(shelf);
    bool has_null = false;
    bool all_null = false;
    if (has_mask) {
      const auto& mask = *pluss::table::detail::validity_mask(shelf);
      has_null = !mask.all().item<bool>();
      all_null = has_null && !mask.any().item<bool>();
    }
    const auto slot_kind = [&] {
      switch (shelf.kind()) {
        case pluss::table::ShelfKind::Series: return CellKind::Series;
        case pluss::table::ShelfKind::Note: return CellKind::Note;
        case pluss::table::ShelfKind::Timeline: return CellKind::Timeline;
        case pluss::table::ShelfKind::Duration: return CellKind::Duration;
      }
      PLUSS_FAIL("Slot: unsupported Shelf kind");
    }();
    profile_cache_ = SlotProfile{
        .kind = all_null ? CellKind::Null : slot_kind,
        .has_null = has_null,
        .stream_compatible = !all_null};
    // A plain CPU column already is the Shelf view of this Slot. Keep it and
    // pack the per-cell buffers only when a cell-level operation needs them,
    // so a Shelf result becomes a Slot without copying it.
    // A Slot has no case labels or name, so they are dropped from the kept
    // view (the payload and validity are shared, not copied).
    if (profile_cache_->kind != CellKind::Null &&
        (shelf.kind() != pluss::table::ShelfKind::Series ||
         shelf.as_series().platform() == pluss::codem::Platform::CPU)) {
      auto view = pluss::table::detail::has_labels(shelf) ? pluss::table::detail::clear_labels(shelf) : shelf;
      if (view.named()) view = view.unname();
      shelf_cache_ = std::move(view);
      return;
    }
    pack_shelf(shelf);
  }

  // Pack the cells of `shelf` into the tag/offset buffers.
  void pack_shelf(const pluss::table::Shelf& shelf) const {
    const auto n = shelf.size();
    const auto has_mask = pluss::table::detail::has_mask(shelf);
    const auto valid = has_mask
        ? pluss::table::detail::validity_mask(shelf)->host<bool>()
        : std::vector<bool>{};
    packed_ = std::make_unique<PackedSlotData>();
    packed_->refs.reserve(static_cast<std::size_t>(n));
    constexpr auto offset_mask = (std::uint64_t{1} << 56) - 1;
    auto add_ref = [&](std::uint8_t tag, std::size_t offset) {
      PLUSS_CHECK(offset <= offset_mask, "Slot: too many packed values");
      packed_->refs.push_back((static_cast<std::uint64_t>(tag) << 56) | offset);
    };
    auto is_null = [&](std::int64_t i) {
      return has_mask && !valid[static_cast<std::size_t>(i)];
    };
    switch (shelf.kind()) {
      case pluss::table::ShelfKind::Series: {
        const auto series = shelf.as_series().to(pluss::codem::Platform::CPU).contiguous();
        const auto tag = static_cast<std::uint8_t>(series.scalar_type());
        const auto width = pluss::codem::dtype_of(series.scalar_type()).itemsize;
        const auto* source = reinterpret_cast<const std::byte*>(series.raw_data());
        auto& bytes = packed_->numeric[tag];
        bytes.assign(source, source + static_cast<std::size_t>(n) * width);
        for (std::int64_t i = 0; i < n; ++i)
          add_ref(is_null(i) ? 20 : tag, static_cast<std::size_t>(i));
        break;
      }
      case pluss::table::ShelfKind::Note: {
        const auto note = shelf.as_note();
        for (std::int64_t i = 0; i < n; ++i) {
          if (is_null(i)) add_ref(20, 0);
          else {
            add_ref(17, packed_->text.size());
            packed_->text.emplace_back(note.at(i));
          }
        }
        break;
      }
      case pluss::table::ShelfKind::Timeline: {
        const auto timeline = shelf.as_timeline();
        const auto ticks = timeline.ticks();
        const auto zone = std::string(timeline.tz());
        for (std::int64_t i = 0; i < n; ++i) {
          if (is_null(i)) add_ref(20, 0);
          else {
            add_ref(18, packed_->timestamps.size());
            packed_->timestamps.emplace_back(ticks[static_cast<std::size_t>(i)], zone);
          }
        }
        break;
      }
      case pluss::table::ShelfKind::Duration: {
        const auto nanos = shelf.as_duration().host();
        for (std::int64_t i = 0; i < n; ++i) {
          if (is_null(i)) add_ref(20, 0);
          else {
            add_ref(19, packed_->durations.size());
            packed_->durations.push_back(nanos[static_cast<std::size_t>(i)]);
          }
        }
        break;
      }
    }
  }

  // A Slot built from a plain Shelf keeps only that Shelf until a cell-level
  // operation needs the packed buffers.
  bool pending() const noexcept { return !values_cache_.has_value() && !packed_ && shelf_cache_.has_value(); }
  void ensure_packed() const {
    if (pending()) pack_shelf(*shelf_cache_);
  }

  std::size_t size() const {
    if (values_cache_.has_value()) return values_cache_->size();
    if (!packed_) return static_cast<std::size_t>(shelf_cache_->size());
    return packed_->refs.size();
  }

  const detail::SlotCell& at(std::size_t index) const {
    if (values_cache_.has_value()) return (*values_cache_)[index];
    ensure_packed();
    auto found = scalar_cache_.find(index);
    if (found != scalar_cache_.end()) return found->second;
    return scalar_cache_.emplace(index, materialize(index)).first->second;
  }

  const std::vector<detail::SlotCell>& values() const {
    if (!values_cache_.has_value()) {
      ensure_packed();
      std::vector<detail::SlotCell> out;
      out.reserve(packed_->refs.size());
      for (std::size_t i = 0; i < packed_->refs.size(); ++i) {
        const auto found = scalar_cache_.find(i);
        out.push_back(found == scalar_cache_.end() ? materialize(i) : found->second);
      }
      values_cache_ = std::move(out);
      packed_.reset();
    }
    return *values_cache_;
  }

  void push(detail::SlotCell value) {
    ensure_packed();
    shelf_cache_.reset();
    kind_part_cache_ = {};
    const auto added_kind = slot_kind_of_value(value);
    if (!profile_cache_.has_value()) profile_cache_ = analyze_slot(values());
    auto profile = *profile_cache_;
    if (profile.kind == CellKind::Empty) {
      profile.kind = added_kind;
      profile.has_null = added_kind == CellKind::Null;
      profile.stream_compatible = added_kind != CellKind::Null;
    } else if (added_kind == CellKind::Null) {
      profile.has_null = true;  // a missing value: the slot keeps its kind and stays a Stream
    } else if (profile.kind == CellKind::Null) {
      profile.kind = added_kind;  // the first value among nulls decides the kind
      profile.stream_compatible = true;
    } else if (profile.kind != added_kind) {
      profile.kind = CellKind::Mixed;
      profile.stream_compatible = false;
    } else if (added_kind == CellKind::Series && profile.stream_compatible) {
      // The dtype of the slot's first value (cells before it may be null).
      const auto dtype = std::get<pluss::Series>(value).scalar_type();
      if (packed_) {
        for (const auto ref : packed_->refs) {
          const auto tag = static_cast<std::uint8_t>(ref >> 56);
          if (tag == kNullTag) continue;
          profile.stream_compatible = tag == static_cast<std::uint8_t>(dtype);
          break;
        }
      } else {
        for (const auto& cell : *values_cache_) {
          if (const auto* first = std::get_if<pluss::Series>(&cell)) {
            profile.stream_compatible = first->scalar_type() == dtype;
            break;
          }
        }
      }
    }
    if (packed_) {
      pack(std::move(value));
    } else {
      values_cache_->push_back(std::move(value));
    }
    profile_cache_ = profile;
  }

private:
  detail::SlotCell materialize(std::size_t index) const {
    const auto ref = packed_->refs[index];
    const auto tag = static_cast<std::uint8_t>(ref >> 56);
    const auto offset = static_cast<std::size_t>(ref & ((std::uint64_t{1} << 56) - 1));
    detail::SlotCell cell;
    if (tag < 17) {
      const auto dtype = static_cast<pluss::codem::ScalarType>(tag);
      const auto width = pluss::codem::dtype_of(dtype).itemsize;
      auto scalar = pluss::series::zeros({1}, dtype);
      std::memcpy(scalar.raw_data(), packed_->numeric[tag].data() + offset * width, width);
      cell = std::move(scalar);
    } else if (tag == 17) {
      cell = pluss::make_note(std::vector<std::string>{packed_->text[offset]});
    } else if (tag == 18) {
      const auto& stamp = packed_->timestamps[offset];
      cell = pluss::timeline::from_epoch({stamp.first}, {1}, stamp.second);
    } else if (tag == 19) {
      cell = pluss::duration::nanos({packed_->durations[offset]}, {1});
    } else if (tag == 21) {
      cell = packed_->fallback[offset];
    }
    return cell;
  }

public:
  std::optional<pluss::table::Shelf> compact_shelf() const {
    const auto one_kind = profile_cache_.has_value() &&
        (profile_cache_->kind == CellKind::Series || profile_cache_->kind == CellKind::Note ||
         profile_cache_->kind == CellKind::Timeline || profile_cache_->kind == CellKind::Duration);
    if (!one_kind) return std::nullopt;
    if (shelf_cache_.has_value() && !values_cache_.has_value()) return shelf_cache_;
    auto built = build_compact_shelf();
    if (built.has_value()) shelf_cache_ = built;
    return built;
  }

  std::optional<pluss::table::Shelf> build_compact_shelf() const {
    if (values_cache_.has_value() || !packed_ || !packed_->fallback.empty() ||
        !profile_cache_.has_value()) return std::nullopt;
    const auto kind = profile_cache_->kind;
    if (kind != CellKind::Series && kind != CellKind::Note &&
        kind != CellKind::Timeline && kind != CellKind::Duration) return std::nullopt;
    const auto n = static_cast<std::int64_t>(packed_->refs.size());
    std::vector<bool> valid(packed_->refs.size(), true);
    bool has_null = false;
    for (std::size_t i = 0; i < packed_->refs.size(); ++i) {
      if (static_cast<std::uint8_t>(packed_->refs[i] >> 56) == 20) {
        valid[i] = false;
        has_null = true;
      }
    }
    const auto mask = has_null ? std::optional<pluss::Series>(validity_mask_from_valid(valid)) : std::nullopt;
    if (kind == CellKind::Series) {
      std::optional<std::uint8_t> dtype_tag;
      for (const auto ref : packed_->refs) {
        const auto tag = static_cast<std::uint8_t>(ref >> 56);
        if (tag == 20) continue;
        if (tag >= 17 || (dtype_tag.has_value() && *dtype_tag != tag)) return std::nullopt;
        dtype_tag = tag;
      }
      if (!dtype_tag.has_value()) return std::nullopt;
      const auto dtype = static_cast<pluss::codem::ScalarType>(*dtype_tag);
      const auto width = pluss::codem::dtype_of(dtype).itemsize;
      auto out = pluss::series::zeros({n}, dtype);
      auto* dst = out.raw_data();
      for (std::size_t i = 0; i < packed_->refs.size(); ++i) {
        if (!valid[i]) continue;
        const auto offset = static_cast<std::size_t>(packed_->refs[i] & ((std::uint64_t{1} << 56) - 1));
        std::memcpy(dst + i * width, packed_->numeric[*dtype_tag].data() + offset * width, width);
      }
      return pluss::table::Shelf(out, mask);
    }
    if (kind == CellKind::Note) {
      std::vector<std::string> out(packed_->refs.size());
      for (std::size_t i = 0; i < packed_->refs.size(); ++i) {
        if (!valid[i]) continue;
        if (static_cast<std::uint8_t>(packed_->refs[i] >> 56) != 17) return std::nullopt;
        out[i] = packed_->text[static_cast<std::size_t>(packed_->refs[i] & ((std::uint64_t{1} << 56) - 1))];
      }
      return pluss::table::Shelf(pluss::make_note(out), mask);
    }
    if (kind == CellKind::Timeline) {
      std::vector<std::int64_t> ticks(packed_->refs.size(), 0);
      std::optional<std::string> zone;
      for (std::size_t i = 0; i < packed_->refs.size(); ++i) {
        if (!valid[i]) continue;
        if (static_cast<std::uint8_t>(packed_->refs[i] >> 56) != 18) return std::nullopt;
        const auto& stamp = packed_->timestamps[static_cast<std::size_t>(packed_->refs[i] & ((std::uint64_t{1} << 56) - 1))];
        if (zone.has_value() && *zone != stamp.second) return std::nullopt;
        zone = stamp.second;
        ticks[i] = stamp.first;
      }
      return pluss::table::Shelf(pluss::timeline::from_epoch(ticks, {n}, zone.value_or("UTC")), mask);
    }
    std::vector<std::int64_t> nanos(packed_->refs.size(), 0);
    for (std::size_t i = 0; i < packed_->refs.size(); ++i) {
      if (!valid[i]) continue;
      if (static_cast<std::uint8_t>(packed_->refs[i] >> 56) != 19) return std::nullopt;
      nanos[i] = packed_->durations[static_cast<std::size_t>(packed_->refs[i] & ((std::uint64_t{1} << 56) - 1))];
    }
    return pluss::table::Shelf(pluss::duration::nanos(nanos, {n}), mask);
  }

  // ---- Packed bookkeeping primitives (mixed-kind policy, take, concat). They
  // read and write the tag/offset buffers directly, so no cell is materialized
  // as a separate Pluss object.
  static constexpr std::uint64_t kOffsetMask = (std::uint64_t{1} << 56) - 1;
  static constexpr std::uint8_t kNullTag = 20;

  bool is_packed() const {
    ensure_packed();
    return !values_cache_.has_value() && packed_ != nullptr;
  }

  CellKind cell_kind(std::size_t i) const {
    if (!is_packed()) return slot_kind_of_value((*values_cache_)[i]);
    const auto ref = packed_->refs[i];
    const auto tag = static_cast<std::uint8_t>(ref >> 56);
    if (tag < 17) return CellKind::Series;
    switch (tag) {
      case 17: return CellKind::Note;
      case 18: return CellKind::Timeline;
      case 19: return CellKind::Duration;
      case kNullTag: return CellKind::Null;
      default: return slot_kind_of_value(packed_->fallback[static_cast<std::size_t>(ref & kOffsetMask)]);
    }
  }

  // Positions of the cells of `kind` and of the null cells, read from the tags.
  std::vector<std::int64_t> kind_positions(CellKind kind) const {
    ensure_packed();
    std::vector<std::int64_t> out;
    const auto n = size();
    out.reserve(n);
    if (!is_packed()) {
      for (std::size_t i = 0; i < n; ++i) {
        const auto k = slot_kind_of_value((*values_cache_)[i]);
        if (k == kind || k == CellKind::Null) out.push_back(static_cast<std::int64_t>(i));
      }
      return out;
    }
    const std::uint8_t want = kind == CellKind::Note ? 17 : kind == CellKind::Timeline ? 18 : 19;
    const auto* refs = packed_->refs.data();
    for (std::size_t i = 0; i < n; ++i) {
      const auto tag = static_cast<std::uint8_t>(refs[i] >> 56);
      const bool hit = tag == kNullTag ||
          (kind == CellKind::Series ? tag < 17 : tag == want) ||
          (tag == 21 && cell_kind(i) == kind);
      if (hit) out.push_back(static_cast<std::int64_t>(i));
    }
    return out;
  }

  // Per-kind split of a mixed Slot, kept until the Slot changes (push clears it).
  struct KindPartCache {
    std::vector<std::int64_t> positions;
    Slot part;
  };
  mutable std::array<std::shared_ptr<const KindPartCache>, 4> kind_part_cache_{};

  std::vector<CellKind> cell_kinds() const {
    ensure_packed();
    std::vector<CellKind> out(size());
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = cell_kind(i);
    return out;
  }

  static void copy_cell(const PackedSlotData& src, std::uint64_t ref, PackedSlotData& dst) {
    const auto tag = static_cast<std::uint8_t>(ref >> 56);
    const auto off = static_cast<std::size_t>(ref & kOffsetMask);
    const auto put = [&](std::uint8_t t, std::size_t o) {
      dst.refs.push_back((static_cast<std::uint64_t>(t) << 56) | o);
    };
    if (tag < 17) {
      const auto width = pluss::codem::dtype_of(static_cast<pluss::codem::ScalarType>(tag)).itemsize;
      auto& bytes = dst.numeric[tag];
      const auto o = bytes.size() / width;
      const auto* from = src.numeric[tag].data() + off * width;
      bytes.insert(bytes.end(), from, from + width);
      put(tag, o);
    } else if (tag == 17) {
      put(17, dst.text.size());
      dst.text.push_back(src.text[off]);
    } else if (tag == 18) {
      put(18, dst.timestamps.size());
      dst.timestamps.push_back(src.timestamps[off]);
    } else if (tag == 19) {
      put(19, dst.durations.size());
      dst.durations.push_back(src.durations[off]);
    } else if (tag == kNullTag) {
      put(kNullTag, 0);
    } else {
      put(21, dst.fallback.size());
      dst.fallback.push_back(src.fallback[off]);
    }
  }

  void refresh_profile() {
    const auto& refs = packed_->refs;
    if (refs.empty()) {
      profile_cache_ = SlotProfile{.kind = CellKind::Empty, .has_null = false, .stream_compatible = true};
      return;
    }
    // One pass over the tags: which tags occur (0-16 numeric dtypes, 17 text,
    // 18 time, 19 duration, 20 null, 21 other values).
    std::array<bool, 22> seen{};
    for (const auto ref : refs) seen[static_cast<std::uint8_t>(ref >> 56)] = true;
    const bool has_null = seen[kNullTag];
    std::optional<CellKind> kind;
    bool mixed = false;
    int numeric_tags = 0;
    const auto note = [&](CellKind k) {
      if (!kind) kind = k;
      else if (*kind != k) mixed = true;
    };
    for (std::uint8_t tag = 0; tag < 17; ++tag)
      if (seen[tag]) ++numeric_tags;
    if (numeric_tags > 0) note(CellKind::Series);
    if (seen[17]) note(CellKind::Note);
    if (seen[18]) note(CellKind::Timeline);
    if (seen[19]) note(CellKind::Duration);
    if (seen[21])
      for (const auto ref : refs)
        if (static_cast<std::uint8_t>(ref >> 56) == 21)
          note(slot_kind_of_value(packed_->fallback[static_cast<std::size_t>(ref & kOffsetMask)]));
    if (mixed) profile_cache_ = SlotProfile{.kind = CellKind::Mixed, .has_null = has_null, .stream_compatible = false};
    else if (!kind) profile_cache_ = SlotProfile{.kind = CellKind::Null, .has_null = true, .stream_compatible = false};
    else if (numeric_tags > 1) profile_cache_ = SlotProfile{.kind = CellKind::Series, .has_null = has_null, .stream_compatible = false};
    else profile_cache_ = SlotProfile{.kind = *kind, .has_null = has_null, .stream_compatible = true};
  }

  // A packed copy holding the given cells, in the given order.
  pluss::msharp::intrusive_ptr<SlotImpl> gather(std::span<const std::int64_t> positions) const {
    PLUSS_CHECK(is_packed(), "Slot: gather needs packed storage");
    auto out = pluss::msharp::make_intrusive<SlotImpl>();
    out->packed_ = std::make_unique<PackedSlotData>();
    out->packed_->refs.reserve(positions.size());
    for (const auto p : positions) {
      PLUSS_CHECK(p >= 0 && static_cast<std::size_t>(p) < packed_->refs.size(), "Slot: index out of bounds");
      copy_cell(*packed_, packed_->refs[static_cast<std::size_t>(p)], *out->packed_);
    }
    out->refresh_profile();
    return out;
  }

  static pluss::msharp::intrusive_ptr<SlotImpl> concat(const SlotImpl& a, const SlotImpl& b) {
    PLUSS_CHECK(a.is_packed() && b.is_packed(), "Slot: concat needs packed storage");
    auto out = pluss::msharp::make_intrusive<SlotImpl>();
    out->packed_ = std::make_unique<PackedSlotData>(*a.packed_);
    out->packed_->refs.reserve(a.packed_->refs.size() + b.packed_->refs.size());
    for (const auto ref : b.packed_->refs) copy_cell(*b.packed_, ref, *out->packed_);
    out->refresh_profile();
    return out;
  }

  // A Shelf of the given cells when they hold one kind (one dtype, one zone) or
  // null; otherwise nullopt.
  std::optional<pluss::table::Shelf> gather_shelf(std::span<const std::int64_t> positions) const {
    if (!is_packed() || !packed_->fallback.empty()) return std::nullopt;
    const auto n = static_cast<std::int64_t>(positions.size());
    std::optional<std::uint8_t> kind_tag;
    std::vector<bool> valid(positions.size(), true);
    bool has_null = false;
    for (std::size_t j = 0; j < positions.size(); ++j) {
      const auto tag = static_cast<std::uint8_t>(packed_->refs[static_cast<std::size_t>(positions[j])] >> 56);
      if (tag == kNullTag) {
        valid[j] = false;
        has_null = true;
        continue;
      }
      if (kind_tag && *kind_tag != tag) return std::nullopt;
      kind_tag = tag;
    }
    if (!kind_tag) return std::nullopt;
    const auto mask = has_null ? std::optional<pluss::Series>(validity_mask_from_valid(valid)) : std::nullopt;
    const auto off_of = [&](std::size_t j) {
      return static_cast<std::size_t>(packed_->refs[static_cast<std::size_t>(positions[j])] & kOffsetMask);
    };
    if (*kind_tag < 17) {
      const auto dtype = static_cast<pluss::codem::ScalarType>(*kind_tag);
      const auto width = pluss::codem::dtype_of(dtype).itemsize;
      auto out = pluss::series::zeros({n}, dtype);
      auto* dst = out.raw_data();
      const auto* src = packed_->numeric[*kind_tag].data();
      const auto copy = [&](auto word) {
        using W = decltype(word);
        auto* d = reinterpret_cast<W*>(dst);
        const auto* s = reinterpret_cast<const W*>(src);
        for (std::size_t j = 0; j < positions.size(); ++j)
          if (valid[j]) d[j] = s[off_of(j)];
      };
      if (width == 8) copy(std::uint64_t{});
      else if (width == 4) copy(std::uint32_t{});
      else if (width == 2) copy(std::uint16_t{});
      else if (width == 1) copy(std::uint8_t{});
      else
        for (std::size_t j = 0; j < positions.size(); ++j)
          if (valid[j]) std::memcpy(dst + j * width, src + off_of(j) * width, width);
      return pluss::table::Shelf(out, mask);
    }
    if (*kind_tag == 17) {
      std::vector<std::string> out(positions.size());
      for (std::size_t j = 0; j < positions.size(); ++j)
        if (valid[j]) out[j] = packed_->text[off_of(j)];
      return pluss::table::Shelf(pluss::make_note(out), mask);
    }
    if (*kind_tag == 18) {
      std::vector<std::int64_t> ticks(positions.size(), 0);
      std::optional<std::string> zone;
      for (std::size_t j = 0; j < positions.size(); ++j) {
        if (!valid[j]) continue;
        const auto& stamp = packed_->timestamps[off_of(j)];
        if (zone && *zone != stamp.second) return std::nullopt;
        zone = stamp.second;
        ticks[j] = stamp.first;
      }
      return pluss::table::Shelf(pluss::timeline::from_epoch(ticks, {n}, zone.value_or("UTC")), mask);
    }
    std::vector<std::int64_t> nanos(positions.size(), 0);
    for (std::size_t j = 0; j < positions.size(); ++j)
      if (valid[j]) nanos[j] = packed_->durations[off_of(j)];
    return pluss::table::Shelf(pluss::duration::nanos(nanos, {n}), mask);
  }

  // Write the cells of `result` (a one-kind Shelf) at `positions`. keep: on a
  // copy of this Slot; otherwise on `size` null cells.
  pluss::msharp::intrusive_ptr<SlotImpl> merge(std::span<const std::int64_t> positions,
                                               const pluss::table::Shelf& result, bool keep,
                                               std::size_t size) const {
    PLUSS_CHECK(static_cast<std::int64_t>(positions.size()) == result.size(),
                "Slot: merge result length differs from its positions");
    auto out = pluss::msharp::make_intrusive<SlotImpl>();
    if (keep) {
      PLUSS_CHECK(is_packed(), "Slot: merge needs packed storage");
      out->packed_ = std::make_unique<PackedSlotData>(*packed_);
    } else {
      out->packed_ = std::make_unique<PackedSlotData>();
      out->packed_->refs.assign(size, static_cast<std::uint64_t>(kNullTag) << 56);
    }
    auto& d = *out->packed_;
    const auto m = positions.size();
    const auto has_mask = pluss::table::detail::has_mask(result);
    const auto valid = has_mask ? pluss::table::detail::validity_mask(result)->host<bool>() : std::vector<bool>{};
    const auto ok = [&](std::size_t j) { return !has_mask || valid[j]; };
    const auto set = [&](std::size_t j, std::uint8_t tag, std::size_t offset) {
      d.refs[static_cast<std::size_t>(positions[j])] = (static_cast<std::uint64_t>(tag) << 56) | offset;
    };
    switch (result.kind()) {
      case pluss::table::ShelfKind::Series: {
        const auto series = result.as_series().to(pluss::codem::Platform::CPU).contiguous();
        const auto tag = static_cast<std::uint8_t>(series.scalar_type());
        const auto width = pluss::codem::dtype_of(series.scalar_type()).itemsize;
        auto& bytes = d.numeric[tag];
        const auto base = bytes.size() / width;
        const auto* raw = reinterpret_cast<const std::byte*>(series.raw_data());
        bytes.insert(bytes.end(), raw, raw + m * width);
        for (std::size_t j = 0; j < m; ++j) set(j, ok(j) ? tag : kNullTag, ok(j) ? base + j : 0);
        break;
      }
      case pluss::table::ShelfKind::Note: {
        const auto note = result.as_note();
        for (std::size_t j = 0; j < m; ++j) {
          if (!ok(j)) { set(j, kNullTag, 0); continue; }
          set(j, 17, d.text.size());
          d.text.emplace_back(note.at(static_cast<std::int64_t>(j)));
        }
        break;
      }
      case pluss::table::ShelfKind::Timeline: {
        const auto line = result.as_timeline();
        const auto ticks = line.ticks();
        const std::string zone(line.tz());
        for (std::size_t j = 0; j < m; ++j) {
          if (!ok(j)) { set(j, kNullTag, 0); continue; }
          set(j, 18, d.timestamps.size());
          d.timestamps.emplace_back(ticks[j], zone);
        }
        break;
      }
      case pluss::table::ShelfKind::Duration: {
        const auto nanos = result.as_duration().host();
        for (std::size_t j = 0; j < m; ++j) {
          if (!ok(j)) { set(j, kNullTag, 0); continue; }
          set(j, 19, d.durations.size());
          d.durations.push_back(nanos[j]);
        }
        break;
      }
    }
    out->refresh_profile();
    return out;
  }

private:
  void pack(detail::SlotCell value) {
    auto add_ref = [&](std::uint8_t tag, std::size_t offset) {
      PLUSS_CHECK(offset < (std::uint64_t{1} << 56), "Slot: too many packed values");
      packed_->refs.push_back((static_cast<std::uint64_t>(tag) << 56) | offset);
    };
    if (auto* number = std::get_if<pluss::Series>(&value);
        number != nullptr && number->platform() == pluss::codem::Platform::CPU) {
      const auto tag = static_cast<std::uint8_t>(number->scalar_type());
      auto& bytes = packed_->numeric[tag];
      const auto width = pluss::codem::dtype_of(number->scalar_type()).itemsize;
      const auto offset = bytes.size() / width;
      const auto scalar = number->contiguous();
      const auto* raw = reinterpret_cast<const std::byte*>(scalar.raw_data());
      bytes.insert(bytes.end(), raw, raw + width);
      add_ref(tag, offset);
    } else if (auto* note = std::get_if<pluss::Note>(&value);
               note != nullptr && note->dtype() == pluss::coden::NoteDType::Text) {
      add_ref(17, packed_->text.size());
      packed_->text.emplace_back(note->at(0));
    } else if (auto* stamp = std::get_if<pluss::Timeline>(&value)) {
      add_ref(18, packed_->timestamps.size());
      packed_->timestamps.emplace_back(stamp->ticks()[0], std::string(stamp->tz()));
    } else if (auto* duration = std::get_if<pluss::Duration>(&value)) {
      add_ref(19, packed_->durations.size());
      packed_->durations.push_back(duration->host()[0]);
    } else if (std::holds_alternative<std::monostate>(value)) {
      add_ref(20, 0);
    } else {
      add_ref(21, packed_->fallback.size());
      packed_->fallback.push_back(std::move(value));
    }
  }

  mutable std::unique_ptr<PackedSlotData> packed_{};
  mutable std::unordered_map<std::size_t, detail::SlotCell> scalar_cache_{};
  mutable std::optional<std::vector<detail::SlotCell>> values_cache_{};

public:
  mutable std::optional<SlotProfile> profile_cache_{};
  // The payload a slot made from a typed column keeps when its cells show no kind (empty or all null), as a Shelf
  // or a Stream keeps its kind; unset for slots built cell by cell (their no-evidence payload is Mixed).
  std::optional<SlotKind> declared_{};
  // The one-kind Shelf view of a packed Slot, built once. Shelf mutations are
  // copy-on-write, so a Shelf handed out cannot change it; push() clears it.
  mutable std::optional<pluss::table::Shelf> shelf_cache_{};
};
} // namespace detail

namespace {

Slot slot_from_shelf(const pluss::table::Shelf& shelf) {
  return Slot::from_shelf(shelf);
}

Slot slot_from_numeric_shelf(const pluss::table::Shelf& shelf) {
  PLUSS_CHECK(shelf.kind() == pluss::table::ShelfKind::Series,
              "Slot: numeric Shelf result must contain Series values");
  return Slot::from_shelf(shelf);
}

const SlotProfile& slot_profile(const detail::SlotImpl& impl) {
  if (!impl.profile_cache_.has_value()) {
    impl.profile_cache_ = analyze_slot(impl.values());
  }
  return *impl.profile_cache_;
}

pluss::table::Shelf slot_family_shelf(const Slot& slot,
                                     CellKind required_kind,
                                     std::string_view where) {
  PLUSS_CHECK(slot.defined(), "Slot: undefined handle");
  PLUSS_CHECK(detail::slot_state(slot) == required_kind,
              std::string(where) + ": slot kind must be " + slot_kind_name(required_kind));
  return slot.tabelize();
}

// Apply a length-preserving Shelf operation to each compatible kind of a mixed
// Slot, then restore the original cell order and null positions.
template <typename Operation>
Slot slot_map_mixed_shelf(const Slot& input, std::string_view where,
                         Operation&& operation) {
  struct Batch {
    CellKind kind{CellKind::Empty};
    std::optional<pluss::codem::ScalarType> dtype{};
    std::vector<std::int64_t> positions{};
    std::vector<detail::SlotCell> values{};
  };

  std::vector<Batch> batches;
  std::vector<std::int64_t> individual_positions;
  std::vector<detail::SlotCell> out(static_cast<std::size_t>(input.size()),
                               std::monostate{});

  for (std::int64_t i = 0; i < input.size(); ++i) {
    const auto& value = detail::slot_at(input, i);
    const auto kind = slot_kind_of_value(value);
    if (kind == CellKind::Null) continue;
    if (!slot_value_scalar_like(value) || kind == CellKind::Duration) {
      individual_positions.push_back(i);
      continue;
    }
    const auto dtype = kind == CellKind::Series
        ? std::optional(std::get<pluss::Series>(value).scalar_type())
        : std::nullopt;
    auto batch = std::find_if(batches.begin(), batches.end(),
                              [&](const Batch& candidate) {
                                return candidate.kind == kind && candidate.dtype == dtype;
                              });
    if (batch == batches.end()) {
      batches.push_back(Batch{.kind = kind, .dtype = dtype});
      batch = std::prev(batches.end());
    }
    batch->positions.push_back(i);
    batch->values.push_back(value);
  }

  for (auto& batch : batches) {
    const auto batched = detail::make_slot(std::move(batch.values));
    const auto result = slot_from_shelf(operation(
        slot_family_shelf(batched, batch.kind, where)));
    PLUSS_CHECK(result.size() == static_cast<std::int64_t>(batch.positions.size()),
                std::string(where) + ": Shelf operation changed the number of cells");
    const auto& result_values = detail::slot_cells(result);
    for (std::size_t j = 0; j < batch.positions.size(); ++j)
      out[static_cast<std::size_t>(batch.positions[j])] = result_values[j];
  }

  for (const auto position : individual_positions) {
    const auto result = operation(shelf_from_slot_value(detail::slot_at(input, position)));
    PLUSS_CHECK(result.size() == 1,
                std::string(where) + ": Shelf operation changed the number of cells");
    out[static_cast<std::size_t>(position)] =
        slot_value_from_shelf_payload(result);
  }
  return detail::make_slot(std::move(out));
}

// Reuse Shelf's sampling contract for a mixed Slot without converting its
// heterogeneous payload. The sampled integer column is only a row plan.
std::vector<std::int64_t> slot_sample_rows(std::int64_t size,
                                           std::optional<std::int64_t> count,
                                           std::optional<std::uint64_t> seed,
                                           bool replace) {
  std::vector<std::int64_t> rows(static_cast<std::size_t>(size));
  std::iota(rows.begin(), rows.end(), std::int64_t{0});
  const auto row_shelf = pluss::table::Shelf(pluss::make_series(std::move(rows), {size}));
  const auto selected = count.has_value()
      ? row_shelf.sample(*count, seed.value_or(std::random_device{}()), replace)
      : row_shelf.shuffle(seed);
  return selected.as_series().host<std::int64_t>();
}

} // namespace


#include "scribble/ops/slot/SlotKindPolicy.inc"
#include "scribble/ops/slot/SlotLifecycleAndOps.inc"
#include "scribble/ops/slot/SlotAccessors.inc"
#include "scribble/ops/slot/SlotInteropAndRender.inc"

} // namespace pluss::scribble
