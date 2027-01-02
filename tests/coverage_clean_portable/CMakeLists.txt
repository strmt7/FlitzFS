cmake_minimum_required(VERSION 3.22)

# Separate coverage QA root. Preserve the clean development root's exact
# out-of-repository namespace gate; no product, Store or driver activation.
file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}" qa_source)
file(REAL_PATH "${qa_source}/../.." repo_root)
file(REAL_PATH "${CMAKE_CURRENT_BINARY_DIR}" qa_binary)
set(repo_compare "${repo_root}")
set(binary_compare "${qa_binary}")
if(CMAKE_HOST_WIN32)
  string(TOLOWER "${repo_compare}" repo_compare)
  string(TOLOWER "${binary_compare}" binary_compare)
endif()
cmake_path(IS_PREFIX repo_compare "${binary_compare}" NORMALIZE qa_inside)
cmake_path(IS_PREFIX binary_compare "${repo_compare}" NORMALIZE qa_contains)
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR
   OR NOT CMAKE_BINARY_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR
   OR NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL qa_source
   OR NOT CMAKE_CURRENT_BINARY_DIR STREQUAL qa_binary
   OR qa_inside OR qa_contains)
  message(FATAL_ERROR "Select this standalone QA source and canonical external build directory")
endif()
project(FlitzFSCleanPortableCoverageQA LANGUAGES CXX)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR "This deterministic QA-only lane requires the separately qualified Linux Clang stock route.")
endif()
enable_testing()

add_library(flitzfs_clean_core STATIC "${repo_root}/src/clean_file_core.cpp")
target_include_directories(flitzfs_clean_core PUBLIC "${repo_root}/src")
target_compile_features(flitzfs_clean_core PUBLIC cxx_std_20)
set_target_properties(flitzfs_clean_core PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(flitzfs_clean_core PRIVATE -Wall -Wextra -Wpedantic -Werror
  -Wconversion -Wsign-conversion -Wshadow)

function(flitz_clean_qa_case target test source link_core)
  add_executable("${target}" "${repo_root}/${source}")
  target_include_directories("${target}" PRIVATE "${repo_root}/src")
  target_compile_features("${target}" PRIVATE cxx_std_20)
  set_target_properties("${target}" PROPERTIES CXX_EXTENSIONS OFF)
  target_compile_options("${target}" PRIVATE -Wall -Wextra -Wpedantic -Werror
    -Wconversion -Wsign-conversion -Wshadow)
  if(link_core)
    target_link_libraries("${target}" PRIVATE flitzfs_clean_core)
  endif()
  add_test(NAME "${test}" COMMAND "${target}")
  set_tests_properties("${test}" PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE
    LABELS clean-product-development)
endfunction()

# Eleven existing clean-root registered cases; retain all target/test names.
flitz_clean_qa_case(flitzfs_clean_core_contract
  clean_core_contract
  "tests/test_clean_file_core.cpp" TRUE)
flitz_clean_qa_case(flitzfs_p1_owner_model_tests
  clean_p1_owner_model
  "clean_product/p1_fixed18_owner_model_tests.cpp" FALSE)
flitz_clean_qa_case(flitzfs_p1_directory_roster_model_tests
  clean_p1_directory_roster_model
  "clean_product/directory_roster_model_tests.cpp" FALSE)
flitz_clean_qa_case(flitzfs_p1_clean_file_ui_fixture
  clean_p1_file_ui_fixture
  "clean_product/p1_clean_file_ui_presenter_tests.cpp" TRUE)
flitz_clean_qa_case(flitzfs_p1_clean_file_ui_receipt_bridge
  clean_p1_file_ui_receipt_bridge
  "clean_product/p1_clean_file_ui_cli_receipt_tests.cpp" TRUE)
flitz_clean_qa_case(flitzfs_p1_ready_go_capture_owner_join_fixture
  clean_p1_capture_owner_join_fixture
  "clean_product/p1_ready_go_capture_owner_join_tests.cpp" FALSE)
flitz_clean_qa_case(flitzfs_p1_ready_go_borrow_aware_parent_owners_fixture
  clean_p1_borrow_aware_parent_owners_fixture
  "clean_product/p1_ready_go_borrow_aware_parent_owners_tests.cpp" FALSE)
flitz_clean_qa_case(flitzfs_p1_ready_go_no_child_retirement_fixture
  clean_p1_no_child_retirement_fixture
  "clean_product/p1_ready_go_no_child_retirement_tests.cpp" FALSE)
flitz_clean_qa_case(flitzfs_p1_file_confirmation
  clean_p1_file_confirmation
  "clean_product/p1_clean_file_ui_independent_confirmation_tests.cpp" TRUE)
flitz_clean_qa_case(flitzfs_p1_ui_fake_native_confirmation
  clean_p1_ui_fake_native_confirmation
  "clean_product/p1_clean_file_ui_fake_native_confirmation_tests.cpp" TRUE)
flitz_clean_qa_case(flitzfs_p1_restore_publication_fake
  clean_p1_restore_publication_fake
  "clean_product/restore_publication_r0_tests.cpp" FALSE)

# Six additional existing portable bounded source fixtures previously not
# registered in the clean standalone development root. No Win32 calls.
flitz_clean_qa_case(flitzfs_p1_ready_go_capture_lifecycle_fixture
  clean_p1_capture_lifecycle_fixture
  "clean_product/p1_ready_go_capture_lifecycle_tests.cpp" FALSE)
flitz_clean_qa_case(flitzfs_p1_ready_go_capture_pipe_shape_fixture
  clean_p1_capture_pipe_shape_fixture
  "clean_product/p1_ready_go_capture_pipe_shape_tests.cpp" FALSE)
flitz_clean_qa_case(flitzfs_p1_ready_go_fixture17_authority
  clean_p1_fixture17_authority
  "clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp" TRUE)
flitz_clean_qa_case(flitzfs_p1_ready_go_fixture_paths
  clean_p1_fixture_paths
  "clean_product/p1_ready_go_fixture_paths_tests.cpp" FALSE)
flitz_clean_qa_case(flitzfs_p1_ready_go_parent_contract
  clean_p1_parent_contract
  "clean_product/p1_ready_go_parent_contract_tests.cpp" FALSE)
flitz_clean_qa_case(flitzfs_p2_native_ui_controller_tests
  clean_p2_native_ui_controller_portable
  "clean_product/p2_clean_native_ui_controller_tests.cpp" FALSE)

# Portable multi-file/directory detach evidence model only; no Cloud Files API or mount.
flitz_clean_qa_case(flitzfs_clean_cfapi_detach_evidence
  clean_cfapi_detach_evidence
  "tests/test_clean_cfapi_detach_evidence.cpp" FALSE)
