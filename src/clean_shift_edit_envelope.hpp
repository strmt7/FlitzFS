// Original private FLTZED01 complete shifted-edit research carrier.
// Existing FLTZCG01 and FLTZPG01 remain unchanged; no product/default path.
#pragma once
#include "clean_generation.hpp"
#include "clean_pair_residual_research.hpp"
#include "clean_shift_edit_research.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitzfs::clean_shift_edit_envelope {
namespace cg=flitzfs::clean_generation;
namespace pg=flitzfs::clean_pair_residual_research;
namespace ed=flitzfs::clean_shift_edit_research;
using cg::Byte;using cg::Bytes;using cg::View;using cg::Mut;using cg::Digest;
using U32=std::uint32_t;
inline constexpr std::size_t width=pg::width,max_edges=32U,max_chunks=11U,max_pairs=5U,max_analyses=max_edges+max_pairs;
inline constexpr std::size_t max_logical=max_chunks*cg::chunk_bytes;
inline constexpr std::size_t max_manifest=cg::manifest_header+max_chunks*cg::entry_bytes;
inline constexpr std::size_t max_complete=max_manifest+max_logical+32U;
inline constexpr std::size_t named_pair=ed::named_bytes;
inline constexpr std::uint16_t no_partner=pg::no_partner;
inline constexpr U32 no_base=pg::no_base;
inline constexpr U32 no_edit=pg::no_delta;
inline constexpr std::array<Byte,8U> magic{'F','L','T','Z','E','D','0','1'};
static_assert(width==8U&&max_logical==720896U&&max_manifest==1184U&&max_complete==722112U&&
              max_analyses==37U&&named_pair==4457257U&&cg::chunk_bytes==ed::chunk_bytes);
enum class Selection { independent,paired,edit };
struct Work {
    std::size_t edges{},admitted_edges{},planned_pairs{},materialized_pairs{},analyses{};
    ed::Work token{};
    bool operator==(const Work&)const=default;
};
struct Packet {
    Bytes manifest,payload;
    Digest manifest_sha{};
};
struct Offer {
    Packet chosen;
    Selection selection{Selection::independent};
    std::size_t independent_complete{},paired_complete{},prior_complete{};
    std::optional<std::size_t> edit_complete;
    Work work{};
};
struct ReadResult {Bytes bytes;std::size_t stored_records{};};

