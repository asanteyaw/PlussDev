// SQL on a Catalog (F7, D5). The Catalog is offered to the query as one
// rectangular table (df, ct) when the query names it, and each key the query
// names as its own table (entry, value) holding only that key's entries, so a
// ragged Catalog can be queried without padding: the JOINs are the alignment.
// DataFrame's SQL engine runs the statement; the result is a Catalog, with
// labels only when the queried Catalog has them.

namespace {

struct SqlFrames {
  pluss::table::DataFrame primary;
  std::vector<pluss::table::DataFrame> sources;  // owned; options point into them
  pluss::table::DataFrame::SqlOptions options;
  bool labelled{false};
};

std::string lower_ascii(std::string_view text) {
  std::string out(text);
  for (auto& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

// The identifiers a statement names (words and quoted names, lower-cased);
// string literals are skipped. A table can only be read if it is named.
std::unordered_set<std::string> named_identifiers(std::string_view statement) {
  std::unordered_set<std::string> names;
  for (std::size_t i = 0; i < statement.size();) {
    const char c = statement[i];
    if (c == '\'') {
      for (++i; i < statement.size(); ++i)
        if (statement[i] == '\'' && (i + 1 >= statement.size() || statement[++i] != '\'')) break;
      continue;
    }
    if (c == '"' || c == '`' || c == '[') {
      const char close = c == '[' ? ']' : c;
      const auto end = statement.find(close, i + 1);
      const auto stop = end == std::string_view::npos ? statement.size() : end;
      names.insert(lower_ascii(statement.substr(i + 1, stop - i - 1)));
      i = stop + 1;
      continue;
    }
    if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
      std::size_t j = i;
      while (j < statement.size() && (std::isalnum(static_cast<unsigned char>(statement[j])) || statement[j] == '_')) ++j;
      names.insert(lower_ascii(statement.substr(i, j - i)));
      i = j;
      continue;
    }
    ++i;
  }
  return names;
}

pluss::table::DataFrame rectangular(const Catalog& catalog, const CatalogSqlOptions& options, std::string_view name) {
  try {
    // The policy passed in the options, else the one the Catalog carries, else the TabelizePolicy.
    if (options.ragged) return catalog.tabelize(*options.ragged);
    if (auto carried = catalog.ragged()) return catalog.tabelize(*carried);
    return catalog.tabelize(options.tabelize);
  } catch (const pluss::Error&) {
    PLUSS_FAIL_FROM("Catalog::sql: '" + std::string(name) +
                        "' cannot be one rectangular table under this policy (the keys differ in length or labels). "
                        "Query its keys as tables instead (SELECT ... FROM <key>, columns entry and value), or set "
                        "options.tabelize / options.ragged to align them",
                    std::current_exception());
  }
}

// A key as a table: entry (its labels, or positions when unlabelled) and value.
pluss::table::DataFrame key_table(const Stream& stream) {
  const auto value = pluss::table::detail::clear_labels(stream.to_shelf());
  pluss::table::Shelf entry;
  if (stream.has_label()) {
    entry = pluss::table::detail::clear_labels(*stream.label());
  } else {
    std::vector<std::int64_t> positions(static_cast<std::size_t>(stream.size()));
    std::iota(positions.begin(), positions.end(), std::int64_t{0});
    entry = pluss::table::Shelf(pluss::make_series(positions));
  }
  return pluss::table::DataFrame({{"entry", entry}, {"value", value}});
}

// The tables a statement reads. With `all_keys` (a prepared statement, whose
// identifiers may change per run) every key is offered.
std::shared_ptr<SqlFrames> sql_frames(const Catalog& base, const CatalogSqlOptions& options, std::string_view statement,
                                      bool all_keys) {
  PLUSS_CHECK(base.defined(), "Catalog::sql: undefined handle");
  const auto named = named_identifiers(statement);
  auto frames = std::make_shared<SqlFrames>();
  frames->options = options.sql;
  // `df` always names the calling frame; a Catalog is also `ct`.
  auto& aliases = frames->options.primary_source_names;
  if (std::find(aliases.begin(), aliases.end(), "ct") == aliases.end()) aliases.emplace_back("ct");
  bool wants_primary = named.contains("df");
  for (const auto& alias : aliases) wants_primary = wants_primary || named.contains(lower_ascii(alias));
  const pluss::table::DataFrame none(std::vector<std::pair<std::string, pluss::table::Shelf>>{});
  if (wants_primary) {
    frames->primary = rectangular(base, options, "the Catalog");
  } else if (all_keys) {
    // Identifiers may name the frame later; offer it when it can be built.
    try {
      frames->primary = rectangular(base, options, "the Catalog");
    } catch (const pluss::Error&) {
      frames->primary = none;
    }
  } else {
    frames->primary = none;
  }
  frames->labelled = !base.empty() && std::all_of(base.keys().begin(), base.keys().end(),
                                                  [&](const std::string& key) { return base.keys(key).has_label(); });

  std::vector<std::string> names;
  for (const auto& [name, source] : options.sources) {
    PLUSS_CHECK(source != nullptr && source->defined(), "Catalog::sql: source '" + name + "' is undefined");
    frames->sources.push_back(rectangular(*source, options, name));
    names.push_back(name);
  }
  std::unordered_set<std::string> taken{"df"};
  for (const auto& alias : aliases) taken.insert(lower_ascii(alias));
  for (const auto& name : names) taken.insert(lower_ascii(name));
  // Extra tables win over a key of the same name.
  for (const auto& [name, frame] : options.frames) {
    if (!all_keys && !named.contains(lower_ascii(name))) continue;
    if (taken.contains(lower_ascii(name))) continue;
    taken.insert(lower_ascii(name));
    frames->sources.push_back(frame);
    names.push_back(name);
  }
  for (const auto& key : base.keys()) {
    if (!all_keys && !named.contains(lower_ascii(key))) continue;
    if (taken.contains(lower_ascii(key))) continue;  // the frame or a source of that name wins
    frames->sources.push_back(key_table(base.keys(key)));
    names.push_back(key);
  }
  frames->options.sources.clear();
  for (std::size_t i = 0; i < names.size(); ++i) frames->options.sources.push_back({names[i], &frames->sources[i]});
  return frames;
}

Catalog sql_result(const pluss::table::DataFrame& result, bool labelled) {
  if (labelled) return result.kindelize();
  KindelizePolicy policy;
  policy.attach_labels = false;
  return result.kindelize(policy);
}

} // namespace

CatalogSqlAccessor Catalog::sql() const { return CatalogSqlAccessor(*this); }

CatalogSqlAccessor Catalog::sql(CatalogSqlOptions options) const { return CatalogSqlAccessor(*this, std::move(options)); }

CatalogSqlAccessor::CatalogSqlAccessor(Catalog base, CatalogSqlOptions options)
    : base_(std::move(base)), options_(std::move(options)) {}

Catalog CatalogSqlAccessor::execute(std::string_view statement) const {
  const auto frames = sql_frames(base_, options_, statement, false);
  return sql_result(frames->primary.sql(frames->options).execute(statement), frames->labelled);
}

// The prepared statement registers its tables once (identifier parameters may
// name any key, so every key is offered) and keeps them: it outlives the
// Catalogs it was prepared from.
CatalogSqlPrepared CatalogSqlAccessor::prepare(std::string_view statement) const {
  const bool identifiers = statement.find("{@") != std::string_view::npos;
  auto frames = sql_frames(base_, options_, statement, identifiers);
  auto prepared = frames->primary.sql(frames->options).prepare(statement);
  const bool labelled = frames->labelled;
  return CatalogSqlPrepared(std::move(prepared), labelled, std::move(frames));
}

CatalogSqlPrepared::CatalogSqlPrepared(pluss::table::DataFrameSqlPrepared prepared, bool labelled,
                                       std::shared_ptr<const void> keep_alive)
    : prepared_(std::make_shared<pluss::table::DataFrameSqlPrepared>(std::move(prepared))),
      labelled_(labelled),
      keep_alive_(std::move(keep_alive)) {}

Catalog CatalogSqlPrepared::execute() const { return sql_result(prepared_->execute(), labelled_); }

Catalog CatalogSqlPrepared::execute(
    std::unordered_map<std::string, pluss::table::DataFrame::SqlOptions::SqlParam> params) const {
  return sql_result(prepared_->execute(std::move(params)), labelled_);
}

Catalog CatalogSqlPrepared::execute(
    std::unordered_map<std::string, pluss::table::DataFrame::SqlOptions::SqlParam> params,
    std::unordered_map<std::string, std::string> identifier_params) const {
  return sql_result(prepared_->execute(std::move(params), std::move(identifier_params)), labelled_);
}
