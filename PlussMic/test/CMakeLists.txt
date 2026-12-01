cmake_minimum_required(VERSION 3.28)
project(PlussMic_tests NONE)

get_filename_component(PLUSSMIC_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

add_executable(plussmic_table_csv_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/table_csv_parser_tests.cpp
)
add_executable(plussmic_nonfinite_family_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/nonfinite_family_tests.cpp
)
target_link_libraries(plussmic_nonfinite_family_tests PRIVATE PlussMic)
add_executable(plussmic_atlas_view_smoke
  ${CMAKE_CURRENT_SOURCE_DIR}/atlas_view_smoke.cpp
)
add_executable(plussmic_dataframe_summary_view_smoke
  ${CMAKE_CURRENT_SOURCE_DIR}/dataframe_summary_view_smoke.cpp
)
add_executable(plussmic_kindle_catalog_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/kindle_catalog_tests.cpp
)
add_executable(plussmic_bundle_locus_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/bundle_locus_tests.cpp
)
add_executable(plussmic_scribble_model_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/scribble_model_tests.cpp
)
add_executable(plussmic_scribble_registry_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/scribble_registry_tests.cpp
)
add_executable(plussmic_table_dataframe_plot_api_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/table_dataframe_plot_api_tests.cpp
)
add_executable(plussmic_table_ts_accessor_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/table_ts_accessor_tests.cpp
)
add_executable(plussmic_table_ts_unsorted_axis_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/table_ts_unsorted_axis_tests.cpp
)
add_executable(plussmic_table_axis_match_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/table_axis_match_tests.cpp
)
add_executable(plussmic_table_statistics_window_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/table_statistics_window_tests.cpp
)
add_executable(plussmic_table_display_filter_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/table_display_filter_tests.cpp
)
add_executable(plussmic_table_flash_dataset_bridge_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/table_flash_dataset_bridge_tests.cpp
)
add_executable(plussmic_temporal_core_migration_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/temporal_core_migration_tests.cpp
)
add_executable(plussmic_bi_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/pluss_bi_tests.cpp
)
add_executable(plussmic_bi_serve_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/pluss_bi_serve_test.cpp
)
add_executable(plussmic_table_gap_benchmark
  ${CMAKE_CURRENT_SOURCE_DIR}/table_gap_benchmark.cpp
)
add_executable(plussmic_scribble_gap_benchmark
  ${CMAKE_CURRENT_SOURCE_DIR}/scribble_gap_benchmark.cpp
)
add_executable(plussmic_slot_storage_benchmark EXCLUDE_FROM_ALL
  ${CMAKE_CURRENT_SOURCE_DIR}/slot_storage_benchmark.cpp
)
add_executable(plussmic_stack_benchmark EXCLUDE_FROM_ALL
  ${CMAKE_CURRENT_SOURCE_DIR}/stack_benchmark.cpp
)
add_executable(plussmic_stack_contract_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/stack_contract_tests.cpp
)

target_link_libraries(plussmic_table_csv_tests PRIVATE PlussMic)
target_link_libraries(plussmic_atlas_view_smoke PRIVATE PlussMic)
target_link_libraries(plussmic_dataframe_summary_view_smoke PRIVATE PlussMic)
target_link_libraries(plussmic_kindle_catalog_tests PRIVATE PlussMic)
target_link_libraries(plussmic_bundle_locus_tests PRIVATE PlussMic)
target_link_libraries(plussmic_scribble_model_tests PRIVATE PlussMic)
target_link_libraries(plussmic_scribble_registry_tests PRIVATE PlussMic)
target_link_libraries(plussmic_table_dataframe_plot_api_tests PRIVATE PlussMic)
target_link_libraries(plussmic_table_ts_accessor_tests PRIVATE PlussMic)
target_link_libraries(plussmic_table_ts_unsorted_axis_tests PRIVATE PlussMic)
target_link_libraries(plussmic_table_axis_match_tests PRIVATE PlussMic)
target_link_libraries(plussmic_table_statistics_window_tests PRIVATE PlussMic)
target_link_libraries(plussmic_table_display_filter_tests PRIVATE PlussMic)
target_link_libraries(plussmic_table_flash_dataset_bridge_tests PRIVATE PlussMic)
target_link_libraries(plussmic_temporal_core_migration_tests PRIVATE PlussMic)
target_link_libraries(plussmic_bi_tests PRIVATE PlussMic)
target_link_libraries(plussmic_bi_serve_tests PRIVATE PlussMic)
target_link_libraries(plussmic_table_gap_benchmark PRIVATE PlussMic)
target_link_libraries(plussmic_scribble_gap_benchmark PRIVATE PlussMic)
target_link_libraries(plussmic_slot_storage_benchmark PRIVATE PlussMic)
target_link_libraries(plussmic_stack_benchmark PRIVATE PlussMic)
target_link_libraries(plussmic_stack_contract_tests PRIVATE PlussMic)
if (WIN32)
  target_link_libraries(plussmic_slot_storage_benchmark PRIVATE psapi)
endif()
target_compile_definitions(plussmic_table_csv_tests PRIVATE
  PLUSSMIC_SOURCE_DIR=\"${PLUSSMIC_ROOT_DIR}\"
)
target_compile_definitions(plussmic_kindle_catalog_tests PRIVATE
  PLUSSMIC_SOURCE_DIR=\"${PLUSSMIC_ROOT_DIR}\"
)
target_compile_definitions(plussmic_scribble_model_tests PRIVATE
  PLUSSMIC_SOURCE_DIR=\"${PLUSSMIC_ROOT_DIR}\"
)
target_compile_definitions(plussmic_table_ts_accessor_tests PRIVATE
  PLUSSMIC_SOURCE_DIR=\"${PLUSSMIC_ROOT_DIR}\"
)
target_compile_definitions(plussmic_table_axis_match_tests PRIVATE
  PLUSSMIC_SOURCE_DIR=\"${PLUSSMIC_ROOT_DIR}\"
)
target_compile_definitions(plussmic_table_statistics_window_tests PRIVATE
  PLUSSMIC_SOURCE_DIR=\"${PLUSSMIC_ROOT_DIR}\"
)
target_compile_definitions(plussmic_table_flash_dataset_bridge_tests PRIVATE
  PLUSSMIC_SOURCE_DIR=\"${PLUSSMIC_ROOT_DIR}\"
)
target_compile_definitions(plussmic_temporal_core_migration_tests PRIVATE
  PLUSSMIC_SOURCE_DIR="${PLUSSMIC_ROOT_DIR}"
)
target_compile_definitions(plussmic_bi_tests PRIVATE
  PLUSSMIC_SOURCE_DIR=\"${PLUSSMIC_ROOT_DIR}\"
)
target_compile_definitions(plussmic_bi_serve_tests PRIVATE
  PLUSSMIC_SOURCE_DIR=\"${PLUSSMIC_ROOT_DIR}\"
)

add_test(NAME plussmic_table_csv COMMAND plussmic_table_csv_tests)
add_test(NAME plussmic_nonfinite_family COMMAND plussmic_nonfinite_family_tests)
add_test(NAME plussmic_kindle_catalog COMMAND plussmic_kindle_catalog_tests)
add_test(NAME plussmic_bundle_locus COMMAND plussmic_bundle_locus_tests)
add_test(NAME plussmic_scribble_model COMMAND plussmic_scribble_model_tests)
add_test(NAME plussmic_stack_contract COMMAND plussmic_stack_contract_tests)
add_test(NAME plussmic_scribble_registry COMMAND plussmic_scribble_registry_tests)
add_test(NAME plussmic_table_dataframe_plot_api COMMAND plussmic_table_dataframe_plot_api_tests)
add_test(NAME plussmic_table_ts_accessor COMMAND plussmic_table_ts_accessor_tests)
add_test(NAME plussmic_table_ts_unsorted_axis COMMAND plussmic_table_ts_unsorted_axis_tests)
add_test(NAME plussmic_table_axis_match COMMAND plussmic_table_axis_match_tests)
add_test(NAME plussmic_table_statistics_window COMMAND plussmic_table_statistics_window_tests)
add_test(NAME plussmic_table_display_filter COMMAND plussmic_table_display_filter_tests)
add_test(NAME plussmic_table_flash_dataset_bridge COMMAND plussmic_table_flash_dataset_bridge_tests)
add_test(NAME plussmic_temporal_core_migration COMMAND plussmic_temporal_core_migration_tests)
add_test(NAME plussmic_bi COMMAND plussmic_bi_tests)
add_test(NAME plussmic_bi_serve COMMAND plussmic_bi_serve_tests)