namespace detail {
inline void need(bool good,const char* why){cg::need(good,why);}
inline std::size_t add(std::size_t a,std::size_t b,std::size_t cap,const char* why){
    need(a<=cap&&b<=cap-a,why);return a+b;
}
inline U32 narrow(std::size_t x){need(x<=(std::numeric_limits<U32>::max)(),"ED_INTEGER");return static_cast<U32>(x);}
inline std::size_t count_edges(std::size_t count){
    need(count<=cg::max_chunks,"ED_EDGE_COUNT");
    std::size_t edges=0U;
    for(std::size_t i=0U;i<count;i+=width){
        const auto n=(std::min)(width,count-i);
        edges=add(edges,n*(n-1U)/2U,pg::max_pair_offers,"ED_EDGE_COUNT");
    }
    return edges;
}
inline std::size_t complete(std::size_t count,std::size_t payload){
    // Identical complete envelope extent accounting, including detached SHA.
    need(count<=cg::max_chunks&&payload<=cg::max_logical,"ED_COMPLETE_EXTENT");
    return pg::detail::complete(count,payload);
}
inline std::size_t packet_complete(const Packet& p){
    return add(add(p.manifest.size(),p.payload.size(),pg::max_complete,"ED_PACKET_PRICE"),32U,pg::max_complete,"ED_PACKET_PRICE");
}
inline bool packet_identity(const Packet& p){
    const View m(p.manifest);
    return m.size()>=cg::manifest_header&&m.size()<=cg::max_manifest&&p.payload.size()<=cg::max_logical&&
        cg::sha256(m)==p.manifest_sha&&cg::sha256(View(p.payload))==cg::digest_at(m,80U);
}
inline void accumulate(Work& a,const ed::Work& b,bool materialized){
    constexpr std::uint64_t unit_max=5000000U;
    constexpr auto total_max=unit_max*max_analyses;
    a.analyses=add(a.analyses,1U,max_analyses,"ED_ANALYSIS_CAP");
    if(materialized)a.materialized_pairs=add(a.materialized_pairs,1U,max_pairs,"ED_MATERIALIZE_CAP");
    else a.edges=add(a.edges,1U,max_edges,"ED_EDGE_CAP");
    auto sum=[&](std::uint64_t& x,std::uint64_t y){
        need(y<=unit_max&&x<=total_max&&y<=total_max-x,"ED_WORK_CAP");x+=y;
    };
    sum(a.token.dense_symbols,b.dense_symbols);sum(a.token.sort_clear,b.sort_clear);
    sum(a.token.sort_hist,b.sort_hist);sum(a.token.sort_prefix,b.sort_prefix);
    sum(a.token.sort_scatter,b.sort_scatter);sum(a.token.rank_pass,b.rank_pass);
    sum(a.token.lcp_equal,b.lcp_equal);sum(a.token.lcp_failed,b.lcp_failed);
    sum(a.token.nearest,b.nearest);sum(a.token.tree_nodes,b.tree_nodes);
    sum(a.token.tree_updates,b.tree_updates);sum(a.token.literal_steps,b.literal_steps);
    need(b.rounds<=18U&&a.token.rounds<=max_analyses*18U&&
         b.rounds<=max_analyses*18U-a.token.rounds,"ED_WORK_ROUNDS");
    a.token.rounds+=b.rounds;
    need(a.analyses==a.edges+a.materialized_pairs,"ED_WORK_ROSTER");
}
using Singles=pg::detail::Singles;
using Deltas=pg::detail::Deltas;
using LocalPartners=pg::detail::LocalPartners;
struct Window {
    LocalPartners partners{};
    Singles single{},prices{};
    std::size_t ordinary_payload{},edit_payload{};
};
inline Window window(std::span<const View> raw,Work& work,const std::atomic_bool* stop){
    need(!raw.empty()&&raw.size()<=width,"ED_WINDOW");
    Window w{};Deltas delta{};delta.fill(no_edit);
    constexpr auto bound=width*cg::chunk_bytes;
    for(std::size_t i=0U;i<raw.size();++i){
        ed::stopped(stop);
        const auto b=raw[i];
        need(!b.empty()&&b.size()<=cg::chunk_bytes&&
             (i+1U==raw.size()||b.size()==cg::chunk_bytes),"ED_WINDOW_EXTENT");
        const auto ordinary=cg::frame_offer(b);
        w.single[i]=narrow(ordinary.wire?ordinary.wire->size():b.size());
        w.ordinary_payload=add(w.ordinary_payload,w.single[i],bound,"ED_WINDOW_PRICE");
    }
    for(std::size_t a=0U;a<raw.size();++a)for(std::size_t b=a+1U;b<raw.size();++b){
        ed::stopped(stop);
        need(work.edges<max_edges,"ED_EDGE_CAP");
        const auto probe=ed::probe(raw[a],raw[b],w.single[b],named_pair,stop);
        accumulate(work,probe.work,false);
        need(probe.wire.empty()&&probe.offered==(probe.cost<w.single[b]),"ED_EDGE_PRICE");
        if(probe.offered){
            need(probe.cost>0U&&probe.cost<w.single[b],"ED_EDGE_PRICE");
            delta[a*width+b]=probe.cost;
            work.admitted_edges=add(work.admitted_edges,1U,work.edges,"ED_ADMITTED_EDGE");
        }
    }
    const auto table=pg::detail::solve(w.single,delta,raw.size());
    const auto mask=(std::size_t{1}<<raw.size())-1U;
    w.partners=pg::detail::choices(table,raw.size(),mask);w.prices=w.single;
    for(std::size_t i=0U;i<raw.size();++i){
        const auto a=w.partners[i];
        if(a!=no_partner&&a<i){
            const auto v=delta[static_cast<std::size_t>(a)*width+i];
            need(v!=no_edit&&v>0U&&v<w.single[i],"ED_SELECTED_EDGE");
            w.prices[i]=v;work.planned_pairs=add(work.planned_pairs,1U,max_pairs,"ED_SELECTED_CAP");
        }
        w.edit_payload=add(w.edit_payload,w.prices[i],bound,"ED_WINDOW_PRICE");
    }
    need(w.edit_payload==table.cost[mask]&&w.edit_payload<=w.ordinary_payload,"ED_WINDOW_OPTIMAL");
    ed::stopped(stop);return w;
}
struct Plan {
    std::array<std::uint16_t,max_chunks> partners{};
    std::array<U32,max_chunks> single{},prices{};
    std::size_t count{},ordinary_payload{},edit_payload{};
    Work work{};
};
inline Plan plan(View source,const std::atomic_bool* stop){
    // Caller has already done the exact all-edges preflight. Recheck before
    // acquiring any of the variable suffix/DP mechanism work.
    Plan out{};out.partners.fill(no_partner);out.count=cg::chunk_count(source.size());
    need(out.count<=max_chunks&&count_edges(out.count)<=max_edges&&source.size()<=max_logical,"ED_PLAN_CAP");
    for(std::size_t start=0U;start<out.count;start+=width){
        const auto c=(std::min)(width,out.count-start);
        std::array<View,width> blocks{};
        for(std::size_t j=0U;j<c;++j)blocks[j]=pg::detail::chunk(source,start+j);
        const auto w=window(std::span<const View>(blocks).first(c),out.work,stop);
        out.ordinary_payload=add(out.ordinary_payload,w.ordinary_payload,source.size(),"ED_TOTAL_PRICE");
        out.edit_payload=add(out.edit_payload,w.edit_payload,source.size(),"ED_TOTAL_PRICE");
        for(std::size_t j=0U;j<c;++j){
            const auto a=w.partners[j];
            if(a!=no_partner){
                need(a<c&&start+a<out.count,"ED_GLOBAL_PARTNER");
                out.partners[start+j]=static_cast<std::uint16_t>(start+a);
            }
            out.single[start+j]=w.single[j];out.prices[start+j]=w.prices[j];
        }
    }
    need(out.work.edges==count_edges(out.count)&&out.work.analyses==out.work.edges&&
         out.work.planned_pairs<=out.work.admitted_edges&&out.edit_payload<=out.ordinary_payload,"ED_PLAN_ROSTER");
    return out;
}
enum class Kind:U32{raw=0U,frame=1U,edit=2U};
struct Entry {
    std::size_t logical_offset{},logical_size{};
    Kind kind{};
    std::size_t stored_offset{},stored_size{};
    U32 base{no_base};
    Digest raw_sha{},stored_sha{};
};
inline void header(Mut m,std::size_t logical,std::size_t count,std::uint64_t generation,const Digest& previous){
    need(cg::chain_valid(generation,previous)&&count==cg::chunk_count(logical)&&count<=max_chunks&&
         count_edges(count)<=max_edges&&m.size()==cg::manifest_header+count*cg::entry_bytes,"ED_HEADER_BUILD");
    std::copy(magic.begin(),magic.end(),m.begin());
    cg::put(m,8U,4U,1U);cg::put(m,12U,4U,cg::manifest_header);
    cg::put(m,16U,8U,generation);cg::put(m,24U,8U,logical);
    cg::put(m,32U,4U,count);cg::put(m,36U,4U,cg::entry_bytes);cg::put_digest(m,48U,previous);
    cg::put(m,112U,4U,width);cg::put(m,116U,4U,2U);
}
inline void entry(Mut m,std::size_t i,const Entry& e){
    need(i<max_chunks&&m.size()>=cg::manifest_header,"ED_ENTRY_BUILD");
    const auto p=cg::manifest_header+i*cg::entry_bytes;
    need(p<=m.size()&&cg::entry_bytes<=m.size()-p,"ED_ENTRY_BUILD");
    cg::put(m,p,8U,e.logical_offset);cg::put(m,p+8U,4U,e.logical_size);
    cg::put(m,p+12U,4U,static_cast<U32>(e.kind));cg::put(m,p+16U,8U,e.stored_offset);
    cg::put(m,p+24U,4U,e.stored_size);cg::put(m,p+28U,4U,e.base);
    cg::put_digest(m,p+32U,e.raw_sha);cg::put_digest(m,p+64U,e.stored_sha);
}
inline void emit(Packet& out,View source,Plan& p,std::size_t i,bool edit,const std::atomic_bool* stop){
    ed::stopped(stop);need(i<p.count,"ED_EMIT_INDEX");
    const auto raw=pg::detail::chunk(source,i);
    const auto a=p.partners[i];
    Bytes encoded;View stored=raw;Kind kind=Kind::raw;
    if(edit){
        need(a<i&&a<p.count&&a/width==i/width&&p.partners[a]==i&&p.prices[i]<p.single[i],"ED_EMIT_BASE");
        const auto base=pg::detail::chunk(source,a);
        need(p.work.materialized_pairs<p.work.planned_pairs,"ED_MATERIALIZE_CAP");
        auto selected=ed::materialize_selected(base,raw,p.prices[i],p.single[i],named_pair,stop);
        accumulate(p.work,selected.work,true);
        need(selected.offered&&selected.cost==p.prices[i]&&selected.wire.size()==selected.cost,"ED_EMIT_SCRIPT");
        encoded=std::move(selected.wire);stored=View(encoded);kind=Kind::edit;
        const auto checked=ed::decode(base,stored,raw.size(),named_pair,stop);
        need(std::ranges::equal(checked,raw),"ED_EMIT_SCRIPT_PARITY");
    }else{
        auto ordinary=cg::frame_offer(raw);
        if(ordinary.wire){
            encoded=std::move(*ordinary.wire);stored=View(encoded);kind=Kind::frame;
            need(std::ranges::equal(cg::frame_decode(stored,raw.size()),raw),"ED_EMIT_FRAME_PARITY");
        }else need(ordinary.attempted>=raw.size(),"ED_RAW_CANONICAL");
        need(stored.size()==p.single[i],"ED_SINGLE_PRICE");
    }
    need(!stored.empty()&&stored.size()==p.prices[i]&&stored.size()<=raw.size()&&
         (kind==Kind::raw?stored.size()==raw.size():stored.size()<raw.size()),"ED_EMIT_PRICE");
    const auto offset=out.payload.size();
    need(offset<=p.edit_payload&&stored.size()<=p.edit_payload-offset,"ED_EMIT_CAP");
    entry(Mut(out.manifest),i,{i*cg::chunk_bytes,raw.size(),kind,offset,stored.size(),
          edit?static_cast<U32>(a):no_base,cg::sha256(raw),cg::sha256(stored)});
    out.payload.insert(out.payload.end(),stored.begin(),stored.end());ed::stopped(stop);
}
inline Packet materialize(View source,Plan& p,std::uint64_t generation,const Digest& previous,
                          const std::atomic_bool* stop){
    need(p.count<=max_chunks&&p.count==cg::chunk_count(source.size())&&p.edit_payload<p.ordinary_payload&&
         p.ordinary_payload<=source.size()&&p.work.planned_pairs>0U&&p.work.materialized_pairs==0U,"ED_MATERIALIZE");
    Packet out{};out.manifest.assign(cg::manifest_header+p.count*cg::entry_bytes,0U);
    header(Mut(out.manifest),source.size(),p.count,generation,previous);
    out.payload.reserve(p.edit_payload);need(out.payload.capacity()<=p.edit_payload,"ED_PAYLOAD_CAPACITY");
    std::array<bool,max_chunks> emitted{};
    for(std::size_t i=0U;i<p.count;++i){
        if(emitted[i])continue;
        const auto b=p.partners[i];
        need(b==no_partner||(b>i&&b<p.count&&b/width==i/width&&p.partners[b]==i&&!emitted[b]),"ED_EMIT_PARTNER");
        emit(out,source,p,i,false,stop);emitted[i]=true;
        if(b!=no_partner){emit(out,source,p,b,true,stop);emitted[b]=true;}
    }
    for(std::size_t i=0U;i<p.count;++i)need(emitted[i],"ED_EMIT_ROSTER");
    need(out.payload.size()==p.edit_payload&&p.work.materialized_pairs==p.work.planned_pairs&&
         p.work.analyses==p.work.edges+p.work.materialized_pairs,"ED_EMIT_TAIL");
    cg::put(Mut(out.manifest),40U,8U,out.payload.size());
    cg::put_digest(Mut(out.manifest),80U,cg::sha256(View(out.payload)));
    out.manifest_sha=cg::sha256(View(out.manifest));ed::stopped(stop);return out;
}
struct Parsed{
    std::array<Entry,max_chunks> rows{};
    std::array<std::uint16_t,max_chunks> partners{};
    std::size_t count{},logical{},edits{};
    std::uint64_t generation{};
    Digest manifest_sha{};
};
inline Parsed parse(View table,View payload,std::uint64_t generation,const Digest& expected,
                    const Digest& previous,const std::atomic_bool* stop){
    ed::stopped(stop);
    need(table.size()>=cg::manifest_header&&table.size()<=max_manifest&&payload.size()<=max_logical,"ED_OPEN_EXTENT");
    Parsed x{};x.partners.fill(no_partner);x.manifest_sha=cg::sha256(table);
    need(cg::chain_valid(generation,previous)&&x.manifest_sha==expected,"ED_EXPECTED");
    need(std::ranges::equal(table.first(8U),magic)&&cg::get(table,8U,4U)==1U&&
         cg::get(table,12U,4U)==cg::manifest_header&&cg::get(table,16U,8U)==generation&&
         cg::digest_at(table,48U)==previous&&cg::get(table,112U,4U)==width&&
         cg::get(table,116U,4U)==2U&&cg::zero(table.subspan(120U,8U)),"ED_HEADER");
    const auto logical=cg::get(table,24U,8U);
    need(logical<=max_logical,"ED_LOGICAL_CAP");x.logical=static_cast<std::size_t>(logical);x.generation=generation;
    x.count=cg::chunk_count(x.logical);
    need(x.count>=2U&&x.count<=max_chunks&&count_edges(x.count)<=max_edges&&
         cg::get(table,32U,4U)==x.count&&cg::get(table,36U,4U)==cg::entry_bytes&&
         table.size()==cg::manifest_header+x.count*cg::entry_bytes&&cg::get(table,40U,8U)==payload.size()&&
         payload.size()<=x.logical&&cg::sha256(payload)==cg::digest_at(table,80U),"ED_TABLE");
    for(std::size_t i=0U;i<x.count;++i){
        ed::stopped(stop);const auto p=cg::manifest_header+i*cg::entry_bytes,off=i*cg::chunk_bytes;
        const auto n=(std::min)(cg::chunk_bytes,x.logical-off);
        const auto kind=cg::get(table,p+12U,4U),offset=cg::get(table,p+16U,8U),
            stored=cg::get(table,p+24U,4U),base=cg::get(table,p+28U,4U);
        need(cg::get(table,p,8U)==off&&cg::get(table,p+8U,4U)==n&&kind<=2U&&stored>0U&&stored<=n&&
             (kind==0U?stored==n:stored<n)&&offset<=payload.size()&&stored<=payload.size()-offset,"ED_ROW");
        if(kind==2U){
            need(stored>=5U&&base<i&&base/width==i/width,"ED_BASE_SCOPE");
            const auto a=static_cast<std::size_t>(base);
            need(x.rows[a].kind!=Kind::edit&&x.rows[a].base==no_base&&x.partners[a]==no_partner,"ED_BASE_IDENTITY");
            x.partners[a]=static_cast<std::uint16_t>(i);x.partners[i]=static_cast<std::uint16_t>(a);
            x.edits=add(x.edits,1U,max_pairs,"ED_EDIT_CAP");
        }else need(base==no_base,"ED_BASE_SENTINEL");
        x.rows[i]={off,n,static_cast<Kind>(kind),static_cast<std::size_t>(offset),
                   static_cast<std::size_t>(stored),static_cast<U32>(base),
                   cg::digest_at(table,p+32U),cg::digest_at(table,p+64U)};
    }
    need(x.edits>0U,"ED_NO_EDIT");
    std::size_t cursor=0U;
    auto consume=[&](std::size_t i){
        const auto& e=x.rows[i];need(e.stored_offset==cursor,"ED_PHYSICAL_ORDER");
        cursor=add(cursor,e.stored_size,payload.size(),"ED_PHYSICAL_EXTENT");
    };
    for(std::size_t i=0U;i<x.count;++i){
        if(x.rows[i].kind==Kind::edit)continue;
        consume(i);const auto b=x.partners[i];
        if(b!=no_partner){need(b>i&&b<x.count&&x.rows[b].kind==Kind::edit,"ED_PHYSICAL_PARTNER");consume(b);}
    }
    need(cursor==payload.size(),"ED_PHYSICAL_TAIL");ed::stopped(stop);return x;
}
} // namespace detail

