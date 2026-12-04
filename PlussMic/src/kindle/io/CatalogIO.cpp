#include "kindle/catalog.h"

#include <iostream>
#include <ostream>

#include "scribble/registry.h"
#include "scribble/RegistryAccess.h"
#include "loader/Loader.h"
#include "kindle/display/Display.h"
#include "kindle/display/GridModel.h"
#include "table/DataFrame.h"
#include "table/display/Display.h"
#include <pluss/tils/kit/output.h>

namespace pluss::kindle {

namespace {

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

// A ragged catalog has no rectangle to write. Each stream shorter than the longest is written as text, its own records as
// they are (a null stays an empty cell) and then the absent-cell token for the records it does not have, so a reader that
// knows the token (Catalog's loaders) gives back streams of their own lengths, and a person opening the file sees
// which cells are absent and which are missing.
Catalog with_absent_cells(const Catalog& catalog) {
  const std::int64_t longest = catalog.maxentries();
  std::vector<std::pair<std::string, Stream>> streams;
  for (const auto& key : catalog.keys()) {
    const Stream stream = catalog.keys(key);
    const std::int64_t own = stream.size();
    if (own == longest) {
      streams.emplace_back(key, stream);
      continue;
    }
    const Stream text = stream.cast().note();
    const pluss::Note& note = text.as_note();
    const auto present = stream.notnull().as_series().to(pluss::pCPU, pluss::ScalarType::Float64).contiguous().host<double>().array().data;
    std::vector<std::string> cells(static_cast<std::size_t>(longest));
    std::vector<double> valid(static_cast<std::size_t>(longest), 1.0);
    for (std::int64_t i = 0; i < longest; ++i) {
      if (i < own) {
        valid[static_cast<std::size_t>(i)] = present[static_cast<std::size_t>(i)];
        cells[static_cast<std::size_t>(i)] = std::string(note.at(i));
      } else {
        cells[static_cast<std::size_t>(i)] = std::string(kAbsentCell);
      }
    }
    std::vector<bool> mask(valid.size());
    for (std::size_t i = 0; i < valid.size(); ++i) mask[i] = valid[i] != 0.0;
    streams.emplace_back(key, Stream(pluss::make_note(cells, {longest}), pluss::make_series(mask)));
  }
  return Catalog(std::move(streams));
}

pluss::table::DataFrame catalog_to_io_frame(const Catalog& source) {
  const Catalog catalog = source.minentries() == source.maxentries() ? source : with_absent_cells(source);
  TabelizePolicy policy;
  policy.align = Align::Outer;
  policy.align_by = AlignBy::Pos;
  policy.fill = FillPolicy::Null;
  policy.dtype = DTypePolicy::BestEffort;
  policy.collision = CollisionPolicy::Suffix;
  policy.include_label_feature = false;
  return catalog.tabelize(policy);
}

} // namespace

pluss::scribble::Registry Catalog::scribbelize() const {
  PLUSS_CHECK(defined(), "Catalog::scribbelize: catalog undefined");
  // Payloads shared, entry labels become state labels, the carried policy carries on.
  auto out = pluss::scribble::detail::RegistryAccess::registry(*this, pluss::scribble::Registry{});
  if (auto policy = ragged()) out = out.ragged(*policy);
  return out;
}

void Catalog::display() const {
  show(std::cout);
}

void Catalog::info() const {
  display::print(std::cout, *this);
}

void Catalog::save_csv(std::string_view filename) const {
  save_csv(filename, {});
}

void Catalog::save_csv(std::string_view filename, const pluss::loader::Config& config) const {
  catalog_to_io_frame(*this).save_csv(filename, config);
}

void Catalog::save_txt(std::string_view filename) const {
  save_txt(filename, {});
}

void Catalog::save_txt(std::string_view filename, const pluss::loader::Config& config) const {
  catalog_to_io_frame(*this).save_txt(filename, config);
}

void Catalog::save_excel(std::string_view filename) const {
  save_excel(filename, {});
}

void Catalog::save_excel(std::string_view filename, const pluss::loader::Config& config) const {
  catalog_to_io_frame(*this).save_excel(filename, config);
}

void Catalog::save_json(std::string_view filename) const {
  save_json(filename, {});
}

void Catalog::save_json(std::string_view filename, const pluss::loader::Config& config) const {
  catalog_to_io_frame(*this).save_json(filename, config);
}

void Catalog::save_parquet(std::string_view filename) const {
  save_parquet(filename, {});
}

void Catalog::save_parquet(std::string_view filename, const pluss::loader::Config& config) const {
  catalog_to_io_frame(*this).save_parquet(filename, config);
}

void Catalog::save_as(std::string_view target_type,
                      std::string_view filename,
                      const pluss::loader::Config& config) const {
  catalog_to_io_frame(*this).save_as(target_type, filename, config);
}

std::string Catalog::to_string() const {
  return display::render(*this);
}

std::string Catalog::to_json() const {
  if (!defined()) return "{ \"_type\": \"Catalog\", \"defined\": false }";

  std::ostringstream oss;
  oss << "{\n";
  oss << "  \"_type\": \"Catalog\",\n";
  oss << "  \"defined\": true,\n";
  oss << "  \"nkeys\": " << nkeys() << ",\n";
  if (minentries() == maxentries()) {
    oss << "  \"nrecords\": " << nentries() << ",\n";
  } else {
    // Streams of different lengths have no one record count: say each stream's own, and the range.
    oss << "  \"nrecords\": null,\n";
    oss << "  \"min_records\": " << minentries() << ",\n";
    oss << "  \"max_records\": " << maxentries() << ",\n";
  }
  oss << "  \"keys\": [";
  const auto& names = keys();
  for (std::size_t i = 0; i < names.size(); ++i) {
    if (i == 0) oss << "\n";
    oss << "    \"" << json_escape(names[i]) << "\"";
    if (i + 1 < names.size()) oss << ",";
    oss << "\n";
  }
  if (!names.empty()) oss << "  ";
  oss << "],\n";
  oss << "  \"streams\": [";
  for (std::size_t i = 0; i < names.size(); ++i) {
    if (i == 0) oss << "\n";
    oss << "    {\n";
    oss << "      \"key\": \"" << json_escape(names[i]) << "\",\n";
    oss << "      \"value\": " << at(names[i]).to_json() << "\n";
    oss << "    }";
    if (i + 1 < names.size()) oss << ",";
    oss << "\n";
  }
  if (!names.empty()) oss << "  ";
  oss << "]\n";
  oss << "}";
  return oss.str();
}

void Catalog::show(std::ostream& os) const { display::print(os, *this); }

pluss::table::display::ModelPage catalog_page(const Catalog& catalog) {
  PLUSS_CHECK(catalog.defined(), "Catalog::show: catalog undefined");
  // The keys side by side as a ragged grid: each column is as long as its own stream and nothing is padded.
  std::vector<std::pair<std::string, std::shared_ptr<const pluss::table::Shelf>>> streams;
  for (const auto& name : catalog.keys()) {
    streams.emplace_back(name, std::make_shared<const pluss::table::Shelf>(catalog.keys(name).to_shelf()));
  }
  return pluss::table::display::ragged_model_page("Catalog", "keys", "key", "entries",
                                                  std::make_shared<display::CatalogGridModel>(catalog), std::move(streams));
}

void Catalog::show() const {
  // In a notebook a catalog is a ragged HTML grid, not a window.
  if (pluss::table::display::show_in_notebook(pluss::table::display::render_notebook_html(*this))) {
    return;
  }
  const auto page = catalog_page(*this);
  // A catalog is not a DataFrame, and opens in Ember so it looks like it unless a default theme was set.
  pluss::table::display::DisplayOptions options;
  if (pluss::table::display::default_theme() == pluss::table::display::DisplayTheme::Default) {
    options.theme = pluss::table::display::DisplayTheme::Ember;
  }
  if (!pluss::table::display::show_model(page, options)) {
    show(std::cout);
  }
}

std::ostream& operator<<(std::ostream& os, const Catalog& catalog) {
  catalog.show(os);
  return os;
}

} // namespace pluss::kindle

namespace pluss::table::display {

// A catalog in a notebook: the keys side by side as a grid, each column exactly as long as its own stream, blank where a
// stream has no entry (which is not a NULL), under a footer that says how ragged it is.
std::string render_notebook_html(const pluss::kindle::Catalog& catalog) {
  if (!catalog.defined()) {
    return "<div class=\"pluss-table\">Catalog &lt;undefined&gt;</div>";
  }
  const pluss::kindle::display::CatalogGridModel model(catalog);
  const auto entries = model.shortest() == model.longest()
                           ? pluss::tils::OutputEngine::format("{} entries", model.longest())
                           : pluss::tils::OutputEngine::format("{} to {} entries", model.shortest(), model.longest());
  return render_notebook_html(model, pluss::tils::OutputEngine::format("{} keys &middot; {}", model.keys(), entries));
}

}  // namespace pluss::table::display
