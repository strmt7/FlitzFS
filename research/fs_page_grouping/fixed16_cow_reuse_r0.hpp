#pragma once
// Original bounded fixed16 immutable frame reuse accounting research.
// Does not serialize an index, allocate storage extents, publish a generation,
// retire an owner, change an existing codec or authorize a filesystem operation.
#include "fixed16_grouping_r0.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace flitz::research::fixed16_cow_reuse {
namespace g = fixed16_grouping;
using g::Authority;
using g::Byte;
using g::Status;
using g::View;
using g::Mutable;
inline constexpr std::size_t index_header = 128U;
inline constexpr std::size_t index_entry = 64U;
inline constexpr std::uint8_t no_reference = 16U;
inline constexpr std::size_t control_allowance = 32768U;
struct Cost {
    std::size_t baseline_wire{}, shared_wire{}, baseline_allocation{}, shared_allocation{};
    std::size_t baseline_new_wire{}, shared_new_wire{};
    std::size_t baseline_new_allocation{}, shared_new_allocation{};
    std::size_t hypothetical_known_old_retired_allocation{}, unknown_retained_allocation{};
    std::array<std::size_t, 2U> baseline_cold_read{}, shared_cold_read{},
                               baseline_cold_ranges{}, shared_cold_ranges{}, cold_decoded{};
};
struct Plan {
    std::array<std::uint8_t, g::page_count> old_reference{};
    std::size_t old_records{}, new_records{}, reused{}, comparisons{};
    Cost cost{};
    bool allocation_offer{};
};
struct Outcome {
    Status status{Status::extent};
    std::optional<Plan> plan{};
};
struct Workspace {
    g::Workspace grouping{};
    std::array<Byte, g::logical_bytes> old_decoded{}, new_decoded{};
    std::array<Byte, g::body_cap> rebuilt{};
};
inline constexpr std::size_t named_budget = sizeof(Workspace) +
    g::control_allowance + g::codec::decode_named + control_allowance;
static_assert(sizeof(Workspace)==480384U);
static_assert(named_budget==10677180U);
static_assert(named_budget < g::codec::maximum_named);
static_assert(sizeof(Plan) < control_allowance);

