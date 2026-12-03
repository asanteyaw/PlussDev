// SQL on a Registry (R7). DataFrame's SQL engine runs the statement through Catalog's SQL, so the rules are Catalog's:
// the registry is offered as one rectangular table (df, ct, rg) when the statement names it, built under the ragged
// policy (passed, else carried, else Strict), and each field the statement names is its own table (entry, value)
// holding only that field's states, so a ragged registry is queried without padding: the JOINs are the alignment.
// The result is a Registry.
//
// What a Registry adds is a field of mixed kinds, which no typed column can hold. It is a table of its own with one
// column per payload: entry, kind (the cell's payload, NULL for a null cell), number, text, time, duration (each NULL
// where the cell is of another kind; time and duration are the cell's text), so `coalesce(number, text)` and
// `WHERE kind = 'Note'` work as in any SQLite query. In the whole-registry table a mixed field is left out unless a
// kinds policy (passed in the options, or carried with kinds(policy)) says how to read it.

namespace {

struct SqlSetup {
  pluss::kindle::Catalog base;
  pluss::kindle::CatalogSqlOptions options;
  std::vector<std::unique_ptr<pluss::kindle::Catalog>> sources;  // what options.sources points at
  std::vector<std::string> left_out;                              // mixed fields missing from the whole table
};

pluss::table::Shelf text_column(const std::vector<std::string>& values, const std::vector<bool>& valid) {
  return pluss::table::Shelf(pluss::make_note(values), pluss::make_series(std::vector<bool>(valid)));
}

// A field of mixed kinds as a table: entry (its state labels, or positions) and one column per payload.
pluss::table::DataFrame mixed_table(const detail::RegistryField& field, std::string_view where) {
  const auto n = static_cast<std::size_t>(field.slot.size());
  std::vector<std::string> kind(n), text(n), time(n), duration(n);
  std::vector<double> number(n, 0.0);
  std::vector<bool> has_kind(n, false), has_number(n, false), has_text(n, false), has_time(n, false),
      has_duration(n, false);
  for (std::size_t i = 0; i < n; ++i) {
    const SlotValue cell(detail::slot_at(field.slot, static_cast<std::int64_t>(i)));
    if (cell.is_null()) continue;
    kind[i] = detail::payload_name(cell.kind());
    has_kind[i] = true;
    switch (cell.kind()) {
      case SlotKind::Series:
        PLUSS_CHECK(cell.as_series().numel() == 1,
                    std::string(where) + ": field '" + field.name + "' has a cell with several values (state " +
                        std::to_string(i) + "), which one number column cannot hold");
        number[i] = cell.to_dbl();
        has_number[i] = true;
        break;
      case SlotKind::Note:
        PLUSS_CHECK(cell.as_note().numel() == 1,
                    std::string(where) + ": field '" + field.name + "' has a cell with several texts (state " +
                        std::to_string(i) + "), which one text column cannot hold");
        text[i] = cell.to_str();
        has_text[i] = true;
        break;
      case SlotKind::Timeline:
        time[i] = cell.to_str();
        has_time[i] = true;
        break;
      case SlotKind::Duration:
        duration[i] = cell.to_str();
        has_duration[i] = true;
        break;
      default:
        PLUSS_FAIL(std::string(where) + ": field '" + field.name + "' has a cell of no known kind");
    }
  }
  pluss::table::Shelf entry;
  if (field.label) {
    entry = pluss::table::detail::clear_labels(*field.label);
  } else {
    std::vector<std::int64_t> positions(n);
    std::iota(positions.begin(), positions.end(), std::int64_t{0});
    entry = pluss::table::Shelf(pluss::make_series(positions));
  }
  return pluss::table::DataFrame({
      {"entry", entry},
      {"kind", text_column(kind, has_kind)},
      {"number", pluss::table::Shelf(pluss::make_series(number), pluss::make_series(std::vector<bool>(has_number)))},
      {"text", text_column(text, has_text)},
      {"time", text_column(time, has_time)},
      {"duration", text_column(duration, has_duration)},
  });
}

// The registry as the Catalog the SQL engine reads: its fields of one kind each, plus its mixed fields read under the
// kinds policy when there is one. The mixed fields that are not read go to `left_out`.
pluss::kindle::Catalog sql_catalog(const Registry& registry, const std::optional<Policy::Kinds>& passed_kinds,
                                   std::vector<std::string>* left_out, std::string_view where) {
  const auto kinds = passed_kinds ? passed_kinds : registry.kinds();
  std::vector<std::pair<std::string, pluss::kindle::Stream>> streams;
  for (const auto& f : RegistryAccess::fields(registry)) {
    if (RegistryAccess::typed(f.slot)) {
      streams.emplace_back(f.name, pluss::kindle::Stream::from_shelf(f.slot.tabelize(), f.label));
    } else if (kinds) {
      auto read = RegistryAccess::stream(f.slot, *kinds, std::string(where) + ": field '" + f.name + "'");
      if (f.label) read = read.with_label(*f.label);
      streams.emplace_back(f.name, std::move(read));
    } else if (left_out != nullptr) {
      left_out->push_back(f.name);
    }
  }
  pluss::kindle::Catalog out(std::move(streams));
  if (const auto carried = registry.ragged()) out = out.ragged(*carried);
  return out;
}

std::shared_ptr<SqlSetup> make_sql_setup(const Registry& registry, const RegistrySqlOptions& options,
                                         std::string_view where) {
  PLUSS_CHECK(registry.defined(), std::string(where) + ": undefined handle");
  auto setup = std::make_shared<SqlSetup>();
  setup->base = sql_catalog(registry, options.kinds, &setup->left_out, where);
  setup->options.sql = options.sql;
  setup->options.ragged = options.ragged ? options.ragged : registry.ragged();
  setup->options.tabelize = pluss::kindle::TabelizePolicy{.align = pluss::kindle::Align::Strict};
  setup->options.sql.primary_source_names.emplace_back("rg");
  for (const auto& [name, source] : options.sources) {
    PLUSS_CHECK(source != nullptr && source->defined(), std::string(where) + ": source '" + name + "' is undefined");
    setup->sources.push_back(
        std::make_unique<pluss::kindle::Catalog>(sql_catalog(*source, options.kinds, nullptr, where)));
    setup->options.sources.emplace_back(name, setup->sources.back().get());
  }
  for (const auto& f : RegistryAccess::fields(registry)) {
    if (!RegistryAccess::typed(f.slot)) setup->options.frames.emplace_back(f.name, mixed_table(f, where));
  }
  return setup;
}

// The statement may have named the whole registry while a mixed field was left out of it: say so.
[[noreturn]] void rethrow_with_hint(const SqlSetup& setup, std::string_view where) {
  std::string names;
  for (const auto& n : setup.left_out) names += (names.empty() ? "'" : ", '") + n + "'";
  PLUSS_FAIL_FROM(std::string(where) + ": the query failed, and the whole-registry table leaves out the field(s) of mixed "
                      "kinds " + names + " (each is a table of its own with columns entry, kind, number, text, time, "
                      "duration; pass or carry a kinds policy to read it in the whole table)",
                  std::current_exception());
}

}  // namespace

