// Original isolated fixed16 page grouping research, not a shipping filesystem format.
#pragma once

#include "../common_cpu_block/block_codec_v1.hpp"
#include "../private_app_cpu/owned_clean_phrase/owned_v2_sha256.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <span>

namespace flitz::research::fixed16_grouping {
namespace codec = flitz::codec::v1;
namespace sha = flitz::research::app_owned_v2::digest;
using Byte = std::byte;
using View = std::span<const Byte>;
using Mutable = std::span<Byte>;
using Digest = codec::Digest;

inline constexpr std::size_t page_bytes = 4096U;
inline constexpr std::size_t page_count = 16U;
inline constexpr std::size_t logical_bytes = page_bytes * page_count;
inline constexpr std::size_t header_bytes = 128U;
inline constexpr std::size_t entry_bytes = 48U;
inline constexpr std::size_t map_bytes = page_count;
inline constexpr std::size_t commit_bytes = 192U;
inline constexpr std::size_t body_cap = 67472U;
inline constexpr std::size_t group_body_cap = 66128U;
inline constexpr std::size_t max_group_bytes = 4U * page_bytes;
inline constexpr std::size_t frame_offers = 24U;
inline constexpr std::size_t control_allowance = 32768U;

enum class Mode : std::uint32_t { independent = 0U, logical4 = 1U, rank4 = 2U };
enum class Status : std::uint8_t { ok, extent, alias, budget, authority, geometry, integrity, codec, cancelled };

struct Authority {
    std::uint64_t generation{};
    std::uint64_t prior_generation{};
    Digest prior_commit{};
    Digest commit{};
};
struct Parent {
    std::uint64_t generation{};
    Digest commit{};
};
struct Price {
    std::size_t body{}, wire{}, allocation{}, max_cold_decoded{}, max_cold_read{}, max_logical_4k{};
    Mode mode{};
    [[nodiscard]] auto key() const noexcept {
        return std::array<std::size_t, 5U>{allocation, wire, max_cold_decoded, max_cold_read,
                                         static_cast<std::size_t>(mode)};
    }
};
struct Offer {
    Mode mode{};
    std::size_t ordinal{}, logical{}, wire{};
    codec::Meta meta{};
    codec::Work work{};
};
struct Encoding {
    Status status{Status::extent};
    std::size_t written{};
    Mode selected{};
    Authority authority{};
    std::array<Price, 3U> prices{};
    std::array<Offer, frame_offers> offers{};
};
struct ColdLocation {
    std::size_t record{}, body_offset{}, wire_bytes{}, within_record{}, decoded_bytes{};
};
// All large fixed scratch is caller-owned. Never publish workspace bytes directly.
struct Workspace {
    std::array<Byte, body_cap> independent{};
    std::array<Byte, group_body_cap> logical4{};
    std::array<Byte, group_body_cap> rank4{};
    std::array<Byte, commit_bytes> commit{};
    std::array<Byte, max_group_bytes> gather{};
    std::array<Byte, logical_bytes> restore{};
};
static_assert(sizeof(Workspace) == 281840U);
static_assert(sizeof(Encoding) < control_allowance);
inline constexpr std::size_t encode_named = sizeof(Workspace) + control_allowance + codec::encode_named;
inline constexpr std::size_t decode_named = sizeof(Workspace) + control_allowance + codec::decode_named;
static_assert(encode_named < codec::maximum_named);

namespace detail {
using Permutation = std::array<std::uint8_t, page_count>;
using Key = std::array<std::uint16_t, 16U>;
inline constexpr std::array<Byte, 8U> body_magic{Byte{'F'}, Byte{'S'}, Byte{'G'}, Byte{'R'},
                                               Byte{'P'}, Byte{'0'}, Byte{13U}, Byte{10U}};
inline constexpr std::array<Byte, 8U> commit_magic{Byte{'F'}, Byte{'S'}, Byte{'G'}, Byte{'C'},
                                                 Byte{'O'}, Byte{'M'}, Byte{'0'}, Byte{10U}};
[[nodiscard]] inline bool zero(Digest const& x) noexcept {
    return std::ranges::all_of(x, [](Byte b) { return b == Byte{}; });
}
[[nodiscard]] inline bool overlaps(View a, View b) noexcept {
    if (a.empty() || b.empty()) return false;
    const std::less<const Byte*> lt{};
    return lt(a.data(), b.data() + b.size()) && lt(b.data(), a.data() + a.size());
}
[[nodiscard]] inline bool disjoint(View a, View b, View c, View d) noexcept {
    return !overlaps(a,b) && !overlaps(a,c) && !overlaps(a,d) &&
           !overlaps(b,c) && !overlaps(b,d) && !overlaps(c,d);
}
[[nodiscard]] inline View workspace_view(Workspace& w) noexcept {
    return std::as_bytes(std::span<Workspace, 1U>{&w, 1U});
}
// These spans are used only for address/extent comparisons; never read the
// representation of an atomic concurrently with its monotonic stop request.
template <class T>
[[nodiscard]] inline View object_bytes(const T& value) noexcept {
    return std::as_bytes(std::span<const T,1U>{&value,1U});
}
template <std::size_t N>
[[nodiscard]] inline bool outside(View owner,const std::array<View,N>& ranges) noexcept {
    return std::ranges::all_of(ranges,[owner](View range){return !overlaps(owner,range);});
}
[[nodiscard]] inline bool stopped(const std::atomic_bool& flag) noexcept {
    return flag.load(std::memory_order_seq_cst);
}
template <std::size_t N>
[[nodiscard]] inline std::uint64_t get(View v, std::size_t at) noexcept {
    static_assert(N == 2U || N == 4U || N == 8U);
    if (at > v.size() || N > v.size() - at) return 0U;
    std::uint64_t out{};
    for (std::size_t i = 0U; i < N; ++i)
        out |= static_cast<std::uint64_t>(std::to_integer<unsigned>(v[at+i])) << static_cast<unsigned>(8U*i);
    return out;
}
template <std::size_t N>
[[nodiscard]] inline bool put(Mutable v, std::size_t at, std::uint64_t x) noexcept {
    static_assert(N == 2U || N == 4U || N == 8U);
    if (at > v.size() || N > v.size()-at) return false;
    if constexpr (N < 8U) {
        if (x >> static_cast<unsigned>(8U*N)) return false;
    }
    for (std::size_t i = 0U; i < N; ++i)
        v[at+i] = static_cast<Byte>((x >> static_cast<unsigned>(8U*i)) & 255U);
    return true;
}
[[nodiscard]] inline bool put_digest(Mutable v, std::size_t at, const Digest& d) noexcept {
    if (at > v.size() || d.size() > v.size()-at) return false;
    std::ranges::copy(d, v.data()+at);
    return true;
}
[[nodiscard]] inline std::optional<Digest> get_digest(View v, std::size_t at) noexcept {
    Digest out{};
    if (at > v.size() || out.size() > v.size()-at) return std::nullopt;
    std::copy_n(v.data()+at, out.size(), out.data());
    return out;
}
// Same first-party SHA recurrence; the prior single-block wrapper caps 65,599.
// The only new larger input is the bounded research body (at most 67,472).
// This is consistency, not authentication. No donor modifications.
[[nodiscard]] inline std::optional<Digest> hash_full(View in) noexcept {
    if (in.size() > body_cap) return std::nullopt;
    if (in.size() <= sha::maximum) return sha::sha256(in);
    sha::detail::Hash h{0x6a09e667U,0xbb67ae85U,0x3c6ef372U,0xa54ff53aU,
                        0x510e527fU,0x9b05688cU,0x1f83d9abU,0x5be0cd19U};
    std::size_t at = 0U;
    while (in.size()-at >= 64U) {
        sha::detail::sha_block(h, std::span<const Byte,64U>{in.data()+at,64U});
        at += 64U;
    }
    std::array<Byte,128U> tail{};
    const auto rest = in.size()-at;
    std::ranges::copy(in.subspan(at), tail.begin());
    tail[rest]=Byte{0x80U};
    const auto extent = rest <= 55U ? 64U : 128U;
    const auto bits = static_cast<std::uint64_t>(in.size())*8U;
    for (std::size_t j=0U;j<8U;++j)
        tail[extent-1U-j]=static_cast<Byte>((bits >> static_cast<unsigned>(8U*j))&255U);
    sha::detail::sha_block(h,std::span<const Byte,64U>{tail.data(),64U});
    if (extent==128U) sha::detail::sha_block(h,std::span<const Byte,64U>{tail.data()+64U,64U});
    Digest result{};
    for (std::size_t i=0U;i<h.size();++i)
        for (unsigned j=0U;j<4U;++j)
            result[i*4U+j]=static_cast<Byte>((h[i]>>(24U-8U*j))&255U);
    return result;
}
[[nodiscard]] inline Permutation identity() noexcept {
    Permutation out{};
    for (std::size_t i=0U;i<out.size();++i) out[i]=static_cast<std::uint8_t>(i);
    return out;
}
[[nodiscard]] inline std::optional<Permutation> inverse(Permutation const& map) noexcept {
    Permutation inv{};
    std::array<bool,page_count> seen{};
    for (std::size_t i=0U;i<map.size();++i) {
        const auto v=static_cast<std::size_t>(map[i]);
        if (v>=page_count || seen[v]) return std::nullopt;
        seen[v]=true;
        inv[v]=static_cast<std::uint8_t>(i);
    }
    return inv;
}
[[nodiscard]] inline std::optional<Permutation> rank(View input) noexcept {
    if (input.size()!=logical_bytes) return std::nullopt;
    std::array<Key,page_count> keys{};
    for (std::size_t p=0U;p<page_count;++p) {
        for (std::size_t lane=0U;lane<8U;++lane) {
            const auto o=p*page_bytes+512U*lane;
            const auto a=std::to_integer<unsigned>(input[o]);
            const auto b=std::to_integer<unsigned>(input[o+127U]);
            const auto c=std::to_integer<unsigned>(input[o+255U]);
            const auto d=std::to_integer<unsigned>(input[o+383U]);
            keys[p][2U*lane]=static_cast<std::uint16_t>(a+b+c+d);
            keys[p][2U*lane+1U]=static_cast<std::uint16_t>((a>b?a-b:b-a)+(c>d?c-d:d-c));
        }
    }
    auto map=identity();
    for (std::size_t i=1U;i<map.size();++i) {
        const auto key=map[i];
        auto at=i;
        while (at!=0U && keys[key]<keys[map[at-1U]]) {
            map[at]=map[at-1U];
            --at;
        }
        map[at]=key;
    }
    return map;
}
[[nodiscard]] inline bool mode_ok(Mode mode) noexcept {
    return mode==Mode::independent || mode==Mode::logical4 || mode==Mode::rank4;
}
[[nodiscard]] inline std::size_t span(Mode m) noexcept {
    return m==Mode::independent ? 1U : mode_ok(m) ? 4U : 0U;
}
[[nodiscard]] inline std::size_t count(Mode m) noexcept {
    const auto n=span(m);
    return n==0U ? 0U : page_count/n;
}
[[nodiscard]] inline std::size_t manifest_extent(Mode m) noexcept {
    return mode_ok(m) ? header_bytes + entry_bytes*count(m) + map_bytes : 0U;
}
[[nodiscard]] inline Mutable candidate(Workspace& w, Mode m) noexcept {
    switch (m) {
    case Mode::independent: return w.independent;
    case Mode::logical4: return w.logical4;
    case Mode::rank4: return w.rank4;
    }
    return {};
}
struct Record {
    std::size_t offset{}, extent{}, raw{}, first{}, span{};
    Digest digest{};
};
struct Layout {
    Mode mode{};
    std::size_t manifest{}, body{}, count{};
    Digest logical{}, body_digest{};
    Permutation map{}, inverse{};
    std::array<Record,page_count> records{};
};
struct Commit {
    std::size_t body{};
    Digest manifest{}, body_digest{}, logical{};
};
static_assert(sizeof(Layout)<control_allowance);
[[nodiscard]] inline bool parent_ok(std::uint64_t generation, const Parent& p) noexcept {
    return p.generation!=std::numeric_limits<std::uint64_t>::max() && generation==p.generation+1U &&
           (p.generation==0U ? zero(p.commit) : !zero(p.commit));
}
[[nodiscard]] inline std::optional<Commit> parse_commit(View raw, const Authority& expected) noexcept {
    if (raw.size()!=commit_bytes || !std::equal(commit_magic.begin(),commit_magic.end(),raw.begin()) ||
        get<4U>(raw,8U)!=1U || get<4U>(raw,12U)!=0U ||
        !std::ranges::all_of(raw.subspan(176U,16U),[](Byte b){return b==Byte{};})) return std::nullopt;
    const auto hash=hash_full(raw);
    if (!hash || *hash!=expected.commit || !parent_ok(expected.generation,Parent{expected.prior_generation,expected.prior_commit})
        || get<8U>(raw,16U)!=expected.generation || get<8U>(raw,24U)!=expected.prior_generation ||
        get<8U>(raw,40U)!=logical_bytes) return std::nullopt;
    const auto size=get<8U>(raw,32U);
    const auto m=get_digest(raw,48U),b=get_digest(raw,80U),p=get_digest(raw,112U),l=get_digest(raw,144U);
    if (size<header_bytes+entry_bytes*4U+map_bytes || size>body_cap || !m || !b || !p || !l ||
        *p!=expected.prior_commit) return std::nullopt;
    return Commit{static_cast<std::size_t>(size),*m,*b,*l};
}
[[nodiscard]] inline std::optional<Layout> parse_manifest(View raw, const Commit& commit,
                                                           const Authority& expected) noexcept {
    if (raw.size()<header_bytes || !std::equal(body_magic.begin(),body_magic.end(),raw.begin()) ||
        get<4U>(raw,8U)!=1U || get<8U>(raw,16U)!=expected.generation ||
        get<4U>(raw,24U)!=page_bytes || get<4U>(raw,28U)!=page_count ||
        get<4U>(raw,32U)!=logical_bytes || get<4U>(raw,44U)!=map_bytes) return std::nullopt;
    const auto mv=get<4U>(raw,12U);
    if (mv>2U) return std::nullopt;
    const auto mode=static_cast<Mode>(mv);
    const auto n=count(mode), s=span(mode), manifest=manifest_extent(mode);
    if (n==0U || s==0U || raw.size()!=manifest || get<4U>(raw,36U)!=n ||
        get<4U>(raw,40U)!=entry_bytes*n || get<8U>(raw,56U)!=commit.body) return std::nullopt;
    const auto logical=get_digest(raw,64U), table=get_digest(raw,96U);
    const auto manifest_hash=hash_full(raw), table_hash=hash_full(raw.subspan(header_bytes));
    if (!logical || !table || !manifest_hash || !table_hash || *logical!=commit.logical ||
        *table!=*table_hash || *manifest_hash!=commit.manifest) return std::nullopt;
    Layout out{};
    out.mode=mode;out.manifest=manifest;out.body=commit.body;out.count=n;out.logical=*logical;
    out.body_digest=commit.body_digest;
    std::size_t cursor=0U;
    for (std::size_t i=0U;i<n;++i) {
        const auto pos=header_bytes+entry_bytes*i;
        const auto off=get<4U>(raw,pos), length=get<4U>(raw,pos+4U), logical_size=get<4U>(raw,pos+8U);
        const auto first=get<2U>(raw,pos+12U), width=get<2U>(raw,pos+14U);
        const auto d=get_digest(raw,pos+16U);
        if (!d || off!=cursor || length<=codec::fixed || length>codec::fixed+s*page_bytes ||
            logical_size!=s*page_bytes || first!=i*s || width!=s ||
            length>body_cap-cursor) return std::nullopt;
        out.records[i]={cursor,static_cast<std::size_t>(length),s*page_bytes,i*s,s,*d};
        cursor+=static_cast<std::size_t>(length);
    }
    if (cursor!=get<8U>(raw,48U) || cursor>body_cap-manifest || manifest+cursor!=commit.body) return std::nullopt;
    for (std::size_t i=0U;i<map_bytes;++i)
        out.map[i]=std::to_integer<std::uint8_t>(raw[header_bytes+entry_bytes*n+i]);
    const auto inv=inverse(out.map);
    if (!inv || (mode!=Mode::rank4 && out.map!=identity())) return std::nullopt;
    out.inverse=*inv;
    return out;
}
[[nodiscard]] inline bool header(Mutable target, Mode mode, std::uint64_t generation,
                                 std::size_t frames, const Digest& logical) noexcept {
    const auto n=count(mode), manifest=manifest_extent(mode);
    if (n==0U || target.size()<manifest || frames>target.size()-manifest) return false;
    std::ranges::copy(body_magic,target.begin());
    const auto table=hash_full(target.subspan(header_bytes,manifest-header_bytes));
    return table && put<4U>(target,8U,1U) && put<4U>(target,12U,static_cast<std::uint32_t>(mode)) &&
           put<8U>(target,16U,generation) && put<4U>(target,24U,page_bytes) &&
           put<4U>(target,28U,page_count) && put<4U>(target,32U,logical_bytes) &&
           put<4U>(target,36U,n) && put<4U>(target,40U,entry_bytes*n) &&
           put<4U>(target,44U,map_bytes) && put<8U>(target,48U,frames) &&
           put<8U>(target,56U,manifest+frames) && put_digest(target,64U,logical) &&
           put_digest(target,96U,*table);
}
[[nodiscard]] inline bool entry(Mutable target, std::size_t i, const Record& r) noexcept {
    if (i>=page_count) return false;
    const auto pos=header_bytes+entry_bytes*i;
    return put<4U>(target,pos,r.offset) && put<4U>(target,pos+4U,r.extent) &&
           put<4U>(target,pos+8U,r.raw) && put<2U>(target,pos+12U,r.first) &&
           put<2U>(target,pos+14U,r.span) && put_digest(target,pos+16U,r.digest);
}
[[nodiscard]] inline std::optional<Price> price(Mode mode, Layout const& layout) noexcept {
    if (!mode_ok(mode) || layout.mode!=mode || layout.count!=count(mode) ||
        layout.manifest!=manifest_extent(mode) || layout.body>body_cap || layout.body<layout.manifest) return std::nullopt;
    Price p{};
    p.mode=mode;p.body=layout.body;p.wire=p.body+commit_bytes;
    p.allocation=((p.body+page_bytes-1U)/page_bytes+1U)*page_bytes;
    std::size_t cursor=0U;
    for (std::size_t i=0U;i<layout.count;++i) {
        const auto& r=layout.records[i];
        if (r.offset!=cursor || r.extent<=codec::fixed || r.extent>codec::fixed+span(mode)*page_bytes ||
            r.raw!=span(mode)*page_bytes || cursor>layout.body-layout.manifest ||
            r.extent>layout.body-layout.manifest-cursor) return std::nullopt;
        p.max_cold_decoded=std::max(p.max_cold_decoded,r.raw);
        p.max_cold_read=std::max(p.max_cold_read,commit_bytes+layout.manifest+r.extent);
        const auto absolute=layout.manifest+r.offset;
        const auto first=absolute/page_bytes,last=(absolute+r.extent-1U)/page_bytes;
        const auto touched=1U+(last-first+1U)-(first==0U?1U:0U)+1U;
        p.max_logical_4k=std::max(p.max_logical_4k,touched);
        cursor+=r.extent;
    }
    if (layout.manifest+cursor!=layout.body) return std::nullopt;
    return p;
}
[[nodiscard]] inline Status build_mode(View input, Permutation const& map, Mode mode,
  std::uint64_t generation,const Digest& logical,Workspace& ws,std::array<Offer,frame_offers>& offers,
  std::size_t& offer_cursor,Price& result,const std::atomic_bool& cancel) noexcept {
    auto output=candidate(ws,mode);
    const auto n=count(mode),wide=span(mode),manifest=manifest_extent(mode);
    if (input.size()!=logical_bytes || n==0U || !inverse(map) || output.size()<manifest ||
        (mode!=Mode::rank4&&map!=identity())) return Status::geometry;
    const auto workspace=workspace_view(ws);
    if (overlaps(input,workspace) || !outside(object_bytes(cancel),std::array<View,2U>{input,workspace}))
        return Status::alias;
    Layout layout{};layout.mode=mode;layout.manifest=manifest;layout.count=n;layout.logical=logical;
    std::size_t cursor=0U;
    for (std::size_t i=0U;i<n;++i) {
        if (stopped(cancel)) return Status::cancelled;
        const auto raw=wide*page_bytes, first=i*wide;
        for (std::size_t p=0U;p<wide;++p)
            std::copy_n(input.data()+static_cast<std::size_t>(map[first+p])*page_bytes,page_bytes,
                        ws.gather.data()+p*page_bytes);
        if (cursor>output.size()-manifest || codec::fixed+raw>output.size()-manifest-cursor ||
            offer_cursor>=offers.size()) return Status::geometry;
        auto frame=output.subspan(manifest+cursor,codec::fixed+raw);
        const auto enc=codec::encode(View{ws.gather.data(),raw},frame,codec::encode_named,cancel);
        if (enc.status!=codec::Status::ok) return enc.status==codec::Status::cancelled?Status::cancelled:Status::codec;
        if (enc.written<=codec::fixed || enc.written>frame.size() || enc.meta.logical!=raw ||
            static_cast<std::size_t>(enc.meta.codec)>=enc.work.complete_price.size() ||
            enc.work.complete_price[static_cast<std::size_t>(enc.meta.codec)]!=enc.written) return Status::codec;
        const auto exact=View{frame.data(),enc.written};
        const auto checked=codec::inspect(exact);
        const auto hash=hash_full(exact);
        if (!hash || checked.status!=codec::Status::ok || checked.meta!=enc.meta) return Status::integrity;
        const Record r{cursor,enc.written,raw,first,wide,*hash};
        layout.records[i]=r;
        if (!entry(output,i,r)) return Status::geometry;
        offers[offer_cursor++]={mode,i,raw,enc.written,enc.meta,enc.work};
        cursor+=enc.written;
    }
    for (std::size_t i=0U;i<map_bytes;++i)
        output[header_bytes+entry_bytes*n+i]=static_cast<Byte>(map[i]);
    if (!header(output,mode,generation,cursor,logical)) return Status::geometry;
    layout.body=manifest+cursor;
    const auto p=price(mode,layout);
    if (!p) return Status::geometry;
    result=*p;
    return Status::ok;
}
[[nodiscard]] inline std::optional<codec::Meta> admitted_frame(View frame,const Record& r) noexcept {
    if (frame.size()!=r.extent || frame.size()<=codec::fixed) return std::nullopt;
    const auto hash=hash_full(frame);
    if (!hash || *hash!=r.digest) return std::nullopt;
    const auto stat=codec::inspect(frame);
    if (stat.status!=codec::Status::ok || stat.meta.logical!=r.raw) return std::nullopt;
    return stat.meta;
}
} // namespace detail

// Caller supplies valid live contiguous spans, exact maximum body capacity
// and exact commit capacity. All borrowed byte/control ranges must remain
// stable for the call, including Parent/Authority; only the distinct atomic
// stop may change monotonically false-to-true. The complete control objects
// are included in pre-touch disjointness. No concurrent mutation of other
// owners is admitted. On non-ok output is unchanged; workspace is scratch.
[[nodiscard]] inline Encoding encode(View input,Mutable body,Mutable commit,Workspace& work,
  std::uint64_t generation,const Parent& parent,std::size_t named_budget,const std::atomic_bool& cancel) noexcept {
    Encoding fail{};
    if (input.size()!=logical_bytes || body.size()!=body_cap || commit.size()!=commit_bytes) return fail;
    const auto workspace=detail::workspace_view(work);
    const auto cancellation=detail::object_bytes(cancel),parent_range=detail::object_bytes(parent);
    const std::array<View,4U> ranges{input,body,commit,workspace};
    if (!detail::disjoint(input,body,commit,workspace) ||
        !detail::outside(cancellation,ranges) || !detail::outside(parent_range,ranges) ||
        detail::overlaps(cancellation,parent_range)) {fail.status=Status::alias;return fail;}
    const Parent fixed_parent=parent;
    if (named_budget<encode_named) {fail.status=Status::budget;return fail;}
    if (!detail::parent_ok(generation,fixed_parent)) {fail.status=Status::authority;return fail;}
    if (detail::stopped(cancel)) {fail.status=Status::cancelled;return fail;}
    const auto logical=detail::hash_full(input);
    const auto ranked=detail::rank(input);
    if (!logical || !ranked) {fail.status=Status::geometry;return fail;}
    Encoding result{};
    std::size_t offer_cursor=0U;
    for (std::size_t i=0U;i<3U;++i) {
        const auto mode=static_cast<Mode>(i);
        const auto map=mode==Mode::rank4?*ranked:detail::identity();
        const auto state=detail::build_mode(input,map,mode,generation,*logical,work,result.offers,offer_cursor,result.prices[i],cancel);
        if (state!=Status::ok) {fail.status=state;return fail;}
    }
    if (offer_cursor!=frame_offers) {fail.status=Status::geometry;return fail;}
    std::size_t best=0U;
    for (std::size_t i=1U;i<result.prices.size();++i)
        if (result.prices[i].key()<result.prices[best].key()) best=i;
    const auto chosen=static_cast<Mode>(best);
    const auto picked=View{detail::candidate(work,chosen).data(),result.prices[best].body};
    const auto manifest=detail::manifest_extent(chosen);
    const auto body_hash=detail::hash_full(picked), manifest_hash=detail::hash_full(picked.first(manifest));
    if (!body_hash || !manifest_hash) {fail.status=Status::integrity;return fail;}
    std::ranges::fill(work.commit,Byte{});
    std::ranges::copy(detail::commit_magic,work.commit.begin());
    auto c=Mutable{work.commit};
    if (!detail::put<4U>(c,8U,1U) || !detail::put<8U>(c,16U,generation) ||
        !detail::put<8U>(c,24U,fixed_parent.generation) || !detail::put<8U>(c,32U,picked.size()) ||
        !detail::put<8U>(c,40U,logical_bytes) || !detail::put_digest(c,48U,*manifest_hash) ||
        !detail::put_digest(c,80U,*body_hash) || !detail::put_digest(c,112U,fixed_parent.commit) ||
        !detail::put_digest(c,144U,*logical)) {fail.status=Status::geometry;return fail;}
    const auto commit_hash=detail::hash_full(c);
    if (!commit_hash) {fail.status=Status::integrity;return fail;}
    const Authority authority{generation,fixed_parent.generation,fixed_parent.commit,*commit_hash};
    const auto admitted_commit=detail::parse_commit(c,authority);
    if (!admitted_commit || !detail::parse_manifest(picked.first(manifest),*admitted_commit,authority)) {
        fail.status=Status::integrity;return fail;
    }
    if (detail::stopped(cancel)) {fail.status=Status::cancelled;return fail;}
    // Final monotonic stop load is the success linearization; no later operation can fail.
    std::ranges::copy(picked,body.begin());
    std::ranges::copy(c,commit.begin());
    result.status=Status::ok;result.written=picked.size();result.selected=chosen;result.authority=authority;
    return result;
}

// The caller independently admits the exact commit digest and generation relation.
// The manifest and selected frame may be disjoint spans of the same stable body;
// no other frame is supplied or read on this cold path.
[[nodiscard]] inline std::optional<ColdLocation> locate(View commit, View manifest,
  const Authority& expected,std::size_t logical_page) noexcept {
    if (logical_page>=page_count || detail::overlaps(commit,manifest) ||
        !detail::outside(detail::object_bytes(expected),std::array<View,2U>{commit,manifest})) return std::nullopt;
    const Authority fixed_expected=expected;
    const auto c=detail::parse_commit(commit,fixed_expected);
    if (!c) return std::nullopt;
    const auto layout=detail::parse_manifest(manifest,*c,fixed_expected);
    if (!layout) return std::nullopt;
    const auto physical=static_cast<std::size_t>(layout->inverse[logical_page]),width=detail::span(layout->mode);
    if (width==0U || physical>=page_count) return std::nullopt;
    const auto ordinal=physical/width, within=physical%width;
    if (ordinal>=layout->count) return std::nullopt;
    const auto& r=layout->records[ordinal];
    return ColdLocation{ordinal,layout->manifest+r.offset,r.extent,within*page_bytes,r.raw};
}
[[nodiscard]] inline Status cold_page(View commit,View manifest,View frame,const Authority& expected,
  std::size_t logical_page,Mutable output,Workspace& work,std::size_t named_budget,
  const std::atomic_bool& cancel) noexcept {
    if (output.size()!=page_bytes || logical_page>=page_count) return Status::extent;
    const auto workspace=detail::workspace_view(work);
    const auto cancellation=detail::object_bytes(cancel),authority_range=detail::object_bytes(expected);
    const std::array<View,5U> ranges{commit,manifest,frame,output,workspace};
    if (!detail::disjoint(commit,manifest,frame,output) || detail::overlaps(workspace,commit) ||
        detail::overlaps(workspace,manifest) || detail::overlaps(workspace,frame) ||
        detail::overlaps(workspace,output) || !detail::outside(cancellation,ranges) ||
        !detail::outside(authority_range,ranges) || detail::overlaps(cancellation,authority_range)) return Status::alias;
    const Authority fixed_expected=expected;
    if (named_budget<decode_named) return Status::budget;
    if (detail::stopped(cancel)) return Status::cancelled;
    const auto c=detail::parse_commit(commit,fixed_expected);
    if (!c) return Status::authority;
    const auto layout=detail::parse_manifest(manifest,*c,fixed_expected);
    if (!layout) return Status::geometry;
    const auto physical=static_cast<std::size_t>(layout->inverse[logical_page]),width=detail::span(layout->mode);
    if (width==0U || physical>=page_count || physical/width>=layout->count) return Status::geometry;
    const auto& r=layout->records[physical/width];
    const auto meta=detail::admitted_frame(frame,r);
    if (!meta) return Status::integrity;
    auto scratch=Mutable{work.gather.data(),page_bytes};
    const auto rc=codec::decode(frame,*meta,(physical%width)*page_bytes,scratch,codec::decode_named,cancel);
    if (rc!=codec::Status::ok) return rc==codec::Status::cancelled?Status::cancelled:Status::codec;
    if (detail::stopped(cancel)) return Status::cancelled;
    std::ranges::copy(scratch,output.begin());
    return Status::ok;
}
[[nodiscard]] inline Status restore(View commit,View body,const Authority& expected,Mutable output,
  Workspace& work,std::size_t named_budget,const std::atomic_bool& cancel) noexcept {
    if (output.size()!=logical_bytes || body.size()<header_bytes || body.size()>body_cap) return Status::extent;
    const auto workspace=detail::workspace_view(work);
    const auto cancellation=detail::object_bytes(cancel),authority_range=detail::object_bytes(expected);
    const std::array<View,4U> ranges{commit,body,output,workspace};
    if (!detail::disjoint(commit,body,output,workspace) || !detail::outside(cancellation,ranges) ||
        !detail::outside(authority_range,ranges) || detail::overlaps(cancellation,authority_range)) return Status::alias;
    const Authority fixed_expected=expected;
    if (named_budget<decode_named) return Status::budget;
    if (detail::stopped(cancel)) return Status::cancelled;
    const auto c=detail::parse_commit(commit,fixed_expected);
    if (!c || body.size()!=c->body) return Status::authority;
    const auto mv=detail::get<4U>(body,12U);
    if (mv>2U) return Status::geometry;
    const auto manifest=detail::manifest_extent(static_cast<Mode>(mv));
    if (manifest==0U || manifest>body.size()) return Status::geometry;
    const auto layout=detail::parse_manifest(body.first(manifest),*c,fixed_expected);
    if (!layout) return Status::geometry;
    const auto full=detail::hash_full(body);
    if (!full || *full!=c->body_digest) return Status::integrity;
    for (std::size_t i=0U;i<layout->count;++i) {
        if (detail::stopped(cancel)) return Status::cancelled;
        const auto& r=layout->records[i];
        const auto frame=body.subspan(manifest+r.offset,r.extent);
        const auto meta=detail::admitted_frame(frame,r);
        if (!meta) return Status::integrity;
        auto scratch=Mutable{work.gather.data(),r.raw};
        const auto rc=codec::decode(frame,*meta,0U,scratch,codec::decode_named,cancel);
        if (rc!=codec::Status::ok) return rc==codec::Status::cancelled?Status::cancelled:Status::codec;
        for (std::size_t p=0U;p<r.span;++p)
            std::copy_n(scratch.data()+p*page_bytes,page_bytes,
                work.restore.data()+static_cast<std::size_t>(layout->map[r.first+p])*page_bytes);
    }
    const auto source=detail::hash_full(work.restore);
    if (!source || *source!=layout->logical) return Status::integrity;
    if (layout->mode==Mode::rank4) {
        const auto map=detail::rank(work.restore);
        if (!map || *map!=layout->map) return Status::geometry;
    }
    if (detail::stopped(cancel)) return Status::cancelled;
    std::ranges::copy(work.restore,output.begin());
    return Status::ok;
}
} // namespace flitz::research::fixed16_grouping
