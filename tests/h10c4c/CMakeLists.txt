# License scope: only copyrightable newly authored original expression owned
# by Efstratios Mitridis in this file is designated under
# LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
# interfaces, dependencies, data, historical grants and combined products
# remain under their independently applicable terms. No title, distribution
# or commercial release approval is asserted.
cmake_minimum_required(VERSION 3.22)

# Private, standalone hosted Stage C4c. Never include under the main project
# or an existing build. Build only the maintained GUI-subsystem application
# image with its explicit closed synthetic entry; never a normal GUI launch.
if(NOT CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
  message(FATAL_ERROR "H10 C4c requires a fresh external standalone build")
endif()
file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}" source_real)
file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../.." root_real)
file(REAL_PATH "${CMAKE_BINARY_DIR}" binary_real)
if(NOT source_real STREQUAL CMAKE_CURRENT_SOURCE_DIR OR
   NOT source_real STREQUAL "${root_real}/tests/h10c4c")
  message(FATAL_ERROR "H10 C4c exact standalone source location required")
endif()
string(TOLOWER "${root_real}" root_folded)
string(TOLOWER "${binary_real}" binary_folded)
cmake_path(IS_PREFIX root_folded "${binary_folded}" NORMALIZE inside_repo)
if(inside_repo)
  message(FATAL_ERROR "H10 C4c build must be outside the source repository")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded" CACHE STRING "" FORCE)
project(FlitzFSH10LocalBridgeC4c LANGUAGES C CXX)
if(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR
   NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(x64|ARM64)$" OR
   NOT CMAKE_C_COMPILER_ARCHITECTURE_ID STREQUAL CMAKE_CXX_COMPILER_ARCHITECTURE_ID)
  message(FATAL_ERROR "H10 C4c requires native Windows MSVC x64 or ARM64")
endif()

# Exact maintained app/controller, held supervisor/worker and durable
# fixed preparation/recovery roles only. The
# existing pinned stock Dokany SDK and static codecs are externally admitted.
# The ordinary app target remains unchanged in a normal build; only this
# standalone build adds the engineering probe to that target. No Explorer,
# WinFSP, packaging/staging target built or invoked, or normal GUI activation.
set(FLITZFS_PORTABLE_CPU ON CACHE BOOL "" FORCE)
foreach(flag
    BUILD_SHARED_LIBS
    FLITZFS_BUILD_TESTS FLITZFS_BUILD_LEGACY_MIGRATION_RESEARCH
    FLITZFS_BUILD_BLOCK_RESEARCH FLITZFS_BUILD_FIXED_CARRIER_RESEARCH
    FLITZFS_BUILD_HOSTED_DOKAN_CARRIER FLITZFS_BUILD_STORE_COMPARISON
    FLITZFS_BUILD_STORE_CRASH_PROBE FLITZFS_BUILD_LEGACY_CODEC_RESEARCH
    FLITZFS_VOLUME_BUNDLE_NOTICES FLITZFS_BUILD_EXPLORER_APP
    FLITZFS_EXPLORER_FILE_BACKING FLITZFS_BUILD_WINFSP
    FLITZFS_BUILD_NATIVE_WRITE_CONTROL FLITZFS_BUILD_MOUNT_PROBE
    FLITZFS_BUILD_WRITE_PROBE FLITZFS_BUILD_RAM_HOST_PROBE
    FLITZFS_BUILD_GPU_RAM_PROBE FLITZFS_BUILD_HIP_ROUTE_PROBE
    FLITZFS_CPU_SIMD FLITZFS_BOUNDED_DIGEST_COMPARISON
    FLITZFS_REGISTER_INTEGRATION_FIXTURES)
  set(${flag} OFF CACHE BOOL "" FORCE)
