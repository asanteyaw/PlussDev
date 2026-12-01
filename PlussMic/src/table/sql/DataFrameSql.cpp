#include "table/sql/DataFrameSql.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <memory>
#include <cstdlib>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include <sqlite3.h>

#include "CodeM/core/Errors.h"
#include <pluss/tils/kit/output.h>

namespace pluss::table {

namespace {

constexpr std::string_view kPrimarySourceName = "df";
constexpr std::string_view kInternalCaseColumn = "__pluss_case__";

enum class SqlTokenKind : std::uint8_t { Word = 0, String = 1, Backtick = 2, Punct = 3 };

struct SqlToken {
  SqlTokenKind kind{SqlTokenKind::Word};
  std::string text{};
  std::size_t begin{0};
  std::size_t end{0};
};

struct ProjectionHints {
  bool parsed{false};
  bool star_only{false};
  std::vector<std::string> output_names{};
};

struct TimeoutContext {
  std::chrono::steady_clock::time_point start{};
  const DataFrame::SqlOptions* options{nullptr};
};

using SqlCell = std::variant<std::monostate, std::int64_t, double, std::string>;

struct ColumnCollector {
  std::string name{};
  std::optional<std::string> declared_type{};
  std::vector<SqlCell> values{};
};

struct SqliteDbCloser {
  void operator()(sqlite3* db) const noexcept {
    if (db != nullptr) {
      sqlite3_close(db);
    }
  }
};

struct SqliteStmtFinalizer {
  void operator()(sqlite3_stmt* stmt) const noexcept {
    if (stmt != nullptr) {
      sqlite3_finalize(stmt);
    }
  }
};

using SqliteDb = std::unique_ptr<sqlite3, SqliteDbCloser>;
using SqliteStmt = std::unique_ptr<sqlite3_stmt, SqliteStmtFinalizer>;

bool iequals(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    const auto lhs = static_cast<unsigned char>(a[i]);
    const auto rhs = static_cast<unsigned char>(b[i]);
    if (std::tolower(lhs) != std::tolower(rhs)) {
      return false;
    }
  }
  return true;
}

std::string lower_ascii_copy(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (const auto ch : s) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  }
  return out;
}

std::string trim_ascii(std::string_view s) {
  std::size_t b = 0;
  std::size_t e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b])) != 0) {
    ++b;
  }
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1])) != 0) {
    --e;
  }
  return std::string(s.substr(b, e - b));
}

bool is_punct_char(const char ch) {
  return ch == '(' || ch == ')' || ch == ',' || ch == ';';
}

std::vector<SqlToken> tokenize_sql(std::string_view sql) {
  std::vector<SqlToken> out;
  std::size_t i = 0;
  while (i < sql.size()) {
    const auto ch = sql[i];
    if (std::isspace(static_cast<unsigned char>(ch)) != 0) {
      ++i;
      continue;
    }

    if (ch == '\'') {
      const auto start = i++;
      std::string body;
      bool closed = false;
      while (i < sql.size()) {
        const auto c = sql[i];
        if (c == '\'') {
          if (i + 1 < sql.size() && sql[i + 1] == '\'') {
            body.push_back('\'');
            i += 2;
            continue;
          }
          ++i;
          closed = true;
          break;
        }
        body.push_back(c);
        ++i;
      }
      PLUSS_CHECK(closed, "DataFrame::sql().execute: unterminated SQL string literal");
      out.push_back(SqlToken{SqlTokenKind::String, std::move(body), start, i});
      continue;
    }

    if (ch == '`') {
      const auto start = i++;
      std::string body;
      bool closed = false;
      while (i < sql.size()) {
        const auto c = sql[i];
        if (c == '`') {
          ++i;
          closed = true;
          break;
        }
        body.push_back(c);
        ++i;
      }
      PLUSS_CHECK(closed, "DataFrame::sql().execute: unterminated backtick identifier");
      out.push_back(SqlToken{SqlTokenKind::Backtick, std::move(body), start, i});
      continue;
    }

    if (is_punct_char(ch)) {
      out.push_back(SqlToken{SqlTokenKind::Punct, std::string(1, ch), i, i + 1});
      ++i;
      continue;
    }

    const auto start = i;
    while (i < sql.size()) {
      const auto c = sql[i];
      if (std::isspace(static_cast<unsigned char>(c)) != 0 || c == '\'' || c == '`' || is_punct_char(c)) {
        break;
      }
      ++i;
    }
    out.push_back(SqlToken{SqlTokenKind::Word, std::string(sql.substr(start, i - start)), start, i});
  }
  return out;
}

bool token_is_word(const SqlToken& tok, std::string_view text) {
  return tok.kind == SqlTokenKind::Word && iequals(tok.text, text);
}

std::vector<std::string> split_top_level_commas(std::string_view text) {
  std::vector<std::string> out;
  std::int64_t depth = 0;
  bool in_single = false;
  bool in_backtick = false;
  bool in_double = false;
  std::size_t part_start = 0;

  for (std::size_t i = 0; i < text.size(); ++i) {
    const auto ch = text[i];
    if (in_single) {
      if (ch == '\'') {
        if (i + 1 < text.size() && text[i + 1] == '\'') {
          ++i;
        } else {
          in_single = false;
        }
      }
      continue;
    }
    if (in_backtick) {
      if (ch == '`') {
        in_backtick = false;
      }
      continue;
    }
    if (in_double) {
      if (ch == '"') {
        if (i + 1 < text.size() && text[i + 1] == '"') {
          ++i;
        } else {
          in_double = false;
        }
      }
      continue;
    }

    if (ch == '\'') {
      in_single = true;
      continue;
    }
    if (ch == '`') {
      in_backtick = true;
      continue;
    }
    if (ch == '"') {
      in_double = true;
      continue;
    }
    if (ch == '(') {
      ++depth;
      continue;
    }
    if (ch == ')') {
      --depth;
      PLUSS_CHECK(depth >= 0, "DataFrame::sql().execute: unbalanced parentheses");
      continue;
    }
    if (ch == ',' && depth == 0) {
      out.push_back(trim_ascii(text.substr(part_start, i - part_start)));
      part_start = i + 1;
    }
  }

  PLUSS_CHECK(!in_single && !in_backtick && !in_double, "DataFrame::sql().execute: unterminated quoted token");
  PLUSS_CHECK(depth == 0, "DataFrame::sql().execute: unbalanced parentheses");
  out.push_back(trim_ascii(text.substr(part_start)));
  return out;
}

std::string parse_identifier_token(const SqlToken& tok, std::string_view context) {
  if (tok.kind == SqlTokenKind::Word || tok.kind == SqlTokenKind::Backtick) {
    PLUSS_CHECK(!tok.text.empty(), std::string(context) + ": identifier cannot be empty");
    if (tok.text.size() >= 2) {
      const auto first = tok.text.front();
      const auto last = tok.text.back();
      if ((first == '"' && last == '"') || (first == '`' && last == '`')) {
        return tok.text.substr(1, tok.text.size() - 2);
      }
    }
    return tok.text;
  }
  PLUSS_FAIL(std::string(context) + ": expected identifier");
}

std::string escape_sql_string_literal(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (const auto ch : s) {
    out.push_back(ch);
    if (ch == '\'') {
      out.push_back('\'');
    }
  }
  return out;
}

std::string escape_sql_identifier(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 8);
  for (const auto ch : s) {
    out.push_back(ch);
    if (ch == '"') {
      out.push_back('"');
    }
  }
  return out;
}

bool is_safe_identifier_char(const char ch) {
  return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '_' || ch == '.';
}

void validate_identifier_value(std::string_view key, std::string_view ident) {
  PLUSS_CHECK(!ident.empty(),
              "DataFrame::sql().execute: identifier param '" + std::string(key) + "' cannot be empty");
  for (const auto ch : ident) {
    PLUSS_CHECK(is_safe_identifier_char(ch),
                "DataFrame::sql().execute: identifier param '" + std::string(key) + "' has invalid character");
  }
}

std::string sql_param_token(const DataFrame::SqlOptions::SqlParam& value) {
  if (const auto* p = std::get_if<std::nullptr_t>(&value)) {
    (void)p;
    return "null";
  }
  if (const auto* p = std::get_if<bool>(&value)) {
    return *p ? "true" : "false";
  }
  if (const auto* p = std::get_if<std::int64_t>(&value)) {
    return std::to_string(*p);
  }
  if (const auto* p = std::get_if<double>(&value)) {
    if (!std::isfinite(*p)) {
      return "null";
    }
    std::ostringstream oss;
    oss << std::setprecision(17) << *p;
    return oss.str();
  }
  const auto& p = std::get<std::string>(value);
  return "'" + escape_sql_string_literal(p) + "'";
}

