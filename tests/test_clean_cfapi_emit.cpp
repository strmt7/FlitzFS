// Original synthetic actual Reader + range-plan + one-shot sink controls.
// No Windows callback, transport, native handle, filesystem IO, or owner data.
#include "../src/clean_cfapi_emit.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace flitz::clean_cfapi;
using cg::Byte;
using cg::Bytes;
using cg::Digest;
using cg::View;
using cg::Mut;
struct Failure { const char* phase; };
void need(bool good,const char* phase){if(!good)throw Failure{phase};}

static unsigned nibble(char c){
    if(c>='0'&&c<='9')return static_cast<unsigned>(c-'0');
    if(c>='a'&&c<='f')return 10U+static_cast<unsigned>(c-'a');
    throw Failure{"HEX"};
}
static Digest hex(std::string_view value){
    need(value.size()==64,"HEX_LENGTH");
    Digest result{};
    for(std::size_t i=0;i<32;++i)result[i]=static_cast<Byte>(16U*nibble(value[i*2])+nibble(value[i*2+1]));
    return result;
}
// Exact original synthetic G0 fixture donor, not a user data source.
static Bytes g0_bytes(){
    Bytes body(2*cg::chunk_bytes+4101,0);
    for(std::size_t i=0;i<cg::chunk_bytes;++i)body[i]=static_cast<Byte>(i%7+1);
    std::uint32_t state=0x9e3779b9U;
    for(std::size_t i=cg::chunk_bytes;i<2*cg::chunk_bytes;++i){
        state^=state<<13;state^=state>>17;state^=state<<5;
        body[i]=static_cast<Byte>(state&255U);
    }
    const std::array<Byte,5> tail{9,0,9,0,0};
    std::copy(tail.begin(),tail.end(),Mut(body).last(5).begin());
    return body;
}

struct Fixture {
    Bytes raw;
    cg::Generation generation;
    GenerationAuthority authority;
    BoundGeneration::Owner owner;
};
Fixture bind_bytes(Bytes raw,std::uint64_t number,const Digest& previous,const Digest& raw_sha,const Digest& manifest,
                   std::size_t expected_payload,const Digest& expected_payload_sha){
    auto generation=cg::build_generation(View(raw),number,previous);
    need(cg::sha256(View(raw))==raw_sha&&generation.manifest_sha==manifest&&generation.manifest.size()==416&&
         generation.payload.size()==expected_payload&&cg::sha256(View(generation.payload))==expected_payload_sha,
         "GENERATION_KAT");
    GenerationAuthority authority{number,manifest,static_cast<std::uint32_t>(raw.size())};
    auto reader=cg::Reader::open(View(generation.manifest),View(generation.payload),number,manifest,previous);
    auto owner=BoundGeneration::bind(std::move(reader),authority);
    need(owner&&owner->authority()==authority,"BOUND_AUTHORITY");
    return {std::move(raw),std::move(generation),authority,std::move(owner)};
}

