SlotCastAccessor::SlotCastAccessor(Slot base, pluss::table::ShelfCastOptions options)
    : base_(std::move(base)), options_(std::move(options)) {}

Slot SlotCastAccessor::series() const {
  return base_.cast(pluss::table::ShelfCastTarget::Series, options_);
}

Slot SlotCastAccessor::note() const {
  return base_.cast(pluss::table::ShelfCastTarget::Note, options_);
}

Slot SlotCastAccessor::timeline() const {
  return base_.cast(pluss::table::ShelfCastTarget::Timeline, options_);
}

Slot SlotCastAccessor::duration() const {
  return base_.cast(pluss::table::ShelfCastTarget::Duration, options_);
}

SlotNoteAccessor::SlotNoteAccessor(Slot base) : base_(std::move(base)) {}

#define PLUSS_SLOT_NT_SHELF() slot_family_shelf(base_, SlotKind::Note, "Slot::nt")
#define PLUSS_SLOT_NT_UNARY(method) \
  Slot SlotNoteAccessor::method() const { \
    return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().method()); \
  }

PLUSS_SLOT_NT_UNARY(strip)
PLUSS_SLOT_NT_UNARY(lstrip)
PLUSS_SLOT_NT_UNARY(rstrip)
PLUSS_SLOT_NT_UNARY(lower)
PLUSS_SLOT_NT_UNARY(upper)
PLUSS_SLOT_NT_UNARY(casefold)
PLUSS_SLOT_NT_UNARY(titlecase)
PLUSS_SLOT_NT_UNARY(length)

#undef PLUSS_SLOT_NT_UNARY

Slot SlotNoteAccessor::strip(std::string_view chars) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().strip(chars));
}

Slot SlotNoteAccessor::lstrip(std::string_view chars) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().lstrip(chars));
}

Slot SlotNoteAccessor::rstrip(std::string_view chars) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().rstrip(chars));
}

Slot SlotNoteAccessor::starts(std::string_view prefix) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().starts(prefix));
}

Slot SlotNoteAccessor::ends(std::string_view suffix) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().ends(suffix));
}

Slot SlotNoteAccessor::has(std::string_view needle,
                           const pluss::table::TextOptions& options) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().has(needle, options));
}

Slot SlotNoteAccessor::count(std::string_view pattern) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().count(pattern));
}

Slot SlotNoteAccessor::count(std::string_view pattern,
                             const pluss::table::TextOptions& options) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().count(pattern, options));
}

Slot SlotNoteAccessor::matches(std::string_view pattern, bool full) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().matches(pattern, full));
}

Slot SlotNoteAccessor::fullmatch(std::string_view pattern) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().fullmatch(pattern));
}

pluss::table::DataFrame SlotNoteAccessor::findall(std::string_view pattern) const {
  return PLUSS_SLOT_NT_SHELF().nt().findall(pattern);
}

pluss::table::DataFrame SlotNoteAccessor::findall(std::string_view pattern,
                                                  const pluss::table::TextOptions& options) const {
  return PLUSS_SLOT_NT_SHELF().nt().findall(pattern, options);
}

pluss::table::DataFrame SlotNoteAccessor::split(std::string_view delimiter,
                                                std::int64_t limit,
                                                std::string prefix) const {
  return PLUSS_SLOT_NT_SHELF().nt().split(delimiter, limit, std::move(prefix));
}

pluss::table::DataFrame SlotNoteAccessor::split(std::string_view pattern,
                                                const pluss::table::TextOptions& options) const {
  return PLUSS_SLOT_NT_SHELF().nt().split(pattern, options);
}

pluss::table::DataFrame SlotNoteAccessor::partition(std::string_view separator,
                                                    std::string prefix) const {
  return PLUSS_SLOT_NT_SHELF().nt().partition(separator, std::move(prefix));
}

Slot SlotNoteAccessor::pad(std::int64_t width,
                           pluss::table::TextAlign align,
                           char fill) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().pad(width, align, fill));
}

Slot SlotNoteAccessor::chars(std::int64_t start,
                             std::optional<std::int64_t> stop,
                             std::int64_t step) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().chars(start, stop, step));
}

Slot SlotNoteAccessor::normalize(pluss::table::UnicodeForm form) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().normalize(form));
}

Slot SlotNoteAccessor::encode(std::string_view encoding) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().encode(encoding));
}

pluss::table::DataFrame SlotNoteAccessor::indicate(std::string_view delimiter,
                                                   std::string prefix) const {
  return PLUSS_SLOT_NT_SHELF().nt().indicate(delimiter, std::move(prefix));
}

Slot SlotNoteAccessor::replace(std::string_view from, std::string_view to) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().replace(from, to));
}

Slot SlotNoteAccessor::replace(std::string_view from,
                               std::string_view to,
                               const pluss::table::TextOptions& options) const {
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().replace(from, to, options));
}

#undef PLUSS_SLOT_NT_SHELF

SlotTimelineAccessor::SlotTimelineAccessor(Slot base) : base_(std::move(base)) {}

#define PLUSS_SLOT_TL_SHELF() slot_family_shelf(base_, SlotKind::Timeline, "Slot::tl")
#define PLUSS_SLOT_TL_UNARY(method) \
  Slot SlotTimelineAccessor::method() const { \
    return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().method()); \
  }

PLUSS_SLOT_TL_UNARY(isnat)
PLUSS_SLOT_TL_UNARY(valid)
PLUSS_SLOT_TL_UNARY(year)
PLUSS_SLOT_TL_UNARY(month)
PLUSS_SLOT_TL_UNARY(day)
PLUSS_SLOT_TL_UNARY(hour)
PLUSS_SLOT_TL_UNARY(minute)
PLUSS_SLOT_TL_UNARY(second)
PLUSS_SLOT_TL_UNARY(weekday)
PLUSS_SLOT_TL_UNARY(yearday)
PLUSS_SLOT_TL_UNARY(quarter)
PLUSS_SLOT_TL_UNARY(week)
PLUSS_SLOT_TL_UNARY(weekend)
PLUSS_SLOT_TL_UNARY(month_start)
PLUSS_SLOT_TL_UNARY(month_end)
PLUSS_SLOT_TL_UNARY(leap)
PLUSS_SLOT_TL_UNARY(weekday_name)
PLUSS_SLOT_TL_UNARY(month_name)
PLUSS_SLOT_TL_UNARY(iso)
PLUSS_SLOT_TL_UNARY(date)
PLUSS_SLOT_TL_UNARY(time)
PLUSS_SLOT_TL_UNARY(utc)

#undef PLUSS_SLOT_TL_UNARY

Slot SlotTimelineAccessor::fmt(std::string_view pattern) const {
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().fmt(pattern));
}

Slot SlotTimelineAccessor::epoch(pluss::table::TimeUnit unit) const {
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().epoch(unit));
}

Slot SlotTimelineAccessor::floor(std::string_view unit) const {
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().floor(unit));
}

Slot SlotTimelineAccessor::ceil(std::string_view unit) const {
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().ceil(unit));
}

Slot SlotTimelineAccessor::round(std::string_view unit) const {
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().round(unit));
}

Slot SlotTimelineAccessor::shift(std::int64_t periods, std::string_view freq) const {
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().shift(periods, freq));
}

Slot SlotTimelineAccessor::period(std::string_view freq) const {
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().period(freq));
}

Slot SlotTimelineAccessor::tz(std::string_view name) const {
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().tz(name));
}

Slot SlotTimelineAccessor::localize(const pluss::table::TimelineLocalizeOptions& options) const {
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().localize(options));
}

#undef PLUSS_SLOT_TL_SHELF
