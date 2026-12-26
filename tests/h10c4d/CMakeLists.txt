# License scope: only copyrightable newly authored original expression owned
# by Efstratios Mitridis in this file is designated under
# LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
# interfaces, dependencies, data, historical grants and combined products
# remain under their independently applicable terms. No title, distribution
# or commercial release approval is asserted.
cmake_minimum_required(VERSION 3.22)

# Private, standalone hosted Stage C4d. Never include under the main project
# or an existing build. This adds only an explicit synthetic fixture target.
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "H10 C4d requires a fresh external standalone build")
endif()
file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}" source_real)
file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../.." root_real)
file(REAL_PATH "${CMAKE_BINARY_DIR}" binary_real)
if(NOT source_real STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   NOT source_real STREQUAL "${root_real}/tests/h10c4d")
  message(FATAL_ERROR "H10 C4d exact standalone source location required")
endif()
string(TOLOWER "${root_real}" root_folded)
string(TOLOWER "${binary_real}" binary_folded)
cmake_path(IS_PREFIX root_folded "${binary_folded}" NORMALIZE inside_repo)
if(inside_repo)
  message(FATAL_ERROR "H10 C4d build must be outside the source repository")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded" CACHE STRING "" FORCE)
project(FlitzFSH10DurableC4d LANGUAGES C CXX)
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR
   NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(x64|ARM64)$" OR
   NOT CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL CMAKE_CXX_COMPILER_ARCHITECTURE_ID)
  message(FATAL_ERROR "H10 C4d requires native Windows MSVC x64 or ARM64")
endif()

# Explicit core only. No stock provider, driver, runtime acquisition, GUI,
# optional external compression supplier or experimental product activation.
# Existing portable core/Stage A transport and stock CNG, DPAPI, and token
# query interfaces only. The standalone synthetic witness does not open or
# publish an actual compressed backing and cannot authorize a provider.
set(FLITZFS_PORTABLE_CPU ON CACHE BOOL "" FORCE)
foreach(flag
    BUILD_SHARED_LIBS
    FLITZFS_WITH_LZ4 FLITZFS_REQUIRE_LZ4
    FLITZFS_WITH_ZSTD FLITZFS_REQUIRE_ZSTD
    FLITZFS_BUILD_TESTS FLITZFS_BUILD_LEGACY_MIGRATION_RESEARCH
    FLITZFS_BUILD_BLOCK_RESEARCH FLITZFS_BUILD_FIXED_CARRIER_RESEARCH
    FLITZFS_BUILD_HOSTED_DOKAN_CARRIER FLITZFS_BUILD_STORE_COMPARISON
    FLITZFS_BUILD_STORE_CRASH_PROBE FLITZFS_BUILD_LEGACY_CODEC_RESEARCH
    FLITZFS_BUILD_VOLUME_APP FLITZFS_BUILD_EXPLORER_APP
    FLITZFS_EXPLORER_FILE_BACKING FLITZFS_BUILD_WINFSP
    FLITZFS_BUILD_NATIVE_WRITE_CONTROL FLITZFS_BUILD_MOUNT_PROBE
    FLITZFS_BUILD_WRITE_PROBE FLITZFS_BUILD_RAM_HOST_PROBE
    FLITZFS_BUILD_GPU_RAM_PROBE FLITZFS_BUILD_HIP_ROUTE_PROBE
    FLITZFS_CPU_SIMD FLITZFS_BOUNDED_DIGEST_COMPARISON
    FLITZFS_REGISTER_INTEGRATION_FIXTURES)
  set(${flag} OFF CACHE BOOL "" FORCE)
endforeach()
set(FLITZFS_DOKAN_SDK "" CACHE PATH "" FORCE)
set(FLITZFS_WINFSP_SDK "" CACHE PATH "" FORCE)
set(FLITZFS_INSTALLED_AMD_PACKAGE_DIR "" CACHE PATH "" FORCE)
set(FLITZFS_INSTALLED_AMD_MANIFEST_SHA256 "" CACHE STRING "" FORCE)
add_subdirectory("${root_real}" "${CMAKE_CURRENT_BINARY_DIR}/core"
                 EXCLUDE_FROM_ALL)

add_executable(flitzfs_h10_c4d_native_protected_witness
    ../hosted_h10_c4d_native_protected_witness.cpp)
target_compile_features(flitzfs_h10_c4d_native_protected_witness
    PRIVATE cxx_std_20)
target_compile_options(flitzfs_h10_c4d_native_protected_witness
    PRIVATE /W4 /EHsc /permissive-)
set_target_properties(flitzfs_h10_c4d_native_protected_witness
    PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded")
target_include_directories(flitzfs_h10_c4d_native_protected_witness PRIVATE
    "${root_real}/src" "${root_real}/third_party/blake3/c")
target_link_libraries(flitzfs_h10_c4d_native_protected_witness PRIVATE
    flitzfs_core flitzfs_blake3 bcrypt crypt32 advapi32)
