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

#define PLUSS_SLOT_NT_SHELF() slot_family_shelf(base_, CellKind::Note, "Slot::nt")
#define PLUSS_SLOT_NT_UNARY(method) \
  Slot SlotNoteAccessor::method() const { \
    if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, slot_nt_family(#method), \
        "Slot::nt()." #method, [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).method(); }); \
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
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Transform, "Slot::nt().strip",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).strip(chars); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().strip(chars));
}

Slot SlotNoteAccessor::lstrip(std::string_view chars) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Transform, "Slot::nt().lstrip",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).lstrip(chars); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().lstrip(chars));
}

Slot SlotNoteAccessor::rstrip(std::string_view chars) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Transform, "Slot::nt().rstrip",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).rstrip(chars); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().rstrip(chars));
}

Slot SlotNoteAccessor::starts(std::string_view prefix) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Measure, "Slot::nt().starts",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).starts(prefix); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().starts(prefix));
}

Slot SlotNoteAccessor::ends(std::string_view suffix) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Measure, "Slot::nt().ends",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).ends(suffix); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().ends(suffix));
}

Slot SlotNoteAccessor::has(std::string_view needle,
                           const pluss::table::TextOptions& options) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Measure, "Slot::nt().has",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).has(needle, options); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().has(needle, options));
}

Slot SlotNoteAccessor::count(std::string_view pattern) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Measure, "Slot::nt().count",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).count(pattern); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().count(pattern));
}

Slot SlotNoteAccessor::count(std::string_view pattern,
                             const pluss::table::TextOptions& options) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Measure, "Slot::nt().count",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).count(pattern, options); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().count(pattern, options));
}

Slot SlotNoteAccessor::matches(std::string_view pattern, bool full) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Measure, "Slot::nt().matches",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).matches(pattern, full); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().matches(pattern, full));
}

Slot SlotNoteAccessor::fullmatch(std::string_view pattern) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Measure, "Slot::nt().fullmatch",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).fullmatch(pattern); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().fullmatch(pattern));
}

Registry SlotNoteAccessor::findall(std::string_view pattern) const {
  if (kinds_) return slot_kinds_accessor_registry(base_, *kinds_, CellKind::Note, "Slot::nt().findall",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).findall(pattern); });
  return PLUSS_SLOT_NT_SHELF().nt().findall(pattern).scribbelize();
}

Registry SlotNoteAccessor::findall(std::string_view pattern,
                                                  const pluss::table::TextOptions& options) const {
  if (kinds_) return slot_kinds_accessor_registry(base_, *kinds_, CellKind::Note, "Slot::nt().findall",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).findall(pattern, options); });
  return PLUSS_SLOT_NT_SHELF().nt().findall(pattern, options).scribbelize();
}

Registry SlotNoteAccessor::split(std::string_view delimiter,
                                                std::int64_t limit,
                                                std::string prefix) const {
  if (kinds_) return slot_kinds_accessor_registry(base_, *kinds_, CellKind::Note, "Slot::nt().split",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).split(delimiter, limit, prefix); });
  return PLUSS_SLOT_NT_SHELF().nt().split(delimiter, limit, std::move(prefix)).scribbelize();
}

Registry SlotNoteAccessor::split(std::string_view pattern,
                                                const pluss::table::TextOptions& options) const {
  if (kinds_) return slot_kinds_accessor_registry(base_, *kinds_, CellKind::Note, "Slot::nt().split",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).split(pattern, options); });
  return PLUSS_SLOT_NT_SHELF().nt().split(pattern, options).scribbelize();
}

Registry SlotNoteAccessor::partition(std::string_view separator,
                                                    std::string prefix) const {
  if (kinds_) return slot_kinds_accessor_registry(base_, *kinds_, CellKind::Note, "Slot::nt().partition",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).partition(separator, prefix); });
  return PLUSS_SLOT_NT_SHELF().nt().partition(separator, std::move(prefix)).scribbelize();
}

Slot SlotNoteAccessor::pad(std::int64_t width,
                           pluss::table::TextAlign align,
                           char fill) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Transform, "Slot::nt().pad",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).pad(width, align, fill); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().pad(width, align, fill));
}

