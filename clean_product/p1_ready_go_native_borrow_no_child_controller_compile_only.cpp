// Separate original native-shaped known-no-child compile-only role.
// No entry point, runtime test, native invocation, process or GO.
#if !defined(FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY) || FLITZ_P1_BORROW_NO_CHILD_TEST_ONLY != 1
#error Private compile-only role
#endif
#include "p1_ready_go_native_borrow_no_child_controller.hpp"
#include <type_traits>

using Controller = flitzfs::p1_parent_borrow_native::NativeBorrowAwareController;
static_assert(sizeof(Controller) > 0U);
static_assert(!std::is_default_constructible_v<Controller>);
static_assert(!std::is_copy_constructible_v<Controller>);
static_assert(!std::is_move_constructible_v<Controller>);
static_assert(!std::is_destructible_v<Controller>);
