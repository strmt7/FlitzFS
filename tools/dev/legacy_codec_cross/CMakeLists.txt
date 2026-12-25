cmake_minimum_required(VERSION 3.22)
# Explicit standalone qualification. Never include from the product build.
project(FlitzFSLegacyCodecCrossTransfer LANGUAGES NONE)

set(FLITZFS_CROSS_PYTHON "" CACHE FILEPATH "Exact qualified ordinary Python 3 actor")
set(FLITZFS_CROSS_PLAN "" CACHE FILEPATH "Exact private proof plan for this source and profile")
set(FLITZFS_CROSS_WORK "" CACHE PATH "Fresh private output parent, outside source and driver build")
set(FLITZFS_CROSS_PROFILE "" CACHE STRING "Explicit strict or san profile")
foreach(role IN ITEMS FLITZFS_CROSS_PYTHON FLITZFS_CROSS_PLAN FLITZFS_CROSS_WORK)
  if(NOT IS_ABSOLUTE "${${role}}" OR NOT EXISTS "${${role}}" OR IS_SYMLINK "${${role}}")
    message(FATAL_ERROR "${role} must be an explicit absolute existing nonlink role")
  endif()
endforeach()
if(IS_DIRECTORY "${FLITZFS_CROSS_PYTHON}" OR IS_DIRECTORY "${FLITZFS_CROSS_PLAN}" OR
   NOT IS_DIRECTORY "${FLITZFS_CROSS_WORK}")
  message(FATAL_ERROR "Cross transfer role geometry differs")
endif()
if(NOT FLITZFS_CROSS_PROFILE STREQUAL "strict" AND NOT FLITZFS_CROSS_PROFILE STREQUAL "san")
  message(FATAL_ERROR "Cross transfer requires exactly strict or san")
endif()
get_filename_component(flitzfs_cross_source "${CMAKE_CURRENT_SOURCE_DIR}/../../.." REALPATH)
get_filename_component(flitzfs_cross_work "${FLITZFS_CROSS_WORK}" REALPATH)
get_filename_component(flitzfs_cross_build "${CMAKE_CURRENT_BINARY_DIR}" REALPATH)
cmake_path(IS_PREFIX flitzfs_cross_source "${flitzfs_cross_work}" NORMALIZE flitzfs_work_in_source)
cmake_path(IS_PREFIX flitzfs_cross_build "${flitzfs_cross_work}" NORMALIZE flitzfs_work_in_build)
cmake_path(IS_PREFIX flitzfs_cross_work "${flitzfs_cross_source}" NORMALIZE flitzfs_source_in_work)
cmake_path(IS_PREFIX flitzfs_cross_work "${flitzfs_cross_build}" NORMALIZE flitzfs_build_in_work)
cmake_path(IS_PREFIX flitzfs_cross_source "${flitzfs_cross_build}" NORMALIZE flitzfs_build_in_source)
cmake_path(IS_PREFIX flitzfs_cross_build "${flitzfs_cross_source}" NORMALIZE flitzfs_source_in_build)
if(flitzfs_work_in_source OR flitzfs_work_in_build OR flitzfs_source_in_work OR flitzfs_build_in_work OR
   flitzfs_build_in_source OR flitzfs_source_in_build)
  message(FATAL_ERROR "Cross transfer source, driver build, and private output must be disjoint")
endif()
set(flitzfs_cross_actor "${flitzfs_cross_source}/tools/ci/run_legacy_codec_cross_transfer.py")
set(flitzfs_cross_parser "${flitzfs_cross_source}/tools/ci/legacy_codec_cross_observer.py")
if(NOT EXISTS "${flitzfs_cross_actor}" OR IS_DIRECTORY "${flitzfs_cross_actor}" OR IS_SYMLINK "${flitzfs_cross_actor}" OR
   NOT EXISTS "${flitzfs_cross_parser}" OR IS_DIRECTORY "${flitzfs_cross_parser}" OR IS_SYMLINK "${flitzfs_cross_parser}")
  message(FATAL_ERROR "Cross transfer original source roles missing")
endif()
enable_testing()
add_test(NAME legacy_codec_cross_transfer_explicit
  COMMAND "${FLITZFS_CROSS_PYTHON}" -I -B -S "${flitzfs_cross_actor}"
    --source "${flitzfs_cross_source}" --plan "${FLITZFS_CROSS_PLAN}"
    --work "${flitzfs_cross_work}" --driver-build "${flitzfs_cross_build}" --profile "${FLITZFS_CROSS_PROFILE}"
    --cmake "${CMAKE_COMMAND}" --ctest "${CMAKE_CTEST_COMMAND}")
# At most 44 serial child calls of <=300 s plus bounded 10 s retirement
# observation each and 600 s wrapper allowance = 14,240 s, below this ceiling.
# CTest's RUN_SERIAL is not a host-global lock or escaped-child sandbox.
set_tests_properties(legacy_codec_cross_transfer_explicit PROPERTIES
  RUN_SERIAL TRUE TIMEOUT 14760 LABELS "legacy_codec_cross;controlled_portable")
