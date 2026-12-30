#if !defined(_WIN32) || !defined(FLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY) || \
    FLITZ_P1_BORROW_GATEWAY_R0_TEST_ONLY != 1
#error Private test-only entry required
#endif
#include "p1_ready_go_native_borrow_no_child_controller.hpp"

#include <cstdint>
#include <cstdio>
#include <string_view>
#include <type_traits>

using Controller = flitzfs::p1_parent_borrow_native::NativeBorrowAwareController;
using Gateway = Controller::GatewayReceipt (*)(std::uint64_t,std::wstring_view) noexcept;
[[nodiscard]] Gateway flitzfs_borrow_gateway_r0_compile_shape() noexcept;
static_assert(!std::is_constructible_v<Controller> && !std::is_copy_constructible_v<Controller> &&
              !std::is_move_constructible_v<Controller> && !std::is_destructible_v<Controller>);
static_assert(std::is_same_v<decltype(&Controller::run_no_child_gateway_r0),Gateway>);

namespace {
using R = Controller::GatewayReceipt;
using O = Controller::GatewayOutcome;
using P = Controller::GatewayPhase;
enum class V : unsigned { complete, known, unknown, shape };
constexpr std::wstring_view suffix = L"7c1e4a8f3d9052b6e0a174c8f29d536b";
static_assert(flitzfs::p1_pipe_shape::event_suffix(suffix));

constexpr V classify(const R& r) noexcept {
    const auto n=r.scheduler_issued,k=r.scheduler_known;
    if (!r.attempted || r.child_attempted || r.attributes_attempted || r.go || n>18U || k>n)
        return V::shape;
    if (r.outcome==O::known_no_child && r.phase==P::retirement &&
        r.all_retired && !r.owner_unknown && n==16U && k==16U)
        return V::complete;
    if (r.outcome==O::known_hold && r.all_retired && !r.owner_unknown && n==k &&
        (((r.phase==P::prefix || r.phase==P::capture) && n==0U) ||
         (r.phase==P::duplicates && n>0U)))
        return V::known;
    if (r.outcome==O::owner_unknown && !r.all_retired && r.owner_unknown &&
        r.phase>=P::prefix && r.phase<=P::retirement)
        return V::unknown;
    return V::shape;
}

// Neutral rows: 3,3,1,1,1,5,5,1,1,1,2.
constexpr unsigned controls[] = {
    0x0420ebU,0x4000caU,0x4000d2U,0x43dee2U,0x80014cU,
    0x800154U,0x80015cU,0x82d964U,0x82d96cU,0xc420edU,
    0xc420e3U,0xc420abU,0xc4206bU,0xc421ebU,0xc41eebU,
    0xc3e0ebU,0xcc20ebU,0xd420ebU,0xe420ebU,0xc00000U,
    0xc00001U,0xc042caU,0xc042d2U,0xc000e2U,0xc086e2U,
    0xc4a76cU,0xc1496cU,0xc109ecU,0xc1086cU,0xc00144U,
    0xc1092cU,
};
constexpr bool bit(unsigned x,unsigned p) noexcept { return ((x>>p)&1U)!=0U; }
constexpr bool controls_ok() noexcept {
    for (const auto x:controls) {
        const R r{static_cast<O>(x&7U),static_cast<P>((x>>3)&7U),
        bit(x,6),bit(x,7),bit(x,8),(x>>9)&31U,(x>>14)&31U,
        bit(x,19),bit(x,20),bit(x,21)};
        if (classify(r)!=static_cast<V>((x>>22)&3U)) return false;
    }
    return true;
}
static_assert(sizeof(controls)/sizeof(controls[0])==31U && controls_ok());

constexpr unsigned u(auto v) noexcept { return static_cast<unsigned>(v); }
int finish(int written,int code) noexcept {
    if (written<0) return 79;
    return std::fflush(stdout)==0?code:79;
}
int refusal(const char* reason,int code,bool attempted=false) noexcept {
    return finish(std::printf("FLITZ_P1_BORROW_GATEWAY_R0_ENTRY state=HOLD reason=%s execution=%s%s raw=NO\n",
        reason,attempted?"ATTEMPTED_UNKNOWN":"NO",attempted?" owner=UNKNOWN":""),code);
}
} // namespace

int main(int argc,char**) {
    if (argc!=1) return refusal("ARGC",78);
    const auto gateway=flitzfs_borrow_gateway_r0_compile_shape();
    if (gateway==nullptr) return refusal("ENTRY_POINTER",79);
    const auto r=gateway(1U,suffix);
    const auto v=classify(r);
    if (v==V::shape) return refusal("RECEIPT_SHAPE",79,true);
    return finish(std::printf("FLITZ_P1_BORROW_GATEWAY_R0_ENTRY state=%s outcome=%u phase=%u "
        "attempted=1 retired=%u owner_unknown=%u issued=%u known=%u "
        "child=0 attributes=0 go=0 raw=NO\n",
        v==V::complete?"PASS":"HOLD",u(r.outcome),
        u(r.phase),u(r.all_retired),
        u(r.owner_unknown),u(r.scheduler_issued),
        u(r.scheduler_known)),
        v==V::complete?0:v==V::known?78:79);
}