struct Probe {
    explicit Probe(const Bytes& bytes) noexcept : raw(bytes) {}
    const Bytes& raw;
    std::vector<TransferRange> ranges;
    std::weak_ptr<const Bytes> last;
    TransferPayload retained;
    std::uint32_t stop_at{};
    SinkDecision decision{SinkDecision::accepted};
    bool throw_at_stop{};
    bool retain_at_stop{};
    SinkDecision operator()(TransferRange range,TransferPayload payload){
        need(payload&&payload->size()==range.length,"PAYLOAD_EXTENT");
        need(range.offset<=raw.size()&&range.length<=raw.size()-range.offset,"PAYLOAD_RANGE");
        const auto want=View(raw).subspan(range.offset,range.length);
        need(std::equal(payload->begin(),payload->end(),want.begin(),want.end()),"PAYLOAD_BYTES");
        last=payload;
        ranges.push_back(range);
        if(stop_at!=0&&ranges.size()==stop_at){
            if(retain_at_stop)retained=std::move(payload);
            if(throw_at_stop)throw std::runtime_error("synthetic unknown sink terminal");
            return decision;
        }
        return SinkDecision::accepted;
    }
};
void repeat_refused(EmitSession& session,const Request& q,const GenerationAuthority& authority,Probe& probe,
                    unsigned& repetitions){
    const auto prior=session.progress();
    const auto calls=probe.ranges.size();
    const auto owner=session.retained_unknown();
    const auto repeated=session.run(q,authority,probe);
    need(!repeated.first_attempt&&repeated.progress==prior&&session.progress()==prior&&
         probe.ranges.size()==calls&&session.retained_unknown()==owner,"REPEAT");
    ++repetitions;
}
void success(const Fixture& f,const Request& q,const std::vector<TransferRange>& expected,
             std::uint32_t extent,unsigned& successes,std::uint64_t& ranges,std::uint64_t& bytes,unsigned& repetitions){
    EmitSession session(f.owner);Probe probe{f.raw};
    const auto result=session.run(q,f.authority,probe);
    const auto& p=result.progress;
    need(result.first_attempt&&p.state==EmitState::complete&&p.plan_status==PlanStatus::ok&&
         p.sink_calls==expected.size()&&p.accepted_ranges==expected.size()&&p.planned_ranges==expected.size()&&
         p.planned_bytes==extent&&p.accepted_bytes==extent&&p.aligned_offset==expected.front().offset&&
         !p.unknown_range&&!session.retained_unknown()&&probe.last.expired()&&probe.ranges==expected,
         "SUCCESS");
    ++successes;ranges+=p.accepted_ranges;bytes+=p.accepted_bytes;
    repeat_refused(session,q,f.authority,probe,repetitions);
}
void authority_refusal(const Fixture& f,BoundGeneration::Owner owner,const Request& q,
                       const GenerationAuthority& expected,unsigned& refuses,unsigned& repetitions){
    EmitSession session(std::move(owner));Probe probe{f.raw};
    const auto result=session.run(q,expected,probe);
    const auto& p=result.progress;
    need(result.first_attempt&&p.state==EmitState::authority_refused&&!p.plan_status&&
         p.sink_calls==0&&p.accepted_bytes==0&&p.planned_ranges==0&&probe.ranges.empty()&&
         !session.retained_unknown(),"AUTHORITY_REFUSED");
    ++refuses;repeat_refused(session,q,expected,probe,repetitions);
}
void request_refusal(const Fixture& f,const Request& q,PlanStatus status,unsigned& refuses,unsigned& repetitions){
    EmitSession session(f.owner);Probe probe{f.raw};
    const auto result=session.run(q,f.authority,probe);
    const auto& p=result.progress;
    need(result.first_attempt&&p.state==EmitState::request_refused&&p.plan_status==status&&
         p.sink_calls==0&&p.accepted_bytes==0&&p.planned_ranges==0&&probe.ranges.empty()&&
         !session.retained_unknown(),"REQUEST_REFUSED");
    ++refuses;repeat_refused(session,q,f.authority,probe,repetitions);
}
void sink_case(const Fixture& f,unsigned stop,SinkDecision decision,bool throwing,bool retain,
               unsigned& known,unsigned& unknown,unsigned& repetitions){
    const Request q{135173,0,-1};
    EmitSession session(f.owner);Probe probe{f.raw};
    probe.stop_at=stop;probe.decision=decision;probe.throw_at_stop=throwing;probe.retain_at_stop=retain;
    const auto result=session.run(q,f.authority,probe);
    const auto& p=result.progress;
    need(result.first_attempt&&p.plan_status==PlanStatus::ok&&p.planned_ranges==3&&
         p.planned_bytes==135173&&p.sink_calls==stop&&p.accepted_ranges==stop-1u&&
         p.accepted_bytes==(stop-1u)*65536u&&probe.ranges.size()==stop,"PARTIAL_PROGRESS");
    if(decision==SinkDecision::refused&&!throwing){
        need(p.state==EmitState::sink_refused&&!p.unknown_range&&!session.retained_unknown()&&
             probe.last.expired()&&!probe.retained,"KNOWN_REFUSAL");++known;
    }else{
        const TransferRange range{(stop-1u)*65536u,65536u};
        auto pending=session.retained_unknown();
        need(p.state==EmitState::sink_unknown&&p.unknown_range==range&&pending&&
             pending->size()==range.length&&!probe.last.expired(),"UNKNOWN_RETENTION");
        const auto want=View(f.raw).subspan(range.offset,range.length);
        need(std::equal(pending->begin(),pending->end(),want.begin(),want.end()),"UNKNOWN_BYTES");
        if(retain)need(probe.retained==pending,"SINK_OWNED_UNKNOWN");
        ++unknown;
    }
    repeat_refused(session,q,f.authority,probe,repetitions);
}