std::string apply_sql_params(std::string_view statement, const DataFrame::SqlOptions& options) {
  std::unordered_set<std::string> used_scalar;
  std::unordered_set<std::string> used_identifier;
  std::string out;
  out.reserve(statement.size() + 32);
  for (std::size_t i = 0; i < statement.size();) {
    const auto ch = statement[i];
    if (ch == '{') {
      if (i + 1 < statement.size() && statement[i + 1] == '{') {
        out.push_back('{');
        i += 2;
        continue;
      }
      const auto close = statement.find('}', i + 1);
      PLUSS_CHECK(close != std::string_view::npos,
                  "DataFrame::sql().execute: unterminated '{' in SQL params template");
      const auto key = trim_ascii(statement.substr(i + 1, close - (i + 1)));
      PLUSS_CHECK(!key.empty(), "DataFrame::sql().execute: empty SQL params placeholder '{}'");

      if (key.size() > 1 && key[0] == '@') {
        const auto ident_key = trim_ascii(std::string_view(key).substr(1));
        PLUSS_CHECK(!ident_key.empty(),
                    "DataFrame::sql().execute: empty SQL identifier placeholder '{@...}'");
        const auto ident_it = options.identifier_params.find(ident_key);
        if (ident_it == options.identifier_params.end()) {
          if (options.missing_param_policy == DataFrame::SqlOptions::MissingParamPolicy::Null) {
            out += "null";
          } else {
            PLUSS_FAIL("DataFrame::sql().execute: SQL identifier params missing key '" + ident_key + "'");
          }
        } else {
          validate_identifier_value(ident_key, ident_it->second);
          used_identifier.insert(ident_key);
          out += "`" + ident_it->second + "`";
        }
      } else {
        const auto it = options.params.find(key);
        if (it == options.params.end()) {
          if (options.missing_param_policy == DataFrame::SqlOptions::MissingParamPolicy::Null) {
            out += "null";
          } else {
            PLUSS_FAIL("DataFrame::sql().execute: SQL params missing key '" + key + "'");
          }
        } else {
          used_scalar.insert(key);
          out += sql_param_token(it->second);
        }
      }

      i = close + 1;
      continue;
    }
    if (ch == '}') {
      if (i + 1 < statement.size() && statement[i + 1] == '}') {
        out.push_back('}');
        i += 2;
        continue;
      }
      PLUSS_FAIL("DataFrame::sql().execute: unmatched '}' in SQL params template");
    }
    out.push_back(ch);
    ++i;
  }

  if (options.reject_unused_params) {
    for (const auto& [k, _] : options.params) {
      PLUSS_CHECK(used_scalar.find(k) != used_scalar.end(),
                  "DataFrame::sql().execute: unused SQL param key '" + k + "'");
    }
    for (const auto& [k, _] : options.identifier_params) {
      PLUSS_CHECK(used_identifier.find(k) != used_identifier.end(),
                  "DataFrame::sql().execute: unused SQL identifier param key '" + k + "'");
    }
  }

  return out;
}

bool is_simple_identifier(std::string_view text) {
  if (text.empty()) {
    return false;
  }
  for (const auto ch : text) {
    if (!is_safe_identifier_char(ch)) {
      return false;
    }
  }
  return true;
}

std::string maybe_expand_table_name(std::string_view statement, const DataFrame::SqlOptions& options) {
  const auto trimmed = trim_ascii(statement);
  if (trimmed.empty()) {
    return trimmed;
  }
  if (!is_simple_identifier(trimmed)) {
    return trimmed;
  }

  if (iequals(trimmed, kPrimarySourceName)) {
    return "SELECT * FROM df";
  }
  for (const auto& alias : options.primary_source_names) {
    if (iequals(trimmed, alias)) {
      return "SELECT * FROM \"" + escape_sql_identifier(alias) + "\"";
    }
  }
  for (const auto& binding : options.sources) {
    if (iequals(trimmed, binding.name)) {
      return "SELECT * FROM \"" + escape_sql_identifier(binding.name) + "\"";
    }
  }
  return trimmed;
}

ProjectionHints parse_projection_hints(std::string_view statement) {
  ProjectionHints hints;
  const auto sql = trim_ascii(statement);
  if (sql.empty()) {
    return hints;
  }

  const auto toks = tokenize_sql(sql);
  if (toks.empty()) {
    return hints;
  }

  std::int64_t depth = 0;
  std::optional<std::size_t> select_idx;
  std::optional<std::size_t> from_idx;
  for (std::size_t i = 0; i < toks.size(); ++i) {
    const auto& tok = toks[i];
    if (tok.kind == SqlTokenKind::Punct && tok.text == "(") {
      ++depth;
      continue;
    }
    if (tok.kind == SqlTokenKind::Punct && tok.text == ")") {
      --depth;
      PLUSS_CHECK(depth >= 0, "DataFrame::sql().execute: unbalanced parentheses");
      continue;
    }
    if (depth == 0 && !select_idx.has_value() && token_is_word(tok, "select")) {
      select_idx = i;
      continue;
    }
    if (depth == 0 && select_idx.has_value() && i > *select_idx && token_is_word(tok, "from")) {
      from_idx = i;
      break;
    }
  }
  if (!select_idx.has_value() || !from_idx.has_value()) {
    return hints;
  }

  const auto select_segment =
      trim_ascii(sql.substr(toks[*select_idx].end, toks[*from_idx].begin - toks[*select_idx].end));
  if (select_segment.empty()) {
    return hints;
  }

  hints.parsed = true;
  const auto items = split_top_level_commas(select_segment);
  hints.star_only = !items.empty();
  for (const auto& item_raw : items) {
    const auto item = trim_ascii(item_raw);
    if (item == "*" || (item.size() > 2 && item.substr(item.size() - 2) == ".*")) {
      continue;
    }
    hints.star_only = false;
    const auto ptoks = tokenize_sql(item);
    if (ptoks.size() == 1 && (ptoks[0].kind == SqlTokenKind::Word || ptoks[0].kind == SqlTokenKind::Backtick)) {
      hints.output_names.push_back(parse_identifier_token(ptoks[0], "DataFrame::sql().execute SELECT"));
      continue;
    }
    if (ptoks.size() >= 3 && token_is_word(ptoks[ptoks.size() - 2], "as")
        && (ptoks.back().kind == SqlTokenKind::Word || ptoks.back().kind == SqlTokenKind::Backtick)) {
      hints.output_names.push_back(parse_identifier_token(ptoks.back(), "DataFrame::sql().execute SELECT AS"));
      continue;
    }
    hints.output_names.clear();
    return hints;
  }

  if (items.size() == 1 && (trim_ascii(items.front()) == "*" || trim_ascii(items.front()).ends_with(".*"))) {
    hints.star_only = true;
  }
  return hints;
}

std::string format_explain_query_plan(sqlite3* db, const std::string& statement) {
  sqlite3_stmt* raw = nullptr;
  const auto explain_sql = "EXPLAIN QUERY PLAN " + statement;
  const auto rc = sqlite3_prepare_v2(db, explain_sql.c_str(), -1, &raw, nullptr);
  PLUSS_CHECK(rc == SQLITE_OK,
              "DataFrame::sql().execute: failed to explain SQL plan: " + std::string(sqlite3_errmsg(db)));
  SqliteStmt stmt(raw);

  std::vector<std::string> lines;
  while ((sqlite3_step(stmt.get())) == SQLITE_ROW) {
    const auto* detail = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), 3));
    lines.push_back(detail != nullptr ? std::string(detail) : std::string());
  }

  std::string out = "SQL Plan:";
  for (const auto& line : lines) {
    out += "\n  " + line;
  }
  return out;
}

std::string sql_identifier(std::string_view value) {
  return "\"" + escape_sql_identifier(value) + "\"";
}

std::string source_internal_table_name(std::size_t index) {
  return pluss::tils::OutputEngine::format("__pluss_src_{}__", index);
}

bool has_feature_named(const DataFrame& frame, std::string_view name) {
  return frame.get(name).has_value();
}

std::vector<std::string> visible_case_aliases(const DataFrame& frame,
                                              const std::vector<std::string>& aliases) {
  std::vector<std::string> out;
  out.reserve(aliases.size());
  for (const auto& alias : aliases) {
    if (!has_feature_named(frame, alias)) {
      out.push_back(alias);
    }
  }
  return out;
}