RegistrySqlAccessor Registry::sql() const { return RegistrySqlAccessor(*this); }

RegistrySqlAccessor Registry::sql(RegistrySqlOptions options) const {
  return RegistrySqlAccessor(*this, std::move(options));
}

RegistrySqlAccessor::RegistrySqlAccessor(Registry base, RegistrySqlOptions options)
    : base_(std::move(base)), options_(std::move(options)) {}

Registry RegistrySqlAccessor::execute(std::string_view statement) const {
  const auto setup = make_sql_setup(base_, options_, "Registry::sql");
  try {
    return RegistryAccess::registry(setup->base.sql(setup->options).execute(statement), base_);
  } catch (const pluss::Error&) {
    if (setup->left_out.empty()) throw;
    rethrow_with_hint(*setup, "Registry::sql");
  }
}

RegistrySqlPrepared RegistrySqlAccessor::prepare(std::string_view statement) const {
  auto setup = make_sql_setup(base_, options_, "Registry::sql().prepare");
  auto prepared = std::make_shared<pluss::kindle::CatalogSqlPrepared>(setup->base.sql(setup->options).prepare(statement));
  return RegistrySqlPrepared(std::move(prepared), base_, std::move(setup));
}

RegistrySqlPrepared::RegistrySqlPrepared(std::shared_ptr<pluss::kindle::CatalogSqlPrepared> prepared, Registry from,
                                         std::shared_ptr<const void> keep_alive)
    : prepared_(std::move(prepared)), from_(std::move(from)), keep_alive_(std::move(keep_alive)) {}

Registry RegistrySqlPrepared::execute() const { return RegistryAccess::registry(prepared_->execute(), from_); }

Registry RegistrySqlPrepared::execute(
    std::unordered_map<std::string, pluss::table::DataFrame::SqlOptions::SqlParam> params) const {
  return RegistryAccess::registry(prepared_->execute(std::move(params)), from_);
}

Registry RegistrySqlPrepared::execute(
    std::unordered_map<std::string, pluss::table::DataFrame::SqlOptions::SqlParam> params,
    std::unordered_map<std::string, std::string> identifier_params) const {
  return RegistryAccess::registry(prepared_->execute(std::move(params), std::move(identifier_params)), from_);
}