int run(){
    const Digest zero{};
    const auto initial=g0_bytes();
    auto old=bind_bytes(initial,1,zero,
        hex("9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0"),
        hex("ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501"),65829,
        hex("a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe"));
    auto changed=initial;
    for(std::size_t i=0;i<4096;++i)changed[8192+i]=static_cast<Byte>((i*13)%251);
    auto next=bind_bytes(changed,2,old.authority.manifest_sha,
        hex("d9467d23538b7f5dfa6491692b12965edea4d0ff76414929e744cf402284aea1"),
        hex("5cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41"),66073,
        hex("af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c98"));
    need(old.raw==initial&&next.raw==changed&&old.raw!=next.raw,"GENERATION_INDEPENDENT");

    unsigned binds=0,authorities=0,requests=0,known=0,unknown=0,successes=0,repetitions=0;
    std::uint64_t ranges=0,bytes=0;
    auto bad_reader=cg::Reader::open(View(old.generation.manifest),View(old.generation.payload),1,
                                     old.authority.manifest_sha,zero);
    for(unsigned i=0;i<3;++i){
        auto bad=old.authority;
        if(i==0)++bad.generation;else if(i==1)bad.manifest_sha[0]^=1;else ++bad.logical_extent;
        bool refused=false;
        try{(void)BoundGeneration::bind(std::move(bad_reader),bad);}
        catch(const std::invalid_argument&){refused=true;}
        need(refused&&bad_reader.generation()==1,"BIND_REFUSAL_BEFORE_MOVE");++binds;
    }
    const auto rebound=BoundGeneration::bind(std::move(bad_reader),old.authority);
    need(rebound&&rebound->authority()==old.authority,"BIND_REUSE_LIVE");
    bool moved_refused=false;
    try{(void)BoundGeneration::bind(std::move(bad_reader),old.authority);}
    catch(const std::invalid_argument&){moved_refused=true;}
    need(moved_refused,"BIND_MOVED_REFUSAL");++binds;

    const std::vector<TransferRange> whole{{0,65536},{65536,65536},{131072,4101}};
    success(old,{135173,0,-1},whole,135173,successes,ranges,bytes,repetitions);
    success(next,{135173,0,135173},whole,135173,successes,ranges,bytes,repetitions);
    success(old,{135173,65535,2},{{61440,8192}},8192,successes,ranges,bytes,repetitions);
    success(next,{135173,131073,-1},{{131072,4101}},4101,successes,ranges,bytes,repetitions);
    success(next,{135173,8193,1},{{8192,4096}},4096,successes,ranges,bytes,repetitions);

    const Request q{135173,0,-1};
    auto wrong=old.authority;++wrong.generation;
    authority_refusal(old,old.owner,q,wrong,authorities,repetitions);
    wrong=old.authority;wrong.manifest_sha[0]^=1;
    authority_refusal(old,old.owner,q,wrong,authorities,repetitions);
    wrong=old.authority;++wrong.logical_extent;
    authority_refusal(old,old.owner,q,wrong,authorities,repetitions);
    authority_refusal(old,{},q,old.authority,authorities,repetitions);
    authority_refusal(old,old.owner,{135174,0,-1},old.authority,authorities,repetitions);

    request_refusal(old,{135173,-1,1},PlanStatus::invalid_required_offset,requests,repetitions);
    request_refusal(old,{135173,135173,-1},PlanStatus::invalid_required_offset,requests,repetitions);
    request_refusal(old,{135173,0,0},PlanStatus::invalid_required_length,requests,repetitions);
    request_refusal(old,{135173,0,-2},PlanStatus::invalid_required_length,requests,repetitions);
    request_refusal(old,{135173,135172,2},PlanStatus::required_overrun,requests,repetitions);
    request_refusal(old,{135173,0,(std::numeric_limits<std::int64_t>::max)()},PlanStatus::required_overrun,requests,repetitions);
    const Bytes empty{};
    auto eg=cg::build_generation(View(empty),1,zero);
    const GenerationAuthority ea{1,eg.manifest_sha,0};
    auto er=cg::Reader::open(View(eg.manifest),View(eg.payload),1,eg.manifest_sha,zero);
    Fixture ef{empty,std::move(eg),ea,BoundGeneration::bind(std::move(er),ea)};
    request_refusal(ef,{0,0,-1},PlanStatus::invalid_logical_extent,requests,repetitions);

    sink_case(next,1,SinkDecision::refused,false,false,known,unknown,repetitions);
    sink_case(next,2,SinkDecision::refused,false,false,known,unknown,repetitions);
    sink_case(next,1,SinkDecision::unknown,false,false,known,unknown,repetitions);
    sink_case(next,2,SinkDecision::unknown,false,true,known,unknown,repetitions);
    sink_case(next,2,static_cast<SinkDecision>(255),false,false,known,unknown,repetitions);
    sink_case(next,2,SinkDecision::accepted,true,true,known,unknown,repetitions);

    // Independent owning sink copy remains valid after the synthetic session
    // object goes out of scope. This is memory ownership only, not a transport
    // retirement proof; a real unknown session must itself remain retained.
    TransferPayload owned;
    {
        EmitSession session(old.owner);
        auto sink=[&](TransferRange range,TransferPayload payload){
            need(range==TransferRange{0,65536},"OWNED_RANGE");owned=std::move(payload);return SinkDecision::unknown;
        };
        const auto result=session.run(q,old.authority,sink);
        need(result.progress.state==EmitState::sink_unknown&&session.retained_unknown()==owned,"OWNED_HANDOFF");
    }
    need(owned&&owned->size()==65536&&std::equal(owned->begin(),owned->end(),old.raw.begin()),"OWNED_RETAINED");
    owned.reset();
    need(successes==5&&ranges==9&&bytes==286735&&binds==4&&authorities==5&&requests==7&&
         known==2&&unknown==4&&repetitions==23,"TOTAL");
    std::printf("FLITZ_CLEAN_CFAPI_EMIT_R1 PASS success=%u ranges=%llu bytes=%llu bind_refused=%u authority_refused=%u request_refused=%u sink_refused=%u sink_unknown=%u repeat_refused=%u owned_unknown=1 native=0 callback=0 durability=0\n",
        successes,static_cast<unsigned long long>(ranges),static_cast<unsigned long long>(bytes),
        binds,authorities,requests,known,unknown,repetitions);
    return 0;
}
} // namespace

int main(){
    try{return run();}
    catch(const Failure& failure){std::printf("FLITZ_CLEAN_CFAPI_EMIT_R1 HOLD phase=%s\n",failure.phase);return 1;}
    catch(...){std::puts("FLITZ_CLEAN_CFAPI_EMIT_R1 HOLD phase=UNEXPECTED");return 1;}
}
