// Original invented fixed16 grouping complete-price and cold/COW correctness.
#include "fixed16_grouping_r0.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace g = flitz::research::fixed16_grouping;
namespace c = flitz::codec::v1;
using g::Byte;
using g::View;
using g::Mutable;
using g::Digest;

namespace {
using Window = std::array<Byte,g::logical_bytes>;
using Body = std::array<Byte,g::body_cap>;
using Commit = std::array<Byte,g::commit_bytes>;
using Rank = std::array<std::uint8_t,g::page_count>;
constexpr Byte canary{0xa5U};
constexpr std::array<std::array<std::string_view,2U>,12U> identities{
    std::array<std::string_view,2U>{"de2f256064a0af797747c2b97505dc0b9f3df0de4f489eac731c23ae9ca9cc31", "81e13dda51f9a1787da6e6365ab73856eae8263ae58ed050749605c3b02d29ef"},
    std::array<std::string_view,2U>{"bacc5287b7d1402bf9be9c1d5b518996becd42909cec3fb9185034bbf938825a", "3a3788f14a002e51fa1f6a7c205f693797ec47fd3d00daa948ab20764a21d088"},
    std::array<std::string_view,2U>{"e478d43376d75d3379c8f2705bc57aacbff5fcd44db6b1b3f278db392b53561d", "1bd3522b7b74b37130aceb9b2a59a63a3e19f8e4739fd92e160b8fe8d4d8c4ce"},
    std::array<std::string_view,2U>{"804d260ac74b7770c0ec155e3fbe611e173f426873a725b81b21e47ce6831b9c", "b47c46b505e716ecffcf10462b3679df63b7782792e01610093eccc1f092ee70"},
    std::array<std::string_view,2U>{"1e857c504c1e7d27f60a2a0feff3aee68eb3f7a71c1ffdf019c75262c3870f7f", "eddc69f48e2b9153432fe65e6f7373d9dc255e9ceb2aee855c26dbc13463775a"},
    std::array<std::string_view,2U>{"94948e8261da893b2f983e72a2d67b2483cbed9ded0b991f4370d1deb15bdd15", "48927511313b40f528ab1fd93607c337a87c7c5b7c28ac858758a34009ad09c3"},
    std::array<std::string_view,2U>{"56d7f93e55bbe4e30baf8a7c5bf7fc687507bd78ee04453cb0a729af013c2a35", "827fa38d0e2116834135a591317211856476bab558ffb5985f088ee501e07bab"},
    std::array<std::string_view,2U>{"5d3d9b3d510747c88b1dee5d4c24e94fb837528caf31744d8dd1ef7e3ae417bc", "b184c7f841bb991b4ed40a8f3e9310984084c5b1997f9791ff0fe4d12e31faa1"},
    std::array<std::string_view,2U>{"d61487113dafb23d8337a58e6293096e005528ef959b44d35a3abeaef1bcdaa3", "bbd87e5f891c484715b2d2eab94feccd7856b12c34a0efa1150964e65cf14857"},
    std::array<std::string_view,2U>{"7c63959808fb8bdab8f3a45ac786813dfe0e732689082171614103f1eeb5b5cc", "771b03a5e8e1c1052451134a835b32c6c7a13125776e7bfcbe27c418353d97c1"},
    std::array<std::string_view,2U>{"3f9acff0ce713f26e2417968bf83c86eb9332ed95594a31415f3d9b9d576f2fe", "5cadbf649fdd11437e545ec6201ae9b897afed837a151ba9316d4211ccd4db75"},
    std::array<std::string_view,2U>{"108e3b6009e9e8ec60bcf73ca242dd57b23c8fe70ca5546a97fd3f736a69fe7e", "535e9bd5491cc9bea986899dd53027bc65e89f94663b895a27e8beb26b92d5f7"}
};
constexpr std::array<std::array<Rank,2U>,12U> expected_rank{
    std::array<Rank,2U>{Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}, Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}},
    std::array<Rank,2U>{Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}, Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}},
    std::array<Rank,2U>{Rank{1U,5U,9U,13U,2U,6U,10U,14U,0U,4U,8U,12U,3U,7U,11U,15U}, Rank{1U,5U,9U,13U,2U,6U,10U,14U,0U,4U,8U,12U,3U,7U,11U,15U}},
    std::array<Rank,2U>{Rank{4U,5U,6U,7U,8U,9U,10U,11U,0U,1U,2U,3U,12U,13U,14U,15U}, Rank{4U,5U,6U,7U,8U,9U,10U,11U,0U,1U,2U,3U,12U,13U,14U,15U}},
    std::array<Rank,2U>{Rank{15U,10U,12U,5U,1U,11U,0U,2U,13U,14U,8U,6U,9U,7U,3U,4U}, Rank{15U,10U,12U,5U,1U,11U,0U,2U,13U,14U,8U,6U,9U,7U,3U,4U}},
    std::array<Rank,2U>{Rank{12U,2U,6U,10U,14U,0U,4U,8U,1U,5U,9U,13U,3U,7U,11U,15U}, Rank{12U,2U,6U,10U,14U,0U,4U,8U,1U,5U,9U,13U,3U,7U,11U,15U}},
    std::array<Rank,2U>{Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}, Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}},
    std::array<Rank,2U>{Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}, Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}},
    std::array<Rank,2U>{Rank{0U,4U,8U,12U,2U,6U,10U,14U,3U,7U,11U,15U,1U,5U,9U,13U}, Rank{0U,4U,8U,12U,2U,6U,10U,14U,3U,7U,11U,15U,1U,5U,9U,13U}},
    std::array<Rank,2U>{Rank{0U,4U,8U,12U,2U,6U,10U,14U,5U,9U,13U,1U,3U,7U,11U,15U}, Rank{0U,4U,8U,12U,2U,6U,10U,14U,5U,9U,13U,1U,3U,7U,11U,15U}},
    std::array<Rank,2U>{Rank{0U,4U,8U,12U,2U,6U,10U,14U,15U,3U,7U,11U,1U,5U,9U,13U}, Rank{0U,4U,8U,12U,2U,6U,10U,14U,15U,3U,7U,11U,1U,5U,9U,13U}},
    std::array<Rank,2U>{Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}, Rank{0U,1U,2U,3U,4U,5U,6U,7U,8U,9U,10U,11U,12U,13U,14U,15U}}
};
struct ShaCase { std::size_t extent; std::string_view hex; };
constexpr std::array<ShaCase,3U> sha_cases{{
    {65599U, "bfae9bd36b8019b27e3a6d92caa2a975d7bfedde8d2cb634c382c66550fd6fb0"},
    {65600U, "da3a970ec146f01739a1ef9af5f47918b6fe5505595a5fe909aaf60305463ecd"},
    {67472U, "ec988f4db3fea90fc421a23a90356cff4c95b5b07cf0893d8412d7acf8baf30a"}
}};
void require(bool ok) {
    if (!ok) throw std::runtime_error("fixed16 research fixture refusal");
}
[[nodiscard]] Byte octet(std::size_t x) {
    return static_cast<Byte>(x&255U);
}
[[nodiscard]] bool equals_hex(const Digest& digest,std::string_view hex) {
    if (hex.size()!=64U) return false;
    constexpr std::string_view digits="0123456789abcdef";
    for (std::size_t i=0U;i<digest.size();++i) {
        const auto n=std::to_integer<unsigned>(digest[i]);
        if (hex[2U*i]!=digits[n>>4U] || hex[2U*i+1U]!=digits[n&15U]) return false;
    }
    return true;
}
[[nodiscard]] std::uint32_t random_state(std::size_t k,std::size_t p) {
    const auto x=0x9e3779b9U^(static_cast<std::uint32_t>(k)*0x85ebca6bU)^
                 (static_cast<std::uint32_t>(p+1U)*0xc2b2ae35U);
    return x==0U?1U:x;
}
[[nodiscard]] Byte random_byte(std::uint32_t& x) {
    x^=x<<13U;x^=x>>17U;x^=x<<5U;
    return octet(x);
}
void fixture(std::size_t k,Window& out) {
    require(k<12U);
    for (std::size_t p=0U;p<g::page_count;++p) {
        auto* b=out.data()+p*g::page_bytes;
        auto state=random_state(k,p);
        for (std::size_t i=0U;i<g::page_bytes;++i) {
            switch(k) {
            case 0U: b[i]=Byte{};break;
            case 1U: b[i]=octet(29U*i+11U);break;
            case 2U: b[i]=octet(17U*i+31U*(p%4U)+7U);break;
            case 3U: b[i]=octet(17U*i+31U*(p/4U)+7U);break;
            case 4U: b[i]=random_byte(state);break;
            case 5U: b[i]=i<2048U?octet(i*13U+3U):octet(11U*i+79U*(p%4U)+p);break;
            case 6U: b[i]=Byte{};break;
            case 7U: b[i]=random_byte(state);break;
            case 8U: b[i]=octet(5U*i+47U*(3U-p%4U));break;
            case 9U:
                switch(p%4U) {
                case 0U: b[i]=Byte{};break;
                case 1U: b[i]=random_byte(state);break;
                case 2U: b[i]=Byte{85U};break;
                default: b[i]=octet(i%2U==0U?0U:255U);break;
                }
                break;
            case 10U: b[i]=p==15U?octet(i*7U+193U):octet(i*3U+61U*((p^3U)%4U));break;
            default: b[i]=octet(p*17U);break;
            }
        }
        if (k==2U || k==3U) b[(251U*p+73U)%g::page_bytes]^=octet(1U+p);
        if (k==6U) b[(257U*p+1U)%g::page_bytes]=octet(p+1U);
        if (k==7U) {
            for (std::size_t lane=0U;lane<8U;++lane)
                for (std::size_t d:std::array<std::size_t,4U>{0U,127U,255U,383U})
                    b[512U*lane+d]=Byte{127U};
        }
        if (k==8U) b[g::page_bytes-1U-p]^=octet(16U+p);
    }
}
void identify(std::size_t k,std::size_t generation,const Window& input) {
    require(k<identities.size() && generation<2U);
    const auto digest=g::detail::hash_full(input);
    const auto rank=g::detail::rank(input);
    require(digest && equals_hex(*digest,identities[k][generation]) &&
            rank && *rank==expected_rank[k][generation]);
}
void report(std::size_t k,std::size_t generation,const g::Encoding& result) {
    require(result.status==g::Status::ok);
    std::array<std::size_t,3U> totals{}, frames{}, records{}, cold_read{}, cold_ranges{};
    std::size_t best=0U;
    for (const auto& offer:result.offers) {
        const auto mode=static_cast<std::size_t>(offer.mode);
        require(mode<3U && offer.ordinal==records[mode] && offer.wire>c::fixed &&
                offer.wire<=offer.logical+c::fixed);
        const auto manifest=g::header_bytes+g::entry_bytes*(mode==0U?16U:4U)+g::map_bytes;
        const auto start=manifest+frames[mode];
        cold_read[mode]=std::max(cold_read[mode],g::commit_bytes+manifest+offer.wire);
        std::size_t physical_ranges=1U; // detached commit occupies its own model range
        for (std::size_t page=0U;page<(g::body_cap+g::page_bytes-1U)/g::page_bytes;++page) {
            const auto lo=page*g::page_bytes,hi=lo+g::page_bytes;
            if (lo<manifest || (lo<start+offer.wire && start<hi)) ++physical_ranges;
        }
        cold_ranges[mode]=std::max(cold_ranges[mode],physical_ranges);
        totals[mode]+=offer.logical;frames[mode]+=offer.wire;++records[mode];
        const auto& w=offer.work;
        std::cout<<"FIXED16_OFFER case="<<k<<" generation="<<generation<<" mode="<<mode
                 <<" ordinal="<<offer.ordinal<<" raw="<<offer.logical<<" wire="<<offer.wire
                 <<" codec="<<static_cast<unsigned>(offer.meta.codec)<<" attempted="<<w.attempted_mask
                 <<" offered="<<w.offered_mask<<" plan="<<static_cast<unsigned>(w.plan)
                 <<" graph_candidates="<<w.graph_candidates<<" graph_comparisons="<<w.graph_comparisons
                 <<" graph_verified="<<w.graph_verified<<" phrases="<<w.phrases
                 <<" direct_rank="<<w.direct_rank_queries<<" linked_rank="<<w.linked_rank_steps<<" complete_prices=";
        for (std::size_t i=0U;i<w.complete_price.size();++i) {
            if (i!=0U) std::cout<<',';
            std::cout<<w.complete_price[i];
        }
        std::cout<<'\n';
    }
    require(totals==std::array<std::size_t,3U>{g::logical_bytes,g::logical_bytes,g::logical_bytes} &&
            records==std::array<std::size_t,3U>{16U,4U,4U});
    for (std::size_t m=0U;m<3U;++m) {
        const auto& p=result.prices[m];
        require(p.mode==static_cast<g::Mode>(m) && p.body==g::header_bytes+g::entry_bytes*records[m]+g::map_bytes+frames[m] &&
                p.wire==p.body+g::commit_bytes && p.allocation==((p.body+g::page_bytes-1U)/g::page_bytes+1U)*g::page_bytes &&
                p.max_cold_decoded==(m==0U?g::page_bytes:4U*g::page_bytes) &&
                p.max_cold_read==cold_read[m] && p.max_logical_4k==cold_ranges[m]);
        if (p.key()<result.prices[best].key()) best=m;
        std::cout<<"FIXED16_PRICE case="<<k<<" generation="<<generation<<" mode="<<m<<" body="<<p.body
                 <<" wire="<<p.wire<<" allocation_model="<<p.allocation<<" cold_decoded="<<p.max_cold_decoded
                 <<" cold_logical_read="<<p.max_cold_read<<" logical_4k_ranges="<<p.max_logical_4k<<'\n';
    }
    require(result.selected==static_cast<g::Mode>(best) && result.written==result.prices[best].body);
    std::cout<<"FIXED16_WINNER case="<<k<<" generation="<<generation<<" mode="<<best<<" wire="<<result.prices[best].wire<<'\n';
}
std::size_t verify(const View body,const View commit,const g::Authority& authority,g::Mode mode,
                   const Window& expected,Window& restored,g::Workspace& workspace,const std::atomic_bool& stop) {
    std::ranges::fill(restored,canary);
    require(g::restore(commit,body,authority,restored,workspace,g::decode_named,stop)==g::Status::ok &&
            restored==expected);
    const auto extent=g::detail::manifest_extent(mode);
    require(extent!=0U && extent<body.size());
    const auto manifest=body.first(extent);
    std::array<Byte,g::page_bytes> page{};
    for (std::size_t p=0U;p<g::page_count;++p) {
        std::ranges::fill(page,canary);
        const auto location=g::locate(commit,manifest,authority,p);
        require(location && location->body_offset>=extent &&
                location->body_offset<=body.size() && location->wire_bytes<=body.size()-location->body_offset &&
                location->within_record<location->decoded_bytes);
        require(g::cold_page(commit,manifest,body.subspan(location->body_offset,location->wire_bytes),
                            authority,p,page,workspace,g::decode_named,stop)==g::Status::ok);
        require(std::equal(page.begin(),page.end(),expected.begin()+static_cast<std::ptrdiff_t>(p*g::page_bytes)));
    }
    return g::page_count;
}
// Test fixture only: independent commit assembly for already staged mode bodies.
// It deliberately does not choose a product winner or publish a filesystem commit.
g::Authority fixture_commit(View body,g::Mode mode,const Window& input,Commit& commit) {
    const auto m=g::detail::manifest_extent(mode);
    require(m>0U&&m<body.size());
    const auto mh=g::detail::hash_full(body.first(m)),bh=g::detail::hash_full(body),lh=g::detail::hash_full(input);
    require(mh&&bh&&lh);
    std::ranges::fill(commit,Byte{});
    constexpr std::array<Byte,8U> magic{Byte{'F'},Byte{'S'},Byte{'G'},Byte{'C'},Byte{'O'},Byte{'M'},Byte{'0'},Byte{10U}};
    std::ranges::copy(magic,commit.begin());
    auto put=[&commit](std::size_t at,std::size_t n,std::uint64_t x){
        require(at<=commit.size()&&n<=commit.size()-at&&n<=8U);
        for (std::size_t i=0U;i<n;++i) commit[at+i]=static_cast<Byte>((x>>static_cast<unsigned>(8U*i))&255U);
    };
    put(8U,4U,1U);put(16U,8U,1U);put(32U,8U,body.size());put(40U,8U,input.size());
    std::ranges::copy(*mh,commit.begin()+48);
    std::ranges::copy(*bh,commit.begin()+80);
    std::ranges::copy(*lh,commit.begin()+144);
    const auto hash=g::detail::hash_full(commit);require(hash.has_value());
    return {1U,0U,{},*hash};
}
void sha_extension() {
    auto bytes=std::make_unique<std::array<Byte,g::body_cap+1U>>();
    for (std::size_t i=0U;i<bytes->size();++i)(*bytes)[i]=octet(17U*i+41U);
    for (const auto& row:sha_cases) {
        const auto digest=g::detail::hash_full(View{bytes->data(),row.extent});
        require(digest&&equals_hex(*digest,row.hex));
    }
    require(!g::detail::hash_full(*bytes));
}
// Live objects, legally borrowed representations; no atomic bytes are read or
// written. The rejected operation must not touch any owner or byte scratch.
template <class Control,std::size_t N>
struct Represented {
    Control control{};
    std::array<Byte,N> tail{};
};
template <class T>
View represented_read(const T& value) {
    return std::as_bytes(std::span<const T,1U>{&value,1U});
}
template <class T>
Mutable represented_write(T& value) {
    return std::as_writable_bytes(std::span<T,1U>{&value,1U});
}
bool is_canary(View value) {
    return std::ranges::all_of(value,[](Byte v){return v==canary;});
}
bool same_authority(const g::Authority& x,const g::Authority& y) {
    return x.generation==y.generation && x.prior_generation==y.prior_generation &&
           x.prior_commit==y.prior_commit && x.commit==y.commit;
}
void control_alias_refuses(const Window& input,const Body& body,const Commit& commit,
                           const g::Encoding& valid,Window& scratch,g::Workspace& ws,
                           const std::atomic_bool& stop) {
    auto before=std::make_unique<g::Workspace>(ws);
    auto output=std::make_unique<Body>();auto detached=std::make_unique<Commit>();
    auto inputAtomic=std::make_unique<Represented<std::atomic_bool,g::logical_bytes>>();
    auto bodyParent=std::make_unique<Represented<g::Parent,g::body_cap>>();
    auto commitAtomic=std::make_unique<Represented<std::atomic_bool,g::commit_bytes>>();
    auto restoreAtomic=std::make_unique<Represented<std::atomic_bool,g::logical_bytes>>();
    auto bodyAuthority=std::make_unique<Represented<g::Authority,g::body_cap>>();
    auto restoreAuthority=std::make_unique<Represented<g::Authority,g::logical_bytes>>();
    auto pageAuthority=std::make_unique<Represented<g::Authority,g::page_bytes>>();
    inputAtomic->control.store(false);commitAtomic->control.store(false);restoreAtomic->control.store(false);
    bodyAuthority->control=valid.authority;restoreAuthority->control=valid.authority;pageAuthority->control=valid.authority;
    std::ranges::fill(inputAtomic->tail,canary);std::ranges::fill(bodyParent->tail,canary);
    std::ranges::fill(commitAtomic->tail,canary);std::ranges::fill(restoreAtomic->tail,canary);
    std::ranges::fill(bodyAuthority->tail,canary);std::ranges::fill(restoreAuthority->tail,canary);
    std::ranges::fill(pageAuthority->tail,canary);std::ranges::fill(*output,canary);
    std::ranges::fill(*detached,canary);std::ranges::fill(scratch,canary);
    std::array<Byte,g::page_bytes> page{};std::ranges::fill(page,canary);
    const auto full=View{body.data(),valid.written};
    const auto manifest=full.first(g::detail::manifest_extent(valid.selected));
    const auto where=g::locate(commit,manifest,valid.authority,0U);require(where.has_value());
    const auto frame=full.subspan(where->body_offset,where->wire_bytes);
    const auto in_alias=represented_read(*inputAtomic).first(g::logical_bytes);
    const auto parent_alias=represented_write(*bodyParent).first(g::body_cap);
    const auto commit_alias=represented_write(*commitAtomic).first(g::commit_bytes);
    const auto restore_atomic_alias=represented_write(*restoreAtomic).first(g::logical_bytes);
    const auto body_alias=represented_read(*bodyAuthority).first(valid.written);
    const auto restore_authority_alias=represented_write(*restoreAuthority).first(g::logical_bytes);
    const auto page_alias=represented_write(*pageAuthority).first(g::page_bytes);
    require(g::detail::overlaps(in_alias,represented_read(inputAtomic->control)) &&
            g::detail::overlaps(parent_alias,represented_read(bodyParent->control)) &&
            g::detail::overlaps(commit_alias,represented_read(commitAtomic->control)) &&
            g::detail::overlaps(restore_atomic_alias,represented_read(restoreAtomic->control)) &&
            g::detail::overlaps(body_alias,represented_read(bodyAuthority->control)) &&
            g::detail::overlaps(restore_authority_alias,represented_read(restoreAuthority->control)) &&
            g::detail::overlaps(page_alias,represented_read(pageAuthority->control)));
    const auto unchanged=[&](){
        return std::ranges::equal(represented_read(ws),represented_read(*before)) &&
            is_canary(*output) && is_canary(*detached) && is_canary(scratch) && is_canary(page) &&
            is_canary(inputAtomic->tail) && is_canary(bodyParent->tail) && is_canary(commitAtomic->tail) &&
            is_canary(restoreAtomic->tail) && is_canary(bodyAuthority->tail) && is_canary(restoreAuthority->tail) &&
            is_canary(pageAuthority->tail) && !inputAtomic->control.load() && !commitAtomic->control.load() &&
            !restoreAtomic->control.load() && bodyParent->control.generation==0U &&
            bodyParent->control.commit==Digest{} && same_authority(bodyAuthority->control,valid.authority) &&
            same_authority(restoreAuthority->control,valid.authority) &&
            same_authority(pageAuthority->control,valid.authority);
    };
    require(g::encode(in_alias,*output,*detached,ws,1U,{},g::encode_named,inputAtomic->control).status==g::Status::alias&&unchanged());
    require(g::encode(input,parent_alias,*detached,ws,1U,bodyParent->control,g::encode_named,stop).status==g::Status::alias&&unchanged());
    require(g::encode(input,*output,commit_alias,ws,1U,{},g::encode_named,commitAtomic->control).status==g::Status::alias&&unchanged());
    require(g::restore(commit,full,valid.authority,restore_atomic_alias,ws,g::decode_named,restoreAtomic->control)==g::Status::alias&&unchanged());
    require(g::restore(commit,body_alias,bodyAuthority->control,scratch,ws,g::decode_named,stop)==g::Status::alias&&unchanged());
    require(g::restore(commit,full,restoreAuthority->control,restore_authority_alias,ws,g::decode_named,stop)==g::Status::alias&&unchanged());
    require(g::cold_page(commit,represented_read(valid.authority),frame,valid.authority,0U,page,ws,g::decode_named,stop)==g::Status::alias&&unchanged());
    require(g::cold_page(commit,manifest,frame,pageAuthority->control,0U,page_alias,ws,g::decode_named,stop)==g::Status::alias&&unchanged());
    require(g::cold_page(commit,manifest,represented_read(stop),valid.authority,0U,page,ws,g::decode_named,stop)==g::Status::alias&&unchanged());
    require(!g::locate(commit,represented_read(valid.authority),valid.authority,0U)&&unchanged());
    struct Adjacent { g::Workspace work{}; std::atomic_bool stop{true}; };
    auto adjacent=std::make_unique<Adjacent>();
    require(!g::detail::overlaps(represented_read(adjacent->work),represented_read(adjacent->stop)));
    require(g::encode(input,*output,*detached,adjacent->work,1U,{},g::encode_named,adjacent->stop).status==g::Status::cancelled &&
            adjacent->stop.load() && std::ranges::all_of(represented_read(adjacent->work),[](Byte v){return v==Byte{};})&&unchanged());
    std::cout<<"FIXED16_CONTROL_ALIAS state=PASS refused=10 adjacent_cancelled=1 unchanged_owners=YES atomic_representation_read=NO\n";
}
void minimum_frame_refuses(const Window& input,Window& scratch,g::Workspace& ws,const std::atomic_bool& stop) {
    // All geometry and detached hashes are consistent except that every
    // purported nonempty V1 frame contains only its fixed header extent.
    auto body=std::make_unique<Body>();std::ranges::fill(*body,Byte{});
    g::detail::Layout layout{};
    layout.mode=g::Mode::independent;layout.count=g::page_count;
    layout.manifest=g::detail::manifest_extent(layout.mode);
    layout.body=layout.manifest+layout.count*c::fixed;
    auto target=Mutable{body->data(),layout.body};
    const auto frameHash=g::detail::hash_full(View{target}.subspan(layout.manifest,c::fixed));
    const auto logical=g::detail::hash_full(input);require(frameHash&&logical);
    for (std::size_t i=0U;i<layout.count;++i) {
        layout.records[i]={i*c::fixed,c::fixed,g::page_bytes,i,1U,*frameHash};
        require(g::detail::entry(target,i,layout.records[i]));
        target[g::header_bytes+g::entry_bytes*layout.count+i]=static_cast<Byte>(i);
    }
    require(g::detail::header(target,layout.mode,1U,layout.count*c::fixed,*logical));
    Commit commit{};
    const auto invented=fixture_commit(target,layout.mode,input,commit);
    std::ranges::fill(scratch,canary);
    require(!g::detail::price(layout.mode,layout));
    require(!g::locate(commit,View{target}.first(layout.manifest),invented,0U));
    require(g::restore(commit,target,invented,scratch,ws,g::decode_named,stop)==g::Status::geometry&&is_canary(scratch));
    std::cout<<"FIXED16_MIN_FRAME state=PASS refused=3 header_only_extent=64 nonempty=YES unchanged_output=YES\n";
}
void refuses(const Window& input,Body& body,Commit& commit,const g::Encoding& valid,
             Window& scratch,g::Workspace& ws,const std::atomic_bool& go) {
    const std::atomic_bool stopped{true};
    auto failBody=std::make_unique<Body>();auto failCommit=std::make_unique<Commit>();
    std::ranges::fill(*failBody,canary);std::ranges::fill(*failCommit,canary);
    const auto unchanged=[&](){return std::ranges::all_of(*failBody,[](Byte v){return v==canary;}) &&
                                     std::ranges::all_of(*failCommit,[](Byte v){return v==canary;});};
    require(g::encode(input,Mutable{failBody->data(),failBody->size()-1U},*failCommit,ws,1U,{},g::encode_named,go).status==g::Status::extent&&unchanged());
    require(g::encode(input,*failBody,*failCommit,ws,1U,{},g::encode_named-1U,go).status==g::Status::budget&&unchanged());
    require(g::encode(View{failBody->data(),g::logical_bytes},*failBody,*failCommit,ws,1U,{},g::encode_named,go).status==g::Status::alias&&unchanged());
    require(g::encode(input,*failBody,*failCommit,ws,2U,{},g::encode_named,go).status==g::Status::authority&&unchanged());
    require(g::encode(input,*failBody,*failCommit,ws,1U,{},g::encode_named,stopped).status==g::Status::cancelled&&unchanged());
    const auto full=View{body.data(),valid.written};
    const auto manifestExtent=g::detail::manifest_extent(valid.selected);
    const auto manifest=full.first(manifestExtent);
    auto wrong=valid.authority;wrong.commit[0]^=Byte{1U};
    std::ranges::fill(scratch,canary);
    auto full_canary=[&](){return std::ranges::all_of(scratch,[](Byte b){return b==canary;});};
    require(g::restore(commit,full,wrong,scratch,ws,g::decode_named,go)==g::Status::authority&&full_canary());
    wrong=valid.authority;wrong.prior_generation=1U;
    require(g::restore(commit,full,wrong,scratch,ws,g::decode_named,go)==g::Status::authority&&full_canary());
    wrong=valid.authority;wrong.generation+=1U;
    require(g::restore(commit,full,wrong,scratch,ws,g::decode_named,go)==g::Status::authority&&full_canary());
    require(g::restore(commit,full.first(full.size()-1U),valid.authority,scratch,ws,g::decode_named,go)==g::Status::authority&&full_canary());
    require(g::restore(commit,full,valid.authority,scratch,ws,g::decode_named-1U,go)==g::Status::budget&&full_canary());
    require(g::restore(commit,full,valid.authority,scratch,ws,g::decode_named,stopped)==g::Status::cancelled&&full_canary());
    const auto loc=g::locate(commit,manifest,valid.authority,0U);require(loc.has_value());
    const auto frame=full.subspan(loc->body_offset,loc->wire_bytes);
    auto badFrame=std::make_unique<std::array<Byte,g::max_group_bytes+c::fixed>>();
    std::ranges::copy(frame,badFrame->begin());(*badFrame)[frame.size()-1U]^=Byte{1U};
    std::array<Byte,g::page_bytes> page{};std::ranges::fill(page,canary);
    auto page_canary=[&](){return std::ranges::all_of(page,[](Byte b){return b==canary;});};
    require(!g::locate(commit,manifest,valid.authority,16U));
    require(g::cold_page(commit,manifest,frame,valid.authority,16U,page,ws,g::decode_named,go)==g::Status::extent&&page_canary());
    require(g::cold_page(commit,manifest,View{badFrame->data(),frame.size()},valid.authority,0U,page,ws,g::decode_named,go)==g::Status::integrity&&page_canary());
    require(g::cold_page(commit,manifest,frame,valid.authority,0U,page,ws,g::decode_named-1U,go)==g::Status::budget&&page_canary());
    require(g::cold_page(commit,manifest,frame,valid.authority,0U,page,ws,g::decode_named,stopped)==g::Status::cancelled&&page_canary());
    require(g::cold_page(commit,manifest,frame,wrong,0U,page,ws,g::decode_named,go)==g::Status::authority&&page_canary());
    require(g::cold_page(commit,manifest,frame,valid.authority,0U,Mutable{ws.gather.data(),g::page_bytes},ws,g::decode_named,go)==g::Status::alias);
    // Geometry refusal under newly internally consistent test-only authority:
    // recompute table/manifest/body/commit hashes after malformed map/offset/span.
    for (std::size_t which=0U;which<3U;++which) {
        auto malformed=std::make_unique<Body>();
        std::ranges::copy(full,malformed->begin());
        auto m=Mutable{malformed->data(),full.size()};
        if (which==0U) m[manifestExtent-1U]=m[manifestExtent-2U];
        else if (which==1U) require(g::detail::put<4U>(m,g::header_bytes,1U));
        else require(g::detail::put<2U>(m,g::header_bytes+14U,0U));
        const auto table=g::detail::hash_full(m.subspan(g::header_bytes,manifestExtent-g::header_bytes));
        require(table.has_value()&&g::detail::put_digest(m,96U,*table));
        Commit fixture{};
        const auto altered=fixture_commit(m,valid.selected,input,fixture);
        require(g::restore(fixture,m,altered,scratch,ws,g::decode_named,go)==g::Status::geometry&&full_canary());
        require(!g::locate(fixture,m.first(manifestExtent),altered,0U));
    }
    std::cout<<"FIXED16_REFUSALS state=PASS encode=5 restore=6 cold_plus_locate=7 geometry_consistent=6 unchanged_output=YES\n";
}
} // namespace

