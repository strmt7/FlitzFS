// Original complete FLTZED01 synthetic source controls.
// Fixed ten input identities, old strongest prior preserved, no corpus/product.
#include "clean_shift_edit_envelope.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <initializer_list>
#include <stdexcept>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace env=flitzfs::clean_shift_edit_envelope;
namespace cg=flitzfs::clean_generation;
namespace pg=flitzfs::clean_pair_residual_research;
namespace ed=flitzfs::clean_shift_edit_research;
using env::Byte;using env::Bytes;using env::View;using env::Mut;using env::Digest;
using env::Packet;using env::Selection;
constexpr auto N=cg::chunk_bytes;
constexpr auto H=cg::manifest_header;
constexpr auto R=cg::entry_bytes;
constexpr Digest previous{};
struct Identity{std::string_view name;std::size_t logical,chunks,edges;std::string_view sha;};
constexpr std::array<Identity,10U> identities{{
    {"empty",0U,0U,0U,"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
    {"single",65536U,1U,0U,"599cebb8e4bf0d75553da8836bba78f7cec1b22b429ffa5dd3dbbb31e74d2b03"},
    {"shifted-pair",131072U,2U,1U,"b9a3af3b0b613d3b7c6a3db0eea21ca1582c347bf56021a8b4eae70bd190971d"},
    {"insert-delete-pair",131072U,2U,1U,"806344c39ee9cb8727e6525c917b2fdf0eed7ed8f657e087d15c4268a8d7155d"},
    {"unequal-tail",69637U,2U,1U,"f2af875ae6410d99f1478ddf7b83fb5c60c99f7cf722b15f94c31fe2a6631fb5"},
    {"zeros-pair",131072U,2U,1U,"fa43239bcee7b97ca62f007cc68487560a39e19f74f3dde7486db3f98df8e471"},
    {"unrelated-pair",131072U,2U,1U,"df7ddace87658d46bd80443d3a23e34c3c4fb83641936920a02583d0148476d7"},
    {"sparse-competition",131072U,2U,1U,"d7591c19d923a67e1be41b2830e21a383746ad9e0349b78ee8c25bd170d21ae2"},
    {"physical-permutation",262144U,4U,6U,"bd241b8fdfca68815f598889a2adf52735dd9da5be9292800f2b417ee74bcea9"},
    {"overcap12",786432U,12U,34U,"599c1bb5ffd4b87229a81958f33f1060821cd01cd7aa7ccafa0d862f4522f3f6"}
}};
constexpr std::string_view zero_manifest="464c545a454430310100000080000000010000000000000000000200000000000200000060000000950000000000000000000000000000000000000000000000000000000000000000000000000000006769d52e956d19a00a03387a44e0416dc61a2147cc854b279a62bcc962be629b0800000002000000000000000000000000000000000000000000010001000000000000000000000090000000ffffffffde2f256064a0af797747c2b97505dc0b9f3df0de4f489eac731c23ae9ca9cc31930ef63d057d932106e5214cd1f0cf3c461ae2ca20c33d9542b56ebf69e9bdfc0000010000000000000001000200000090000000000000000500000000000000de2f256064a0af797747c2b97505dc0b9f3df0de4f489eac731c23ae9ca9cc31c7b0e575a8a36c30e7790a54f99f99bde9022993241fe5b9ad86fd5fa1939d1d";
constexpr std::string_view zero_payload="46434746524d30310000010010000800001000000100000000100000010000000010000001000000001000000100000000100000010000000010000001000000001000000100000000100000010000000010000001000000001000000100000000100000010000000010000001000000001000000100000000100000010000000010000001000000001000000100000001ffff0000";
constexpr std::string_view zero_manifest_sha="d3419b3521d41d8435adfe21dd0e2b7ae6a6184c698441730b9abe273bfeec16";
constexpr std::string_view zero_payload_sha="6769d52e956d19a00a03387a44e0416dc61a2147cc854b279a62bcc962be629b";
// Finite failure-only synthetic diagnostics, no input/body/path emission.
std::size_t fixture_phase=0U,refusal_ordinal=0U;
void check(bool good,const char* why,const std::source_location at=std::source_location::current()){
    if(!good){
        std::cerr<<"ED_ENVELOPE_FIXTURE_HOLD phase="<<fixture_phase<<" refusal="<<refusal_ordinal
                 <<" check_line="<<at.line()<<"\n";
        throw std::runtime_error(why);
    }
}
std::string hex(const Digest& digest){
    constexpr std::string_view alphabet="0123456789abcdef";
    std::string out;out.reserve(64U);
    for(Byte b:digest){out.push_back(alphabet[static_cast<std::size_t>(b>>4U)]);out.push_back(alphabet[static_cast<std::size_t>(b&15U)]);}
    return out;
}
unsigned nibble(char c){check((c>='0'&&c<='9')||(c>='a'&&c<='f'),"hex digit");
    return c<='9'?static_cast<unsigned>(c-'0'):10U+static_cast<unsigned>(c-'a');}
Bytes unhex(std::string_view s){
    check(s.size()%2U==0U,"hex shape");Bytes out(s.size()/2U);
    for(std::size_t i=0U;i<out.size();++i)out[i]=static_cast<Byte>(16U*nibble(s[2U*i])+nibble(s[2U*i+1U]));
    return out;
}
Bytes rng(std::uint32_t x){
    Bytes out(N);for(auto& b:out){x^=x<<13U;x^=x>>17U;x^=x<<5U;b=static_cast<Byte>(x&255U);}return out;
}
Bytes join(std::initializer_list<View> parts){
    std::size_t size=0U;for(auto p:parts)size+=p.size();Bytes out;out.reserve(size);
    for(auto p:parts)out.insert(out.end(),p.begin(),p.end());
    return out;
}
std::vector<Bytes> fixtures(){
    const auto a=rng(0xe4c01235U),q=rng(0x10db9237U);const Bytes z(N,0U);
    const Bytes prefix{251U,252U,253U},insertion{17U,29U,71U,131U,197U,211U,239U},
                last{244U,245U,246U,247U,248U},qtail{11U,23U,37U,43U,59U};
    const View va(a),vq(q);
    const auto shift=join({prefix,va.first(N-3U)}),
               insert=join({va.first(20000U),insertion,va.subspan(20012U),last}),
               qshift=join({vq.subspan(5U),qtail});
    auto sparse=a;
    for(std::size_t i=0U;i<16U;++i){const auto j=(13U+211U*i)%N;sparse[j]=static_cast<Byte>(sparse[j]^static_cast<Byte>(i+1U));}
    check(shift.size()==N&&insert.size()==N&&qshift.size()==N,"fixture shape");
    std::vector<Bytes> out;out.reserve(10U);
    out.emplace_back();out.push_back(a);out.push_back(join({va,shift}));out.push_back(join({va,insert}));
    out.push_back(join({va,va.subspan(27123U,4101U)}));out.push_back(join({z,z}));
    out.push_back(join({va,vq}));out.push_back(join({va,sparse}));
    out.push_back(join({va,vq,shift,qshift}));out.emplace_back(12U*N,0U);return out;
}
void identity(const std::vector<Bytes>& rows){
    check(rows.size()==identities.size(),"fixture roster");std::size_t total=0U;
    for(std::size_t i=0U;i<rows.size();++i){
        const auto& k=identities[i];const auto b=View(rows[i]);
        check(b.size()==k.logical&&cg::chunk_count(b.size())==k.chunks&&
              env::edge_count(k.chunks)==k.edges&&hex(cg::sha256(b))==k.sha,"frozen source");
        total+=b.size();
    }
    check(total==1839109U,"frozen total");
}
template<class T>std::size_t complete(const T& p){return p.manifest.size()+p.payload.size()+32U;}
template<class T>bool same(const Packet& x,const T& y){
    return x.manifest==y.manifest&&x.payload==y.payload&&x.manifest_sha==y.manifest_sha;
}
struct RangeStats{std::size_t full{},cross{},zero{},compared{},max_edit_records{};};
template<class Read>void ranges(View source,Read read,RangeStats& stats){
    const auto count=cg::chunk_count(source.size());
    auto one=[&](std::size_t at,std::size_t n){
        auto r=read(at,n);check(std::ranges::equal(r,source.subspan(at,n)),"range exact");stats.compared+=n;
    };
    for(std::size_t i=0U;i<count;++i){
        const auto at=i*N,n=(std::min)(N,source.size()-at);one(at,n);++stats.full;
    }
    for(std::size_t i=1U;i<count;++i){
        const auto at=i*N,left=(std::min)(std::size_t{4096U},at),
            right=(std::min)(std::size_t{4096U},source.size()-at);
        one(at-left,left+right);++stats.cross;
    }
    one(source.size(),0U);++stats.zero;
}
struct Stats{
    std::size_t offered{},kept{},capped{},edges{},admitted{},pairs{},materialized{},analyses{};
    RangeStats ranges{};
};
void one_row(const Bytes& raw,std::size_t ordinal,Stats& stats,Packet& zeros,Packet& permutation){
    const View source(raw);const auto& k=identities[ordinal];
    // Independent actual incumbent observation: retained CG/PG packet must be
    // byte-identical to these separately produced exact old-format bodies.
    const auto independent=cg::build_generation(source,1U,previous);
    const auto paired=pg::offer(source,1U,previous);
    const auto result=env::offer(source,1U,previous);
    check(result.independent_complete==complete(independent)&&paired.incumbent_complete==complete(independent)&&
          result.paired_complete==paired.paired_complete&&
          result.prior_complete==(std::min)(result.independent_complete,result.paired_complete),"old exact complete");
    check((paired.paired_complete<paired.incumbent_complete)==paired.selected.has_value(),"old strict");
    if(paired.selected)check(complete(*paired.selected)==paired.paired_complete,"old exact body price");
    if(k.edges>env::max_edges){
        check(!result.edit_complete.has_value()&&result.work==env::Work{}&&result.selection!=Selection::edit,"preflight cap");
        ++stats.capped;
    }else{
        check(result.edit_complete.has_value()&&result.work.edges==k.edges&&result.work.analyses==result.work.edges+result.work.materialized_pairs&&
              result.work.planned_pairs<=result.work.admitted_edges&&result.work.admitted_edges<=result.work.edges&&
              result.work.analyses<=env::max_analyses&&
              (*result.edit_complete<result.prior_complete)==(result.selection==Selection::edit),"strict complete selection");
    }
    stats.edges+=result.work.edges;stats.admitted+=result.work.admitted_edges;
    stats.pairs+=result.work.planned_pairs;stats.materialized+=result.work.materialized_pairs;stats.analyses+=result.work.analyses;
    const auto& chosen=result.chosen;
    check(cg::sha256(View(chosen.manifest))==chosen.manifest_sha&&cg::sha256(View(chosen.payload))==cg::digest_at(View(chosen.manifest),80U),"selected identity");
    if(result.selection==Selection::edit){
        check(result.edit_complete&&complete(chosen)==*result.edit_complete&&complete(chosen)<result.prior_complete&&
              result.work.materialized_pairs==result.work.planned_pairs&&result.work.materialized_pairs>0U,"edit winner");
        auto copied=chosen;
        auto reader=env::Reader::open(View(copied.manifest),View(copied.payload),1U,chosen.manifest_sha,previous);
        std::fill(copied.manifest.begin(),copied.manifest.end(),0U);std::fill(copied.payload.begin(),copied.payload.end(),0U);
        check(reader.size()==source.size()&&reader.records()==k.chunks&&reader.generation()==1U&&
              reader.manifest_sha()==chosen.manifest_sha&&reader.admission_work()==result.work,"private canonical admission");
        ranges(source,[&](std::size_t at,std::size_t n){
            auto r=reader.read(at,n);check(r.stored_records<=4U,"stored records");
            stats.ranges.max_edit_records=(std::max)(stats.ranges.max_edit_records,r.stored_records);
            return std::move(r.bytes);
        },stats.ranges);
        ++stats.offered;
    }else{
        check(result.work.materialized_pairs==0U&&complete(chosen)==result.prior_complete,"keep prior");
        if(paired.selected){
            check(result.selection==Selection::paired&&same(chosen,*paired.selected),"exact old paired keep");
            auto reader=pg::Reader::open(View(chosen.manifest),View(chosen.payload),1U,chosen.manifest_sha,previous);
            ranges(source,[&](std::size_t at,std::size_t n){auto r=reader.read(at,n);return std::move(r.bytes);},stats.ranges);
        }else{
            check(result.selection==Selection::independent&&same(chosen,independent),"exact old independent keep");
            auto reader=cg::Reader::open(View(chosen.manifest),View(chosen.payload),1U,chosen.manifest_sha,previous);
            ranges(source,[&](std::size_t at,std::size_t n){return reader.read(at,n);},stats.ranges);
        }
        ++stats.kept;
    }
    // Static directed guarantees: these two-chunk scripts cost <=28, below
    // the full-chunk FRAMED minimum144; unequal-tail PG cannot pair.
    if(ordinal>=2U&&ordinal<=5U)check(result.selection==Selection::edit,"directed strict edit");
    if(ordinal==0U||ordinal==1U||ordinal==6U||ordinal==9U)check(result.selection!=Selection::edit,"directed exact keep");
    if(ordinal==5U){
        check(result.independent_complete==640U&&result.paired_complete==640U&&result.edit_complete==501U&&
              chosen.manifest==unhex(zero_manifest)&&chosen.payload==unhex(zero_payload)&&hex(chosen.manifest_sha)==zero_manifest_sha&&
              hex(cg::sha256(View(chosen.payload)))==zero_payload_sha,"independent zero complete KAT");
        zeros=chosen;
    }
    if(ordinal==8U){
        check(result.selection==Selection::edit&&result.work.planned_pairs==2U&&result.work.admitted_edges==2U,"cross-pair exact plan");
        const auto m=View(chosen.manifest);
        check(cg::get(m,H+28U,4U)==env::no_base&&cg::get(m,H+R+28U,4U)==env::no_base&&
              cg::get(m,H+2U*R+28U,4U)==0U&&cg::get(m,H+3U*R+28U,4U)==1U,"cross-pair base map");
        auto off=[&](std::size_t i){return cg::get(m,H+i*R+16U,8U);};
        auto len=[&](std::size_t i){return cg::get(m,H+i*R+24U,4U);};
        check(off(0U)==0U&&off(2U)==len(0U)&&off(1U)==off(2U)+len(2U)&&
              off(3U)==off(1U)+len(1U)&&off(3U)+len(3U)==chosen.payload.size(),"cross-pair physical order");
        permutation=chosen;
    }
    std::cout<<"ED_ENVELOPE_ROW ordinal="<<ordinal<<" logical="<<source.size()<<" cg="<<result.independent_complete
             <<" pg="<<result.paired_complete<<" ed="<<result.edit_complete.value_or(0U)
             <<" chosen="<<static_cast<unsigned>(result.selection)<<" edges="<<result.work.edges
             <<" admitted="<<result.work.admitted_edges<<" pairs="<<result.work.planned_pairs
             <<" materialized="<<result.work.materialized_pairs<<" analyses="<<result.work.analyses<<"\n";
}
void manifest_repeat(Packet& p){p.manifest_sha=cg::sha256(View(p.manifest));}
void payload_repeat(Packet& p){
    cg::put(Mut(p.manifest),40U,8U,p.payload.size());
    cg::put_digest(Mut(p.manifest),80U,cg::sha256(View(p.payload)));manifest_repeat(p);
}
void row_digest(Packet& p,std::size_t row){
    const auto m=View(p.manifest);const auto at=H+row*R,
        off=static_cast<std::size_t>(cg::get(m,at+16U,8U)),len=static_cast<std::size_t>(cg::get(m,at+24U,4U));
    check(off<=p.payload.size()&&len<=p.payload.size()-off,"directed row geometry");
    cg::put_digest(Mut(p.manifest),at+64U,cg::sha256(View(p.payload).subspan(off,len)));payload_repeat(p);
}
template<class F>void deny(F fn,std::string_view why,std::size_t& count){
    refusal_ordinal=count+1U;bool caught=false;try{fn();}catch(const std::invalid_argument& e){caught=true;check(e.what()==why,"exact envelope refusal");}
    check(caught,"missing envelope refusal");++count;
}
template<class F>void deny_edit(F fn,ed::Fault why,std::size_t& count){
    refusal_ordinal=count+1U;bool caught=false;try{fn();}catch(const ed::Refusal& e){caught=true;check(e.why()==why,"exact edit refusal");}
    check(caught,"missing edit refusal");++count;
}
void reject(const Packet& p,std::string_view why,std::size_t& count){
    deny([&]{(void)env::Reader::open(View(p.manifest),View(p.payload),1U,p.manifest_sha,previous);},why,count);
}
void reject_edit(const Packet& p,ed::Fault why,std::size_t& count){
    deny_edit([&]{(void)env::Reader::open(View(p.manifest),View(p.payload),1U,p.manifest_sha,previous);},why,count);
}
void controls(const std::vector<Bytes>& rows,const Packet& zero,const Packet& permutation,std::size_t& denied){
    check(!zero.manifest.empty()&&!permutation.manifest.empty(),"directed packets");
    auto reader=env::Reader::open(View(zero.manifest),View(zero.payload),1U,zero.manifest_sha,previous);
    auto moved=std::move(reader);
    deny([&]{(void)reader.read(0U,1U);},"ED_READ_RANGE",denied);
    deny([&]{(void)moved.read(2U*N,1U);},"ED_READ_RANGE",denied);
    deny([&]{(void)moved.read(0U,N+1U);},"ED_READ_RANGE",denied);
    check(moved.read(N-3U,8U).bytes==Bytes(8U,0U),"move survivor");
    auto wrong=zero.manifest_sha;wrong[0]=static_cast<Byte>(wrong[0]^1U);
    deny([&]{(void)env::Reader::open(zero.manifest,zero.payload,1U,wrong,previous);},"ED_EXPECTED",denied);
    deny([&]{(void)env::Reader::open(zero.manifest,zero.payload,2U,zero.manifest_sha,previous);},"ED_EXPECTED",denied);
    deny([&]{(void)env::Reader::open(zero.manifest,zero.payload,1U,zero.manifest_sha,wrong);},"ED_EXPECTED",denied);
    deny([&]{(void)env::Reader::open(View(zero.manifest).first(127U),zero.payload,1U,wrong,previous);},"ED_OPEN_EXTENT",denied);
    struct Field{std::size_t at,n;std::uint64_t value;std::string_view why;};
    constexpr std::array<Field,24U> fields{{
        {0U,1U,0U,"ED_HEADER"},{8U,4U,2U,"ED_HEADER"},{12U,4U,129U,"ED_HEADER"},
        {16U,8U,2U,"ED_HEADER"},{24U,8U,env::max_logical+1U,"ED_LOGICAL_CAP"},
        {32U,4U,3U,"ED_TABLE"},{36U,4U,95U,"ED_TABLE"},{40U,8U,150U,"ED_TABLE"},
        {48U,1U,1U,"ED_HEADER"},{112U,4U,7U,"ED_HEADER"},{116U,4U,1U,"ED_HEADER"},
        {120U,1U,1U,"ED_HEADER"},{H,8U,1U,"ED_ROW"},{H+8U,4U,65535U,"ED_ROW"},
        {H+12U,4U,3U,"ED_ROW"},{H+16U,8U,1U,"ED_PHYSICAL_ORDER"},
        {H+24U,4U,0U,"ED_ROW"},{H+24U,4U,65537U,"ED_ROW"},
        {H+28U,4U,0U,"ED_BASE_SENTINEL"},{H+R+28U,4U,1U,"ED_BASE_SCOPE"},
        {H+R+28U,4U,env::no_base,"ED_BASE_SCOPE"},{H+R+24U,4U,4U,"ED_BASE_SCOPE"},
        {H+R+12U,4U,0U,"ED_ROW"},{H+R+16U,8U,0U,"ED_PHYSICAL_ORDER"}
    }};
    for(const auto& f:fields){auto p=zero;cg::put(Mut(p.manifest),f.at,f.n,f.value);manifest_repeat(p);reject(p,f.why,denied);}
    for(const auto& f:std::array<std::pair<std::size_t,std::string_view>,3U>{{
        {80U,"ED_TABLE"},{H+R+64U,"ED_STORED_SHA"},{H+R+32U,"ED_RAW_SHA"}}}){
        auto p=zero;p.manifest[f.first]=static_cast<Byte>(p.manifest[f.first]^1U);manifest_repeat(p);reject(p,f.second,denied);
    }
    {auto p=zero;p.payload[144U]=2U;row_digest(p,1U);reject_edit(p,ed::Fault::token_kind,denied);}
    {auto p=zero;p.payload[147U]=1U;row_digest(p,1U);reject_edit(p,ed::Fault::copy_base,denied);}
    {auto p=zero;p.payload[145U]=254U;row_digest(p,1U);reject_edit(p,ed::Fault::decode_end,denied);}
    {auto p=zero;p.payload.push_back(0U);payload_repeat(p);reject(p,"ED_PHYSICAL_TAIL",denied);}
    // The target may be short and have many equal longest offsets. With all
    // zeros, unique separator/end order places nearest base at offset61435.
    // Offset0 reconstructs the same 4101 zeros but is not the canonical wire.
    {
        auto p=zero;const Bytes tail(4101U,0U);
        cg::put(Mut(p.manifest),24U,8U,N+tail.size());cg::put(Mut(p.manifest),H+R+8U,4U,tail.size());
        cg::put_digest(Mut(p.manifest),H+R+32U,cg::sha256(View(tail)));
        p.payload[145U]=4U;p.payload[146U]=16U;p.payload[147U]=0U;p.payload[148U]=0U;
        row_digest(p,1U);reject(p,"ED_VERIFY_SCRIPT",denied);
    }
    // Duplicate base and base-as-target are both independently refused.
    {auto p=permutation;cg::put(Mut(p.manifest),H+3U*R+28U,4U,0U);manifest_repeat(p);reject(p,"ED_BASE_IDENTITY",denied);}
    {auto p=permutation;cg::put(Mut(p.manifest),H+3U*R+28U,4U,2U);manifest_repeat(p);reject(p,"ED_BASE_IDENTITY",denied);}
    const auto independent=cg::build_generation(View(rows[5U]),1U,previous);
    deny([&]{(void)env::Reader::open(independent.manifest,independent.payload,1U,independent.manifest_sha,previous);},"ED_HEADER",denied);
    const auto twice=join({rows[1U],rows[1U]});const auto old_pair=pg::offer(View(twice),1U,previous);
    check(old_pair.selected.has_value(),"old paired control");
    deny([&]{(void)env::Reader::open(old_pair.selected->manifest,old_pair.selected->payload,1U,old_pair.selected->manifest_sha,previous);},"ED_HEADER",denied);
    deny([&]{(void)cg::Reader::open(zero.manifest,zero.payload,1U,zero.manifest_sha,previous);},"CG_HEADER",denied);
    deny([&]{(void)pg::Reader::open(zero.manifest,zero.payload,1U,zero.manifest_sha,previous);},"PG_HEADER",denied);
    {Packet p{independent.manifest,independent.payload,independent.manifest_sha};
        std::copy(env::magic.begin(),env::magic.end(),p.manifest.begin());
        cg::put(Mut(p.manifest),112U,4U,env::width);cg::put(Mut(p.manifest),116U,4U,2U);
        cg::put(Mut(p.manifest),H+28U,4U,env::no_base);cg::put(Mut(p.manifest),H+R+28U,4U,env::no_base);
        manifest_repeat(p);reject(p,"ED_NO_EDIT",denied);}
    const std::atomic_bool stop{true};
    deny_edit([&]{(void)env::offer(View(rows[5U]),1U,previous,&stop);},ed::Fault::cancelled,denied);
    deny_edit([&]{(void)env::Reader::open(zero.manifest,zero.payload,1U,zero.manifest_sha,previous,&stop);},ed::Fault::cancelled,denied);
    deny_edit([&]{(void)moved.read(0U,1U,&stop);},ed::Fault::cancelled,denied);
    deny([&]{(void)env::offer(View(rows[5U]),0U,previous);},"ED_CHAIN",denied);
    deny([&]{(void)env::edge_count(cg::max_chunks+1U);},"ED_EDGE_COUNT",denied);
}
void generation_two(const Bytes& raw,const Packet& zero){
    const auto p=env::offer(View(raw),2U,zero.manifest_sha);
    check(p.selection==Selection::edit&&p.chosen.payload==zero.payload&&p.chosen.manifest!=zero.manifest,"generation two exact");
    auto reader=env::Reader::open(p.chosen.manifest,p.chosen.payload,2U,p.chosen.manifest_sha,zero.manifest_sha);
    check(reader.generation()==2U&&reader.read(N,17U).bytes==Bytes(17U,0U),"generation two reader");
}
} // namespace
int main(){
    try{
        const auto rows=fixtures();identity(rows);
        check(env::edge_count(8U)==28U&&env::edge_count(10U)==29U&&env::edge_count(11U)==31U&&
              env::edge_count(12U)==34U&&env::edge_count(256U)==896U,"edge geometry");
        Packet zeros,permutation;Stats stats{};
        for(std::size_t i=0U;i<rows.size();++i){fixture_phase=i+1U;one_row(rows[i],i,stats,zeros,permutation);}
        fixture_phase=11U;std::size_t denied=0U;controls(rows,zeros,permutation,denied);
        fixture_phase=12U;refusal_ordinal=0U;generation_two(rows[5U],zeros);identity(rows);
        check(stats.offered+stats.kept==10U&&stats.offered>=5U&&stats.kept>=4U&&stats.capped==1U&&stats.edges==12U&&
              stats.analyses==stats.edges+stats.materialized&&stats.ranges.full==29U&&stats.ranges.cross==20U&&
              stats.ranges.zero==10U&&stats.ranges.compared==2002949U&&stats.ranges.max_edit_records<=4U&&denied==51U,"typed roster");
        std::cout<<"ED_ENVELOPE_OK cases=10 identity_pre_post=10 offered="<<stats.offered<<" kept="<<stats.kept
                 <<" capped="<<stats.capped<<" edges="<<stats.edges<<" admitted="<<stats.admitted<<" planned_pairs="<<stats.pairs
                 <<" materialized="<<stats.materialized<<" analyses="<<stats.analyses<<" full="<<stats.ranges.full
                 <<" cross="<<stats.ranges.cross<<" zero="<<stats.ranges.zero<<" compared="<<stats.ranges.compared
                 <<" max_edit_records="<<stats.ranges.max_edit_records<<" refused="<<denied<<" generations=2 named_pair="<<env::named_pair
                 <<" prior_exact=YES corpus=NO product=NO native=NO\n";
        return 0;
    }catch(const ed::Refusal& e){std::cerr<<"ED_ENVELOPE_HOLD edit_fault="<<static_cast<unsigned>(e.why())<<"\n";return 78;}
    catch(const std::exception&){std::cerr<<"ED_ENVELOPE_HOLD\n";return 78;}
}