inline std::size_t edge_count(std::size_t chunks){return detail::count_edges(chunks);}
// Caller owns immutable source and external chain facts. The returned old arm
// is byte-identical actual prior output, never a reconstructed proxy on ties.
inline Offer offer(View source,std::uint64_t generation,const Digest& previous,const std::atomic_bool* stop=nullptr){
    ed::stopped(stop);const auto count=cg::chunk_count(source.size());
    detail::need(cg::chain_valid(generation,previous),"ED_CHAIN");
    const auto expected_source=cg::sha256(source);
    auto independent=cg::build_generation(source,generation,previous);
    ed::stopped(stop);
    auto paired=pg::offer(source,generation,previous); // Old work unchanged; no mid-call cancellation claim.
    ed::stopped(stop);
    Offer out{};
    out.chosen={std::move(independent.manifest),std::move(independent.payload),independent.manifest_sha};
    out.independent_complete=detail::packet_complete(out.chosen);
    out.paired_complete=paired.paired_complete;
    detail::need(paired.incumbent_complete==out.independent_complete&&out.paired_complete<=out.independent_complete&&
                 (out.paired_complete<out.independent_complete)==paired.selected.has_value(),"ED_PRIOR_PRICE");
    detail::need(detail::packet_identity(out.chosen),"ED_PRIOR_SHA");
    if(paired.selected){
        auto& p=*paired.selected;
        out.chosen={std::move(p.manifest),std::move(p.payload),p.manifest_sha};out.selection=Selection::paired;
        detail::need(detail::packet_complete(out.chosen)==out.paired_complete&&
                     detail::packet_identity(out.chosen),"ED_PRIOR_PACKET");
    }
    out.prior_complete=detail::packet_complete(out.chosen);
    detail::need(out.prior_complete==(std::min)(out.independent_complete,out.paired_complete),"ED_PRIOR_COMPLETE");
    if(detail::count_edges(count)<=max_edges){
        auto p=detail::plan(source,stop);
        detail::need(detail::complete(p.count,p.ordinary_payload)==out.independent_complete,"ED_SINGLE_COMPLETE");
        out.edit_complete=detail::complete(p.count,p.edit_payload);
        if(*out.edit_complete<out.prior_complete){
            auto selected=detail::materialize(source,p,generation,previous,stop);
            detail::need(detail::packet_complete(selected)==*out.edit_complete,"ED_COMPLETE_PRICE");
            out.chosen=std::move(selected);out.selection=Selection::edit;
        }
        out.work=p.work;
    } // Entire new format declined before any edit-work owner on edge-cap.
    detail::need(detail::packet_complete(out.chosen)==(out.selection==Selection::edit?*out.edit_complete:out.prior_complete)&&
                 detail::packet_identity(out.chosen)&&cg::sha256(source)==expected_source,"ED_FINAL");
    ed::stopped(stop);return out;
}

