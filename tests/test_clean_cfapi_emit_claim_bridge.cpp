// Original synthetic controls of the exact production Reader/claim bridge.
// No Windows callbacks, filesystem, native action or owner data in this test.
#include "../src/clean_cfapi_emit_claim_bridge.hpp"
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace {
using namespace flitz::clean_cfapi;
using cg::Byte;
using cg::Bytes;
using cg::Digest;
using cg::View;
struct Failure { const char* phase; };
void need(bool good,const char* phase){if(!good)throw Failure{phase};}

Byte expected_byte(std::uint32_t at) noexcept {
    return static_cast<Byte>(((at % 113u) * 37u + (at / 113u) % 29u) & 255u);
}
struct Fixture {
    LedgerAuthority authority;
    BoundGeneration::Owner generation;
};
Fixture make_fixture(std::uint32_t size) {
    Bytes raw(size);
    for(std::uint32_t i=0;i<size;++i)raw[i]=expected_byte(i);
    const Digest previous{};
    auto generation=cg::build_generation(View(raw),1,previous);
    auto reader=cg::Reader::open(View(generation.manifest),View(generation.payload),
                                 1,generation.manifest_sha,previous);
    LedgerAuthority authority{};
    authority.epoch=1;authority.connection[0]=1;authority.volume_serial=7;
    authority.root_file_id=11;authority.placeholder_file_id=22;
    authority.placeholder_identity_sha=cg::sha256(View(raw));
    authority.generation=1;authority.manifest_sha=generation.manifest_sha;
    authority.logical_extent=size;
    const GenerationAuthority expected{1,generation.manifest_sha,size};
    auto owner=BoundGeneration::bind(std::move(reader),expected);
    need(owner&&owner->authority()==expected,"BOUND_GENERATION");
    return {authority,std::move(owner)};
}
LedgerRequestKey key(std::uint8_t identifier){
    LedgerRequestKey result{};
    result.transfer[0]=7;result.request[0]=identifier;
    return result;
}
struct Positive {
    std::vector<TransferRange> ranges;
    std::weak_ptr<const Bytes> last;
    DirectClaimResult operator()(TransferRange range,TransferPayload payload){
        need(payload&&payload->size()==range.length,"PAYLOAD_SIZE");
        for(std::uint32_t i=0;i<range.length;++i)
            need((*payload)[i]==expected_byte(range.offset+i),"PAYLOAD_BYTE");
        ranges.push_back(range);last=payload;
        return DirectClaimResult::positive;
    }
};
auto live=[]() noexcept {return true;};
auto expired=[]() noexcept {return false;};
LedgerClaim next_ready(EmitClaimBridge& bridge,const LedgerAuthority& authority,
                       const LedgerRequestKey& request){
    auto next=bridge.next(authority,request);
    need(next.kind==ClaimNextKind::ready,"READY");
    return next.claim;
}
void retire(EmitClaimBridge& bridge){
    need(!bridge.retire_payloads(true,true),"EARLY_RETIRE");
    need(bridge.fence_disconnect(),"DISCONNECT_FENCE");
    need(!bridge.retire_payloads(false,true)&&!bridge.retire_payloads(true,false),"QUIET_REFUSAL");
    need(bridge.retire_payloads(true,true),"KNOWN_RETIRE");
    need(!bridge.retire_payloads(true,true),"SECOND_RETIRE");
    auto observation=bridge.observe();
    need(observation.released&&observation.retained==0&&observation.retained_bytes==0&&
         !observation.fatal,"RETIRE_OBSERVATION");
}
void full_and_eof(){
    const auto f=make_fixture(135173);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(1);
    need(bridge.admit(f.authority,request,{135173,0,-1},LedgerFetch::normal),"ADMIT_FULL");
    Positive sink{};
    const std::array<TransferRange,3> expected{{{0,65536},{65536,65536},{131072,4101}}};
    for(std::size_t i=0;i<expected.size();++i){
        const auto claim=next_ready(bridge,f.authority,request);
        need(claim.token==i+1&&claim.range==expected[i],"FULL_CLAIM");
        auto result=bridge.emit(f.authority,request,claim,sink,live);
        need(result.kind==ClaimEmitKind::positive&&result.credited_bytes==claim.range.length,"FULL_EMIT");
    }
    need(bridge.next(f.authority,request).kind==ClaimNextKind::terminal,"FULL_TERMINAL");
    auto observation=bridge.observe();
    need(observation.ledger.claims_issued==3&&observation.retained==3&&observation.known_positive==3&&
         observation.retained_bytes==135173&&observation.uncertain==0&&!sink.last.expired(),"FULL_RETAIN");
    need(sink.ranges.size()==expected.size(),"FULL_RANGES");
    retire(bridge);need(sink.last.expired(),"FULL_OWNER_RELEASE");
}
void partial_and_stale(){
    const auto f=make_fixture(135173);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(2);
    need(bridge.admit(f.authority,request,{135173,0,135173},LedgerFetch::normal),"PARTIAL_ADMIT");
    const auto stale=next_ready(bridge,f.authority,request);
    need(bridge.cancel(f.authority,request,4096,4096,LedgerCancel::io_aborted),"PARTIAL_CANCEL");
    Positive sink{};
    need(bridge.emit(f.authority,request,stale,sink,live).kind==ClaimEmitKind::stale_discarded&&
         sink.ranges.empty(),"STALE_NO_CALL");
    const std::array<TransferRange,3> remainder{{{0,4096},{8192,65536},{73728,61445}}};
    for(std::size_t i=0;i<remainder.size();++i){
        const auto claim=next_ready(bridge,f.authority,request);
        need(claim.token==i+2&&claim.range==remainder[i],"PARTIAL_REMAINING");
        need(bridge.emit(f.authority,request,claim,sink,live).kind==ClaimEmitKind::positive,"PARTIAL_EMIT");
    }
    need(bridge.next(f.authority,request).kind==ClaimNextKind::terminal,"PARTIAL_TERMINAL");
    auto observation=bridge.observe();
    need(observation.ledger.claims_issued==4&&observation.known_positive==3&&
         observation.retained_bytes==135173u-4096u,"PARTIAL_COUNT");
    retire(bridge);
}
void eof_cancel_sentinel(){
    // The bridge uses the same admitted original request authority and raw
    // sentinel; no fabricated native receipt or platform callback.
    constexpr std::uint32_t logical=8193;
    constexpr std::int64_t start=4096;
    const auto f=make_fixture(logical);
    const auto request=key(31);
    constexpr auto none=LedgerCancel::unspecified;
    {
        EmitClaimBridge bridge(f.authority,f.generation);
        need(bridge.admit(f.authority,request,{logical,start,-1},LedgerFetch::normal),
             "EOF_CANCEL_BRIDGE_READY_ADMIT");
        need(bridge.cancel(f.authority,request,start,-1,none)&&
             bridge.cancel(f.authority,request,start,-1,none)&&
             bridge.next(f.authority,request).kind==ClaimNextKind::terminal,
             "EOF_CANCEL_BRIDGE_READY_TERMINAL");
        const auto state=bridge.observe();
        need(!state.fatal&&state.retained==0&&state.ledger.claims_issued==0&&
             state.ledger.cancel_changes==1&&state.ledger.outstanding_owners==0,
             "EOF_CANCEL_BRIDGE_READY_NO_CALL");
        retire(bridge);
    }
    {
        EmitClaimBridge bridge(f.authority,f.generation);
        need(bridge.admit(f.authority,request,{logical,start,-1},LedgerFetch::normal),
             "EOF_CANCEL_BRIDGE_PREPARED_ADMIT");
        const auto stale=next_ready(bridge,f.authority,request);
        need(stale.range==TransferRange{4096,4097}&&
             bridge.cancel(f.authority,request,start,-1,LedgerCancel::io_timeout),
             "EOF_CANCEL_BRIDGE_PREPARED_ECHO");
        Positive sink{};
        need(bridge.emit(f.authority,request,stale,sink,live).kind==ClaimEmitKind::stale_discarded&&
             sink.ranges.empty()&&bridge.next(f.authority,request).kind==ClaimNextKind::terminal,
             "EOF_CANCEL_BRIDGE_PREPARED_DISCARD");
        const auto state=bridge.observe();
        need(state.retained==0&&!state.fatal&&state.ledger.outstanding_owners==0,
             "EOF_CANCEL_BRIDGE_PREPARED_NO_CALL");
        retire(bridge);
    }
    {
        const auto large=make_fixture(135173);
        EmitClaimBridge bridge(large.authority,large.generation);
        need(bridge.admit(large.authority,request,{135173,start,-1},LedgerFetch::normal),
             "EOF_CANCEL_BRIDGE_SUBMIT_ADMIT");
        const auto owner=next_ready(bridge,large.authority,request);
        need(owner.range==TransferRange{4096,65536},"EOF_CANCEL_BRIDGE_SUBMIT_OWNER");
        Positive sink{};
        auto racing=[&](TransferRange range,TransferPayload payload){
            need(bridge.cancel(large.authority,request,start,-1,none)&&
                 bridge.cancel(large.authority,request,start,-1,none),
                 "EOF_CANCEL_BRIDGE_SUBMIT_ECHO");
            need(bridge.observe().ledger.outstanding_owners==1,
                 "EOF_CANCEL_BRIDGE_SUBMIT_STILL_OWNED");
            return sink(range,std::move(payload));
        };
        const auto result=bridge.emit(large.authority,request,owner,racing,live);
        const auto state=bridge.observe();
        need(result.kind==ClaimEmitKind::positive&&result.credited_bytes==owner.range.length&&
             sink.ranges.size()==1&&sink.ranges[0]==owner.range&&
             bridge.next(large.authority,request).kind==ClaimNextKind::terminal&&
             !state.fatal&&state.retained==1&&state.known_positive==1&&
             state.retained_bytes==owner.range.length&&state.ledger.cancel_changes==1&&
             state.ledger.outstanding_owners==0,"EOF_CANCEL_BRIDGE_SUBMIT_NO_REPLAY");
        retire(bridge);need(sink.last.expired(),"EOF_CANCEL_BRIDGE_SUBMIT_RETIRE");
    }
    for (const bool finite : {false,true}) {
        EmitClaimBridge bridge(f.authority,f.generation);
        need(bridge.admit(f.authority,request,
             {logical,start,finite?4097:-1},LedgerFetch::normal),"EOF_CANCEL_BRIDGE_NEGATIVE_ADMIT");
        const auto offset=finite?start:start+1;
        need(!bridge.cancel(f.authority,request,offset,-1,none),
             "EOF_CANCEL_BRIDGE_NEGATIVE_FENCE");
        const auto state=bridge.observe();
        need(state.fatal&&state.retained==0&&state.ledger.cancel_changes==0&&
             state.ledger.claims_issued==0&&state.ledger.outstanding_owners==0&&
             bridge.next(f.authority,request).kind==ClaimNextKind::hold&&
             !bridge.retire_payloads(true,true),"EOF_CANCEL_BRIDGE_NEGATIVE_NO_SUCCESSOR");
    }
}

void full_cancel(){
    const auto f=make_fixture(8192);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(3);
    need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::explicit_hydration),"CANCEL_ADMIT");
    const auto stale=next_ready(bridge,f.authority,request);
    need(bridge.cancel(f.authority,request,0,8192,LedgerCancel::io_timeout),"FULL_CANCEL");
    Positive sink{};
    need(bridge.emit(f.authority,request,stale,sink,live).kind==ClaimEmitKind::stale_discarded&&
         bridge.next(f.authority,request).kind==ClaimNextKind::terminal&&sink.ranges.empty(),"CANCEL_TERMINAL");
    need(bridge.observe().retained==0,"CANCEL_NO_OWNER");retire(bridge);
}
void cancel_inside_direct(){
    const auto f=make_fixture(135173);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(4);
    need(bridge.admit(f.authority,request,{135173,0,135173},LedgerFetch::normal),"RACE_ADMIT");
    const auto first=next_ready(bridge,f.authority,request);
    Positive sink{};
    auto racing=[&](TransferRange range,TransferPayload payload){
        // Synchronous same-caller re-entry proves the state mutex is not
        // held through the direct seam. This is not a native cancel receipt.
        need(bridge.cancel(f.authority,request,0,4096,LedgerCancel::io_aborted),"RACE_CANCEL");
        return sink(range,std::move(payload));
    };
    need(bridge.emit(f.authority,request,first,racing,live).kind==ClaimEmitKind::positive,"RACE_POSITIVE");
    const auto second=next_ready(bridge,f.authority,request);
    need(second.range==TransferRange{65536,65536},"RACE_NO_REPLAY");
    need(bridge.emit(f.authority,request,second,sink,live).kind==ClaimEmitKind::positive,"RACE_SECOND");
    const auto third=next_ready(bridge,f.authority,request);
    need(third.range==TransferRange{131072,4101},"RACE_EOF");
    need(bridge.emit(f.authority,request,third,sink,live).kind==ClaimEmitKind::positive,"RACE_THIRD");
    need(bridge.next(f.authority,request).kind==ClaimNextKind::terminal&&
         bridge.observe().retained_bytes==135173,"RACE_END");retire(bridge);
}
void fatal_before_arm(){
    const auto f=make_fixture(8192);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(13);
    need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal),"PREARM_ADMIT");
    const auto claim=next_ready(bridge,f.authority,request);
    Positive sink{};std::uint32_t checks=0;
    auto fence_before_sink=[&]() noexcept {
        ++checks;
        if(checks==2u)bridge.fence_bad();
        return true;
    };
    const auto result=bridge.emit(f.authority,request,claim,sink,fence_before_sink);
    const auto observation=bridge.observe();
    need(checks==2u&&result.kind==ClaimEmitKind::hold&&result.credited_bytes==0&&
         sink.ranges.empty()&&observation.fatal&&observation.retained==0&&
         observation.ledger.outstanding_owners==0,"PREARM_NO_CALL");
    need(!bridge.admit(f.authority,key(14),{8192,0,8192},LedgerFetch::normal)&&
         !bridge.cancel(f.authority,request,0,4096,LedgerCancel::io_aborted)&&
         bridge.next(f.authority,request).kind==ClaimNextKind::hold&&
         !bridge.fence_disconnect()&&!bridge.retire_payloads(true,true),"PREARM_NO_SUCCESSOR");
}
void fatal_inside_known_direct(){
    const auto f=make_fixture(8192);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(15);
    need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal),"FATAL_DIRECT_ADMIT");
    const auto claim=next_ready(bridge,f.authority,request);
    Positive sink{};
    auto fatal_direct=[&](TransferRange range,TransferPayload payload){
        auto result=sink(range,std::move(payload));
        bridge.fence_bad();
        return result;
    };
    const auto result=bridge.emit(f.authority,request,claim,fatal_direct,live);
    const auto observation=bridge.observe();
    need(result.kind==ClaimEmitKind::hold&&result.credited_bytes==8192&&
         sink.ranges.size()==1&&!sink.last.expired()&&observation.fatal&&
         observation.retained==1&&observation.known_positive==1&&observation.uncertain==0&&
         observation.ledger.fenced&&observation.ledger.outstanding_owners==0,
         "FATAL_DIRECT_KNOWN_RETAINED");
    need(bridge.next(f.authority,request).kind==ClaimNextKind::hold&&
         !bridge.retire_payloads(true,true)&&!sink.last.expired(),"FATAL_DIRECT_NO_SUCCESSOR");
}
void disconnect_inside_known_direct(bool fatal_before_release){
    const auto f=make_fixture(8192);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(16);
    need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal),"DISCONNECT_DIRECT_ADMIT");
    const auto claim=next_ready(bridge,f.authority,request);
    Positive sink{};
    auto disconnect_direct=[&](TransferRange range,TransferPayload payload){
        auto result=sink(range,std::move(payload));
        need(bridge.fence_disconnect(),"DISCONNECT_DIRECT_FENCE");
        need(!bridge.retire_payloads(true,true),"DISCONNECT_DIRECT_LIVE_OWNER");
        return result;
    };
    const auto result=bridge.emit(f.authority,request,claim,disconnect_direct,live);
    const auto observation=bridge.observe();
    need(result.kind==ClaimEmitKind::positive&&result.credited_bytes==8192&&
         observation.disconnect_fenced&&observation.ledger.fenced&&observation.retained==1&&
         observation.known_positive==1&&observation.ledger.outstanding_owners==0&&
         !sink.last.expired(),"DISCONNECT_DIRECT_KNOWN_RETAINED");
    need(bridge.next(f.authority,request).kind==ClaimNextKind::hold&&
         !bridge.admit(f.authority,key(17),{8192,0,8192},LedgerFetch::normal)&&
         !bridge.retire_payloads(true,false),"DISCONNECT_DIRECT_NO_SUCCESSOR");
    if(fatal_before_release){
        bridge.fence_bad();
        need(!bridge.retire_payloads(true,true)&&!sink.last.expired()&&
             bridge.observe().fatal,"DISCONNECT_PRIOR_FATAL_NO_RELEASE");
    }else{
        need(bridge.retire_payloads(true,true)&&sink.last.expired()&&
             bridge.observe().released,"DISCONNECT_DIRECT_QUIET_RELEASE");
    }
}
// Actual two-thread fixture synchronization. Every wait has a finite bound;
// no test mutex is the production bridge mutex, and no timing lottery.
struct ThreadExchange {
    std::mutex mutex;
    std::condition_variable cv;
    bool reached=false;
    bool released=false;

