#include "common/FillValue.h"

#include <string>
#include <vector>

#include "CodeM/core/Errors.h"

namespace pluss::mic {

namespace {
const char* kind_name(FillValue::Kind kind) {
  switch (kind) {
    case FillValue::Kind::Number: return "a number";
    case FillValue::Kind::Text: return "text";
    case FillValue::Kind::Timeline: return "a time";
    case FillValue::Kind::Duration: return "a duration";
  }
  return "a value";
}
} // namespace

FillValue::FillValue(const char* text) : kind_(Kind::Text), text_(text != nullptr ? text : "") {}

FillValue::FillValue(std::string_view text) : kind_(Kind::Text), text_(text) {}

FillValue::FillValue(const pluss::Series& value) : kind_(Kind::Number) {
  PLUSS_CHECK(value.numel() == 1, "fill value: a Series fill must hold exactly one value (it has " +
                                      std::to_string(value.numel()) + ")");
  number_ = value.reshape({1}).to(pluss::codem::Platform::CPU).to(pluss::codem::ScalarType::Float64).host<double>()[0];
}

FillValue::FillValue(const pluss::Note& value) : kind_(Kind::Text) {
  PLUSS_CHECK(value.numel() == 1, "fill value: a Note fill must hold exactly one value (it has " +
                                      std::to_string(value.numel()) + ")");
  text_ = std::string(value.at(0));
}

FillValue::FillValue(const pluss::Timeline& value) : kind_(Kind::Timeline), timeline_(value) {
  PLUSS_CHECK(value.numel() == 1, "fill value: a Timeline fill must hold exactly one value (it has " +
                                      std::to_string(value.numel()) + ")");
}

FillValue::FillValue(const pluss::Duration& value) : kind_(Kind::Duration), duration_(value) {
  PLUSS_CHECK(value.numel() == 1, "fill value: a Duration fill must hold exactly one value (it has " +
                                      std::to_string(value.numel()) + ")");
}

double FillValue::number(std::string_view where) const {
  PLUSS_CHECK(kind_ == Kind::Number,
              std::string(where) + ": this fill needs a number, not " + kind_name(kind_));
  return number_;
}

std::string_view FillValue::text(std::string_view where) const {
  PLUSS_CHECK(kind_ == Kind::Text, std::string(where) + ": this fill needs text, not " + kind_name(kind_));
  return text_;
}

const pluss::Timeline& FillValue::timeline(std::string_view where) const {
  PLUSS_CHECK(kind_ == Kind::Timeline, std::string(where) + ": this fill needs a time, not " + kind_name(kind_));
  return *timeline_;
}

const pluss::Duration& FillValue::duration(std::string_view where) const {
  PLUSS_CHECK(kind_ == Kind::Duration,
              std::string(where) + ": this fill needs a duration, not " + kind_name(kind_));
  return *duration_;
}

bool FillValue::operator==(const FillValue& other) const {
  if (kind_ != other.kind_) return false;
  switch (kind_) {
    case Kind::Number: return number_ == other.number_;
    case Kind::Text: return text_ == other.text_;
    case Kind::Timeline: {
      const auto& a = timeline_->ticks();
      const auto& b = other.timeline_->ticks();
      return std::vector<std::int64_t>(a.begin(), a.end()) == std::vector<std::int64_t>(b.begin(), b.end());
    }
    case Kind::Duration: return duration_->host() == other.duration_->host();
  }
  return false;
}

std::string FillValue::describe() const {
  switch (kind_) {
    case Kind::Number: return "n:" + std::to_string(number_);
    case Kind::Text: return "t:" + text_;
    case Kind::Timeline: return "time:" + std::to_string(timeline_->ticks()[0]);
    case Kind::Duration: return "duration:" + std::to_string(duration_->host()[0]);
  }
  return {};
}

} // namespace pluss::mic
