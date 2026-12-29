cmake_minimum_required(VERSION 3.22)

# Reject nested, aliased or in-repository builds before compiler discovery.
file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}" clean_source)
file(REAL_PATH "${clean_source}/.." clean_root)
file(REAL_PATH "${CMAKE_CURRENT_BINARY_DIR}" clean_binary)
set(clean_repository_compare "${clean_root}")
set(clean_binary_compare "${clean_binary}")
if(CMAKE_HOST_WIN32)
  string(TOLOWER "${clean_repository_compare}" clean_repository_compare)
  string(TOLOWER "${clean_binary_compare}" clean_binary_compare)
endif()
cmake_path(IS_PREFIX clean_repository_compare "${clean_binary_compare}" NORMALIZE clean_inside)
cmake_path(IS_PREFIX clean_binary_compare "${clean_repository_compare}" NORMALIZE clean_contains)
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR
   OR NOT CMAKE_BINARY_DIR STREQUAL CMAKE_CURRENT_BINARY_DIR
   OR NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL clean_source
   OR NOT CMAKE_CURRENT_BINARY_DIR STREQUAL clean_binary
   OR clean_inside OR clean_contains)
  message(FATAL_ERROR "Select this standalone source and a canonical external build directory")
endif()
# Separate explicit development root; no parent application, installed target,
# vendor acquisition, package materialization, WinFSP or Store activation.
project(FlitzFSCleanProductDevelopment LANGUAGES CXX)
add_library(flitzfs_clean_core STATIC "${clean_root}/src/clean_file_core.cpp")
target_include_directories(flitzfs_clean_core PUBLIC "${clean_root}/src")
target_compile_features(flitzfs_clean_core PUBLIC cxx_std_20)

add_executable(flitzfs_clean_core_contract "${clean_root}/tests/test_clean_file_core.cpp")
target_link_libraries(flitzfs_clean_core_contract PRIVATE flitzfs_clean_core)
enable_testing()
add_test(NAME clean_core_contract COMMAND flitzfs_clean_core_contract)
set_tests_properties(clean_core_contract PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE
  LABELS clean-product-development)

set(clean_targets flitzfs_clean_core flitzfs_clean_core_contract)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  add_executable(flitzfs_clean_file_dev "${clean_root}/src/clean_file_dev_linux.cpp")
  target_link_libraries(flitzfs_clean_file_dev PRIVATE flitzfs_clean_core)
  list(APPEND clean_targets flitzfs_clean_file_dev)