endforeach()
set(FLITZFS_BUILD_VOLUME_APP ON CACHE BOOL "" FORCE)
set(FLITZFS_VOLUME_BUNDLE_SOURCE_COMMIT "" CACHE STRING "" FORCE)
foreach(flag FLITZFS_WITH_LZ4 FLITZFS_REQUIRE_LZ4 FLITZFS_WITH_ZSTD FLITZFS_REQUIRE_ZSTD)
  set(${flag} ON CACHE BOOL "" FORCE)
endforeach()
if(NOT IS_ABSOLUTE "${FLITZFS_DOKAN_SDK}" OR
   NOT FLITZFS_DOKAN_SDK STREQUAL "C:/Program Files/Dokan/DokanLibrary-2.3.1")
  message(FATAL_ERROR "H10 C4c requires exact admitted stock Dokan SDK")
endif()
foreach(name IN ITEMS include/dokan/dokan.h include/dokan/fileinfo.h include/dokan/public.h lib/dokan2.lib)
  if(NOT EXISTS "${FLITZFS_DOKAN_SDK}/${name}" OR
     IS_DIRECTORY "${FLITZFS_DOKAN_SDK}/${name}" OR
     IS_SYMLINK "${FLITZFS_DOKAN_SDK}/${name}")
    message(FATAL_ERROR "H10 C4c missing exact stock SDK role")
  endif()
endforeach()
foreach(role IN ITEMS FLITZFS_LZ4_INCLUDE FLITZFS_LZ4_LIBRARY FLITZFS_ZSTD_INCLUDE FLITZFS_ZSTD_LIBRARY)
  if(NOT IS_ABSOLUTE "${${role}}" OR NOT EXISTS "${${role}}")
    message(FATAL_ERROR "H10 C4c missing exact codec build role")
  endif()
endforeach()
set(FLITZFS_WINFSP_SDK "" CACHE PATH "" FORCE)
set(FLITZFS_INSTALLED_AMD_PACKAGE_DIR "" CACHE PATH "" FORCE)
set(FLITZFS_INSTALLED_AMD_MANIFEST_SHA256 "" CACHE STRING "" FORCE)
add_subdirectory("${root_real}" "${CMAKE_CURRENT_BINARY_DIR}/core"
                 EXCLUDE_FROM_ALL)
if(NOT TARGET flitzfs_volume_app OR NOT TARGET flitzfs_volume_app_core OR
   TARGET flitzfs_winfsp OR TARGET flitzfs_volume_app_mount OR
   TARGET flitzfs_h10_local_bridge_stage_c1_fixture OR
   TARGET flitzfs_h10_local_bridge_stage_c3_fixture OR
   TARGET flitzfs_h10_c4b_native_journal OR
   TARGET flitzfs_h10_local_bridge_stage_b2_fixture)
  message(FATAL_ERROR "H10 C4c exact maintained app without WinFSP or standalone fixtures required")
endif()
get_target_property(app_gui_subsystem flitzfs_volume_app WIN32_EXECUTABLE)
if(NOT app_gui_subsystem)
  message(FATAL_ERROR "H10 C4c requires the maintained WIN32 app executable")
endif()

target_sources(flitzfs_volume_app PRIVATE
    "${root_real}/tests/h10_transfer_stage_b2_fixture.cpp")
target_compile_features(flitzfs_volume_app PRIVATE cxx_std_20)
target_compile_definitions(flitzfs_volume_app PRIVATE
    FLITZFS_H10_C4C_DURABLE_APP=1)
target_compile_options(flitzfs_volume_app PRIVATE /EHsc)
set_target_properties(flitzfs_volume_app PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded")
target_include_directories(flitzfs_volume_app PRIVATE
    "${root_real}/src" "${root_real}/third_party/blake3/c"
    "${FLITZFS_DOKAN_SDK}/include")
target_link_libraries(flitzfs_volume_app PRIVATE
    flitzfs_core flitzfs_blake3
    "${FLITZFS_DOKAN_SDK}/lib/dokan2.lib"
    virtdisk advapi32 bcrypt ole32 uuid)
