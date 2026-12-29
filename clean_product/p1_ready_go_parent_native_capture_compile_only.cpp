// Distinct test-only compile-shaped carrier; no entry or runtime call.
#if !defined(FLITZ_P1_PARENT_CAPTURE_TEST_ONLY) || FLITZ_P1_PARENT_CAPTURE_TEST_ONLY != 1
#error Private native capture compile-only role
#endif
#include "p1_ready_go_parent_native_capture.hpp"
static_assert(flitzfs::p1_pipe_shape::acl_extent == 36U);
static_assert(flitzfs::p1_capture::caps[0] == 512U && flitzfs::p1_capture::caps[1] == 256U);