std::string series_scalar_text(const pluss::Series& s, std::int64_t row) {
  const auto* base = s.raw_data();
  switch (s.scalar_type()) {
    case pluss::codem::ScalarType::Bool:
      return reinterpret_cast<const bool*>(base)[row] ? "true" : "false";
    case pluss::codem::ScalarType::Int8:
      return pluss::tils::OutputEngine::format("{}", static_cast<int>(reinterpret_cast<const std::int8_t*>(base)[row]));
    case pluss::codem::ScalarType::Int16:
      return pluss::tils::OutputEngine::format("{}", reinterpret_cast<const std::int16_t*>(base)[row]);
    case pluss::codem::ScalarType::Int32:
      return pluss::tils::OutputEngine::format("{}", reinterpret_cast<const std::int32_t*>(base)[row]);
    case pluss::codem::ScalarType::Int64:
      return pluss::tils::OutputEngine::format("{}", reinterpret_cast<const std::int64_t*>(base)[row]);
    case pluss::codem::ScalarType::UInt8:
      return pluss::tils::OutputEngine::format("{}", static_cast<unsigned>(reinterpret_cast<const std::uint8_t*>(base)[row]));
    case pluss::codem::ScalarType::UInt16:
      return pluss::tils::OutputEngine::format("{}", reinterpret_cast<const std::uint16_t*>(base)[row]);
    case pluss::codem::ScalarType::UInt32:
      return pluss::tils::OutputEngine::format("{}", reinterpret_cast<const std::uint32_t*>(base)[row]);
    case pluss::codem::ScalarType::UInt64:
      return pluss::tils::OutputEngine::format("{}", reinterpret_cast<const std::uint64_t*>(base)[row]);
    case pluss::codem::ScalarType::Float16:
      return pluss::tils::OutputEngine::format("{:.6g}",
                         pluss::codem::float16_to_float(reinterpret_cast<const pluss::codem::Float16*>(base)[row]));
    case pluss::codem::ScalarType::BFloat16:
      return pluss::tils::OutputEngine::format("{:.6g}",
                         pluss::codem::bfloat16_to_float(reinterpret_cast<const pluss::codem::BFloat16*>(base)[row]));
    case pluss::codem::ScalarType::Float32:
      return pluss::tils::OutputEngine::format("{:.8g}", reinterpret_cast<const float*>(base)[row]);
    case pluss::codem::ScalarType::Float64:
      return pluss::tils::OutputEngine::format("{:.12g}", reinterpret_cast<const double*>(base)[row]);
    case pluss::codem::ScalarType::Complex64: {
      const auto v = reinterpret_cast<const pluss::codem::Complex64*>(base)[row];
      return pluss::tils::OutputEngine::format("({:.6g}{:+.6g}j)", v.real(), v.imag());
    }
    case pluss::codem::ScalarType::Complex128: {
      const auto v = reinterpret_cast<const pluss::codem::Complex128*>(base)[row];
      return pluss::tils::OutputEngine::format("({:.6g}{:+.6g}j)", v.real(), v.imag());
    }
    default:
      return "";
  }
}

bool row_is_valid(const Shelf& shelf, std::int64_t row) {
  if (detail::has_mask(shelf) &&
      !detail::validity_mask(shelf)->host<bool>()[static_cast<std::size_t>(row)]) {
    return false;
  }
  return shelf.kind() != ShelfKind::Duration ||
         shelf.as_duration().host()[static_cast<std::size_t>(row)] !=
             pluss::Duration::kNaT;
}

void bind_sqlite_null(sqlite3_stmt* stmt, const int index) {
  PLUSS_CHECK(sqlite3_bind_null(stmt, index) == SQLITE_OK,
              "DataFrame::sql().execute: sqlite bind null failed");
}

void bind_sqlite_text(sqlite3_stmt* stmt, const int index, const std::string& text) {
  PLUSS_CHECK(sqlite3_bind_text(stmt, index, text.c_str(), static_cast<int>(text.size()), SQLITE_TRANSIENT) == SQLITE_OK,
              "DataFrame::sql().execute: sqlite bind text failed");
}