namespace detail {
[[nodiscard]] constexpr std::size_t index_bytes(std::size_t n) noexcept {
    return n >= 1U && n <= g::page_count ? index_header + index_entry*n : 0U;
}
[[nodiscard]] constexpr std::size_t rounded(std::size_t n) noexcept {
    // All admitted physical model extents are at most one body plus its index.
    if (n==0U || n>g::body_cap+index_bytes(g::page_count)) return 0U;
    return ((n-1U)/g::page_bytes+1U)*g::page_bytes;
}
template<std::size_t N>
[[nodiscard]] bool separate(const std::array<View,N>& ranges) noexcept {
    for (std::size_t i=0U;i<N;++i)
        for (std::size_t j=i+1U;j<N;++j)
            if (g::detail::overlaps(ranges[i],ranges[j])) return false;
    return true;
}
[[nodiscard]] inline std::optional<g::detail::Layout>
layout(View commit, View body, const Authority& authority) noexcept {
    const auto c=g::detail::parse_commit(commit,authority);
    if (!c || body.size()!=c->body || body.size()<g::header_bytes) return std::nullopt;
    const auto mode=g::detail::get<4U>(body,12U);
    if (mode>2U) return std::nullopt;
    const auto n=g::detail::manifest_extent(static_cast<g::Mode>(mode));
    if (n==0U || n>body.size()) return std::nullopt;
    return g::detail::parse_manifest(body.first(n),*c,authority);
}
[[nodiscard]] inline bool record_ok(const g::detail::Layout& l,
                                    std::size_t ordinal) noexcept {
    if (!g::detail::mode_ok(l.mode) || l.count!=g::detail::count(l.mode) ||
        ordinal>=l.count || l.count>g::page_count) return false;
    const auto& r=l.records[ordinal];
    return r.span==g::detail::span(l.mode) && r.first==ordinal*r.span &&
           r.span<=g::page_count && r.first<=g::page_count-r.span &&
           r.raw==r.span*g::page_bytes && r.extent>g::codec::fixed &&
           r.extent<=g::codec::fixed+r.raw &&
           l.manifest==g::detail::manifest_extent(l.mode) && l.body<=g::body_cap &&
           l.manifest<=l.body && r.offset<=l.body-l.manifest &&
           r.extent<=l.body-l.manifest-r.offset;
}
[[nodiscard]] inline std::optional<View> frame(
    View body,const g::detail::Layout& l,std::size_t ordinal) noexcept {
    if (!record_ok(l,ordinal) || l.body!=body.size()) return std::nullopt;
    const auto& r=l.records[ordinal];
    return body.subspan(l.manifest+r.offset,r.extent);
}
// Matching is deliberately more conservative than equal decoded bytes or digest.
// Both full frames have been validated by existing restore before this join.
[[nodiscard]] inline bool same_frame(const g::detail::Layout& a,std::size_t ai,View av,
                                     const g::detail::Layout& b,std::size_t bi,View bv) noexcept {
    if (a.mode!=b.mode || !record_ok(a,ai) || !record_ok(b,bi)) return false;
    const auto& x=a.records[ai];const auto& y=b.records[bi];
    if (x.span!=y.span || x.raw!=y.raw || x.extent!=y.extent ||
        x.digest!=y.digest || av.size()!=x.extent || bv.size()!=y.extent) return false;
    for (std::size_t p=0U;p<x.span;++p) {
        const auto ap=a.map[x.first+p],bp=b.map[y.first+p];
        if (ap>=g::page_count || bp>=g::page_count || ap!=bp) return false;
    }
    return std::ranges::equal(av,bv);
}
[[nodiscard]] inline std::optional<Cost> price(
    const g::detail::Layout& old,View old_body,
    const g::detail::Layout& next,View new_body,const Plan& p) noexcept {
    const auto po=g::detail::price(old.mode,old),pn=g::detail::price(next.mode,next);
    const auto io=index_bytes(old.count),in=index_bytes(next.count);
    if (!po || !pn || io==0U || in==0U || p.old_records!=old.count ||
        p.new_records!=next.count || p.comparisons>old.count*next.count ||
        old_body.size()!=old.body || new_body.size()!=next.body) return std::nullopt;
    for (std::size_t i=next.count;i<g::page_count;++i)
        if (p.old_reference[i]!=no_reference) return std::nullopt;
    const auto mo=old.manifest+io,mn=next.manifest+in;
    const auto amo=rounded(mo),amn=rounded(mn);
    if (amo==0U || amn==0U) return std::nullopt;
    std::array<bool,g::page_count> used{};
    std::size_t old_wire=0U,old_alloc=0U,new_alloc=0U,write_wire=0U,write_alloc=0U,reused=0U;
    Cost c{};
    for (std::size_t i=0U;i<old.count;++i) {
        if (!record_ok(old,i)) return std::nullopt;
        const auto& r=old.records[i];
        const auto a=rounded(r.extent);if (a==0U) return std::nullopt;
        old_wire+=r.extent;old_alloc+=a;
        c.shared_cold_ranges[0]=std::max(c.shared_cold_ranges[0],
            1U+amo/g::page_bytes+a/g::page_bytes);
    }
    for (std::size_t i=0U;i<next.count;++i) {
        if (!record_ok(next,i)) return std::nullopt;
        const auto& r=next.records[i];
        const auto a=rounded(r.extent);if (a==0U) return std::nullopt;
        new_alloc+=a;
        c.shared_cold_ranges[1]=std::max(c.shared_cold_ranges[1],
            1U+amn/g::page_bytes+a/g::page_bytes);
        const auto ref=static_cast<std::size_t>(p.old_reference[i]);
        if (ref==no_reference) {write_wire+=r.extent;write_alloc+=a;}
        else {
            if (ref>=old.count || used[ref]) return std::nullopt;
            const auto prior=frame(old_body,old,ref),fresh=frame(new_body,next,i);
            if (!prior || !fresh || !same_frame(old,ref,*prior,next,i,*fresh))
                return std::nullopt;
            used[ref]=true;++reused;
        }
    }
    if (reused!=p.reused) return std::nullopt;
    // Existing full-body model plus explicit new external index overhead.
    c.baseline_wire=po->wire+pn->wire;
    c.shared_wire=old_wire+write_wire+mo+mn+2U*g::commit_bytes;
    c.baseline_allocation=po->allocation+pn->allocation;
    c.shared_allocation=old_alloc+write_alloc+amo+amn+2U*g::page_bytes;
    c.baseline_new_wire=pn->wire;c.shared_new_wire=write_wire+mn+g::commit_bytes;
    c.baseline_new_allocation=pn->allocation;
    c.shared_new_allocation=write_alloc+amn+g::page_bytes;
    c.hypothetical_known_old_retired_allocation=new_alloc+amn+g::page_bytes;
    c.unknown_retained_allocation=c.shared_allocation;
    c.baseline_cold_read={po->max_cold_read,pn->max_cold_read};
    c.shared_cold_read={po->max_cold_read+io,pn->max_cold_read+in};
    c.baseline_cold_ranges={po->max_logical_4k,pn->max_logical_4k};
    c.cold_decoded={po->max_cold_decoded,pn->max_cold_decoded};
    return c;
}
} // namespace detail