endif()
foreach(target IN LISTS clean_targets)
  set_target_properties("${target}" PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options("${target}" PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options("${target}" PRIVATE -Wall -Wextra -Wpedantic -Werror
      -Wconversion -Wsign-conversion -Wshadow)
  else()
    message(FATAL_ERROR "Clean product development compiler not admitted")
  endif()
endforeach()
# File fixture is intentionally not an automatic CTest: a separate qualified
# owner supplies a new private root and two fixed fresh phase processes.

# Separate original Windows clean-file executable, not a legacy target or package.
option(FLITZ_FS_ENABLE_CLEAN_WIN32_CLI "Build the explicit Windows clean-file development executable" OFF)
if(FLITZ_FS_ENABLE_CLEAN_WIN32_CLI)
  if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "Select a separately qualified Windows MSVC clean-file build.")
  endif()
  add_executable(flitzfs_clean_windows_cli "${clean_source}/windows_file_cli.cpp")
  target_link_libraries(flitzfs_clean_windows_cli PRIVATE flitzfs_clean_core Kernel32 Advapi32)
  target_compile_features(flitzfs_clean_windows_cli PRIVATE cxx_std_20)
  set_target_properties(flitzfs_clean_windows_cli PROPERTIES CXX_EXTENSIONS OFF)
  target_compile_definitions(flitzfs_clean_windows_cli PRIVATE UNICODE _UNICODE WINVER=0x0A00 _WIN32_WINNT=0x0A00 NTDDI_VERSION=NTDDI_WIN11_GE)
  target_compile_options(flitzfs_clean_windows_cli PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
  target_link_options(flitzfs_clean_windows_cli PRIVATE "/MANIFESTUAC:level='asInvoker' uiAccess='false'")
endif()

# Original deterministic runtime-controller and held-roster development models.
# Neither target opens a native handle or executes the Windows clean-file CLI.
option(FLITZ_FS_ENABLE_P1_RUNTIME_MODELS "Build the explicit portable P1 runtime model tests" OFF)
if(FLITZ_FS_ENABLE_P1_RUNTIME_MODELS)
  add_executable(flitzfs_p1_owner_model_tests "${clean_source}/p1_fixed18_owner_model_tests.cpp")
  add_executable(flitzfs_p1_directory_roster_model_tests "${clean_source}/directory_roster_model_tests.cpp")
  foreach(target IN ITEMS flitzfs_p1_owner_model_tests flitzfs_p1_directory_roster_model_tests)
    target_compile_features("${target}" PRIVATE cxx_std_20)
    set_target_properties("${target}" PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
      target_compile_options("${target}" PRIVATE /W4 /WX /EHsc /permissive- /utf-8)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
      target_compile_options("${target}" PRIVATE -Wall -Wextra -Wpedantic -Werror
        -Wconversion -Wsign-conversion -Wshadow)
    else()
      message(FATAL_ERROR "Clean product runtime model compiler not admitted")
    endif()
  endforeach()
  add_test(NAME clean_p1_owner_model COMMAND flitzfs_p1_owner_model_tests)
  add_test(NAME clean_p1_directory_roster_model COMMAND flitzfs_p1_directory_roster_model_tests)
  set_tests_properties(clean_p1_owner_model clean_p1_directory_roster_model
    PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE LABELS clean-product-development)
endif()

# Original clean-file UI integration fixture, no OS or native UI invocation.
option(
  FLITZ_FS_ENABLE_P1_CLEAN_FILE_UI_FIXTURE
  "Build the explicit portable P1 clean-file UI integration fixture"
  OFF
)
if(FLITZ_FS_ENABLE_P1_CLEAN_FILE_UI_FIXTURE)
  add_executable(
    flitzfs_p1_clean_file_ui_fixture
    "${clean_source}/p1_clean_file_ui_presenter_tests.cpp"
  )
  target_link_libraries(
    flitzfs_p1_clean_file_ui_fixture
    PRIVATE flitzfs_clean_core
  )
  target_compile_features(flitzfs_p1_clean_file_ui_fixture PRIVATE cxx_std_20)
  set_target_properties(
    flitzfs_p1_clean_file_ui_fixture
    PROPERTIES CXX_EXTENSIONS OFF
  )
  if(MSVC)
    target_compile_options(
      flitzfs_p1_clean_file_ui_fixture
      PRIVATE /W4 /WX /EHsc /permissive- /utf-8
    )
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(
      flitzfs_p1_clean_file_ui_fixture
      PRIVATE -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion
              -Wshadow
    )
  else()
    message(FATAL_ERROR "Clean file UI fixture compiler not admitted")
  endif()
  add_test(
    NAME clean_p1_file_ui_fixture
    COMMAND flitzfs_p1_clean_file_ui_fixture
  )
  set_tests_properties(clean_p1_file_ui_fixture PROPERTIES
    TIMEOUT 120 RUN_SERIAL TRUE LABELS clean-product-development)
endif()

# Original clean-file UI typed receipt bridge, no process or native invocation.
option(
  FLITZ_FS_ENABLE_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE
  "Build the explicit portable P1 clean-file UI receipt bridge"
  OFF
)
if(FLITZ_FS_ENABLE_P1_CLEAN_FILE_UI_RECEIPT_BRIDGE)
  add_executable(
    flitzfs_p1_clean_file_ui_receipt_bridge
    "${clean_source}/p1_clean_file_ui_cli_receipt_tests.cpp"
  )
  target_link_libraries(
    flitzfs_p1_clean_file_ui_receipt_bridge
    PRIVATE flitzfs_clean_core
  )
  target_compile_features(
    flitzfs_p1_clean_file_ui_receipt_bridge PRIVATE cxx_std_20
  )
  set_target_properties(
    flitzfs_p1_clean_file_ui_receipt_bridge
    PROPERTIES CXX_EXTENSIONS OFF
  )
  if(MSVC)
    target_compile_options(
      flitzfs_p1_clean_file_ui_receipt_bridge
      PRIVATE /W4 /WX /EHsc /permissive- /utf-8
    )
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(
      flitzfs_p1_clean_file_ui_receipt_bridge
      PRIVATE -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion
              -Wshadow
    )
  else()
    message(FATAL_ERROR "Clean file UI receipt bridge compiler not admitted")
  endif()
  add_test(
    NAME clean_p1_file_ui_receipt_bridge
    COMMAND flitzfs_p1_clean_file_ui_receipt_bridge
  )
  set_tests_properties(clean_p1_file_ui_receipt_bridge PROPERTIES
    TIMEOUT 120 RUN_SERIAL TRUE LABELS clean-product-development)
endif()

# Original portable P1 borrow-aware known-no-child state-model fixtures.
option(
  FLITZ_FS_ENABLE_P1_BORROW_NO_CHILD_PORTABLE_TESTS
  "Build the explicit portable P1 borrow-aware no-child state-model tests"
  OFF
)
if(FLITZ_FS_ENABLE_P1_BORROW_NO_CHILD_PORTABLE_TESTS)
  foreach(portable_role IN ITEMS
    capture_owner_join
    borrow_aware_parent_owners
    no_child_retirement
  )
    set(portable_target "flitzfs_p1_ready_go_${portable_role}_fixture")
    add_executable(
      "${portable_target}"
      "${clean_source}/p1_ready_go_${portable_role}_tests.cpp"
    )
    target_compile_features("${portable_target}" PRIVATE cxx_std_20)
    set_target_properties("${portable_target}" PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
      target_compile_options(
        "${portable_target}" PRIVATE /W4 /WX /EHsc /permissive- /utf-8
      )
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
      target_compile_options(
        "${portable_target}"
        PRIVATE -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion
                -Wshadow
      )
    else()
      message(FATAL_ERROR
        "Portable borrow/no-child fixture compiler not admitted"
      )
    endif()
    add_test(
      NAME "clean_p1_${portable_role}_fixture"
      COMMAND "${portable_target}"
    )
    set_tests_properties("clean_p1_${portable_role}_fixture" PROPERTIES
      TIMEOUT 120 RUN_SERIAL TRUE LABELS clean-product-development)
  endforeach()
endif()

# Original portable independent file-confirmation fixture; no native I/O.
option(
  FLITZ_FS_ENABLE_P1_FILE_CONFIRMATION
  "Build the explicit portable P1 independent file-confirmation fixture"
  OFF
)
if(FLITZ_FS_ENABLE_P1_FILE_CONFIRMATION)
  add_executable(
    flitzfs_p1_file_confirmation
    "${clean_source}/p1_clean_file_ui_independent_confirmation_tests.cpp"
  )
  target_link_libraries(
    flitzfs_p1_file_confirmation PRIVATE flitzfs_clean_core
  )
  target_compile_features(
    flitzfs_p1_file_confirmation PRIVATE cxx_std_20
  )
  set_target_properties(
    flitzfs_p1_file_confirmation PROPERTIES CXX_EXTENSIONS OFF
  )
  if(MSVC)
    target_compile_options(
      flitzfs_p1_file_confirmation
      PRIVATE /W4 /WX /EHsc /permissive- /utf-8
    )
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(
      flitzfs_p1_file_confirmation
      PRIVATE -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion
              -Wshadow
    )
  else()
    message(FATAL_ERROR
      "Independent file-confirmation fixture compiler not admitted"
    )
  endif()
  add_test(
    NAME clean_p1_file_confirmation
    COMMAND flitzfs_p1_file_confirmation
  )
  set_tests_properties(clean_p1_file_confirmation PROPERTIES
    TIMEOUT 120 RUN_SERIAL TRUE LABELS clean-product-development)
endif()

# Original portable fake native-evidence fixture; no native I/O.
option(
  FLITZ_FS_ENABLE_P1_UI_FAKE_NATIVE_CONFIRMATION
  "Build the explicit portable fake native-evidence fixture"
  OFF
)
if(FLITZ_FS_ENABLE_P1_UI_FAKE_NATIVE_CONFIRMATION)
  add_executable(
    flitzfs_p1_ui_fake_native_confirmation
    "${clean_source}/p1_clean_file_ui_fake_native_confirmation_tests.cpp"
  )
  target_link_libraries(
    flitzfs_p1_ui_fake_native_confirmation PRIVATE flitzfs_clean_core
  )
  target_compile_features(
    flitzfs_p1_ui_fake_native_confirmation PRIVATE cxx_std_20
  )
  set_target_properties(
    flitzfs_p1_ui_fake_native_confirmation PROPERTIES CXX_EXTENSIONS OFF
  )
  if(MSVC)
    target_compile_options(
      flitzfs_p1_ui_fake_native_confirmation
      PRIVATE /W4 /WX /EHsc /permissive- /utf-8
    )
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(
      flitzfs_p1_ui_fake_native_confirmation
      PRIVATE -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion
              -Wshadow
    )
  else()
    message(FATAL_ERROR
      "Portable fake publication fixture compiler not admitted"
    )
  endif()
  add_test(
    NAME clean_p1_ui_fake_native_confirmation
    COMMAND flitzfs_p1_ui_fake_native_confirmation
  )
  set_tests_properties(
    clean_p1_ui_fake_native_confirmation PROPERTIES
    TIMEOUT 120 RUN_SERIAL TRUE LABELS clean-product-development
  )
endif()

# Original portable restore publication fake fixture; no native I/O.
option(
  FLITZ_FS_ENABLE_P1_RESTORE_PUBLICATION_FAKE
  "Build the explicit portable restore publication fake fixture"
  OFF
)
if(FLITZ_FS_ENABLE_P1_RESTORE_PUBLICATION_FAKE)
  add_executable(
    flitzfs_p1_restore_publication_fake
    "${clean_source}/restore_publication_r0_tests.cpp"
  )
  target_compile_features(
    flitzfs_p1_restore_publication_fake PRIVATE cxx_std_20
  )
  set_target_properties(
    flitzfs_p1_restore_publication_fake PROPERTIES CXX_EXTENSIONS OFF
  )
  if(MSVC)
    target_compile_options(
      flitzfs_p1_restore_publication_fake
      PRIVATE /W4 /WX /EHsc /permissive- /utf-8
    )
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(
      flitzfs_p1_restore_publication_fake
      PRIVATE -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion
              -Wshadow
    )
  else()
    message(FATAL_ERROR
      "Portable fake publication fixture compiler not admitted"
    )
  endif()
  add_test(
    NAME clean_p1_restore_publication_fake
    COMMAND flitzfs_p1_restore_publication_fake
  )
  set_tests_properties(
    clean_p1_restore_publication_fake PROPERTIES
    TIMEOUT 120 RUN_SERIAL TRUE LABELS clean-product-development
  )
endif()
