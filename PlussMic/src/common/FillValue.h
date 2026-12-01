#pragma once

#include <concepts>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>

#include "pluss/codeh/codeh.h"
#include "pluss/codem/codem.h"
#include "pluss/coden/coden.h"

namespace pluss::mic {

// The value a fill method writes: any C++ number, text, or one Series, Note,
// Timeline or Duration value. Shared by every fill method of the table, kindle,
// scribble and bundle stacks, so `x.fillinf(0)`, `x.fillinf(0.5)`,
// `x.fillinf(pluss::make_series(0.2))`, `x.fillabsent("n/a")` and
// `x.fillnull(some_timeline)` all go through one parameter type.
//
// A Series, Note, Timeline or Duration must hold exactly one value; a fill is
// one value written into every chosen cell. A method that only fills numbers
// (fillnan, fillinf, ...) raises pluss::Error for a text or time value.
class FillValue {
public:
  enum class Kind : std::uint8_t { Number, Text, Timeline, Duration };

  template <typename T>
    requires std::is_arithmetic_v<T>
  FillValue(T value) : kind_(Kind::Number), number_(static_cast<double>(value)) {}  // NOLINT(google-explicit-constructor)
  FillValue(const char* text);                // NOLINT(google-explicit-constructor)
  FillValue(std::string_view text);           // NOLINT(google-explicit-constructor)
  FillValue(const pluss::Series& value);      // NOLINT(google-explicit-constructor)
  FillValue(const pluss::Note& value);        // NOLINT(google-explicit-constructor)
  FillValue(const pluss::Timeline& value);    // NOLINT(google-explicit-constructor)
  FillValue(const pluss::Duration& value);    // NOLINT(google-explicit-constructor)

  Kind kind() const noexcept { return kind_; }
  bool operator==(const FillValue& other) const;
  // A stable text form (kind and value), for keys and messages.
  std::string describe() const;
  bool is_number() const noexcept { return kind_ == Kind::Number; }

  // The value in the form a typed fill needs; pluss::Error names `where` when
  // the kind does not match.
  double number(std::string_view where) const;
  std::string_view text(std::string_view where) const;
  const pluss::Timeline& timeline(std::string_view where) const;
  const pluss::Duration& duration(std::string_view where) const;

  // Calls `fn` with the value as double, std::string_view, Timeline or
  // Duration, so a method with typed overloads needs one line to accept any
  // fill value.
  template <typename Fn>
  decltype(auto) dispatch(Fn&& fn) const {
    switch (kind_) {
      case Kind::Number: return fn(number_);
      case Kind::Text: return fn(std::string_view(text_));
      case Kind::Timeline: return fn(*timeline_);
      case Kind::Duration: return fn(*duration_);
    }
    return fn(number_);
  }

private:
  Kind kind_{Kind::Number};
  double number_{0.0};
  std::string text_{};
  std::optional<pluss::Timeline> timeline_{};
  std::optional<pluss::Duration> duration_{};
};

} // namespace pluss::mic