Slot SlotNoteAccessor::chars(std::int64_t start,
                             std::optional<std::int64_t> stop,
                             std::int64_t step) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Transform, "Slot::nt().chars",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).chars(start, stop, step); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().chars(start, stop, step));
}

Slot SlotNoteAccessor::normalize(pluss::table::UnicodeForm form) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Transform, "Slot::nt().normalize",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).normalize(form); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().normalize(form));
}

Slot SlotNoteAccessor::encode(std::string_view encoding) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Transform, "Slot::nt().encode",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).encode(encoding); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().encode(encoding));
}

Registry SlotNoteAccessor::indicate(std::string_view delimiter,
                                                   std::string prefix) const {
  if (kinds_) return slot_kinds_accessor_registry(base_, *kinds_, CellKind::Note, "Slot::nt().indicate",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).indicate(delimiter, prefix); });
  return PLUSS_SLOT_NT_SHELF().nt().indicate(delimiter, std::move(prefix)).scribbelize();
}

Slot SlotNoteAccessor::replace(std::string_view from, std::string_view to) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Transform, "Slot::nt().replace",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).replace(from, to); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().replace(from, to));
}

Slot SlotNoteAccessor::replace(std::string_view from,
                               std::string_view to,
                               const pluss::table::TextOptions& options) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Note, SlotFamily::Transform, "Slot::nt().replace",
      [&](const SlotKindPart& kp) { return SlotNoteAccessor(kp.part).replace(from, to, options); });
  return slot_from_shelf(PLUSS_SLOT_NT_SHELF().nt().replace(from, to, options));
}

#undef PLUSS_SLOT_NT_SHELF

SlotTimelineAccessor::SlotTimelineAccessor(Slot base) : base_(std::move(base)) {}

#define PLUSS_SLOT_TL_SHELF() slot_family_shelf(base_, CellKind::Timeline, "Slot::tl")
#define PLUSS_SLOT_TL_UNARY(method) \
  Slot SlotTimelineAccessor::method() const { \
    if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, slot_tl_family(#method), \
        "Slot::tl()." #method, [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).method(); }); \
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
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, SlotFamily::Measure, "Slot::tl().fmt",
      [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).fmt(pattern); });
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().fmt(pattern));
}

Slot SlotTimelineAccessor::epoch(pluss::table::TimeUnit unit) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, SlotFamily::Measure, "Slot::tl().epoch",
      [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).epoch(unit); });
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().epoch(unit));
}

Slot SlotTimelineAccessor::floor(std::string_view unit) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, SlotFamily::Transform, "Slot::tl().floor",
      [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).floor(unit); });
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().floor(unit));
}

Slot SlotTimelineAccessor::ceil(std::string_view unit) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, SlotFamily::Transform, "Slot::tl().ceil",
      [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).ceil(unit); });
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().ceil(unit));
}

Slot SlotTimelineAccessor::round(std::string_view unit) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, SlotFamily::Transform, "Slot::tl().round",
      [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).round(unit); });
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().round(unit));
}

Slot SlotTimelineAccessor::shift(std::int64_t periods, std::string_view freq) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, SlotFamily::Transform, "Slot::tl().shift",
      [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).shift(periods, freq); });
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().shift(periods, freq));
}

Slot SlotTimelineAccessor::period(std::string_view freq) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, SlotFamily::Measure, "Slot::tl().period",
      [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).period(freq); });
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().period(freq));
}

Slot SlotTimelineAccessor::tz(std::string_view name) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, SlotFamily::Transform, "Slot::tl().tz",
      [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).tz(name); });
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().tz(name));
}

Slot SlotTimelineAccessor::localize(const pluss::table::TimelineLocalizeOptions& options) const {
  if (kinds_) return slot_kinds_accessor(base_, *kinds_, CellKind::Timeline, SlotFamily::Transform, "Slot::tl().localize",
      [&](const SlotKindPart& kp) { return SlotTimelineAccessor(kp.part).localize(options); });
  return slot_from_shelf(PLUSS_SLOT_TL_SHELF().tl().localize(options));
}

#undef PLUSS_SLOT_TL_SHELF