class Reader {
public:
    Reader(const Reader&)=delete;Reader& operator=(const Reader&)=delete;
    Reader(Reader&& other)noexcept:manifest_(std::move(other.manifest_)),payload_(std::move(other.payload_)),
        parsed_(other.parsed_),work_(other.work_),live_(other.live_){other.live_=false;}
    Reader& operator=(Reader&&)=delete;
    static Reader open(View manifest,View payload,std::uint64_t expected_generation,const Digest& expected_manifest,
                       const Digest& previous,const std::atomic_bool* stop=nullptr){
        // Fixed max11 row/partner arrays only before complete geometry/chain/
        // physical/hash closure; no target or variable reader owners yet.
        const auto expected=expected_manifest,prior=previous;
        auto admitted=detail::parse(manifest,payload,expected_generation,expected,prior,stop);
        Reader r;
        r.manifest_.assign(manifest.begin(),manifest.end());r.payload_.assign(payload.begin(),payload.end());
        detail::need(r.manifest_.capacity()<=max_manifest&&r.payload_.capacity()<=max_logical&&
                     cg::sha256(View(r.manifest_))==expected&&
                     cg::sha256(View(r.payload_))==cg::digest_at(View(r.manifest_),80U),"ED_COPY_IDENTITY");
        r.parsed_=admitted;r.verify(stop);ed::stopped(stop);r.live_=true;return r;
    }
    [[nodiscard]] std::size_t size()const{detail::need(live_,"ED_READER_STATE");return parsed_.logical;}
    [[nodiscard]] std::size_t records()const{detail::need(live_,"ED_READER_STATE");return parsed_.count;}
    [[nodiscard]] std::uint64_t generation()const{detail::need(live_,"ED_READER_STATE");return parsed_.generation;}
    [[nodiscard]] Digest manifest_sha()const{detail::need(live_,"ED_READER_STATE");return parsed_.manifest_sha;}
    [[nodiscard]] Work admission_work()const{detail::need(live_,"ED_READER_STATE");return work_;}
    [[nodiscard]] ReadResult read(std::size_t offset,std::size_t extent,const std::atomic_bool* stop=nullptr)const{
        detail::need(live_&&offset<=parsed_.logical&&extent<=cg::chunk_bytes&&extent<=parsed_.logical-offset,"ED_READ_RANGE");
        ed::stopped(stop);ReadResult out{Bytes(extent),0U};std::size_t written=0U;
        while(written<extent){
            ed::stopped(stop);const auto absolute=offset+written,index=absolute/cg::chunk_bytes;
            detail::need(index<parsed_.count,"ED_READ_INDEX");
            const auto within=absolute-parsed_.rows[index].logical_offset;
            auto raw=decode(index,out.stored_records,stop);
            detail::need(within<raw.size(),"ED_READ_WITHIN");
            const auto amount=(std::min)(extent-written,raw.size()-within);
            detail::need(amount>0U,"ED_READ_PROGRESS");
            std::copy_n(View(raw).subspan(within,amount).begin(),amount,Mut(out.bytes).subspan(written,amount).begin());
            written+=amount;
        }
        detail::need(written==extent&&out.stored_records<=4U,"ED_READ_BOUND");ed::stopped(stop);return out;
    }
private:
    Reader()=default;
    using Kind=detail::Kind;
    Bytes manifest_,payload_;
    detail::Parsed parsed_{};
    Work work_{};
    bool live_{};
    [[nodiscard]] View stored(std::size_t i,std::size_t& touched)const{
        detail::need(i<parsed_.count,"ED_STORED_INDEX");
        const auto& e=parsed_.rows[i];const auto b=View(payload_).subspan(e.stored_offset,e.stored_size);
        detail::need(cg::sha256(b)==e.stored_sha,"ED_STORED_SHA");++touched;return b;
    }
    [[nodiscard]] Bytes independent(std::size_t i,std::size_t& touched)const{
        detail::need(i<parsed_.count&&parsed_.rows[i].kind!=Kind::edit,"ED_INDEPENDENT_BASE");
        const auto& e=parsed_.rows[i];const auto b=stored(i,touched);Bytes raw;
        if(e.kind==Kind::raw){
            detail::need(!cg::frame_offer(b).wire,"ED_RAW_CANONICAL");raw.assign(b.begin(),b.end());
        }else raw=cg::frame_decode(b,e.logical_size);
        detail::need(raw.size()==e.logical_size&&cg::sha256(View(raw))==e.raw_sha,"ED_RAW_SHA");return raw;
    }
    [[nodiscard]] Bytes decode(std::size_t i,std::size_t& touched,const std::atomic_bool* stop)const{
        ed::stopped(stop);detail::need(i<parsed_.count,"ED_DECODE_INDEX");
        const auto& e=parsed_.rows[i];
        if(e.kind!=Kind::edit)return independent(i,touched);
        const auto b=stored(i,touched);
        detail::need(e.base<i&&e.base/width==i/width,"ED_DECODE_BASE");
        const auto base=independent(e.base,touched);
        auto raw=ed::decode(View(base),b,e.logical_size,named_pair,stop);
        detail::need(raw.size()==e.logical_size&&cg::sha256(View(raw))==e.raw_sha,"ED_RAW_SHA");
        ed::stopped(stop);return raw;
    }
    void verify(const std::atomic_bool* stop){
        std::size_t ordinary=0U,paired=0U,edit=0U,compared=0U;
        for(std::size_t start=0U;start<parsed_.count;start+=width){
            ed::stopped(stop);const auto c=(std::min)(width,parsed_.count-start);
            std::array<Bytes,width> scratch{};std::array<View,width> views{};std::size_t touched=0U;
            for(std::size_t i=0U;i<c;++i){
                scratch[i]=decode(start+i,touched,stop);views[i]=View(scratch[i]);
                compared=detail::add(compared,scratch[i].size(),parsed_.logical,"ED_VERIFY_EXTENT");
            }
            detail::need(touched<=2U*c,"ED_VERIFY_TOUCHED");
            const auto raw=std::span<const View>(views).first(c);
            const auto prior=pg::detail::window(raw);
            ed::stopped(stop);const auto w=detail::window(raw,work_,stop);
            detail::need(w.ordinary_payload==prior.old_payload,"ED_VERIFY_PRIOR");
            ordinary=detail::add(ordinary,w.ordinary_payload,parsed_.logical,"ED_VERIFY_PRICE");
            paired=detail::add(paired,prior.paired_payload,parsed_.logical,"ED_VERIFY_PRICE");
            edit=detail::add(edit,w.edit_payload,parsed_.logical,"ED_VERIFY_PRICE");
            for(std::size_t i=0U;i<c;++i){
                const auto a=w.partners[i];const auto index=start+i;
                const auto expected=a==no_partner?no_partner:static_cast<std::uint16_t>(start+a);
                const auto& e=parsed_.rows[index];const bool target=a!=no_partner&&a<i;
                detail::need(parsed_.partners[index]==expected&&e.stored_size==w.prices[i]&&
                             (e.kind==Kind::edit)==target,"ED_VERIFY_PLAN");
                if(target){
                    detail::need(work_.materialized_pairs<work_.planned_pairs,"ED_VERIFY_MATERIALIZE");
                    const auto selected=ed::materialize_selected(views[a],views[i],w.prices[i],w.single[i],named_pair,stop);
                    detail::accumulate(work_,selected.work,true);
                    const auto original=View(payload_).subspan(e.stored_offset,e.stored_size);
                    detail::need(selected.offered&&selected.cost==e.stored_size&&
                                 std::ranges::equal(selected.wire,original),"ED_VERIFY_SCRIPT");
                }
            }
        } // All raw window owners and pair work retired per iteration.
        detail::need(compared==parsed_.logical&&edit==payload_.size()&&work_.edges==edge_count(parsed_.count)&&
             work_.planned_pairs==parsed_.edits&&work_.materialized_pairs==parsed_.edits&&
             work_.analyses==work_.edges+work_.materialized_pairs&&
             detail::complete(parsed_.count,edit)<(std::min)(detail::complete(parsed_.count,ordinary),
             detail::complete(parsed_.count,paired)),"ED_VERIFY_COMPLETE");
        ed::stopped(stop);
    }
};
} // namespace flitzfs::clean_shift_edit_envelope
