#if !defined(_WIN32) || !defined(FLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY) || \
    FLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY != 1
#error Distinct Windows test-only no-child gateway compile role required
#endif
#include "p1_ready_go_native_borrow_no_child_controller.hpp"

#include <cstdint>
#include <string_view>
#include <type_traits>

using Controller = flitzfs::p1_parent_borrow_native::NativeBorrowAwareController;
using Gateway = Controller::GatewayReceipt (*)(std::uint64_t,std::wstring_view) noexcept;
static_assert(!std::is_constructible_v<Controller> && !std::is_copy_constructible_v<Controller> &&
              !std::is_move_constructible_v<Controller> && !std::is_destructible_v<Controller>);
static_assert(std::is_same_v<decltype(&Controller::run_no_child_gateway_r0),Gateway>);
// Compile-only exact function shape. No gateway invocation, native entry,
// child creation, file fixture, linker, loader or runtime in this TU.
[[nodiscard]] Gateway flitzfs_borrow_gateway_r0_compile_shape() noexcept {
    return &Controller::run_no_child_gateway_r0;
}
