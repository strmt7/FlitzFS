// Original fixed16 COW frame reuse complete price experiment; no storage or native.
#include "fixed16_cow_reuse_r0.hpp"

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
namespace x = flitz::research::fixed16_cow_reuse;
using g::Byte;
using g::View;
using g::Digest;
namespace {
using Window = std::array<Byte,g::logical_bytes>;
using Body = std::array<Byte,g::body_cap>;
using Commit = std::array<Byte,g::commit_bytes>;
using Rank = std::array<std::uint8_t,g::page_count>;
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
// Independent byte parser and all-pair oracle for validated existing original body.
[[nodiscard]] std::size_t u32(View b,std::size_t at) {
    require(at<=b.size() && b.size()-at>=4U);
    std::size_t v=0U;
    for (std::size_t j=0U;j<4U;++j)
        v|=static_cast<std::size_t>(std::to_integer<unsigned>(b[at+j]))<<(8U*j);
    return v;
}
struct Record { std::size_t offset{}, extent{}, raw{}, first{}, span{}; View bytes{}; };
struct Independent {
    std::size_t mode{}, count{}, manifest{};
    std::array<std::uint8_t,g::page_count> pages{};
    std::array<Record,g::page_count> records{};
};
[[nodiscard]] Independent read(View b) {
    Independent v{};v.mode=u32(b,12U);v.count=u32(b,36U);
    require(v.mode<=2U && v.count==(v.mode==0U?16U:4U));
    v.manifest=128U+48U*v.count+16U;require(v.manifest<=b.size());
    const auto width=v.mode==0U?1U:4U;
    for (std::size_t i=0U;i<16U;++i)
        v.pages[i]=std::to_integer<std::uint8_t>(b[128U+48U*v.count+i]);
    std::size_t cursor=0U;
    for (std::size_t i=0U;i<v.count;++i) {
        const auto at=128U+48U*i;const auto offset=u32(b,at),n=u32(b,at+4U),raw=u32(b,at+8U);
        require(offset==cursor && n>g::codec::fixed && raw==width*g::page_bytes &&
                offset<=b.size()-v.manifest && n<=b.size()-v.manifest-offset);
        v.records[i]={offset,n,raw,i*width,width,b.subspan(v.manifest+offset,n)};cursor+=n;
    }
    require(v.manifest+cursor==b.size());return v;
}
[[nodiscard]] std::size_t round(std::size_t n) { return ((n+4095U)/4096U)*4096U; }
std::array<std::uint8_t,16U> oracle(const Independent& o,const Independent& n) {
    std::array<std::uint8_t,16U> refs{};refs.fill(x::no_reference);
    std::array<bool,16U> used{};
    for (std::size_t i=0U;i<n.count;++i) {
        for (std::size_t j=0U;j<o.count;++j) {
            const auto& a=o.records[j];const auto& b=n.records[i];
            if (o.mode!=n.mode || a.raw!=b.raw || a.span!=b.span || a.extent!=b.extent) continue;
            bool page=true;
            for (std::size_t k=0U;k<a.span;++k)
                page=page && o.pages[a.first+k]==n.pages[b.first+k];
            if (!page || !std::ranges::equal(a.bytes,b.bytes)) continue;
            // Each validated permutation is disjoint; no competing exact slice.
            require(refs[i]==x::no_reference && !used[j]);
            refs[i]=static_cast<std::uint8_t>(j);used[j]=true;
        }
    }
    return refs;
}
void verify_price(const x::Plan& p,const Independent& o,const Independent& n,
                  std::size_t old_body,std::size_t new_body) {
    const auto refs=oracle(o,n);require(refs==p.old_reference);
    std::size_t reuse=0U,oldwire=0U,sharedwrite=0U,oldalloc=0U,writealloc=0U,newalloc=0U;
    std::array<std::size_t,2U> maxframe{},base_ranges{},shared_ranges{};
    const std::array<std::size_t,2U> index{128U+64U*o.count,128U+64U*n.count};
    for (std::size_t role=0U;role<2U;++role) {
        const auto& v=role==0U?o:n;
        const auto metadata=round(v.manifest+index[role]);
        for (std::size_t i=0U;i<v.count;++i) {
            const auto& r=v.records[i];
            const auto a=round(r.extent);
            maxframe[role]=std::max(maxframe[role],r.extent);
            shared_ranges[role]=std::max(shared_ranges[role],1U+metadata/4096U+a/4096U);
            std::size_t count=1U;
            const auto body_size=role==0U?old_body:new_body;
            for (std::size_t page=0U;page<round(body_size)/4096U;++page) {
                const auto lo=page*4096U,hi=lo+4096U,start=v.manifest+r.offset;
                if (lo<v.manifest || (lo<start+r.extent && start<hi)) ++count;
            }
            base_ranges[role]=std::max(base_ranges[role],count);
            if (role==0U) {oldwire+=r.extent;oldalloc+=a;}
            else {
                newalloc+=a;
                if (refs[i]==x::no_reference) {sharedwrite+=r.extent;writealloc+=a;}
                else ++reuse;
            }
        }
    }
    const auto om=round(o.manifest+index[0]),nm=round(n.manifest+index[1]);
    const auto& c=p.cost;
    std::size_t expected_comparisons=0U;
    for (std::size_t i=0U;i<n.count;++i)
        expected_comparisons+=refs[i]==x::no_reference?o.count:static_cast<std::size_t>(refs[i])+1U;
    require(p.reused==reuse && p.old_records==o.count && p.new_records==n.count &&
            p.comparisons==expected_comparisons && p.comparisons<=o.count*n.count);
    require(c.baseline_wire==old_body+new_body+384U &&
            c.shared_wire==oldwire+sharedwrite+o.manifest+n.manifest+index[0]+index[1]+384U &&
            c.baseline_allocation==round(old_body)+round(new_body)+8192U &&
            c.shared_allocation==oldalloc+writealloc+om+nm+8192U &&
            c.baseline_new_wire==new_body+192U &&
            c.shared_new_wire==sharedwrite+n.manifest+index[1]+192U &&
            c.baseline_new_allocation==round(new_body)+4096U &&
            c.shared_new_allocation==writealloc+nm+4096U &&
            c.hypothetical_known_old_retired_allocation==newalloc+nm+4096U &&
            c.unknown_retained_allocation==c.shared_allocation);
    require(c.baseline_cold_read==std::array<std::size_t,2U>{
        192U+o.manifest+maxframe[0],192U+n.manifest+maxframe[1]} &&
        c.shared_cold_read==std::array<std::size_t,2U>{
        c.baseline_cold_read[0]+index[0],c.baseline_cold_read[1]+index[1]} &&
        c.baseline_cold_ranges==base_ranges && c.shared_cold_ranges==shared_ranges &&
        c.cold_decoded==std::array<std::size_t,2U>{
        (o.mode==0U?1U:4U)*4096U,(n.mode==0U?1U:4U)*4096U});
    require(p.allocation_offer==(c.shared_wire<c.baseline_wire &&
        c.shared_allocation<c.baseline_allocation &&
        c.shared_new_allocation<c.baseline_new_allocation &&
        index[0]<=4096U && index[1]<=4096U));
}
void cold(const x::Plan& p,const Independent& o,const Independent& n,View commit,View body,
          const g::Authority& authority,const Window& expected,g::Workspace& w,
          const std::atomic_bool& go) {
    std::array<Byte,4096U> page{};
    for (std::size_t k=0U;k<16U;++k) {
        const auto location=g::locate(commit,body.first(n.manifest),authority,k);
        require(location && location->record<n.count);
        const auto ref=p.old_reference[location->record];
        require(ref==x::no_reference || ref<o.count);
        const auto frame=ref==x::no_reference?n.records[location->record].bytes:o.records[ref].bytes;
        require(g::cold_page(commit,body.first(n.manifest),frame,authority,k,page,w,g::decode_named,go)==g::Status::ok);
        require(std::ranges::equal(page,View{expected}.subspan(k*4096U,4096U)));
    }
}
// Directed exact identity and direct price reference refusals, using one
// genuine already-validated original frame, no forged codec admission.
void identity_controls(View body,View commit,const g::Authority& authority) {
    const auto a=x::detail::layout(commit,body,authority);
    require(a.has_value());
    const auto fr=x::detail::frame(body,*a,0U);require(fr.has_value());
    const auto exact=[&](const g::detail::Layout& b,std::size_t ordinal,View bytes) {
        return x::detail::same_frame(*a,0U,*fr,b,ordinal,bytes);
    };
    require(exact(*a,0U,*fr));
    auto bad=*a;
    bad.mode=a->mode==g::Mode::independent?g::Mode::logical4:g::Mode::independent;
    require(!exact(bad,0U,*fr));
    bad=*a;bad.map[bad.records[0].first]=
        static_cast<std::uint8_t>(bad.map[bad.records[0].first]^1U);
    require(!exact(bad,0U,*fr));
    bad=*a;bad.records[0].digest[0]^=Byte{1U};
    require(!exact(bad,0U,*fr));
    bad=*a;bad.records[0].raw-=1U;
    require(!exact(bad,0U,*fr));
    bad=*a;bad.records[0].span+=1U;
    require(!exact(bad,0U,*fr));
    bad=*a;bad.records[0].extent-=1U;
    require(!exact(bad,0U,*fr));
    bad=*a;bad.records[0].first=g::page_count;
    require(!exact(bad,0U,*fr));
    bad=*a;bad.count=g::page_count+1U;
    require(!exact(bad,0U,*fr));
    require(!exact(*a,g::page_count,*fr));
    require(!exact(*a,0U,fr->first(fr->size()-1U)));
    auto altered=std::make_unique<Body>();
    std::ranges::copy(*fr,altered->begin());(*altered)[fr->size()-1U]^=Byte{1U};
    require(!exact(*a,0U,View{altered->data(),fr->size()}));
    require(!x::detail::frame(body,*a,g::page_count));
    x::Plan references{};references.old_reference.fill(x::no_reference);
    references.old_records=a->count;references.new_records=a->count;
    references.reused=a->count;
    for (std::size_t i=0U;i<a->count;++i)
        references.old_reference[i]=static_cast<std::uint8_t>(i);
    require(x::detail::price(*a,body,*a,body,references).has_value());
    auto forged=references;forged.old_reference[1]=0U;
    require(!x::detail::price(*a,body,*a,body,forged));
    forged=references;forged.old_reference[0]=x::no_reference;
    require(!x::detail::price(*a,body,*a,body,forged));
    forged=references;forged.old_reference[0]=static_cast<std::uint8_t>(x::no_reference+1U);
    require(!x::detail::price(*a,body,*a,body,forged));
    forged=references;forged.comparisons=a->count*a->count+1U;
    require(!x::detail::price(*a,body,*a,body,forged));
}
void refuses(View oc,View ob,const g::Authority& oa,View nc,View nb,
             const g::Authority& na,x::Workspace& w,const std::atomic_bool& go) {
    const auto none=[](const x::Outcome& r){return r.status!=g::Status::ok && !r.plan;};
    const std::atomic_bool stopped{true};
    const auto old_hash=g::detail::hash_full(ob),new_hash=g::detail::hash_full(nb);
    require(old_hash&&new_hash);
    const auto snapshot=std::make_unique<x::Workspace>(w);
    const auto same=[&]{
        return w.old_decoded==snapshot->old_decoded && w.new_decoded==snapshot->new_decoded &&
            w.rebuilt==snapshot->rebuilt &&
            w.grouping.independent==snapshot->grouping.independent &&
            w.grouping.logical4==snapshot->grouping.logical4 && w.grouping.rank4==snapshot->grouping.rank4 &&
            w.grouping.commit==snapshot->grouping.commit && w.grouping.gather==snapshot->grouping.gather &&
            w.grouping.restore==snapshot->grouping.restore;
    };
    require(none(x::analyze(oc,ob,oa,nc,nb,na,w,x::named_budget-1U,go)) && same());
    require(none(x::analyze(oc,ob,oa,nc,nb,na,w,x::named_budget,stopped)) && same());
    require(none(x::analyze(oc,ob,oa,nc,ob,na,w,x::named_budget,go)) && same());
    require(none(x::analyze(oc,ob,oa,nc,nb,oa,w,x::named_budget,go)) && same());
    require(none(x::analyze(oc,ob,oa,nc,View{w.rebuilt.data(),nb.size()},na,w,x::named_budget,go)) && same());
    struct StopStorage { std::atomic_bool stop{false};std::array<Byte,192U> bytes{}; };
    StopStorage stop_storage{};
    const auto stop_bytes=std::as_bytes(std::span<const StopStorage,1U>{&stop_storage,1U});
    require(none(x::analyze(oc,ob,oa,nc,stop_bytes,na,w,x::named_budget,stop_storage.stop)) && same());
    struct AuthorityStorage { g::Authority control{};std::array<Byte,192U> bytes{}; };
    AuthorityStorage authority_storage{};authority_storage.control=na;
    const auto authority_bytes=std::as_bytes(std::span<const AuthorityStorage,1U>{&authority_storage,1U});
    require(none(x::analyze(oc,ob,oa,nc,authority_bytes,authority_storage.control,w,x::named_budget,go)) && same());
    require(none(x::analyze(oc.first(oc.size()-1U),ob,oa,nc,nb,na,w,x::named_budget,go)));
    require(none(x::analyze(oc,ob,oa,nc,nb.first(nb.size()-1U),na,w,x::named_budget,go)));
    auto wrong=na;wrong.prior_commit[0]^=Byte{1U};
    require(none(x::analyze(oc,ob,oa,nc,nb,wrong,w,x::named_budget,go)));
    wrong=na;wrong.generation+=1U;
    require(none(x::analyze(oc,ob,oa,nc,nb,wrong,w,x::named_budget,go)));
    auto bad=std::make_unique<Body>();std::ranges::copy(nb,bad->begin());(*bad)[nb.size()-1U]^=Byte{1U};
    require(none(x::analyze(oc,ob,oa,nc,View{bad->data(),nb.size()},na,w,x::named_budget,go)));
    auto corrupt=std::make_unique<Commit>();std::ranges::copy(nc,corrupt->begin());(*corrupt)[0]^=Byte{1U};
    require(none(x::analyze(oc,ob,oa,*corrupt,nb,na,w,x::named_budget,go)));
    require(g::detail::hash_full(ob)==old_hash && g::detail::hash_full(nb)==new_hash);
}
} // namespace

