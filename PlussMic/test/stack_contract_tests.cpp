#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "pluss/pluss.h"

namespace {
void require(bool value, const char* message) {
  if (!value) throw std::runtime_error(message);
}

template <class F>
void require_pluss_error(F&& fn, const char* message) {
  try {
    fn();
  } catch (const pluss::Error&) {
    return;
  }
  throw std::runtime_error(message);
}
} // namespace

int main() {
  try {
    using pluss::table::Atlas;
    using pluss::table::DataFrame;
    using pluss::table::Shelf;
    const auto first = DataFrame({{"value", Shelf(pluss::make_series(std::vector<double>{1, 2}))}});
    const auto second = DataFrame({{"value", Shelf(pluss::make_series(std::vector<double>{3, 4}))}});
    const auto labels = Shelf(pluss::make_note({"day one", "day two"}));
    const Atlas dense({first, second}, labels);

    require(dense.slice_frames(1, 2).frame(0).features("value").as_series().host<double>()[0] == 3,
            "validated Atlas slice changed its data");
    require(dense.slice_frames(1, 2).axis0_labels()->size() == 1,
            "validated Atlas slice lost its depth label");
    require(dense.sort_depth(false).frame(0).features("value").as_series().host<double>()[0] == 3,
            "validated Atlas sort changed its frame order");
    require(dense.relabel_depth(labels).depth() == 2, "validated Atlas relabel failed");
    require(dense.sum_depth().features("value").as_series().host<double>()[0] == 4,
            "Atlas depth sum changed a cell");
    require(dense.mean_depth().features("value").as_series().host<double>()[1] == 3,
            "Atlas depth mean changed a cell");
    require(dense.kindelize().sum_depth().keys("value").to_shelf().as_series().host<double>()[0] == 4,
            "Archive strict-cube depth sum diverged from Atlas");
    const auto archive = dense.kindelize();
    const pluss::kindle::Archive unlabeled_archive({first.kindelize(), second.kindelize()});
    const auto default_depth_labels = unlabeled_archive.label().values().as_series().host<std::int64_t>();
    require(!unlabeled_archive.label().has() && default_depth_labels == std::vector<std::int64_t>({0, 1}),
            "Archive did not expose positional depth labels when none were set");
    require(unlabeled_archive.label().range().label().has(),
            "Archive::label().range did not install positional depth labels");
    const auto other_depth = pluss::kindle::Stream(pluss::make_note({"day two", "day three"}));
    require(archive.label().unite(other_depth).size() == 3 &&
                archive.label().intersect(other_depth).size() == 1 &&
                archive.label().diff(other_depth).size() == 1,
            "Archive depth-label set operations diverged from Atlas");
    require(archive.label().unite(other_depth).to_shelf()
                .eq(dense.label().unite(other_depth.to_shelf())).all().to_int() != 0,
            "Archive and Atlas depth-label union returned different values");
    const auto repeated_depth = Shelf(pluss::make_note({"same", "same"}));
    const auto target_depth = Shelf(pluss::make_note({"same"}));
    const auto repeated_atlas = dense.relabel_depth(repeated_depth);
    const auto repeated_archive = repeated_atlas.kindelize();
    require(repeated_archive.label().align(pluss::kindle::Stream::from_shelf(target_depth))
                .catalog(0).keys("value").to_shelf().as_series().host<double>()[0] ==
                repeated_atlas.align_depth(target_depth).frame(0).features("value").as_series().host<double>()[0],
            "Archive and Atlas chose different occurrences of a repeated depth label");
    require(archive.slice_depth(0, 1).squeeze().keys("value").size() == 2,
            "Archive::squeeze did not return its only Catalog");
    require_pluss_error([&] { (void)archive.squeeze(); },
                        "Archive::squeeze accepted more than one Catalog");
    require(archive.flow([](const pluss::kindle::Archive& value) { return value.head(1); }).depth() == 1,
            "Archive::flow did not return the callback's Archive");
    require(archive.map([](const pluss::kindle::StreamValue& value) { return value; })
                .catalog(1).keys("value").to_shelf().as_series().host<double>()[0] == 3,
            "Archive::map did not preserve mapped Catalog values");
    auto valid = pluss::series::zeros({2}, pluss::codem::ScalarType::Bool);
    auto* valid_bits = reinterpret_cast<bool*>(valid.raw_data());
    valid_bits[0] = true;
    const Atlas nullable({DataFrame({{"value", Shelf(pluss::make_series(std::vector<double>{1, 2}), valid)}}), second});
    require(nullable.sum_depth().features("value").as_series().host<double>()[1] == 4,
            "Atlas depth sum did not skip a null");
    require(nullable.sum_depth(false).features("value").isnull().as_series().host<bool>()[1],
            "Atlas depth sum did not propagate a null");
    require(nullable.mean_depth().features("value").as_series().host<double>()[1] == 4,
            "Atlas depth mean used nulls in its divisor");
    const auto nullable_archive = nullable.kindelize();
    require(nullable_archive.sum_depth().keys("value").to_shelf().as_series().host<double>()[1] ==
                nullable.sum_depth().features("value").as_series().host<double>()[1],
            "Archive and Atlas skipped nulls differently in depth sum");
    pluss::kindle::ArchiveDepthReduceOptions propagate;
    propagate.entries.skipnull = false;
    require(nullable_archive.sum_depth(propagate).keys("value").to_shelf().isnull().as_series().host<bool>()[1] ==
                nullable.sum_depth(false).features("value").isnull().as_series().host<bool>()[1],
            "Archive and Atlas propagated nulls differently in depth sum");
    require_pluss_error([&] { (void)Atlas({DataFrame({{"text", Shelf(pluss::make_note({"a"}))}})}).sum_depth(); },
                        "Atlas numeric depth sum accepted text");
    require_pluss_error([&] { (void)dense.relabel_depth(Shelf(pluss::make_note({"only one"}))); },
                        "Atlas accepted a short depth label");
    require_pluss_error([&] {
      (void)Atlas({first, DataFrame({{"other", Shelf(pluss::make_series(std::vector<double>{3, 4}))}})});
    }, "Atlas accepted a changed schema");
    const auto case_a = Shelf(pluss::make_note({"contract A", "contract B"}));
    const auto case_b = Shelf(pluss::make_note({"contract B", "contract A"}));
    const auto labeled_first = DataFrame({{"value", Shelf(pluss::make_series(std::vector<double>{1, 2}))}}, case_a);
    const auto labeled_second = DataFrame({{"value", Shelf(pluss::make_series(std::vector<double>{3, 4}))}}, case_a);
    require(Atlas({labeled_first, labeled_second}).sum_depth().labels().values().eq(case_a).all(false).to_int() != 0,
            "Atlas depth sum lost case identity");
    require_pluss_error([&] {
      (void)Atlas({labeled_first,
                   DataFrame({{"value", Shelf(pluss::make_series(std::vector<double>{3, 4}))}}, case_b)});
    }, "Atlas accepted mismatched case identities");

    const auto direct_axel = dense.scribbelize();
    int atlas_map_calls = 0;
    int axel_map_calls = 0;
    const auto atlas_mapped = nullable.map([&](const pluss::table::ShelfValue& value) {
      ++atlas_map_calls;
      return value;
    });
    const auto axel_mapped = nullable.scribbelize().map([&](const pluss::scribble::SlotValue& value) {
      ++axel_map_calls;
      return value;
    });
    require(atlas_map_calls == 3 && axel_map_calls == atlas_map_calls,
            "Axel::map visited a different set of values than Atlas::map");
    require(axel_mapped.tabelize().frame(0).features("value").isnull().as_series().host<bool>()[1] ==
                atlas_mapped.frame(0).features("value").isnull().as_series().host<bool>()[1],
            "Axel::map changed null handling on a strict cube");
    const auto via_archive = dense.kindelize().scribbelize();
    require(direct_axel.depth() == via_archive.depth(), "direct Atlas to Axel changed depth");
    require(direct_axel.labels().has_value(), "direct Atlas to Axel lost depth labels");
    require(direct_axel.registry(1).fields("value").size() == 2,
            "direct Atlas to Axel changed a field");
    require(direct_axel.dloc(1).fields("value").size() == 2,
            "Axel::dloc did not select the requested registry");
    require(direct_axel.slice(0, 1).squeeze().fields("value").size() == 2,
            "Axel::squeeze did not return its only registry");
    require_pluss_error([&] { (void)direct_axel.squeeze(); },
                        "Axel::squeeze accepted more than one registry");
    require(direct_axel.flow([](const pluss::scribble::Axel& value) { return value.head(1); }).depth() == 1,
            "Axel::flow did not return the callback's Axel");
    require(direct_axel.sum_depth().fields("value").tabelize().as_series().host<double>()[0] ==
                dense.sum_depth().features("value").as_series().host<double>()[0],
            "Axel strict-cube depth sum diverged from Atlas");
    require(direct_axel.mean_depth().fields("value").tabelize().as_series().host<double>()[1] ==
                dense.mean_depth().features("value").as_series().host<double>()[1],
            "Axel strict-cube depth mean diverged from Atlas");
    const auto roundtrip = direct_axel.tabelize();
    require(roundtrip.depth() == 2 && roundtrip.axis0_labels()->size() == 2,
            "direct Axel to Atlas lost depth labels");
    require(roundtrip.frame(1).features("value").as_series().host<double>()[1] == 4,
            "direct Axel to Atlas changed a cell");

    const pluss::scribble::Axel mixed_axel({
        pluss::scribble::Registry({{"value", pluss::scribble::Slot({
            pluss::make_series(1.0), pluss::make_note("text")})}}),
        pluss::scribble::Registry({{"value", pluss::scribble::Slot({
            pluss::make_series(3.0), pluss::make_series(4.0)})}}),
    });
    require_pluss_error([&] { (void)mixed_axel.sum_depth(); },
                        "Axel depth sum silently accepted mixed kinds");
    pluss::scribble::AxelDepthReduceOptions numeric_only;
    numeric_only.states.kinds = pluss::scribble::Policy::series_only;
    require(mixed_axel.sum_depth(numeric_only).fields("value").tabelize()
                .as_series().host<double>() == std::vector<double>({4.0, 4.0}),
            "Axel depth sum did not select numeric cells from mixed Slots");

    // A panel can have a rectangular cross-section on each date and still
    // change its contract universe or available fields between dates.
    const auto later = DataFrame({
        {"value", Shelf(pluss::make_series(std::vector<double>{5, 6, 7}))},
        {"volume", Shelf(pluss::make_series(std::vector<double>{8, 9, 10}))},
    });
    const auto panel = pluss::kindle::Archive({first.kindelize(), later.kindelize()});
    require(panel.depth() == 2 && panel.minrecords() == 2 && panel.maxrecords() == 3,
            "Archive did not preserve changing cross-section sizes");
    require(panel.minkeys() == 1 && panel.maxkeys() == 2,
            "Archive did not preserve changing fields");
    const auto panel_sum = panel.sum_depth();
    const auto panel_values = panel_sum.keys("value").to_shelf().as_series().host<double>();
    require(panel_values.size() == 3 && panel_values[0] == 6 && panel_values[1] == 8 && panel_values[2] == 7,
            "Archive depth sum did not combine available entries");
    require(panel_sum.keys("volume").size() == 3,
            "Archive depth sum lost a key present at only one date");
    const auto stable_labels = dense.kindelize().sum_depth().keys("value");
    require(stable_labels.has_label() && stable_labels.label()->size() == 2,
            "Archive depth sum lost identical entry labels on the fast path");
    pluss::kindle::ArchiveDepthReduceOptions inner;
    inner.keys = pluss::kindle::Align::Inner;
    require(panel.sum_depth(inner).nkeys() == 1,
            "Archive inner depth sum retained a key absent from a date");
    pluss::kindle::ArchiveDepthReduceOptions strict;
    strict.keys = pluss::kindle::Align::Strict;
    require_pluss_error([&] { (void)panel.sum_depth(strict); },
                        "Archive strict depth sum accepted different key sets");
    require_pluss_error([&] { (void)panel.tabelize(); },
                        "Atlas accepted a panel with changing cross-sections");

    // Raggedness within a date and changes between dates are independent.
    // The first Catalog has unequal key lengths; the second has a different
    // shape and an additional key. Archive must preserve both dimensions.
    const pluss::kindle::Archive doubly_ragged({
        pluss::kindle::Catalog({
            {"price", pluss::kindle::Stream(pluss::make_series(std::vector<double>{1, 2}))},
            {"volume", pluss::kindle::Stream(pluss::make_series(std::vector<double>{10}))},
        }),
        pluss::kindle::Catalog({
            {"price", pluss::kindle::Stream(pluss::make_series(std::vector<double>{3, 4, 5}))},
            {"volume", pluss::kindle::Stream(pluss::make_series(std::vector<double>{20, 30}))},
            {"open_interest", pluss::kindle::Stream(pluss::make_series(std::vector<double>{7}))},
        }),
    });
    require(doubly_ragged.catalog(0).minentries() == 1 &&
                doubly_ragged.catalog(0).maxentries() == 2 &&
                doubly_ragged.catalog(1).minentries() == 1 &&
                doubly_ragged.catalog(1).maxentries() == 3,
            "Archive flattened raggedness within a date");
    require(doubly_ragged.minkeys() == 2 && doubly_ragged.maxkeys() == 3 &&
                doubly_ragged.minrecords() == 1 && doubly_ragged.maxrecords() == 3,
            "Archive flattened shape changes between dates");
    const auto ragged_sum = doubly_ragged.sum_depth();
    const auto prices = ragged_sum.keys("price").to_shelf().as_series().host<double>();
    const auto volumes = ragged_sum.keys("volume").to_shelf().as_series().host<double>();
    require(prices.size() == 3 && prices[0] == 4 && prices[1] == 6 && prices[2] == 5 &&
                volumes.size() == 2 && volumes[0] == 30 && volumes[1] == 30 &&
                ragged_sum.keys("open_interest").size() == 1,
            "Archive depth sum did not align both kinds of raggedness");
    const auto ragged_axel = doubly_ragged.scribbelize();
    const auto axel_sum = ragged_axel.sum_depth();
    require(axel_sum.fields("price").tabelize().as_series().host<double>() == prices &&
                axel_sum.fields("volume").tabelize().as_series().host<double>() == volumes &&
                axel_sum.fields("open_interest").size() == 1,
            "Axel depth sum diverged from Archive on two-dimensional raggedness");
    pluss::scribble::AxelDepthReduceOptions inner_axel;
    inner_axel.fields = pluss::scribble::AxelFieldDomain::Inner;
    require(ragged_axel.sum_depth(inner_axel).nfields() == 2,
            "Axel inner depth reduction kept a field absent from one Registry");
    pluss::scribble::AxelDepthReduceOptions strict_axel;
    strict_axel.fields = pluss::scribble::AxelFieldDomain::Strict;
    require_pluss_error([&] { (void)ragged_axel.sum_depth(strict_axel); },
                        "Axel strict depth reduction accepted different field sets");
    const pluss::kindle::Archive sparse_panel({
        pluss::kindle::Catalog({{"a", pluss::kindle::Stream(pluss::make_series({1.0}))}}),
        pluss::kindle::Catalog({{"b", pluss::kindle::Stream(pluss::make_series({2.0}))}}),
        pluss::kindle::Catalog({{"c", pluss::kindle::Stream(pluss::make_series({3.0}))}}),
        pluss::kindle::Catalog({{"d", pluss::kindle::Stream(pluss::make_series({4.0}))}}),
    });
    const auto sparse_sum = sparse_panel.sum_depth();
    require(sparse_sum.nkeys() == 4 && sparse_sum.keys("d").sum().to_dbl() == 4,
            "Archive sparse depth coordination lost a key");
    pluss::kindle::ArchiveDepthReduceOptions left_sparse;
    left_sparse.keys = pluss::kindle::Align::Left;
    require(sparse_panel.sum_depth(left_sparse).nkeys() == 1 &&
                sparse_panel.sum_depth(left_sparse).keys("a").sum().to_dbl() == 1,
            "Archive sparse depth coordination ignored the selected key domain");
    const auto ragged_mean = doubly_ragged.mean_depth().keys("price").to_shelf().as_series().host<double>();
    const auto ragged_min = doubly_ragged.min_depth().keys("price").to_shelf().as_series().host<double>();
    const auto ragged_max = doubly_ragged.max_depth().keys("price").to_shelf().as_series().host<double>();
    require(ragged_mean[0] == 2 && ragged_mean[1] == 3 && ragged_mean[2] == 5 &&
                ragged_min[0] == 1 && ragged_min[1] == 2 && ragged_min[2] == 5 &&
                ragged_max[0] == 3 && ragged_max[1] == 4 && ragged_max[2] == 5,
            "Archive depth statistics did not coordinate ragged catalogs");
    const auto ragged_var = doubly_ragged.var_depth().keys("price").to_shelf().as_series().host<double>();
    const auto ragged_std = doubly_ragged.std_depth().keys("price").to_shelf().as_series().host<double>();
    require(ragged_var[0] == 2 && ragged_var[1] == 2 &&
                ragged_std[0] > 1.414 && ragged_std[0] < 1.415,
            "Archive depth variance or standard deviation changed the sample statistic");
    require_pluss_error([&] { (void)doubly_ragged.tabelize(); },
                        "Atlas accepted raggedness within and between dates");

    // Equal dimensions after per-slice padding are not evidence of an
    // already strict cube. The user must opt into that preprocessing.
    const pluss::kindle::Archive equally_ragged({
        pluss::kindle::Catalog({
            {"price", pluss::kindle::Stream(pluss::make_series(std::vector<double>{1, 2}))},
            {"volume", pluss::kindle::Stream(pluss::make_series(std::vector<double>{10}))},
        }),
        pluss::kindle::Catalog({
            {"price", pluss::kindle::Stream(pluss::make_series(std::vector<double>{3, 4}))},
            {"volume", pluss::kindle::Stream(pluss::make_series(std::vector<double>{20}))},
        }),
    });
    require_pluss_error([&] { (void)equally_ragged.tabelize(); },
                        "Archive silently padded ragged slices into Atlas");
    pluss::kindle::TabelizePolicy explicit_padding;
    explicit_padding.align = pluss::kindle::Align::Outer;
    explicit_padding.align_by = pluss::kindle::AlignBy::Pos;
    require(equally_ragged.tabelize(explicit_padding).depth() == 2,
            "Explicit preprocessing did not produce a strict Atlas cube");

    const auto ids_a = Shelf(pluss::make_note({"A", "B"}));
    const auto ids_b = Shelf(pluss::make_note({"B", "A"}));
    const pluss::kindle::Archive identified({
        pluss::kindle::Catalog({{"price", pluss::kindle::Stream(
            pluss::make_series(std::vector<double>{10, 20}), std::nullopt, ids_a)}}),
        pluss::kindle::Catalog({{"price", pluss::kindle::Stream(
            pluss::make_series(std::vector<double>{3, 4}), std::nullopt, ids_b)}}),
    });
    const auto matched_stream = identified.sum_depth().keys("price");
    const auto matched = matched_stream.to_shelf().as_series().host<double>();
    require(matched.size() == 2 && matched[0] == 14 && matched[1] == 23,
            "Archive depth sum did not match changing contract order by label");
    require(matched_stream.has_label() &&
                matched_stream.label()->eq(ids_a).all().to_int() != 0,
            "Archive depth sum lost contract identity");
    pluss::kindle::ArchiveDepthReduceOptions positional;
    positional.matching = pluss::kindle::ArchiveDepthMatching::Position;
    const auto position_sum = identified.sum_depth(positional).keys("price").to_shelf().as_series().host<double>();
    require(position_sum[0] == 13 && position_sum[1] == 24,
            "Archive explicit positional matching did not use entry position");

    const auto mixed = panel.scribbelize();
    require(mixed.registry(0).nfields() == 1 && mixed.registry(1).nfields() == 2,
            "Axel did not preserve the panel fields");
    const auto reduced = mixed.aggregate_depth(
        [](const std::vector<pluss::scribble::Registry>& slices) { return slices.front(); });
    require(reduced.nfields() == 1, "Axel depth reduction did not return a Registry");
    std::cout << "3D stack contracts passed\n";
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