    bool worker_wait(){
        std::unique_lock lock(mutex);
        reached=true;
        cv.notify_all();
        return cv.wait_for(lock,std::chrono::seconds(5),[&]{return released;});
    }
    bool parent_wait(){
        std::unique_lock lock(mutex);
        return cv.wait_for(lock,std::chrono::seconds(5),[&]{return reached;});
    }
    void parent_release(){
        const std::lock_guard lock(mutex);
        released=true;
        cv.notify_all();
    }
};
void threaded_prearm_fatal(){
    const auto f=make_fixture(8192);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(18);
    need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal),"THREAD_PREARM_ADMIT");
    const auto claim=next_ready(bridge,f.authority,request);
    ThreadExchange exchange{};Positive sink{};ClaimEmit result{};std::uint32_t checks=0;
    auto gated_live=[&](){
        ++checks;
        return checks!=2u||exchange.worker_wait();
    };
    std::jthread worker([&]{
        result=bridge.emit(f.authority,request,claim,sink,gated_live);
    });
    need(exchange.parent_wait(),"THREAD_PREARM_REACHED");
    bridge.fence_bad();
    exchange.parent_release();
    worker.join();
    const auto observation=bridge.observe();
    need(checks==2u&&result.kind==ClaimEmitKind::hold&&result.credited_bytes==0&&sink.ranges.empty()&&
         observation.fatal&&observation.ledger.outstanding_owners==0&&observation.retained==0&&
         bridge.next(f.authority,request).kind==ClaimNextKind::hold&&!bridge.retire_payloads(true,true),
         "THREAD_PREARM_FENCED");
}
void threaded_cancel_during_direct(){
    const auto f=make_fixture(135173);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(19);
    need(bridge.admit(f.authority,request,{135173,0,135173},LedgerFetch::normal),"THREAD_CANCEL_ADMIT");
    const auto claim=next_ready(bridge,f.authority,request);
    need(claim.range==TransferRange{0,65536},"THREAD_CANCEL_RANGE");
    ThreadExchange exchange{};Positive sink{};ClaimEmit result{};
    auto direct=[&](TransferRange range,TransferPayload payload){
        const auto known=sink(range,std::move(payload));
        return exchange.worker_wait()?known:DirectClaimResult::unknown;
    };
    std::jthread worker([&]{
        result=bridge.emit(f.authority,request,claim,direct,live);
    });
    need(exchange.parent_wait(),"THREAD_CANCEL_REACHED");
    const auto active=bridge.observe();
    need(!active.fatal&&active.retained==1&&active.uncertain==1&&
         active.ledger.outstanding_owners==1&&active.retained_bytes==65536,"THREAD_CANCEL_ACTIVE_OWNER");
    need(bridge.cancel(f.authority,request,0,4096,LedgerCancel::io_aborted),"THREAD_CANCEL_EXACT");
    exchange.parent_release();
    worker.join();
    need(result.kind==ClaimEmitKind::positive&&result.credited_bytes==65536&&
         sink.ranges.size()==1&&!sink.last.expired(),"THREAD_CANCEL_KNOWN");
    const auto second=next_ready(bridge,f.authority,request);
    need(second.range==TransferRange{65536,65536},"THREAD_CANCEL_REMAINDER");
    need(bridge.emit(f.authority,request,second,sink,live).kind==ClaimEmitKind::positive,"THREAD_CANCEL_SECOND");
    const auto final=next_ready(bridge,f.authority,request);
    need(final.range==TransferRange{131072,4101},"THREAD_CANCEL_EOF");
    need(bridge.emit(f.authority,request,final,sink,live).kind==ClaimEmitKind::positive&&
         bridge.next(f.authority,request).kind==ClaimNextKind::terminal&&
         bridge.observe().retained_bytes==135173,"THREAD_CANCEL_COMPLETE");
    retire(bridge);
}
void threaded_fatal_during_direct(){
    const auto f=make_fixture(8192);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(20);
    need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal),"THREAD_FATAL_ADMIT");
    const auto claim=next_ready(bridge,f.authority,request);
    ThreadExchange exchange{};Positive sink{};ClaimEmit result{};
    auto direct=[&](TransferRange range,TransferPayload payload){
        const auto known=sink(range,std::move(payload));
        return exchange.worker_wait()?known:DirectClaimResult::unknown;
    };
    std::jthread worker([&]{
        result=bridge.emit(f.authority,request,claim,direct,live);
    });
    need(exchange.parent_wait(),"THREAD_FATAL_REACHED");
    const auto active=bridge.observe();
    need(!active.fatal&&active.retained==1&&active.uncertain==1&&
         active.ledger.outstanding_owners==1&&active.retained_bytes==8192,"THREAD_FATAL_ACTIVE_OWNER");
    bridge.fence_bad();
    exchange.parent_release();
    worker.join();
    const auto final=bridge.observe();
    need(result.kind==ClaimEmitKind::hold&&result.credited_bytes==8192&&sink.ranges.size()==1&&
         !sink.last.expired()&&final.fatal&&final.known_positive==1&&final.retained==1&&final.uncertain==0&&
         final.ledger.fenced&&final.ledger.outstanding_owners==0&&
         bridge.next(f.authority,request).kind==ClaimNextKind::hold&&!bridge.retire_payloads(true,true),
         "THREAD_FATAL_KNOWN_RETAINED");
}
void unknown_after_positive(bool throws){
    const auto f=make_fixture(135173);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(5);
    need(bridge.admit(f.authority,request,{135173,0,135173},LedgerFetch::normal),"UNKNOWN_ADMIT");
    Positive sink{};
    const auto first=next_ready(bridge,f.authority,request);
    need(bridge.emit(f.authority,request,first,sink,live).kind==ClaimEmitKind::positive,"UNKNOWN_PRIOR");
    const auto second=next_ready(bridge,f.authority,request);
    std::weak_ptr<const Bytes> uncertain;
    auto direct=[&](TransferRange range,TransferPayload payload)->DirectClaimResult {
        static_cast<void>(sink(range,payload));uncertain=payload;
        if(throws)throw Failure{"DIRECT_EXCEPTION"};
        return DirectClaimResult::unknown;
    };
    auto result=bridge.emit(f.authority,request,second,direct,live);
    need(result.kind==ClaimEmitKind::hold&&result.credited_bytes==0&&!uncertain.expired(),"UNKNOWN_HELD");
    auto observation=bridge.observe();
    need(observation.fatal&&observation.retained==2&&observation.known_positive==1&&
         observation.uncertain==1&&observation.retained_bytes==131072&&
         observation.ledger.outstanding_owners==1,"UNKNOWN_COUNT");
    need(bridge.next(f.authority,request).kind==ClaimNextKind::hold&&
         !bridge.fence_disconnect()&&!bridge.retire_payloads(true,true)&&!uncertain.expired(),
         "UNKNOWN_NO_SUCCESSOR");
}
void deadline_after_direct(){
    const auto f=make_fixture(8192);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(8);
    need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal),"LATE_ADMIT");
    const auto claim=next_ready(bridge,f.authority,request);
    Positive sink{};bool within=true;
    auto deadline=[&]() noexcept {return within;};
    auto late=[&](TransferRange range,TransferPayload payload){
        auto result=sink(range,std::move(payload));within=false;return result;
    };
    auto result=bridge.emit(f.authority,request,claim,late,deadline);
    need(result.kind==ClaimEmitKind::hold&&result.credited_bytes==0&&
         bridge.fatal()&&!sink.last.expired(),"LATE_HOLD");
    const auto observation=bridge.observe();
    need(observation.uncertain==1&&observation.retained_bytes==8192&&
         observation.ledger.outstanding_owners==1&&!bridge.retire_payloads(true,true),"LATE_OWNER");
}
void malformed_and_deadline(){
    const auto f=make_fixture(8192);
    const auto request=key(9);
    {
        EmitClaimBridge bridge(f.authority,f.generation);
        auto foreign=f.authority;foreign.generation=2;
        need(!bridge.admit(foreign,request,{8192,0,8192},LedgerFetch::normal)&&bridge.fatal(),"FOREIGN");
    }
    {
        EmitClaimBridge bridge(f.authority,f.generation);
        need(!bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::recover)&&bridge.fatal(),"RECOVER");
    }
    {
        EmitClaimBridge bridge(f.authority,f.generation);
        need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal),"WRONG_CLAIM_ADMIT");
        auto claim=next_ready(bridge,f.authority,request);++claim.token;
        Positive sink{};
        need(bridge.emit(f.authority,request,claim,sink,live).kind==ClaimEmitKind::hold&&
             sink.ranges.empty()&&bridge.fatal(),"WRONG_CLAIM");
    }
    {
        EmitClaimBridge bridge(f.authority,f.generation);
        need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal),"DEADLINE_ADMIT");
        auto claim=next_ready(bridge,f.authority,request);
        Positive sink{};
        need(bridge.emit(f.authority,request,claim,sink,expired).kind==ClaimEmitKind::hold&&
             sink.ranges.empty()&&bridge.fatal(),"DEADLINE_NO_CALL");
        auto observation=bridge.observe();
        need(observation.retained==0&&observation.ledger.outstanding_owners==0,"DEADLINE_DISCARD");
    }
    {
        EmitClaimBridge bridge(f.authority,f.generation);
        need(bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal),"DUP_ADMIT");
        need(!bridge.admit(f.authority,request,{8192,0,8192},LedgerFetch::normal)&&bridge.fatal(),"DUP_HOLD");
    }
}
void cap_all_claims(){
    constexpr std::uint32_t pages=65;
    constexpr std::uint32_t extent=pages*transfer_alignment;
    const auto f=make_fixture(extent);
    EmitClaimBridge bridge(f.authority,f.generation);
    const auto request=key(10);
    need(bridge.admit(f.authority,request,{extent,0,extent},LedgerFetch::normal),"CAP_ADMIT");
    Positive sink{};
    for(std::uint32_t i=0;i<64u;++i){
        auto claim=next_ready(bridge,f.authority,request);
        need(claim.token==i+1u&&claim.range.offset==i*transfer_alignment,"CAP_CLAIM");
        need(bridge.cancel(f.authority,request,static_cast<std::int64_t>(i)*static_cast<std::int64_t>(transfer_alignment),
                           transfer_alignment,LedgerCancel::io_aborted),"CAP_CANCEL");
        need(bridge.emit(f.authority,request,claim,sink,live).kind==ClaimEmitKind::stale_discarded,"CAP_DISCARD");
    }
    need(bridge.next(f.authority,request).kind==ClaimNextKind::hold&&bridge.fatal()&&sink.ranges.empty(),"CAP_HOLD");
    auto observation=bridge.observe();
    need(observation.ledger.claims_issued==64&&observation.ledger.outstanding_owners==0&&
         observation.retained==0,"CAP_ALL_CLAIMS");
}
void distinct_overlap(){
    const auto f=make_fixture(135173);
    EmitClaimBridge bridge(f.authority,f.generation);
    auto a=key(11);auto b=key(12);
    need(bridge.admit(f.authority,a,{135173,61440,8192},LedgerFetch::normal)&&
         bridge.admit(f.authority,b,{135173,61440,8192},LedgerFetch::normal),"OVERLAP_ADMIT");
    Positive sink{};
    for(const auto& token: {a,b}){
        auto claim=next_ready(bridge,f.authority,token);
        need(claim.range==TransferRange{61440,8192},"CROSS_RECORD");
        need(bridge.emit(f.authority,token,claim,sink,live).kind==ClaimEmitKind::positive&&
             bridge.next(f.authority,token).kind==ClaimNextKind::terminal,"OVERLAP_COMPLETE");
    }
    need(bridge.observe().retained_bytes==16384&&sink.ranges.size()==2,"OVERLAP_SEPARATE");
    retire(bridge);
}
}
int main(){
    try{
        full_and_eof();partial_and_stale();full_cancel();cancel_inside_direct();eof_cancel_sentinel();
        fatal_before_arm();fatal_inside_known_direct();
        disconnect_inside_known_direct(false);disconnect_inside_known_direct(true);
        threaded_prearm_fatal();threaded_cancel_during_direct();threaded_fatal_during_direct();
        unknown_after_positive(false);unknown_after_positive(true);
        deadline_after_direct();malformed_and_deadline();cap_all_claims();distinct_overlap();
        std::puts("FLITZ_CFAPI_EMIT_CLAIM_BRIDGE_R1b PASS full=3 eof=4101 stale_partial=1 full_cancel=1 in_submit_cancel=1 prior_fatal=1 armed_fatal_known=1 disconnect_direct=2 two_thread_cases=3 unknown=2 late_direct_hold=1 invalid=5 all_claim_cap=64 overlap=2 retained_pool=64 native=0 callback=0 durability=0");
        return 0;
    }catch(const Failure& failure){
        std::printf("FLITZ_CFAPI_EMIT_CLAIM_BRIDGE_R1b HOLD phase=%s\n",failure.phase);
        return 78;
    }catch(...){
        std::puts("FLITZ_CFAPI_EMIT_CLAIM_BRIDGE_R1b HOLD phase=UNEXPECTED");
        return 78;
    }
}