// Caller owns all input and scratch, and keeps both immutable inputs and both
// authority objects stable for this call. Cancellation may only become true.
// Returned Plan is pricing evidence only, never a storage or retirement grant.
[[nodiscard]] inline Outcome analyze(View old_commit,View old_body,const Authority& old_authority,
                                      View new_commit,View new_body,const Authority& new_authority,
                                      Workspace& work,std::size_t budget,
                                      const std::atomic_bool& cancel) noexcept {
    if (old_commit.size()!=g::commit_bytes || new_commit.size()!=g::commit_bytes ||
        old_body.size()<g::header_bytes || new_body.size()<g::header_bytes ||
        old_body.size()>g::body_cap || new_body.size()>g::body_cap)
        return {Status::extent,std::nullopt};
    const auto scratch=std::as_bytes(std::span<Workspace,1U>{&work,1U});
    const std::array<View,8U> ranges{old_commit,old_body,new_commit,new_body,scratch,
        g::detail::object_bytes(old_authority),g::detail::object_bytes(new_authority),
        g::detail::object_bytes(cancel)};
    if (!detail::separate(ranges)) return {Status::alias,std::nullopt};
    if (budget<named_budget) return {Status::budget,std::nullopt};
    if (g::detail::stopped(cancel)) return {Status::cancelled,std::nullopt};
    const Authority old_fixed=old_authority,new_fixed=new_authority;
    if (old_fixed.generation==std::numeric_limits<std::uint64_t>::max() ||
        new_fixed.generation!=old_fixed.generation+1U ||
        new_fixed.prior_generation!=old_fixed.generation ||
        new_fixed.prior_commit!=old_fixed.commit)
        return {Status::authority,std::nullopt};
    auto rc=g::restore(old_commit,old_body,old_fixed,work.old_decoded,work.grouping,g::decode_named,cancel);
    if (rc!=Status::ok) return {rc,std::nullopt};
    rc=g::restore(new_commit,new_body,new_fixed,work.new_decoded,work.grouping,g::decode_named,cancel);
    if (rc!=Status::ok) return {rc,std::nullopt};
    const auto old=detail::layout(old_commit,old_body,old_fixed);
    const auto next=detail::layout(new_commit,new_body,new_fixed);
    if (!old || !next) return {Status::geometry,std::nullopt};
    Plan p{};p.old_reference.fill(no_reference);p.old_records=old->count;p.new_records=next->count;
    std::array<bool,g::page_count> used{};
    std::copy_n(new_body.begin(),next->manifest,work.rebuilt.begin());
    for (std::size_t i=0U;i<next->count;++i) {
        if (g::detail::stopped(cancel)) return {Status::cancelled,std::nullopt};
        const auto nf=detail::frame(new_body,*next,i);
        if (!nf) return {Status::geometry,std::nullopt};
        auto selected=*nf;
        for (std::size_t j=0U;j<old->count;++j) {
            if (g::detail::stopped(cancel)) return {Status::cancelled,std::nullopt};
            ++p.comparisons;
            if (used[j]) continue;
            const auto of=detail::frame(old_body,*old,j);
            if (!of) return {Status::geometry,std::nullopt};
            if (detail::same_frame(*old,j,*of,*next,i,*nf)) {
                used[j]=true;p.old_reference[i]=static_cast<std::uint8_t>(j);
                ++p.reused;selected=*of;break;
            }
        }
        const auto& record=next->records[i];
        std::ranges::copy(selected,work.rebuilt.begin()+
            static_cast<std::ptrdiff_t>(next->manifest+record.offset));
    }
    if (p.comparisons>g::page_count*g::page_count) return {Status::geometry,std::nullopt};
    const View rebuilt{work.rebuilt.data(),new_body.size()};
    if (!std::ranges::equal(rebuilt,new_body)) return {Status::integrity,std::nullopt};
    // Full existing restore of exact reassembled bytes. The old decoded scratch
    // is reused only after old authority was validated; it is not published.
    rc=g::restore(new_commit,rebuilt,new_fixed,work.old_decoded,work.grouping,g::decode_named,cancel);
    if (rc!=Status::ok) return {rc,std::nullopt};
    if (work.old_decoded!=work.new_decoded) return {Status::integrity,std::nullopt};
    const auto cost=detail::price(*old,old_body,*next,new_body,p);
    if (!cost) return {Status::geometry,std::nullopt};
    p.cost=*cost;
    p.allocation_offer=p.cost.shared_wire<p.cost.baseline_wire &&
        p.cost.shared_allocation<p.cost.baseline_allocation &&
        p.cost.shared_new_allocation<p.cost.baseline_new_allocation &&
        p.cost.shared_cold_read[0]-p.cost.baseline_cold_read[0]<=g::page_bytes &&
        p.cost.shared_cold_read[1]-p.cost.baseline_cold_read[1]<=g::page_bytes;
    if (g::detail::stopped(cancel)) return {Status::cancelled,std::nullopt};
    return {Status::ok,p};
}
} // namespace flitz::research::fixed16_cow_reuse