void bind_shelf_value(sqlite3_stmt* stmt, const int index, const Shelf& shelf, const std::int64_t row) {
  if (!row_is_valid(shelf, row)) {
    bind_sqlite_null(stmt, index);
    return;
  }

  switch (shelf.kind()) {
    case ShelfKind::Series: {
      const auto& series = shelf.as_series();
      const auto* base = series.raw_data();
      switch (series.scalar_type()) {
        case pluss::codem::ScalarType::Bool:
          PLUSS_CHECK(sqlite3_bind_int64(stmt, index, reinterpret_cast<const bool*>(base)[row] ? 1 : 0) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind bool failed");
          return;
        case pluss::codem::ScalarType::Int8:
          PLUSS_CHECK(sqlite3_bind_int64(stmt, index, reinterpret_cast<const std::int8_t*>(base)[row]) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind int8 failed");
          return;
        case pluss::codem::ScalarType::Int16:
          PLUSS_CHECK(sqlite3_bind_int64(stmt, index, reinterpret_cast<const std::int16_t*>(base)[row]) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind int16 failed");
          return;
        case pluss::codem::ScalarType::Int32:
          PLUSS_CHECK(sqlite3_bind_int64(stmt, index, reinterpret_cast<const std::int32_t*>(base)[row]) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind int32 failed");
          return;
        case pluss::codem::ScalarType::Int64:
          PLUSS_CHECK(sqlite3_bind_int64(stmt, index, reinterpret_cast<const std::int64_t*>(base)[row]) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind int64 failed");
          return;
        case pluss::codem::ScalarType::UInt8:
          PLUSS_CHECK(sqlite3_bind_int64(stmt, index, reinterpret_cast<const std::uint8_t*>(base)[row]) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind uint8 failed");
          return;
        case pluss::codem::ScalarType::UInt16:
          PLUSS_CHECK(sqlite3_bind_int64(stmt, index, reinterpret_cast<const std::uint16_t*>(base)[row]) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind uint16 failed");
          return;
        case pluss::codem::ScalarType::UInt32:
          PLUSS_CHECK(sqlite3_bind_int64(stmt, index, reinterpret_cast<const std::uint32_t*>(base)[row]) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind uint32 failed");
          return;
        case pluss::codem::ScalarType::UInt64:
          PLUSS_CHECK(sqlite3_bind_int64(stmt, index, static_cast<sqlite3_int64>(reinterpret_cast<const std::uint64_t*>(base)[row])) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind uint64 failed");
          return;
        case pluss::codem::ScalarType::Float16:
          PLUSS_CHECK(sqlite3_bind_double(stmt,
                                          index,
                                          pluss::codem::float16_to_float(reinterpret_cast<const pluss::codem::Float16*>(base)[row])) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind float16 failed");
          return;
        case pluss::codem::ScalarType::BFloat16:
          PLUSS_CHECK(sqlite3_bind_double(stmt,
                                          index,
                                          pluss::codem::bfloat16_to_float(reinterpret_cast<const pluss::codem::BFloat16*>(base)[row])) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind bfloat16 failed");
          return;
        case pluss::codem::ScalarType::Float32:
          PLUSS_CHECK(sqlite3_bind_double(stmt, index, reinterpret_cast<const float*>(base)[row]) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind float32 failed");
          return;
        case pluss::codem::ScalarType::Float64:
          PLUSS_CHECK(sqlite3_bind_double(stmt, index, reinterpret_cast<const double*>(base)[row]) == SQLITE_OK,
                      "DataFrame::sql().execute: sqlite bind float64 failed");
          return;
        default:
          bind_sqlite_text(stmt, index, series_scalar_text(series, row));
          return;
      }
    }
    case ShelfKind::Note:
      bind_sqlite_text(stmt, index, std::string(shelf.as_note().at(row)));
      return;
    case ShelfKind::Timeline:
      PLUSS_CHECK(sqlite3_bind_int64(
                      stmt,
                      index,
                      static_cast<sqlite3_int64>(shelf.as_timeline().ticks()[static_cast<std::size_t>(row)]))
                      == SQLITE_OK,
                  "DataFrame::sql().execute: sqlite bind timeline failed");
      return;
    case ShelfKind::Duration:
      PLUSS_CHECK(sqlite3_bind_int64(
                      stmt,
                      index,
                      static_cast<sqlite3_int64>(
                          shelf.as_duration().host()[static_cast<std::size_t>(row)]))
                      == SQLITE_OK,
                  "DataFrame::sql().execute: sqlite bind duration failed");
      return;
  }
}

std::string sqlite_declared_type(const Shelf& shelf) {
  switch (shelf.kind()) {
    case ShelfKind::Series: {
      const auto dt = shelf.as_series().dtype();
      if (dt.scalar == pluss::codem::ScalarType::Bool || dt.is_integral()) {
        return "INTEGER";
      }
      if (dt.is_floating()) {
        return "REAL";
      }
      return "TEXT";
    }
    case ShelfKind::Timeline:
    case ShelfKind::Duration:
      return "INTEGER";
    case ShelfKind::Note:
      return "TEXT";
  }
}

void exec_sql(sqlite3* db, std::string_view sql, std::string_view where) {
  char* errmsg = nullptr;
  const auto rc = sqlite3_exec(db, std::string(sql).c_str(), nullptr, nullptr, &errmsg);
  if (rc != SQLITE_OK) {
    const std::string detail = (errmsg != nullptr) ? std::string(errmsg) : std::string(sqlite3_errmsg(db));
    if (errmsg != nullptr) {
      sqlite3_free(errmsg);
    }
    PLUSS_FAIL(std::string(where) + ": " + detail);
  }
}

std::optional<pluss::Series> maybe_validity(const std::vector<bool>& valid) {
  if (std::all_of(valid.begin(), valid.end(), [](const bool v) { return v; })) {
    return std::nullopt;
  }
  return pluss::make_series(valid);
}

std::string hex_blob(const void* data, const int nbytes) {
  const auto* bytes = reinterpret_cast<const unsigned char*>(data);
  static constexpr char kHex[] = "0123456789ABCDEF";
  std::string out;
  out.reserve(static_cast<std::size_t>(nbytes) * 2);
  for (int i = 0; i < nbytes; ++i) {
    out.push_back(kHex[(bytes[i] >> 4) & 0xF]);
    out.push_back(kHex[bytes[i] & 0xF]);
  }
  return out;
}

bool declared_type_is_integer(std::string_view decl) {
  const auto low = lower_ascii_copy(decl);
  return low.find("int") != std::string::npos;
}

bool declared_type_is_float(std::string_view decl) {
  const auto low = lower_ascii_copy(decl);
  return low.find("real") != std::string::npos || low.find("float") != std::string::npos
         || low.find("double") != std::string::npos || low.find("numeric") != std::string::npos
         || low.find("decimal") != std::string::npos;
}

Shelf build_column_shelf(const ColumnCollector& collector) {
  bool saw_text = false;
  bool saw_double = false;
  bool saw_int = false;
  for (const auto& cell : collector.values) {
    if (std::holds_alternative<std::string>(cell)) {
      saw_text = true;
      break;
    }
    if (std::holds_alternative<double>(cell)) {
      saw_double = true;
    } else if (std::holds_alternative<std::int64_t>(cell)) {
      saw_int = true;
    }
  }

  if (!saw_text && !saw_double && !saw_int && collector.declared_type.has_value()) {
    saw_int = declared_type_is_integer(*collector.declared_type);
    saw_double = !saw_int && declared_type_is_float(*collector.declared_type);
  }

  std::vector<bool> valid;
  valid.reserve(collector.values.size());
  for (const auto& cell : collector.values) {
    valid.push_back(!std::holds_alternative<std::monostate>(cell));
  }
  const auto valid_mask = maybe_validity(valid);

  if (saw_text || (!saw_double && !saw_int)) {
    std::vector<std::string> values;
    values.reserve(collector.values.size());
    for (const auto& cell : collector.values) {
      if (const auto* p = std::get_if<std::string>(&cell)) {
        values.push_back(*p);
      } else if (const auto* p = std::get_if<double>(&cell)) {
        values.push_back(pluss::tils::OutputEngine::format("{:.17g}", *p));
      } else if (const auto* p = std::get_if<std::int64_t>(&cell)) {
        values.push_back(std::to_string(*p));
      } else {
        values.emplace_back();
      }
    }
    return valid_mask.has_value() ? Shelf(pluss::make_note(values), *valid_mask) : Shelf(pluss::make_note(values));
  }

  if (saw_double) {
    std::vector<double> values;
    values.reserve(collector.values.size());
    for (const auto& cell : collector.values) {
      if (const auto* p = std::get_if<double>(&cell)) {
        values.push_back(*p);
      } else if (const auto* p = std::get_if<std::int64_t>(&cell)) {
        values.push_back(static_cast<double>(*p));
      } else {
        values.push_back(0.0);
      }
    }
    return valid_mask.has_value() ? Shelf(pluss::make_series(values), *valid_mask) : Shelf(pluss::make_series(values));
  }

  std::vector<std::int64_t> values;
  values.reserve(collector.values.size());
  for (const auto& cell : collector.values) {
    if (const auto* p = std::get_if<std::int64_t>(&cell)) {
      values.push_back(*p);
    } else if (const auto* p = std::get_if<double>(&cell)) {
      values.push_back(static_cast<std::int64_t>(*p));
    } else {
      values.push_back(0);
    }
  }
  return valid_mask.has_value() ? Shelf(pluss::make_series(values), *valid_mask) : Shelf(pluss::make_series(values));
}

std::int64_t estimate_frame_bytes(const DataFrame& frame) {
  constexpr std::int64_t kCellHint = 16;
  const auto cells = frame.ncases() * frame.nfeatures();
  if (cells < 0) {
    return 0;
  }
  if (cells > std::numeric_limits<std::int64_t>::max() / kCellHint) {
    return std::numeric_limits<std::int64_t>::max();
  }
  return cells * kCellHint;
}

void enforce_memory_budget(const DataFrame::SqlOptions& options, const DataFrame& frame, std::string_view stage) {
  if (!options.memory_budget_mb.has_value()) {
    return;
  }
  PLUSS_CHECK(*options.memory_budget_mb > 0, "DataFrame::sql().execute: memory_budget_mb must be > 0");
  const auto budget_bytes = *options.memory_budget_mb * 1024LL * 1024LL;
  PLUSS_CHECK(estimate_frame_bytes(frame) <= budget_bytes,
              "DataFrame::sql().execute: estimated memory exceeds budget at stage '" + std::string(stage) + "'");
}

int sqlite_progress_callback(void* raw) {
  auto* ctx = static_cast<TimeoutContext*>(raw);
  if (ctx == nullptr || ctx->options == nullptr || !ctx->options->timeout_ms.has_value()) {
    return 0;
  }
  const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now() - ctx->start).count();
  return elapsed > *ctx->options->timeout_ms ? 1 : 0;
}

void attach_timeout_handler(sqlite3* db, TimeoutContext* ctx) {
  if (ctx == nullptr || ctx->options == nullptr || !ctx->options->timeout_ms.has_value()) {
    sqlite3_progress_handler(db, 0, nullptr, nullptr);
    return;
  }
  PLUSS_CHECK(*ctx->options->timeout_ms >= 0, "DataFrame::sql().execute: timeout_ms must be >= 0");
  sqlite3_progress_handler(db, 1000, sqlite_progress_callback, ctx);
}

// The text of a row's case label, as SQL sees it in the case column.
std::string case_label_text(const Shelf& labels, std::int64_t row) {
  if (!row_is_valid(labels, row)) return {};
  switch (labels.kind()) {
    case ShelfKind::Series:
      return series_scalar_text(labels.as_series(), row);
    case ShelfKind::Note:
      return std::string(labels.as_note().at(row));
    case ShelfKind::Timeline:
      return pluss::tils::OutputEngine::format("{}", labels.as_timeline().ticks()[static_cast<std::size_t>(row)]);
    case ShelfKind::Duration:
      return pluss::tils::OutputEngine::format("{}", labels.as_duration().host()[static_cast<std::size_t>(row)]);
  }
  return {};
}

// ---------------------------------------------------------------------------
// Zero-copy tables. Each frame is a SQLite virtual table that reads its cells
// from the column buffers when a query asks for them, with the same values the
// row-by-row load produced (integers, floats, text, timeline and duration
// ticks, nulls). Equality constraints (WHERE x = v, join keys) are answered
// from a hash index built on first use; the index may return extra rows,
// because SQLite re-checks every constraint, so it never changes a result.
// ---------------------------------------------------------------------------

enum class CellFamily : std::uint8_t { Integer, Real, Text };

struct VColumn {
  Shelf shelf{};
  pluss::Series series{};                      // CPU, contiguous (Series columns)
  std::optional<pluss::Note> note{};           // Note columns
  std::vector<std::int64_t> ticks{};           // Timeline and Duration columns
  std::vector<bool> valid{};                   // empty: no mask
  CellFamily family{CellFamily::Text};
};

using RowIndex = std::unordered_map<std::string, std::vector<std::int64_t>>;

struct VTable {
  std::string schema{};
  std::vector<VColumn> columns{};  // the features; the case column follows them
  Shelf labels{};
  std::int64_t rows{0};
  std::mutex mutex{};
  std::unordered_map<int, std::shared_ptr<const RowIndex>> indexes{};
};

CellFamily family_of(const Shelf& shelf) {
  switch (shelf.kind()) {
    case ShelfKind::Series: {
      const auto dt = shelf.as_series().dtype();
      if (dt.scalar == pluss::codem::ScalarType::Bool || dt.is_integral()) return CellFamily::Integer;
      if (dt.is_floating()) return CellFamily::Real;
      return CellFamily::Text;
    }
    case ShelfKind::Timeline:
    case ShelfKind::Duration:
      return CellFamily::Integer;
    case ShelfKind::Note:
      return CellFamily::Text;
  }
  return CellFamily::Text;
}

std::unique_ptr<VTable> make_vtable(const DataFrame& frame) {
  auto table = std::make_unique<VTable>();
  const auto names = frame.features();
  table->rows = frame.ncases();
  table->labels = frame.labels().values();
  table->columns.reserve(names.size());
  std::string schema = "CREATE TABLE x(";
  for (const auto& name : names) {
    const auto shelf = frame.features(name);
    VColumn col;
    col.shelf = shelf;
    col.family = family_of(shelf);
    if (detail::has_mask(shelf)) col.valid = detail::validity_mask(shelf)->host<bool>();
    switch (shelf.kind()) {
      case ShelfKind::Series:
        col.series = shelf.as_series().to(pluss::codem::Platform::CPU).contiguous();
        break;
      case ShelfKind::Note:
        col.note.emplace(shelf.as_note());
        break;
      case ShelfKind::Timeline: {
        const auto& ticks = shelf.as_timeline().ticks();
        col.ticks.assign(ticks.begin(), ticks.end());
        break;
      }
      case ShelfKind::Duration: {
        const auto host = shelf.as_duration().host();
        col.ticks.assign(host.begin(), host.end());
        break;
      }
    }
    schema += sql_identifier(name) + " " + sqlite_declared_type(shelf) + ", ";
    table->columns.push_back(std::move(col));
  }
  schema += sql_identifier(kInternalCaseColumn) + " TEXT)";
  table->schema = std::move(schema);
  return table;
}

bool cell_valid(const VColumn& col, std::int64_t row) {
  if (!col.valid.empty() && !col.valid[static_cast<std::size_t>(row)]) return false;
  return col.shelf.kind() != ShelfKind::Duration || col.ticks[static_cast<std::size_t>(row)] != pluss::Duration::kNaT;
}

// The value of a cell in SQLite's terms; the same conversions as bind_shelf_value.
void result_cell(sqlite3_context* ctx, const VTable& table, int column, std::int64_t row) {
  if (column == static_cast<int>(table.columns.size())) {
    const auto text = case_label_text(table.labels, row);
    sqlite3_result_text(ctx, text.data(), static_cast<int>(text.size()), SQLITE_TRANSIENT);
    return;
  }
  const auto& col = table.columns[static_cast<std::size_t>(column)];
  if (!cell_valid(col, row)) {
    sqlite3_result_null(ctx);
    return;
  }
  switch (col.shelf.kind()) {
    case ShelfKind::Series: {
      const auto* base = col.series.raw_data();
      switch (col.series.scalar_type()) {
        case pluss::codem::ScalarType::Bool:
          sqlite3_result_int64(ctx, reinterpret_cast<const bool*>(base)[row] ? 1 : 0);
          return;
        case pluss::codem::ScalarType::Int8:
          sqlite3_result_int64(ctx, reinterpret_cast<const std::int8_t*>(base)[row]);
          return;
        case pluss::codem::ScalarType::Int16:
          sqlite3_result_int64(ctx, reinterpret_cast<const std::int16_t*>(base)[row]);
          return;
        case pluss::codem::ScalarType::Int32:
          sqlite3_result_int64(ctx, reinterpret_cast<const std::int32_t*>(base)[row]);
          return;
        case pluss::codem::ScalarType::Int64:
          sqlite3_result_int64(ctx, reinterpret_cast<const std::int64_t*>(base)[row]);
          return;
        case pluss::codem::ScalarType::UInt8:
          sqlite3_result_int64(ctx, reinterpret_cast<const std::uint8_t*>(base)[row]);
          return;
        case pluss::codem::ScalarType::UInt16:
          sqlite3_result_int64(ctx, reinterpret_cast<const std::uint16_t*>(base)[row]);
          return;
        case pluss::codem::ScalarType::UInt32:
          sqlite3_result_int64(ctx, reinterpret_cast<const std::uint32_t*>(base)[row]);
          return;
        case pluss::codem::ScalarType::UInt64:
          sqlite3_result_int64(ctx, static_cast<sqlite3_int64>(reinterpret_cast<const std::uint64_t*>(base)[row]));
          return;
        case pluss::codem::ScalarType::Float16:
          sqlite3_result_double(ctx, pluss::codem::float16_to_float(reinterpret_cast<const pluss::codem::Float16*>(base)[row]));
          return;
        case pluss::codem::ScalarType::BFloat16:
          sqlite3_result_double(ctx, pluss::codem::bfloat16_to_float(reinterpret_cast<const pluss::codem::BFloat16*>(base)[row]));
          return;
        case pluss::codem::ScalarType::Float32:
          sqlite3_result_double(ctx, reinterpret_cast<const float*>(base)[row]);
          return;
        case pluss::codem::ScalarType::Float64:
          sqlite3_result_double(ctx, reinterpret_cast<const double*>(base)[row]);
          return;
        default: {
          const auto text = series_scalar_text(col.series, row);
          sqlite3_result_text(ctx, text.data(), static_cast<int>(text.size()), SQLITE_TRANSIENT);
          return;
        }
      }
    }
    case ShelfKind::Note: {
      const auto text = col.note->at(row);
      sqlite3_result_text(ctx, text.data(), static_cast<int>(text.size()), SQLITE_TRANSIENT);
      return;
    }
    case ShelfKind::Timeline:
    case ShelfKind::Duration:
      sqlite3_result_int64(ctx, static_cast<sqlite3_int64>(col.ticks[static_cast<std::size_t>(row)]));
      return;
  }
}

// Index keys: numbers that are whole and exactly representable share the key
// of the integer; other numbers key by their bits; text keys by itself.
constexpr double kExactInteger = 9007199254740992.0;  // 2^53

std::string integer_key(std::int64_t v) { return "i" + std::to_string(v); }
std::optional<std::string> real_key(double v) {
  if (std::isnan(v)) return std::nullopt;
  if (v == std::floor(v) && std::fabs(v) < kExactInteger) return integer_key(static_cast<std::int64_t>(v));
  std::uint64_t bits = 0;
  std::memcpy(&bits, &v, sizeof bits);
  return "d" + std::to_string(bits);
}

// The key of a column cell; nullopt for a null (never equal to anything).
std::optional<std::string> cell_key(const VTable& table, int column, std::int64_t row) {
  if (column == static_cast<int>(table.columns.size())) {
    if (!row_is_valid(table.labels, row)) return std::string("t");
    return "t" + case_label_text(table.labels, row);
  }
  const auto& col = table.columns[static_cast<std::size_t>(column)];
  if (!cell_valid(col, row)) return std::nullopt;
  switch (col.shelf.kind()) {
    case ShelfKind::Series: {
      const auto* base = col.series.raw_data();
      switch (col.series.scalar_type()) {
        case pluss::codem::ScalarType::Bool: return integer_key(reinterpret_cast<const bool*>(base)[row] ? 1 : 0);
        case pluss::codem::ScalarType::Int8: return integer_key(reinterpret_cast<const std::int8_t*>(base)[row]);
        case pluss::codem::ScalarType::Int16: return integer_key(reinterpret_cast<const std::int16_t*>(base)[row]);
        case pluss::codem::ScalarType::Int32: return integer_key(reinterpret_cast<const std::int32_t*>(base)[row]);
        case pluss::codem::ScalarType::Int64: return integer_key(reinterpret_cast<const std::int64_t*>(base)[row]);
        case pluss::codem::ScalarType::UInt8: return integer_key(reinterpret_cast<const std::uint8_t*>(base)[row]);
        case pluss::codem::ScalarType::UInt16: return integer_key(reinterpret_cast<const std::uint16_t*>(base)[row]);
        case pluss::codem::ScalarType::UInt32: return integer_key(reinterpret_cast<const std::uint32_t*>(base)[row]);
        case pluss::codem::ScalarType::UInt64:
          return integer_key(static_cast<std::int64_t>(reinterpret_cast<const std::uint64_t*>(base)[row]));
        case pluss::codem::ScalarType::Float16:
          return real_key(pluss::codem::float16_to_float(reinterpret_cast<const pluss::codem::Float16*>(base)[row]));
        case pluss::codem::ScalarType::BFloat16:
          return real_key(pluss::codem::bfloat16_to_float(reinterpret_cast<const pluss::codem::BFloat16*>(base)[row]));
        case pluss::codem::ScalarType::Float32: return real_key(reinterpret_cast<const float*>(base)[row]);
        case pluss::codem::ScalarType::Float64: return real_key(reinterpret_cast<const double*>(base)[row]);
        default: return "t" + series_scalar_text(col.series, row);
      }
    }
    case ShelfKind::Note: return "t" + std::string(col.note->at(row));
    case ShelfKind::Timeline:
    case ShelfKind::Duration: return integer_key(col.ticks[static_cast<std::size_t>(row)]);
  }
  return std::nullopt;
}

CellFamily column_family(const VTable& table, int column) {
  return column == static_cast<int>(table.columns.size()) ? CellFamily::Text
                                                          : table.columns[static_cast<std::size_t>(column)].family;
}

// The key of a looked-up value, or nullopt when the index cannot answer it
// exactly-or-more (a value of another family, a huge integer against reals,
// a NULL): the cursor then scans every row and SQLite filters.
std::optional<std::string> lookup_key(CellFamily family, sqlite3_value* value) {
  switch (sqlite3_value_type(value)) {
    case SQLITE_INTEGER: {
      if (family == CellFamily::Text) return std::nullopt;
      const auto v = static_cast<std::int64_t>(sqlite3_value_int64(value));
      if (family == CellFamily::Real && std::fabs(static_cast<double>(v)) >= kExactInteger) return std::nullopt;
      return integer_key(v);
    }
    case SQLITE_FLOAT: {
      if (family == CellFamily::Text) return std::nullopt;
      const double v = sqlite3_value_double(value);
      if (family == CellFamily::Integer && std::fabs(v) >= kExactInteger) return std::nullopt;
      return real_key(v);
    }
    case SQLITE_TEXT: {
      if (family != CellFamily::Text) return std::nullopt;
      const auto* text = reinterpret_cast<const char*>(sqlite3_value_text(value));
      return "t" + std::string(text != nullptr ? text : "", static_cast<std::size_t>(sqlite3_value_bytes(value)));
    }
    default:
      return std::nullopt;
  }
}

std::shared_ptr<const RowIndex> column_index(VTable& table, int column) {
  std::lock_guard<std::mutex> lock(table.mutex);
  auto& slot = table.indexes[column];
  if (!slot) {
    auto index = std::make_shared<RowIndex>();
    index->reserve(static_cast<std::size_t>(table.rows));
    for (std::int64_t row = 0; row < table.rows; ++row)
      if (auto key = cell_key(table, column, row)) (*index)[*key].push_back(row);
    slot = std::move(index);
  }
  return slot;
}

struct FrameVtab {
  sqlite3_vtab base{};
  VTable* table{nullptr};
};

struct FrameCursor {
  sqlite3_vtab_cursor base{};
  VTable* table{nullptr};
  std::shared_ptr<const RowIndex> index{};
  const std::vector<std::int64_t>* rows{nullptr};  // null: every row
  std::int64_t pos{0};
  std::int64_t end{0};
};

struct SqlWorkspace;

int frame_connect(sqlite3* db, void* aux, int argc, const char* const* argv, sqlite3_vtab** out, char** err);

int frame_best_index(sqlite3_vtab* vtab, sqlite3_index_info* info) {
  const auto* table = reinterpret_cast<FrameVtab*>(vtab)->table;
  for (int i = 0; i < info->nConstraint; ++i) {
    const auto& c = info->aConstraint[i];
    if (!c.usable || c.op != SQLITE_INDEX_CONSTRAINT_EQ || c.iColumn < 0) continue;
    const char* collation = sqlite3_vtab_collation(info, i);
    if (collation != nullptr && sqlite3_stricmp(collation, "BINARY") != 0) continue;
    info->aConstraintUsage[i].argvIndex = 1;
    info->aConstraintUsage[i].omit = 0;  // SQLite re-checks the rows the index returns
    info->idxNum = c.iColumn + 1;
    info->estimatedCost = 10.0;
    info->estimatedRows = 10;
    return SQLITE_OK;
  }
  info->idxNum = 0;
  info->estimatedCost = static_cast<double>(std::max<std::int64_t>(table->rows, 1));
  info->estimatedRows = std::max<std::int64_t>(table->rows, 1);
  return SQLITE_OK;
}

int frame_disconnect(sqlite3_vtab* vtab) {
  delete reinterpret_cast<FrameVtab*>(vtab);
  return SQLITE_OK;
}

int frame_open(sqlite3_vtab* vtab, sqlite3_vtab_cursor** out) {
  auto* cursor = new FrameCursor;
  cursor->table = reinterpret_cast<FrameVtab*>(vtab)->table;
  *out = &cursor->base;
  return SQLITE_OK;
}

int frame_close(sqlite3_vtab_cursor* cur) {
  delete reinterpret_cast<FrameCursor*>(cur);
  return SQLITE_OK;
}

int frame_filter(sqlite3_vtab_cursor* cur, int idx_num, const char*, int argc, sqlite3_value** argv) {
  auto* cursor = reinterpret_cast<FrameCursor*>(cur);
  cursor->rows = nullptr;
  cursor->index.reset();
  cursor->pos = 0;
  cursor->end = cursor->table->rows;
  if (idx_num > 0 && argc == 1) {
    const int column = idx_num - 1;
    if (sqlite3_value_type(argv[0]) == SQLITE_NULL) {
      cursor->end = 0;  // nothing equals NULL
      return SQLITE_OK;
    }
    if (const auto key = lookup_key(column_family(*cursor->table, column), argv[0])) {
      try {
        cursor->index = column_index(*cursor->table, column);
      } catch (...) {
        return SQLITE_NOMEM;
      }
      const auto found = cursor->index->find(*key);
      static const std::vector<std::int64_t> none;
      cursor->rows = found == cursor->index->end() ? &none : &found->second;
      cursor->end = static_cast<std::int64_t>(cursor->rows->size());
    }
  }
  return SQLITE_OK;
}

int frame_next(sqlite3_vtab_cursor* cur) {
  ++reinterpret_cast<FrameCursor*>(cur)->pos;
  return SQLITE_OK;
}

int frame_eof(sqlite3_vtab_cursor* cur) {
  const auto* cursor = reinterpret_cast<FrameCursor*>(cur);
  return cursor->pos >= cursor->end ? 1 : 0;
}

std::int64_t cursor_row(const FrameCursor* cursor) {
  return cursor->rows == nullptr ? cursor->pos : (*cursor->rows)[static_cast<std::size_t>(cursor->pos)];
}

int frame_column(sqlite3_vtab_cursor* cur, sqlite3_context* ctx, int column) {
  const auto* cursor = reinterpret_cast<FrameCursor*>(cur);
  try {
    result_cell(ctx, *cursor->table, column, cursor_row(cursor));
  } catch (...) {
    sqlite3_result_error_nomem(ctx);
  }
  return SQLITE_OK;
}

int frame_rowid(sqlite3_vtab_cursor* cur, sqlite3_int64* rowid) {
  *rowid = cursor_row(reinterpret_cast<FrameCursor*>(cur));
  return SQLITE_OK;
}

// Each field is named and the rest stay zero: the struct has more members in newer SQLite versions (xShadowName,
// xIntegrity), so a list by position compiles with one version and not another.
const sqlite3_module kFrameModule = [] {
  sqlite3_module module{};
  module.iVersion = 0;
  module.xCreate = frame_connect;
  module.xConnect = frame_connect;
  module.xBestIndex = frame_best_index;
  module.xDisconnect = frame_disconnect;
  module.xDestroy = frame_disconnect;
  module.xOpen = frame_open;
  module.xClose = frame_close;
  module.xFilter = frame_filter;
  module.xNext = frame_next;
  module.xEof = frame_eof;
  module.xColumn = frame_column;
  module.xRowid = frame_rowid;
  return module;
}();

// The SQLite database of a query and the tables it reads. The tables outlive
// the database (members are destroyed in reverse order).
struct SqlWorkspace {
  std::vector<std::unique_ptr<VTable>> tables{};
  SqliteDb db{};
  std::mutex run{};  // one statement at a time on this database
};

int frame_connect(sqlite3* db, void* aux, int argc, const char* const* argv, sqlite3_vtab** out, char** err) {
  auto* ws = static_cast<SqlWorkspace*>(aux);
  if (argc < 4) {
    *err = sqlite3_mprintf("pluss_frame: missing table index");
    return SQLITE_ERROR;
  }
  const auto index = static_cast<std::size_t>(std::strtoull(argv[3], nullptr, 10));
  if (index >= ws->tables.size()) {
    *err = sqlite3_mprintf("pluss_frame: unknown table index");
    return SQLITE_ERROR;
  }
  auto* table = ws->tables[index].get();
  const int rc = sqlite3_declare_vtab(db, table->schema.c_str());
  if (rc != SQLITE_OK) return rc;
  auto* vtab = new FrameVtab;
  vtab->table = table;
  *out = &vtab->base;
  return SQLITE_OK;
}


void load_source(SqlWorkspace& ws,
                 const std::string& source_name,
                 const DataFrame& frame,
                 const std::vector<std::string>& case_aliases,
                 const std::size_t source_index) {
  sqlite3* db = ws.db.get();
  const auto internal_name = source_internal_table_name(source_index);
  const auto feature_names = frame.features();
  const auto slot = ws.tables.size();
  ws.tables.push_back(make_vtable(frame));
  exec_sql(db,
           "CREATE VIRTUAL TABLE temp." + sql_identifier(internal_name) + " USING pluss_frame(" + std::to_string(slot) + ")",
           "DataFrame::sql().execute");

  std::string view_sql = "CREATE TEMP VIEW " + sql_identifier(source_name) + " AS SELECT ";
  bool first = true;
  for (const auto& feature_name : feature_names) {
    if (!first) {
      view_sql += ", ";
    }
    first = false;
    view_sql += sql_identifier(feature_name);
  }
  for (const auto& alias : visible_case_aliases(frame, case_aliases)) {
    if (!first) {
      view_sql += ", ";
    }
    first = false;
    view_sql += sql_identifier(kInternalCaseColumn) + " AS " + sql_identifier(alias);
  }
  view_sql += " FROM " + sql_identifier(internal_name);
  exec_sql(db, view_sql, "DataFrame::sql().execute");
}

std::string rewrite_case_alias_references(std::string_view statement,
                                          const std::vector<std::string>& case_aliases) {
  if (case_aliases.empty()) {
    return std::string(statement);
  }

  std::unordered_set<std::string> alias_lookup;
  alias_lookup.reserve(case_aliases.size());
  for (const auto& alias : case_aliases) {
    alias_lookup.insert(lower_ascii_copy(alias));
  }

  const auto toks = tokenize_sql(statement);
  if (toks.empty()) {
    return std::string(statement);
  }

  std::string out;
  out.reserve(statement.size() + case_aliases.size() * 8);
  std::size_t cursor = 0;
  for (std::size_t i = 0; i < toks.size(); ++i) {
    const auto& tok = toks[i];
    out.append(statement.substr(cursor, tok.begin - cursor));
    cursor = tok.end;

    std::string replacement = tok.text;
    bool changed = false;

    if (tok.kind == SqlTokenKind::Word) {
      const auto dot = tok.text.rfind('.');
      if (dot != std::string::npos && dot + 1 < tok.text.size()) {
        const auto suffix = lower_ascii_copy(std::string_view(tok.text).substr(dot + 1));
        if (alias_lookup.contains(suffix)) {
          replacement = tok.text.substr(0, dot + 1) + "\"" + tok.text.substr(dot + 1) + "\"";
          changed = true;
        }
      } else if (alias_lookup.contains(lower_ascii_copy(tok.text))) {
        const bool is_case_when = token_is_word(tok, "case") && i + 1 < toks.size() && token_is_word(toks[i + 1], "when");
        if (!is_case_when) {
          replacement = "\"" + tok.text + "\"";
          changed = true;
        }
      }
    }

    out += changed ? replacement : std::string(statement.substr(tok.begin, tok.end - tok.begin));
  }
  out.append(statement.substr(cursor));
  return out;
}

std::vector<ColumnCollector> collect_sqlite_rows(sqlite3* db,
                                                 std::string_view statement,
                                                 const DataFrame::SqlOptions& options,
                                                 TimeoutContext* timeout) {
  sqlite3_stmt* raw = nullptr;
  const char* tail = nullptr;
  const auto rc = sqlite3_prepare_v2(db, std::string(statement).c_str(), -1, &raw, &tail);
  PLUSS_CHECK(rc == SQLITE_OK,
              "DataFrame::sql().execute: sqlite prepare failed: " + std::string(sqlite3_errmsg(db)));
  SqliteStmt stmt(raw);

  PLUSS_CHECK(trim_ascii(tail != nullptr ? std::string_view(tail) : std::string_view()).empty(),
              "DataFrame::sql().execute: only one SQL statement is allowed per execute() call");

  const auto ncols = sqlite3_column_count(stmt.get());
  PLUSS_CHECK(ncols > 0,
              "DataFrame::sql().execute: statement did not produce a result set");

  std::vector<ColumnCollector> collectors;
  collectors.reserve(static_cast<std::size_t>(ncols));
  for (int i = 0; i < ncols; ++i) {
    const auto* raw_name = sqlite3_column_name(stmt.get(), i);
    const auto* raw_decl = sqlite3_column_decltype(stmt.get(), i);
    collectors.push_back(ColumnCollector{
        .name = raw_name != nullptr ? std::string(raw_name) : pluss::tils::OutputEngine::format("column_{}", i),
        .declared_type = raw_decl != nullptr ? std::optional<std::string>(raw_decl) : std::nullopt,
        .values = {},
    });
  }

  while (true) {
    const auto step_rc = sqlite3_step(stmt.get());
    if (step_rc == SQLITE_DONE) {
      break;
    }
    if (step_rc == SQLITE_INTERRUPT && options.timeout_ms.has_value()) {
      const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::steady_clock::now() - timeout->start).count();
      PLUSS_CHECK(elapsed <= *options.timeout_ms,
                  "DataFrame::sql().execute: timeout exceeded during SQL execution");
    }
    PLUSS_CHECK(step_rc == SQLITE_ROW,
                "DataFrame::sql().execute: sqlite step failed: " + std::string(sqlite3_errmsg(db)));

    for (int i = 0; i < ncols; ++i) {
      auto& collector = collectors[static_cast<std::size_t>(i)];
      switch (sqlite3_column_type(stmt.get(), i)) {
        case SQLITE_NULL:
          collector.values.emplace_back(std::monostate{});
          break;
        case SQLITE_INTEGER:
          collector.values.emplace_back(static_cast<std::int64_t>(sqlite3_column_int64(stmt.get(), i)));
          break;
        case SQLITE_FLOAT:
          collector.values.emplace_back(sqlite3_column_double(stmt.get(), i));
          break;
        case SQLITE_TEXT: {
          const auto* raw_text = reinterpret_cast<const char*>(sqlite3_column_text(stmt.get(), i));
          const auto nbytes = sqlite3_column_bytes(stmt.get(), i);
          collector.values.emplace_back(
              raw_text != nullptr ? std::string(raw_text, raw_text + nbytes) : std::string());
          break;
        }
        case SQLITE_BLOB:
        default:
          collector.values.emplace_back(hex_blob(sqlite3_column_blob(stmt.get(), i), sqlite3_column_bytes(stmt.get(), i)));
          break;
      }
    }
  }

  return collectors;
}

DataFrame build_result_frame(std::vector<ColumnCollector> collectors,
                             const DataFrame::SqlOptions& options,
                             const ProjectionHints& projection_hints) {
  if (projection_hints.parsed && !projection_hints.star_only
      && projection_hints.output_names.size() == collectors.size()) {
    for (std::size_t i = 0; i < collectors.size(); ++i) {
      collectors[i].name = projection_hints.output_names[i];
    }
  }

  std::vector<ColumnCollector> filtered;
  filtered.reserve(collectors.size());
  for (auto& collector : collectors) {
    if (projection_hints.star_only
        && std::find(options.case_axis_aliases.begin(), options.case_axis_aliases.end(), collector.name)
               != options.case_axis_aliases.end()) {
      continue;
    }
    filtered.push_back(std::move(collector));
  }

  std::unordered_map<std::string, std::size_t> name_to_pos;
  std::vector<std::pair<std::string, Shelf>> cols;
  cols.reserve(filtered.size());
  for (auto& collector : filtered) {
    auto out_name = collector.name;
    const auto it = name_to_pos.find(out_name);
    if (it != name_to_pos.end()) {
      switch (options.collision_policy) {
        case DataFrame::SqlOptions::CollisionPolicy::Error:
          PLUSS_FAIL("DataFrame::sql().execute: duplicate projected column name '" + out_name + "'");
        case DataFrame::SqlOptions::CollisionPolicy::Overwrite:
          cols[it->second].second = build_column_shelf(collector);
          continue;
        case DataFrame::SqlOptions::CollisionPolicy::Suffix: {
          std::size_t k = 2;
          std::string candidate = pluss::tils::OutputEngine::format("{}_{}", out_name, k);
          while (name_to_pos.find(candidate) != name_to_pos.end()) {
            ++k;
            candidate = pluss::tils::OutputEngine::format("{}_{}", out_name, k);
          }
          out_name = std::move(candidate);
          break;
        }
      }
    }

    name_to_pos.emplace(out_name, cols.size());
    cols.emplace_back(out_name, build_column_shelf(collector));
  }

  auto out = DataFrame(std::move(cols));
  if (options.max_result_rows.has_value() && out.ncases() > *options.max_result_rows) {
    out = out.slice(0, *options.max_result_rows);
  }
  enforce_memory_budget(options, out, "result");
  return out;
}

std::shared_ptr<SqlWorkspace> build_sqlite_workspace(const DataFrame& primary_frame,
                                                     const DataFrame::SqlOptions& options) {
  auto ws = std::make_shared<SqlWorkspace>();
  sqlite3* raw_db = nullptr;
  PLUSS_CHECK(sqlite3_open(":memory:", &raw_db) == SQLITE_OK,
              "DataFrame::sql().execute: failed to open in-memory sqlite database");
  ws->db.reset(raw_db);
  PLUSS_CHECK(sqlite3_create_module_v2(raw_db, "pluss_frame", &kFrameModule, ws.get(), nullptr) == SQLITE_OK,
              "DataFrame::sql().execute: failed to register the frame tables");

  exec_sql(raw_db, "PRAGMA temp_store = MEMORY", "DataFrame::sql().execute");

  std::size_t source_index = 0;
  load_source(*ws, std::string(kPrimarySourceName), primary_frame, options.case_axis_aliases, source_index++);
  for (const auto& alias : options.primary_source_names) {
    exec_sql(raw_db,
             "CREATE TEMP VIEW " + sql_identifier(alias) + " AS SELECT * FROM " + sql_identifier(kPrimarySourceName),
             "DataFrame::sql().execute");
  }
  for (const auto& binding : options.sources) {
    PLUSS_CHECK(binding.frame != nullptr,
                "DataFrame::sql().execute: source '" + binding.name + "' is bound to null DataFrame");
    load_source(*ws, binding.name, *binding.frame, options.case_axis_aliases, source_index++);
  }
  return ws;
}

} // namespace

namespace detail {

std::string sql_primary_source_name(std::string_view statement, const DataFrame::SqlOptions& options) {
  const auto rendered = apply_sql_params(statement, options);
  const auto expanded = maybe_expand_table_name(rendered, options);
  const auto trimmed = trim_ascii(expanded);
  if (trimmed.empty()) {
    return {};
  }
  if (is_simple_identifier(trimmed)) {
    return trimmed;
  }

  const auto toks = tokenize_sql(trimmed);
  std::int64_t depth = 0;
  for (std::size_t i = 0; i + 1 < toks.size(); ++i) {
    const auto& tok = toks[i];
    if (tok.kind == SqlTokenKind::Punct && tok.text == "(") {
      ++depth;
      continue;
    }
    if (tok.kind == SqlTokenKind::Punct && tok.text == ")") {
      --depth;
      continue;
    }
    if (depth == 0 && token_is_word(tok, "from")) {
      return parse_identifier_token(toks[i + 1], "DataFrame::sql().execute FROM");
    }
  }
  return {};
}

} // namespace detail

DataFrameSqlAccessor::DataFrameSqlAccessor(DataFrame frame, DataFrame::SqlOptions options)
    : frame_(std::move(frame)),
      options_(std::move(options)) {}

namespace {

// Runs one statement on a workspace (its tables already registered).
DataFrame execute_on(SqlWorkspace& ws, const DataFrame::SqlOptions& options_, std::string_view statement) {
  std::lock_guard<std::mutex> one_at_a_time(ws.run);
  const auto t0 = std::chrono::steady_clock::now();
  const auto rendered = apply_sql_params(statement, options_);
  auto sql = maybe_expand_table_name(rendered, options_);
  sql = rewrite_case_alias_references(sql, options_.case_axis_aliases);
  sql = trim_ascii(sql);
  PLUSS_CHECK(!sql.empty(), "DataFrame::sql().execute: SQL statement cannot be empty");

  if (options_.diagnostics_trace_tokens) {
    const auto toks = tokenize_sql(sql);
    std::string token_dump;
    token_dump.reserve(toks.size() * 12);
    for (std::size_t i = 0; i < toks.size(); ++i) {
      token_dump += toks[i].text;
      if (i + 1 < toks.size()) {
        token_dump += " | ";
      }
    }
    ::pluss::codem::warn("sql.trace.tokens: " + token_dump);
  }

  sqlite3* db = ws.db.get();
  TimeoutContext timeout{
      .start = t0,
      .options = &options_,
  };
  attach_timeout_handler(db, &timeout);

  if (options_.diagnostics_explain || options_.diagnostics_trace_plan) {
    ::pluss::codem::warn(format_explain_query_plan(db, sql));
  }

  const auto projection_hints = parse_projection_hints(sql);
  auto collectors = collect_sqlite_rows(db, sql, options_, &timeout);
  auto out = build_result_frame(std::move(collectors), options_, projection_hints);

  if (options_.result_mode == DataFrame::SqlOptions::ResultMode::Chunked) {
    ::pluss::codem::warn(pluss::tils::OutputEngine::format("sql.result_mode=Chunked requested (chunk_rows={}) but execute() "
                                     "returns a materialized DataFrame",
                                     options_.chunk_rows));
  }

  if (options_.diagnostics_profile) {
    const auto total_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - t0).count();
    ::pluss::codem::warn(
        pluss::tils::OutputEngine::format("sql.profile: total={}ms rows={}", total_ms, out.ncases()));
  }

  return out;
}

} // namespace

DataFrame DataFrameSqlAccessor::execute(std::string_view statement) const {
  return execute_on(*build_sqlite_workspace(frame_, options_), options_, statement);
}

DataFrameSqlPrepared DataFrameSqlAccessor::prepare(std::string_view statement) const {
  return DataFrameSqlPrepared(frame_, options_, std::string(statement));
}

DataFrameSqlPrepared::DataFrameSqlPrepared(DataFrame frame,
                                           DataFrame::SqlOptions options,
                                           std::string statement_template)
    : frame_(std::move(frame)),
      options_(std::move(options)),
      statement_template_(std::move(statement_template)),
      workspace_(build_sqlite_workspace(frame_, options_)) {}

DataFrame DataFrameSqlPrepared::execute() const {
  return execute_on(*std::static_pointer_cast<SqlWorkspace>(workspace_), options_, statement_template_);
}

DataFrame DataFrameSqlPrepared::execute(
    std::unordered_map<std::string, DataFrame::SqlOptions::SqlParam> params) const {
  auto opts = options_;
  for (auto& [k, v] : params) {
    opts.params[k] = std::move(v);
  }
  return execute_on(*std::static_pointer_cast<SqlWorkspace>(workspace_), opts, statement_template_);
}

DataFrame DataFrameSqlPrepared::execute(
    std::unordered_map<std::string, DataFrame::SqlOptions::SqlParam> params,
    std::unordered_map<std::string, std::string> identifier_params) const {
  auto opts = options_;
  for (auto& [k, v] : params) {
    opts.params[k] = std::move(v);
  }
  for (auto& [k, v] : identifier_params) {
    opts.identifier_params[k] = std::move(v);
  }
  return execute_on(*std::static_pointer_cast<SqlWorkspace>(workspace_), opts, statement_template_);
}

DataFrameSqlAccessor DataFrame::sql(SqlOptions options) const {
  return DataFrameSqlAccessor(*this, std::move(options));
}

DataFrameSqlAccessor DataFrame::sql() const {
  return DataFrameSqlAccessor(*this, SqlOptions{});
}

DataFrameSqlPrepared DataFrame::prep_sql(std::string_view statement) const {
  return sql().prepare(statement);
}

DataFrameSqlPrepared DataFrame::prep_sql(std::string_view statement, SqlOptions options) const {
  return sql(std::move(options)).prepare(statement);
}

} // namespace pluss::table
