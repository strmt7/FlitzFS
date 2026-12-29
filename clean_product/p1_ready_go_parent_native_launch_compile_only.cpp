// Original test-only declaration translation unit. Native compile is separate.
#include "p1_ready_go_parent_native_launch.hpp"
#include <type_traits>
static_assert(!std::is_copy_constructible_v<flitzfs::p1_parent_launch::NativeParentLaunch>);
static_assert(!std::is_move_constructible_v<flitzfs::p1_parent_launch::NativeParentLaunch>);
static_assert(std::is_default_constructible_v<flitzfs::p1_parent_launch::NativeParentLaunch>);
static_assert(flitzfs::p1_parent_launch::count == 20U);
static_assert(flitzfs::p1_parent_launch::inherited_roles.size() == 5U);
