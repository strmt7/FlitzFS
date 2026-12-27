cmake_minimum_required(VERSION 3.22)
project(FlitzFSCleanGenerationResearch LANGUAGES CXX)

# Standalone opt-in research project. No legacy FlitzFS project is configured,
# no supplier acquisition is requested, and no executable links flitzfs_core.
enable_testing()
set(FLITZFS_CLEAN_SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")

add_executable(flitzfs_framed_prefix_block_research_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_framed_prefix_block_research.cpp")
add_executable(flitzfs_clean_generation_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_generation.cpp")
add_executable(flitzfs_clean_generation_recovery_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_generation_recovery.cpp")
add_executable(flitzfs_clean_cfapi_range_plan_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_range_plan.cpp")
add_executable(flitzfs_clean_cold_reopen_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cold_reopen.cpp")
add_executable(flitzfs_clean_cold_ticket_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cold_ticket.cpp")
add_executable(flitzfs_clean_cfapi_request_ledger_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_request_ledger.cpp")
add_executable(flitzfs_clean_cfapi_emit_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_emit.cpp")
add_executable(flitzfs_clean_persistent_vault_authority_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_persistent_vault_authority.cpp")

foreach(target IN ITEMS flitzfs_framed_prefix_block_research_tests flitzfs_clean_generation_tests
    flitzfs_clean_generation_recovery_tests flitzfs_clean_cfapi_range_plan_tests
    flitzfs_clean_cold_reopen_tests flitzfs_clean_cold_ticket_tests
    flitzfs_clean_cfapi_request_ledger_tests flitzfs_clean_cfapi_emit_tests
    flitzfs_clean_persistent_vault_authority_tests)
  target_include_directories("${target}" PRIVATE "${FLITZFS_CLEAN_SOURCE_ROOT}/src")
  target_compile_features("${target}" PRIVATE cxx_std_20)
  set_target_properties("${target}" PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options("${target}" PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options("${target}" PRIVATE -Wall -Wextra -Wpedantic -Werror
      -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Clean generation research compiler is not qualified")
  endif()
endforeach()

add_test(NAME bounded_framed_prefix_block_research COMMAND flitzfs_framed_prefix_block_research_tests)
add_test(NAME bounded_clean_generation_research COMMAND flitzfs_clean_generation_tests)
add_test(NAME bounded_clean_generation_recovery_research COMMAND flitzfs_clean_generation_recovery_tests)
add_test(NAME bounded_clean_cfapi_range_research COMMAND flitzfs_clean_cfapi_range_plan_tests)
add_test(NAME bounded_clean_cold_reopen_research COMMAND flitzfs_clean_cold_reopen_tests)
add_test(NAME bounded_clean_cold_ticket_research COMMAND flitzfs_clean_cold_ticket_tests)
add_test(NAME bounded_clean_cfapi_request_ledger_research COMMAND flitzfs_clean_cfapi_request_ledger_tests)
add_test(NAME bounded_clean_cfapi_emit_research COMMAND flitzfs_clean_cfapi_emit_tests)
add_test(NAME bounded_clean_persistent_vault_authority_research COMMAND flitzfs_clean_persistent_vault_authority_tests)
set_tests_properties(bounded_framed_prefix_block_research bounded_clean_generation_research
  bounded_clean_generation_recovery_research bounded_clean_cfapi_range_research
  bounded_clean_cold_reopen_research bounded_clean_cold_ticket_research
  bounded_clean_cfapi_request_ledger_research bounded_clean_cfapi_emit_research
  bounded_clean_persistent_vault_authority_research PROPERTIES
  TIMEOUT 180 LABELS clean-generation-research RUN_SERIAL TRUE)
