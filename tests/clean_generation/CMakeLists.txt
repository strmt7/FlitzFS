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
add_executable(flitzfs_clean_cfapi_emit_claim_bridge_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_emit_claim_bridge.cpp")
add_executable(flitzfs_clean_local_capacity_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_local_capacity.cpp")
add_executable(flitzfs_clean_dirty_writeback_journal_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_dirty_writeback_journal.cpp")
add_executable(flitzfs_clean_pair_residual_research_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_pair_residual_research.cpp")
add_executable(flitzfs_clean_shift_edit_research_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_shift_edit_research.cpp")
add_executable(flitzfs_clean_shift_edit_envelope_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_shift_edit_envelope.cpp")
add_executable(flitzfs_clean_committed_readonly_snapshot_tests
  "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_committed_readonly_snapshot.cpp")
set(THREADS_PREFER_PTHREAD_FLAG TRUE)
find_package(Threads REQUIRED)
target_link_libraries(flitzfs_clean_cfapi_emit_claim_bridge_tests PRIVATE Threads::Threads)

foreach(target IN ITEMS flitzfs_framed_prefix_block_research_tests flitzfs_clean_generation_tests
    flitzfs_clean_generation_recovery_tests flitzfs_clean_cfapi_range_plan_tests
    flitzfs_clean_cold_reopen_tests flitzfs_clean_cold_ticket_tests
    flitzfs_clean_cfapi_request_ledger_tests flitzfs_clean_cfapi_emit_tests
    flitzfs_clean_persistent_vault_authority_tests flitzfs_clean_cfapi_emit_claim_bridge_tests
    flitzfs_clean_local_capacity_tests flitzfs_clean_dirty_writeback_journal_tests
    flitzfs_clean_pair_residual_research_tests flitzfs_clean_shift_edit_research_tests
    flitzfs_clean_shift_edit_envelope_tests flitzfs_clean_committed_readonly_snapshot_tests)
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
add_test(NAME bounded_clean_cfapi_emit_claim_bridge_research COMMAND flitzfs_clean_cfapi_emit_claim_bridge_tests)
add_test(NAME bounded_clean_local_capacity_research COMMAND flitzfs_clean_local_capacity_tests)
add_test(NAME bounded_clean_dirty_writeback_journal_research COMMAND flitzfs_clean_dirty_writeback_journal_tests)
add_test(NAME bounded_clean_pair_residual_research COMMAND flitzfs_clean_pair_residual_research_tests)
add_test(NAME bounded_clean_shift_edit_research COMMAND flitzfs_clean_shift_edit_research_tests)
add_test(NAME bounded_clean_shift_edit_envelope_research COMMAND flitzfs_clean_shift_edit_envelope_tests)
add_test(NAME bounded_clean_committed_readonly_snapshot_research COMMAND flitzfs_clean_committed_readonly_snapshot_tests)
set_tests_properties(bounded_framed_prefix_block_research bounded_clean_generation_research
  bounded_clean_generation_recovery_research bounded_clean_cfapi_range_research
  bounded_clean_cold_reopen_research bounded_clean_cold_ticket_research
  bounded_clean_cfapi_request_ledger_research bounded_clean_cfapi_emit_research
  bounded_clean_persistent_vault_authority_research bounded_clean_cfapi_emit_claim_bridge_research
  bounded_clean_local_capacity_research bounded_clean_dirty_writeback_journal_research
  bounded_clean_pair_residual_research bounded_clean_shift_edit_research
  bounded_clean_shift_edit_envelope_research bounded_clean_committed_readonly_snapshot_research PROPERTIES
  TIMEOUT 180 LABELS clean-generation-research RUN_SERIAL TRUE)

# The original portable cancellation owner is an inert synthetic model.
# Explicit standalone opt-in only: no Win32 I/O, native authority or product target.
option(FLITZ_CLEAN_NATIVE_CANCEL_MODEL "Build isolated portable cancellation model" OFF)
if(FLITZ_CLEAN_NATIVE_CANCEL_MODEL)
  add_executable(flitzfs_clean_native_cancel_model_tests
    "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_native_cancel_model.cpp")
  target_include_directories(flitzfs_clean_native_cancel_model_tests PRIVATE "${FLITZFS_CLEAN_SOURCE_ROOT}/src")
  target_compile_features(flitzfs_clean_native_cancel_model_tests PRIVATE cxx_std_20)
  set_target_properties(flitzfs_clean_native_cancel_model_tests PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(flitzfs_clean_native_cancel_model_tests PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(flitzfs_clean_native_cancel_model_tests PRIVATE -Wall -Wextra -Wpedantic -Werror
      -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Clean native cancellation model compiler is not qualified")
  endif()
  add_test(NAME bounded_clean_native_cancel_model COMMAND flitzfs_clean_native_cancel_model_tests)
  set_tests_properties(bounded_clean_native_cancel_model PROPERTIES
    TIMEOUT 180 LABELS clean-generation-research RUN_SERIAL TRUE)
endif()

# The original cancellation fixture protocol is a portable synthetic contract.
# It owns no native handle and does not create, open or publish a filesystem.
option(FLITZ_CLEAN_NATIVE_CANCEL_FIXTURE_PROTOCOL "Build isolated portable cancellation fixture protocol" OFF)
if(FLITZ_CLEAN_NATIVE_CANCEL_FIXTURE_PROTOCOL)
  add_executable(flitzfs_clean_native_cancel_fixture_protocol_tests
    "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_native_cancel_fixture_protocol.cpp")
  target_include_directories(flitzfs_clean_native_cancel_fixture_protocol_tests PRIVATE "${FLITZFS_CLEAN_SOURCE_ROOT}/src")
  target_compile_features(flitzfs_clean_native_cancel_fixture_protocol_tests PRIVATE cxx_std_20)
  set_target_properties(flitzfs_clean_native_cancel_fixture_protocol_tests PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(flitzfs_clean_native_cancel_fixture_protocol_tests PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(flitzfs_clean_native_cancel_fixture_protocol_tests PRIVATE -Wall -Wextra -Wpedantic -Werror
      -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Clean native cancellation fixture protocol compiler is not qualified")
  endif()
  add_test(NAME bounded_clean_native_cancel_fixture_protocol COMMAND flitzfs_clean_native_cancel_fixture_protocol_tests)
  set_tests_properties(bounded_clean_native_cancel_fixture_protocol PROPERTIES
    TIMEOUT 180 LABELS clean-generation-research RUN_SERIAL TRUE)
endif()

# Explicit compile-only development target; no executable, link, registration
# or automatic CTest. The hosted direct stock-role route is a separate gate.
option(FLITZ_CLEAN_NATIVE_CANCEL_FIXTURE_COMPILE "Build isolated Windows cancellation fixture objects only" OFF)
if(FLITZ_CLEAN_NATIVE_CANCEL_FIXTURE_COMPILE)
  if(NOT WIN32 OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC"
      OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "Windows x64 MSVC required for the native cancellation fixture compile-only target")
  endif()
  add_library(flitzfs_clean_native_cancel_fixture_objects OBJECT
    "${FLITZFS_CLEAN_SOURCE_ROOT}/src/cfapi_standalone_transport.cpp"
    "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_native_cancel_fixture_win32.cpp")
  set_target_properties(flitzfs_clean_native_cancel_fixture_objects PROPERTIES
    EXCLUDE_FROM_ALL TRUE CXX_EXTENSIONS OFF MSVC_RUNTIME_LIBRARY MultiThreaded)
  target_include_directories(flitzfs_clean_native_cancel_fixture_objects PRIVATE "${FLITZFS_CLEAN_SOURCE_ROOT}/src")
  target_compile_features(flitzfs_clean_native_cancel_fixture_objects PRIVATE cxx_std_20)
  target_compile_definitions(flitzfs_clean_native_cancel_fixture_objects PRIVATE
    UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00 NTDDI_VERSION=NTDDI_WIN11_GE)
  target_compile_options(flitzfs_clean_native_cancel_fixture_objects PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
endif()

# The native fixture executables are opt-in and not CTest cases: the fixed
# hosted runner owns the separate-process authority relay and private roots.
option(FLITZ_CLEAN_NATIVE_COLD_INGEST "Build isolated native cold/ingest fixtures" OFF)
if(FLITZ_CLEAN_NATIVE_COLD_INGEST)
  if(NOT WIN32 OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC"
      OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "Native cold/ingest fixtures require Windows x64 MSVC")
  endif()
  add_executable(flitzfs_clean_native_cold_process_fixture
    "${FLITZFS_CLEAN_SOURCE_ROOT}/src/cfapi_standalone_transport.cpp"
    "${FLITZFS_CLEAN_SOURCE_ROOT}/src/clean_native_cold_process.cpp"
    "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_native_cold_process.cpp")
  add_executable(flitzfs_clean_ordinary_ingest_fixture
    "${FLITZFS_CLEAN_SOURCE_ROOT}/src/cfapi_standalone_transport.cpp"
    "${FLITZFS_CLEAN_SOURCE_ROOT}/src/clean_ordinary_ingest.cpp"
    "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_cfapi_clean_ordinary_ingest.cpp")
  foreach(target IN ITEMS flitzfs_clean_native_cold_process_fixture flitzfs_clean_ordinary_ingest_fixture)
    target_include_directories("${target}" PRIVATE "${FLITZFS_CLEAN_SOURCE_ROOT}/src")
    target_compile_features("${target}" PRIVATE cxx_std_20)
    set_target_properties("${target}" PROPERTIES CXX_EXTENSIONS OFF MSVC_RUNTIME_LIBRARY "MultiThreaded")
    target_compile_definitions("${target}" PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    target_compile_options("${target}" PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
    target_link_libraries("${target}" PRIVATE CldApi Bcrypt Advapi32 Kernel32)
    target_link_options("${target}" PRIVATE /SUBSYSTEM:CONSOLE /INCREMENTAL:NO /DYNAMICBASE /NXCOMPAT /MANIFEST:EMBED)
  endforeach()
endif()

# The maintained persistent and metadata fixtures have independent hosted
# process/authority lifecycles. Build only on explicit opt-in; do not register
# them as CTest cases that could run without the fixed synthetic owner.
option(FLITZ_CLEAN_NATIVE_PERSISTENT_VAULT "Build isolated native persistent vault fixture" OFF)
option(FLITZ_CLEAN_NATIVE_WRITEBACK_METADATA "Build isolated native metadata writeback fixture" OFF)
if(FLITZ_CLEAN_NATIVE_PERSISTENT_VAULT OR FLITZ_CLEAN_NATIVE_WRITEBACK_METADATA)
  if(NOT WIN32 OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC"
      OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
    message(FATAL_ERROR "Native persistent/metadata fixtures require Windows x64 MSVC")
  endif()
  set(flitzfs_clean_native_extended_targets)
  if(FLITZ_CLEAN_NATIVE_PERSISTENT_VAULT)
    add_executable(flitzfs_clean_native_persistent_vault_fixture
      "${FLITZFS_CLEAN_SOURCE_ROOT}/src/cfapi_standalone_transport.cpp"
      "${FLITZFS_CLEAN_SOURCE_ROOT}/src/clean_native_persistent_vault.cpp"
      "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_native_persistent_vault.cpp")
    list(APPEND flitzfs_clean_native_extended_targets flitzfs_clean_native_persistent_vault_fixture)
  endif()
  if(FLITZ_CLEAN_NATIVE_WRITEBACK_METADATA)
    add_executable(flitzfs_clean_native_writeback_metadata_fixture
      "${FLITZFS_CLEAN_SOURCE_ROOT}/src/cfapi_standalone_transport.cpp"
      "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_cfapi_standalone_writeback_metadata.cpp")
    list(APPEND flitzfs_clean_native_extended_targets flitzfs_clean_native_writeback_metadata_fixture)
  endif()
  foreach(target IN LISTS flitzfs_clean_native_extended_targets)
    target_include_directories("${target}" PRIVATE "${FLITZFS_CLEAN_SOURCE_ROOT}/src")
    target_compile_features("${target}" PRIVATE cxx_std_20)
    set_target_properties("${target}" PROPERTIES CXX_EXTENSIONS OFF MSVC_RUNTIME_LIBRARY "MultiThreaded")
    target_compile_definitions("${target}" PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00 WINVER=0x0A00)
    target_compile_options("${target}" PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
    target_link_libraries("${target}" PRIVATE CldApi Bcrypt Advapi32 Kernel32)
    target_link_options("${target}" PRIVATE /SUBSYSTEM:CONSOLE /ENTRY:wmainCRTStartup
      /INCREMENTAL:NO /DYNAMICBASE /NXCOMPAT /MANIFEST:EMBED)
  endforeach()
endif()

# Original bounded portable shared-generation failed completion owner model.
# Explicit standalone opt-in only: no Win32 I/O, native authority or product target.
option(FLITZ_CLEAN_CFAPI_FAILED_COMPLETION_R0
  "Build isolated portable shared-generation failed-completion model" OFF)
if(FLITZ_CLEAN_CFAPI_FAILED_COMPLETION_R0)
  add_executable(flitzfs_clean_cfapi_failed_completion_r0_tests
    "${FLITZFS_CLEAN_SOURCE_ROOT}/tests/test_clean_cfapi_failed_completion_r0.cpp")
  target_include_directories(flitzfs_clean_cfapi_failed_completion_r0_tests PRIVATE
    "${FLITZFS_CLEAN_SOURCE_ROOT}/src")
  target_link_libraries(flitzfs_clean_cfapi_failed_completion_r0_tests PRIVATE Threads::Threads)
  target_compile_features(flitzfs_clean_cfapi_failed_completion_r0_tests PRIVATE cxx_std_20)
  set_target_properties(flitzfs_clean_cfapi_failed_completion_r0_tests PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(flitzfs_clean_cfapi_failed_completion_r0_tests PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(flitzfs_clean_cfapi_failed_completion_r0_tests PRIVATE
      -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Clean CFAPI failed-completion model compiler is not qualified")
  endif()
  add_test(NAME bounded_clean_cfapi_failed_completion_r0 COMMAND flitzfs_clean_cfapi_failed_completion_r0_tests)
  set_tests_properties(bounded_clean_cfapi_failed_completion_r0 PROPERTIES
    TIMEOUT 180 LABELS clean-generation-research RUN_SERIAL TRUE)
endif()

# Original bounded distinct new17 fixture authority, portable and test-only.
# No Windows owner, gateway, product executable or native operation is linked.
option(FLITZ_CLEAN_P1_READY_GO_FIXTURE17_AUTHORITY_R0
  "Build isolated portable new17 fixture authority tests" OFF)
if(FLITZ_CLEAN_P1_READY_GO_FIXTURE17_AUTHORITY_R0)
  add_executable(flitzfs_p1_ready_go_fixture17_authority_r0_tests
    "${FLITZFS_CLEAN_SOURCE_ROOT}/clean_product/p1_ready_go_fixture17_authority_r0_tests.cpp"
    "${FLITZFS_CLEAN_SOURCE_ROOT}/src/clean_file_core.cpp")
  target_include_directories(flitzfs_p1_ready_go_fixture17_authority_r0_tests PRIVATE
    "${FLITZFS_CLEAN_SOURCE_ROOT}/clean_product"
    "${FLITZFS_CLEAN_SOURCE_ROOT}/src")
  target_compile_features(flitzfs_p1_ready_go_fixture17_authority_r0_tests PRIVATE cxx_std_20)
  set_target_properties(flitzfs_p1_ready_go_fixture17_authority_r0_tests PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(flitzfs_p1_ready_go_fixture17_authority_r0_tests PRIVATE
      /W4 /WX /EHsc /permissive- /utf-8)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(flitzfs_p1_ready_go_fixture17_authority_r0_tests PRIVATE
      -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Portable new17 fixture authority compiler is not qualified")
  endif()
  add_test(NAME bounded_p1_ready_go_fixture17_authority_r0
    COMMAND flitzfs_p1_ready_go_fixture17_authority_r0_tests)
  set_tests_properties(bounded_p1_ready_go_fixture17_authority_r0 PROPERTIES
    TIMEOUT 180 LABELS clean-generation-research RUN_SERIAL TRUE)
endif()