int main() {
    try {
        sha_extension();
        auto ws=std::make_unique<g::Workspace>();
        auto input=std::make_unique<Window>(),modified=std::make_unique<Window>(),restored=std::make_unique<Window>();
        auto body=std::make_unique<Body>(),newBody=std::make_unique<Body>();
        auto commit=std::make_unique<Commit>(),newCommit=std::make_unique<Commit>();
        const std::atomic_bool go{false};
        std::size_t cold=0U,complete=0U,allmode=0U;
        for (std::size_t k=0U;k<12U;++k) {
            fixture(k,*input);identify(k,0U,*input);
            std::ranges::fill(*body,canary);std::ranges::fill(*commit,canary);
            const auto first=g::encode(*input,*body,*commit,*ws,1U,{},g::encode_named,go);
            report(k,0U,first);++complete;
            require(std::ranges::all_of(View{body->data()+first.written,body->size()-first.written},[](Byte b){return b==canary;}));
            cold+=verify(View{body->data(),first.written},*commit,first.authority,first.selected,*input,*restored,*ws,go);
            if (k==0U) {
                refuses(*input,*body,*commit,first,*restored,*ws,go);
                control_alias_refuses(*input,*body,*commit,first,*restored,*ws,go);
                minimum_frame_refuses(*input,*restored,*ws,go);
            }
            if (k==2U) {
                for (std::size_t m=0U;m<3U;++m) {
                    const auto mode=static_cast<g::Mode>(m);
                    const auto exact=View{g::detail::candidate(*ws,mode).data(),first.prices[m].body};
                    Commit c0{};
                    const auto anchor=fixture_commit(exact,mode,*input,c0);
                    // The mode body resides in Workspace. Copy to separate fixture-owned storage before actual restore.
                    auto copy=std::make_unique<Body>();std::ranges::copy(exact,copy->begin());
                    cold+=verify(View{copy->data(),exact.size()},c0,anchor,mode,*input,*restored,*ws,go);
                    ++allmode;
                }
            }
            const auto retainedHash=g::detail::hash_full(View{body->data(),first.written});
            const auto retainedCommit=g::detail::hash_full(*commit);
            require(retainedHash&&retainedCommit);
            // Full immutable old restore into separate caller-owned window, then one fixed new byte.
            require(g::restore(*commit,View{body->data(),first.written},first.authority,*modified,*ws,g::decode_named,go)==g::Status::ok);
            const auto at=((5U*k+3U)%16U)*g::page_bytes+(257U*k+19U)%g::page_bytes;
            (*modified)[at]^=octet(k+1U);identify(k,1U,*modified);
            std::ranges::fill(*newBody,canary);std::ranges::fill(*newCommit,canary);
            const auto second=g::encode(*modified,*newBody,*newCommit,*ws,2U,g::Parent{1U,first.authority.commit},g::encode_named,go);
            report(k,1U,second);++complete;
            require(g::detail::hash_full(View{body->data(),first.written})==retainedHash &&
                    g::detail::hash_full(*commit)==retainedCommit);
            cold+=verify(View{newBody->data(),second.written},*newCommit,second.authority,second.selected,*modified,*restored,*ws,go);
            for (std::size_t m=0U;m<3U;++m)
                std::cout<<"FIXED16_COW case="<<k<<" mode="<<m<<" old_wire="<<first.prices[m].wire
                         <<" new_wire="<<second.prices[m].wire<<" old_new_allocation_model="<<
                         first.prices[m].allocation+second.prices[m].allocation<<" raw_rewrite_input=65536 changed_bytes=1\n";
        }
        require(cold==432U&&complete==24U&&allmode==3U);
        std::cout<<"FIXED16_GROUPING_R0a state=PASS complete_windows=24 offers=576 all_mode_fixture=3 cold_pages=432 SHA_extension=3 control_alias=10 adjacent=1 minimum_frame=3 product=NO native=NO allocation_model=YES\n";
        return 0;
    } catch (const std::exception&) {
        std::cerr<<"FIXED16_GROUPING_R0 state=HOLD\n";
        return 1;
    }
}