int main() {
    try {
        auto codec=std::make_unique<g::Workspace>();auto work=std::make_unique<x::Workspace>();
        auto input=std::make_unique<Window>(),modified=std::make_unique<Window>(),restored=std::make_unique<Window>();
        auto oldbody=std::make_unique<Body>(),newbody=std::make_unique<Body>();
        auto oldcommit=std::make_unique<Commit>(),newcommit=std::make_unique<Commit>();
        const std::atomic_bool go{false};
        std::size_t offers=0U,total=0U,cold_pages=0U;
        for (std::size_t k=0U;k<12U;++k) {
            fixture(k,*input);identify(k,0U,*input);
            const auto old=g::encode(*input,*oldbody,*oldcommit,*codec,1U,{},g::encode_named,go);
            require(old.status==g::Status::ok);
            const View ob{oldbody->data(),old.written};
            require(g::restore(*oldcommit,ob,old.authority,*modified,*codec,g::decode_named,go)==g::Status::ok && *modified==*input);
            const auto at=((5U*k+3U)%16U)*g::page_bytes+(257U*k+19U)%g::page_bytes;
            (*modified)[at]^=octet(k+1U);identify(k,1U,*modified);
            const auto next=g::encode(*modified,*newbody,*newcommit,*codec,2U,g::Parent{1U,old.authority.commit},g::encode_named,go);
            require(next.status==g::Status::ok);
            const View nb{newbody->data(),next.written};
            const auto obhash=g::detail::hash_full(ob),nbhash=g::detail::hash_full(nb);
            require(g::restore(*newcommit,nb,next.authority,*restored,*codec,g::decode_named,go)==g::Status::ok && *restored==*modified);
            const auto r=x::analyze(*oldcommit,ob,old.authority,*newcommit,nb,next.authority,*work,x::named_budget,go);
            require(r.status==g::Status::ok && r.plan.has_value());
            const auto o=read(ob),n=read(nb);
            verify_price(*r.plan,o,n,ob.size(),nb.size());
            cold(*r.plan,o,n,*newcommit,nb,next.authority,*modified,*codec,go);cold_pages+=16U;
            if (k==0U) {
                identity_controls(ob,*oldcommit,old.authority);
                refuses(*oldcommit,ob,old.authority,*newcommit,nb,next.authority,*work,go);
            }
            require(g::detail::hash_full(ob)==obhash && g::detail::hash_full(nb)==nbhash);
            const auto& p=*r.plan;const auto& c=p.cost;
            offers+=p.allocation_offer?1U:0U;total+=p.reused;
            std::cout<<"FIXED16_COW_REUSE case="<<k<<" old_mode="<<o.mode<<" new_mode="<<n.mode
                     <<" old_records="<<p.old_records<<" new_records="<<p.new_records
                     <<" reused="<<p.reused<<" search_comparisons="<<p.comparisons
                     <<" pricing_rechecks="<<p.reused
                     <<" baseline_wire="<<c.baseline_wire<<" shared_wire="<<c.shared_wire
                     <<" baseline_allocation="<<c.baseline_allocation<<" shared_allocation="<<c.shared_allocation
                     <<" baseline_new_wire="<<c.baseline_new_wire<<" shared_new_wire="<<c.shared_new_wire
                     <<" baseline_new_allocation="<<c.baseline_new_allocation<<" shared_new_allocation="<<c.shared_new_allocation
                     <<" modeled_known_old_retired="<<c.hypothetical_known_old_retired_allocation
                     <<" unknown_retained="<<c.unknown_retained_allocation
                     <<" old_cold_read="<<c.baseline_cold_read[0]<<"/"<<c.shared_cold_read[0]
                     <<" new_cold_read="<<c.baseline_cold_read[1]<<"/"<<c.shared_cold_read[1]
                     <<" old_cold_ranges="<<c.baseline_cold_ranges[0]<<"/"<<c.shared_cold_ranges[0]
                     <<" new_cold_ranges="<<c.baseline_cold_ranges[1]<<"/"<<c.shared_cold_ranges[1]
                     <<" offer="<<(p.allocation_offer?1:0)<<"\n";
        }
        require(cold_pages==192U);
        std::cout<<"FIXED16_COW_REUSE_R0b state=PASS pairs=12 actual_encodes=24 cold_pages="<<cold_pages
                 <<" reused="<<total<<" offers="<<offers<<" fallback="<<(12U-offers)
                 <<" refusals=13 identity_refusals=12 forged_price_refusals=4 reconstruction=EXACT storage=NO format=NO product=NO native=NO\n";
        return 0;
    } catch (const std::exception&) {
        std::cerr<<"FIXED16_COW_REUSE_R0b state=HOLD\n";return 1;
    }
}
