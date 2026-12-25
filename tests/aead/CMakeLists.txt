cmake_minimum_required(VERSION 3.22)

# Standalone or explicitly enrolled structural test only. No cryptographic
# provider, production target, packaging, installation or shipping format.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(FlitzAeadEnvelopePreflightControls LANGUAGES CXX)
  enable_testing()
endif()

get_filename_component(FLITZ_AEAD_ROOT
                       "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

add_executable(
  flitz_aead_envelope_preflight_tests
  "${FLITZ_AEAD_ROOT}/tests/aead_envelope_preflight_tests.cpp")
target_include_directories(
  flitz_aead_envelope_preflight_tests
  PRIVATE "${FLITZ_AEAD_ROOT}/include/flitz/research")
set_target_properties(
  flitz_aead_envelope_preflight_tests
  PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)

if(MSVC)
  target_compile_options(flitz_aead_envelope_preflight_tests
                         PRIVATE /W4 /WX /permissive- /EHsc)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
  target_compile_options(
    flitz_aead_envelope_preflight_tests
    PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror)
else()
  message(FATAL_ERROR "AEAD structural control compiler is not qualified")
endif()

add_test(NAME flitz_aead_envelope_preflight
         COMMAND flitz_aead_envelope_preflight_tests)
set_tests_properties(flitz_aead_envelope_preflight PROPERTIES
                     TIMEOUT 20 LABELS correctness)
