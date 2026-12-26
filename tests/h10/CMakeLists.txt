cmake_minimum_required(VERSION 3.28)
project(FlitzFSStageATransfer LANGUAGES C CXX)

# Explicit standalone engineering qualification. Never part of the root
# FlitzFS project, app, provider, driver, native disk or product build.
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR
   NOT CMAKE_GENERATOR MATCHES "^Visual Studio ")
  message(FATAL_ERROR "Stage A requires explicit standalone native MSVC")
endif()
if(NOT CMAKE_GENERATOR_PLATFORM STREQUAL "x64" AND
   NOT CMAKE_GENERATOR_PLATFORM STREQUAL "ARM64")
  message(FATAL_ERROR "Stage A requires native x64 or ARM64")
endif()

set(FLITZ_ROOT "${CMAKE_CURRENT_LIST_DIR}/../..")
set(BLAKE3_ROOT "${FLITZ_ROOT}/third_party/blake3/c")
# Existing exact upstream portable BLAKE3 only; no new fetch or dependency.
add_library(flitzfs_h10_digest STATIC
  "${BLAKE3_ROOT}/blake3.c"
  "${BLAKE3_ROOT}/blake3_dispatch.c"
  "${BLAKE3_ROOT}/blake3_portable.c")
target_include_directories(flitzfs_h10_digest PUBLIC "${BLAKE3_ROOT}")
target_compile_definitions(flitzfs_h10_digest PRIVATE
  BLAKE3_USE_NEON=0 BLAKE3_NO_SSE2=1 BLAKE3_NO_SSE41=1
  BLAKE3_NO_AVX2=1 BLAKE3_NO_AVX512=1)
set_property(TARGET flitzfs_h10_digest PROPERTY MSVC_RUNTIME_LIBRARY
  "MultiThreaded")

add_executable(flitzfs_h10_transfer_fixture
  "${FLITZ_ROOT}/tests/h10_transfer_stage_a_fixture.cpp"
  "${FLITZ_ROOT}/src/record_digest.cpp")
target_include_directories(flitzfs_h10_transfer_fixture PRIVATE
  "${FLITZ_ROOT}/src" "${FLITZ_ROOT}/tests")
target_compile_features(flitzfs_h10_transfer_fixture PRIVATE cxx_std_20)
target_compile_options(flitzfs_h10_transfer_fixture PRIVATE
  /W4 /permissive- /utf-8 /EHsc)
target_link_libraries(flitzfs_h10_transfer_fixture PRIVATE
  flitzfs_h10_digest bcrypt)
set_target_properties(flitzfs_h10_transfer_fixture PROPERTIES
  CXX_EXTENSIONS OFF MSVC_RUNTIME_LIBRARY "MultiThreaded")
