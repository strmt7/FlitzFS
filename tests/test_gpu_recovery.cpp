#include "flitzfs/gpu_recovery.hpp"
#include "flitzfs/lz4_worker_wire.hpp"
#include <algorithm>
#include <utility>
#include <iostream>
#include <stdexcept>

namespace {
unsigned checks = 0;
void require(bool value, const char* message) {
  ++checks;
  if(!value) throw std::runtime_error(message);
}
flitzfs::PreparedGpuBatch batch() {
  const flitzfs::GpuBlockView block{1,42,8193,{}};
  return flitzfs::PreparedGpuBatch::prepare({&block,1});
}
flitzfs::GpuHealthEvidence evidence() {
  flitzfs::GpuHealthEvidence e;
  e.configuration[0] = std::byte{1};
  e.sequence = 1; e.recovery_generation = 1;
  e.compatible = e.supervisor_quiescent = true;
  e.memory.luid[0] = std::byte{7}; e.memory.node_mask = 1;
  e.memory.captured_ms = 100;
  e.memory.dedicated_bytes = e.memory.local_budget = 1024ULL*1024*1024;
  e.memory.local_usage = 8ULL*1024*1024;
  e.memory.valid = e.memory.amd_hardware = true;
  e.memory.nonlocal_budget=8ULL<<30;
  e.memory.physical_total=16ULL<<30;e.memory.physical_available=8ULL<<30;
  e.memory.commit_limit=32ULL<<30;e.memory.commit_available=16ULL<<30;
  return e;
}
void advance(flitzfs::GpuHealthEvidence& e) { ++e.sequence; ++e.memory.captured_ms; }
auto choose(flitzfs::GpuRecoveryPolicy& policy, const flitzfs::GpuHealthEvidence& e) {
  return policy.consider(true,true,e,batch(),e.memory.captured_ms);
}

void recovery_generation_rollback() {
  using namespace flitzfs;
  GpuRecoveryPolicy policy;
  auto health=evidence();
  auto tried=choose(policy,health);
  require(tried.try_gpu() && policy.finish(tried.ticket,GpuRecoveryOutcome::temporary_pressure,true),
          "recovery rollback pressure setup");
  advance(health);
  tried=choose(policy,health);
  require(tried.try_gpu() && policy.finish(tried.ticket,GpuRecoveryOutcome::device_fault,true),
          "recovery rollback fault setup");
  advance(health);
  ++health.recovery_generation;
  require(choose(policy,health).reason==GpuRouteReason::recovering,"recovery rollback streak setup");
  advance(health);
  auto outdated=health;
  --outdated.recovery_generation;
  require(choose(policy,outdated).reason==GpuRouteReason::device_quarantined,"outdated device proof escaped quarantine");
  advance(health);
  require(choose(policy,health).reason==GpuRouteReason::recovering,"outdated device proof kept a partial recovery streak");
  advance(health);
  require(choose(policy,health).try_gpu(),"two independent observations did not restore the device route");
}

void quarantined_adapter_binding() {
  using namespace flitzfs;
  for(const bool different_luid:{true,false}) {
    GpuRecoveryPolicy policy;
    auto health=evidence(), other=health;
    auto tried=choose(policy,health);
    require(tried.try_gpu() && policy.finish(tried.ticket,GpuRecoveryOutcome::device_fault,true),
            "adapter binding fault setup");
    other.configuration[0]=std::byte{2};
    advance(other);
    tried=choose(policy,other);
    require(tried.try_gpu() && policy.finish(tried.ticket,GpuRecoveryOutcome::accepted,true),
            "independent adapter binding setup");
    advance(health);
    advance(health);
    ++health.recovery_generation;
    auto wrong=health;
    if(different_luid)wrong.memory.luid[0]=std::byte{9};
    else wrong.memory.node_mask=2;
    require(choose(policy,wrong).reason==GpuRouteReason::bad_evidence,"quarantined route admitted another adapter or node");
    require(choose(policy,health).try_gpu(),"original requalified device binding did not recover");
  }
}

// Same healthy observations, different dispositions of the second unused
// preparation. A reported outcome and confirmed retirement are separate.
void uniform_preparation_recovery() {
  using namespace flitzfs;
  for(const bool expired : {false,true}) {
    GpuRecoveryPolicy route;
    auto health=evidence();
    const auto probe=[&] {
      return route.consider_uniform_preparation(true,health,1024*1024,health.memory.captured_ms);
    };
    const auto first=probe();
    require(first.try_gpu() && first.ticket &&
        route.finish(first.ticket,GpuRecoveryOutcome::temporary_pressure,true),
        "First preparation did not record temporary pressure");
    advance(health);
    const auto second=probe();
    require(second.try_gpu() && second.ticket && second.ticket!=first.ticket,
        "Next healthy observation did not admit an independent preparation");
    const bool reported=expired?
        route.finish(second.ticket,GpuRecoveryOutcome::temporary_pressure,false):
        route.abandon(second.ticket,false);
    require(reported && !route.finish(second.ticket,GpuRecoveryOutcome::accepted,true),
        "Late completion changed an unused preparation");
    advance(health);
    require(probe().reason==GpuRouteReason::worker_busy &&
        !route.confirm_quiescent(first.ticket) && route.confirm_quiescent(second.ticket),
        "Only exact supervision can release the second preparation");
    auto third=probe();
    if(expired) {
      require(third.reason==GpuRouteReason::recovering && !third.ticket &&
          route.consecutive_failures()==2,"Repeated expiry admitted one observation too early");
      require(probe().reason==GpuRouteReason::recovering,"Duplicate recovered an expired preparation");
      advance(health);
      third=probe();
    } else {
      require(route.consecutive_failures()==1,"Foreground yield changed the pressure count");
    }
    require(third.try_gpu() && third.ticket && third.ticket!=second.ticket &&
        route.abandon(third.ticket,true),"Fresh preparation or final release failed");
  }
}
}

int main() {
  try {
    using namespace flitzfs;
    recovery_generation_rollback();
    quarantined_adapter_binding();
    uniform_preparation_recovery();
    // Compression admission accounts for the complete candidate slab, not
    // just plaintext, and a moved-from batch cannot launch work.
    {
      std::vector<std::byte> source(65536,std::byte{0x5a});
      const std::array<Lz4WorkerBytes,1> views{source};
      auto input=PreparedLz4WorkerBatch::prepare(views);
      require(input.device_layout().total_bytes>input.input_bytes(),
          "compression admission omitted output/scratch");
      GpuRecoveryPolicy compression;
      auto health=evidence();
      require(!compression.consider(false,true,health,input,100).try_gpu(),
          "compression consent bypass");
      require(!compression.consider(true,false,health,input,100).try_gpu(),
          "compression workload qualification bypass");
      const auto admitted=compression.consider(true,true,health,input,100);
      require(admitted.try_gpu(),"complete bounded compression slab refused");
      require(compression.finish(admitted.ticket,GpuRecoveryOutcome::runtime_unavailable,false),
          "compression unavailable report");
      advance(health);
      require(compression.consider(true,true,health,input,101).reason==GpuRouteReason::worker_busy,
          "compression retry preceded exact retirement");
      require(compression.confirm_quiescent(admitted.ticket),"compression retirement confirmation");
      require(compression.consider(true,true,health,input,101).reason==GpuRouteReason::configuration_blocked,
          "unchanged unavailable compression runtime rediscovered");
      auto retained=std::move(input);
      GpuRecoveryPolicy moved;
      require(!moved.consider(true,true,evidence(),input,100).try_gpu() && retained.ready(),
          "moved compression source admitted");
      GpuRecoveryPolicy pressure;
      health=evidence();
      health.memory.local_budget=health.memory.local_usage+retained.input_bytes();
      require(!pressure.consider(true,true,health,retained,100).try_gpu(),
          "plaintext-only compression headroom admitted");
    }
    auto e = evidence();
    {
      GpuRecoveryPolicy anchor;
      auto health=evidence();
      const auto now=health.memory.captured_ms;
      require(!anchor.consider_anchor(false,health,1024*1024,now).try_gpu(),"Unqualified anchor launched");
      require(!anchor.consider_anchor(true,health,0,now).try_gpu(),"Empty anchor launch admitted");
      require(!anchor.consider_anchor(true,health,1024ULL*1024*1024,now).try_gpu(),
          "Anchor allocation bypassed the memory envelope");
      advance(health);
      const auto decision=anchor.consider_anchor(true,health,1024*1024,health.memory.captured_ms);
      require(decision.try_gpu() && anchor.abandon(decision.ticket,false) &&
          !anchor.finish(decision.ticket,GpuRecoveryOutcome::accepted,true),"Abandoned anchor accepted a late result");
      advance(health);
      require(anchor.consider_anchor(true,health,1024*1024,health.memory.captured_ms).reason==GpuRouteReason::worker_busy,
          "Anchor relaunched before retirement");
      require(anchor.confirm_quiescent(decision.ticket) && anchor.consecutive_failures()==0 &&
          anchor.consider_anchor(true,health,1024*1024,health.memory.captured_ms).try_gpu(),
          "Foreground yield quarantined a healthy adapter");
    }
    GpuRecoveryPolicy policy;
    require(!policy.consider(false,true,e,batch(),100).try_gpu(), "consent bypass");
    require(!policy.consider(true,false,e,batch(),100).try_gpu(), "workload qualification bypass");
    auto bad = e; bad.compatible = false;
    require(!choose(policy,bad).try_gpu(), "incompatible environment");
    bad = e; bad.configuration = {};
    require(!choose(policy,bad).try_gpu(), "unqualified configuration");
    bad = e; bad.sequence = 0;
    require(!choose(policy,bad).try_gpu(), "missing sequence");
    bad = e; bad.supervisor_quiescent = false;
    require(!choose(policy,bad).try_gpu(), "worker supervision bypass");
    bad = e; bad.memory.local_usage = bad.memory.local_budget;
    require(choose(policy,bad).reason == GpuRouteReason::memory_pressure, "memory reserve bypass");
    for(auto member: {&GpuMemorySnapshot::valid,&GpuMemorySnapshot::amd_hardware}) {
      bad = e; bad.memory.*member = false;
      require(!choose(policy,bad).try_gpu(), "invalid hardware budget");
    }
    auto decision = choose(policy,e);
    require(decision.try_gpu() && decision.ticket, "qualified initial candidate");
    require(!choose(policy,e).try_gpu(), "second outstanding candidate");
    require(!policy.finish(decision.ticket+1,GpuRecoveryOutcome::accepted,true), "foreign completion");
    require(!policy.finish(decision.ticket,static_cast<GpuRecoveryOutcome>(99),true), "unknown outcome");
    require(policy.finish(decision.ticket,GpuRecoveryOutcome::temporary_pressure,true), "temporary failure report");
    require(!policy.finish(decision.ticket,GpuRecoveryOutcome::accepted,true), "late success erased failure");
    require(!choose(policy,e).try_gpu(), "same evidence retried");
    advance(e);
    require(choose(policy,e).try_gpu(), "first temporary failure did not retry next healthy round");

    // Exponential evidence hysteresis; repeated calls/ticks cannot satisfy it.
    GpuRecoveryPolicy flapping;
    e = evidence();
    decision = choose(flapping,e);
    for(unsigned failure = 1; failure <= 9; ++failure) {
      require(flapping.finish(decision.ticket,GpuRecoveryOutcome::temporary_pressure,true), "flapping report");
      const auto required = 1u << (std::min)(failure-1,5u);
      require(flapping.required_healthy_observations() == required, "unbounded/wrong health hysteresis");
      for(unsigned i = 1; i <= required; ++i) {
        require(!choose(flapping,e).try_gpu(), "duplicate evidence counted toward recovery");
        auto forged = e; ++forged.sequence;
        require(!choose(flapping,forged).try_gpu(), "new sequence with old timestamp counted");
        advance(e);
        decision = choose(flapping,e);
        require(decision.try_gpu() == (i == required), "health streak admitted too soon/late");
      }
    }
    require(flapping.finish(decision.ticket,GpuRecoveryOutcome::accepted,true), "first success");
    require(flapping.consecutive_failures() != 0, "one success erased flapping history");
    for(unsigned i = 0; i < flapping.required_healthy_observations(); ++i) { advance(e); decision = choose(flapping,e); }
    require(decision.try_gpu() && flapping.finish(decision.ticket,GpuRecoveryOutcome::accepted,true), "second recovery success");
    require(flapping.consecutive_failures() == 0, "stable recovery did not clear transient history");

    // A partial healthy streak must not survive an observed loss of
    // compatibility, identity, supervision, sequence or monotonic time.
    for(unsigned interruption = 0; interruption < 5; ++interruption) {
      GpuRecoveryPolicy interrupted;
      e = evidence(); decision = choose(interrupted,e);
      require(decision.try_gpu() && interrupted.finish(decision.ticket,GpuRecoveryOutcome::temporary_pressure,true),
              "first interruption setup failure");
      advance(e); decision = choose(interrupted,e);
      require(decision.try_gpu() && interrupted.finish(decision.ticket,GpuRecoveryOutcome::temporary_pressure,true),
              "second interruption setup failure");
      advance(e);
      require(choose(interrupted,e).reason == GpuRouteReason::recovering, "partial recovery streak setup");
      bad = e; advance(bad);
      if(interruption == 0) bad.compatible = false;
      if(interruption == 1) bad.configuration = {};
      if(interruption == 2) bad.sequence = 0;
      if(interruption == 3) bad.supervisor_quiescent = false;
      const auto denied = interruption == 4 ?
          interrupted.consider(true,true,bad,batch(),e.memory.captured_ms-1) : choose(interrupted,bad);
      require(!denied.try_gpu(), "invalid interruption evidence admitted");
      advance(e);
      require(choose(interrupted,e).reason == GpuRouteReason::recovering,
              "interrupted incompatible evidence retained health streak");
      advance(e);
      require(choose(interrupted,e).try_gpu(), "fresh recovery streak did not complete");
    }

    // Immediate CPU fallback does not wait for worker cleanup, but that worker
    // blocks any later GPU round until separate supervisor confirmation.
    GpuRecoveryPolicy teardown;
    e = evidence(); decision = choose(teardown,e);
    GpuResultGate gate(batch(),e.memory.luid,1);
    const auto submitted = gate.begin(true,e.memory,100);
    require(submitted.code == GpuGateCode::admitted, "gate admission");
    const auto cpu = gate.use_cpu_fallback();
    require(cpu.size() == 8193 && std::all_of(cpu.begin(),cpu.end(),[](auto b){return b==std::byte{42};}), "independent CPU fallback");
    require(gate.state() == GpuGateState::poisoned && gate.accepted_bytes().empty(), "fallback did not terminally fence output");
    require(teardown.finish(decision.ticket,GpuRecoveryOutcome::device_fault,false), "pre-teardown failure report");
    advance(e); ++e.recovery_generation;
    require(!choose(teardown,e).try_gpu(), "unconfirmed worker exit admitted new work");
    auto different = e; different.configuration[0] = std::byte{2};
    require(!choose(teardown,different).try_gpu(), "config change bypassed unconfirmed worker");
    require(!teardown.confirm_quiescent(decision.ticket+1), "foreign supervisor confirmation");
    require(teardown.confirm_quiescent(decision.ticket), "supervised worker retirement");
    GpuBatchReply late; late.generation = submitted.generation;
    late.bytes.assign(cpu.begin(),cpu.end());
    late.status.assign(gate.batch().tasks().size(),gpu_detail::success);
    require(gate.complete(std::move(late),e.memory,e.memory.captured_ms) == GpuGateCode::wrong_state,
            "late GPU result revived CPU-fallback request");
    require(choose(teardown,e).try_gpu(), "separately requalified device did not recover");

    // A fresh budget or elapsed time is not recovery from a driver fault.
    GpuRecoveryPolicy device;
    e = evidence(); decision = choose(device,e);
    require(device.finish(decision.ticket,GpuRecoveryOutcome::device_fault,true), "device fault report");
    advance(e);
    require(choose(device,e).reason == GpuRouteReason::device_quarantined, "budget alone repaired device");
    auto other = e; other.configuration[0] = std::byte{2};
    auto other_decision = choose(device,other);
    require(other_decision.try_gpu() && device.finish(other_decision.ticket,GpuRecoveryOutcome::accepted,true), "different qualified config");
    advance(e);
    require(choose(device,e).reason == GpuRouteReason::device_quarantined, "A B A forgot driver fault");
    ++e.recovery_generation;
    require(choose(device,e).try_gpu(), "fresh independent device qualification");

    for(auto outcome: {GpuRecoveryOutcome::runtime_unavailable,GpuRecoveryOutcome::unsupported_configuration,
                       GpuRecoveryOutcome::integrity_failure}) {
      GpuRecoveryPolicy blocked;
      e = evidence(); decision = choose(blocked,e);
      require(blocked.finish(decision.ticket,outcome,true), "configuration failure report");
      for(unsigned i = 0; i < 128; ++i) {
        advance(e); ++e.recovery_generation;
        require(choose(blocked,e).reason == GpuRouteReason::configuration_blocked, "unproductive repeated discovery/attempt");
      }
      other = e; other.configuration[0] = std::byte{3};
      other_decision = choose(blocked,other);
      require(other_decision.try_gpu() && blocked.finish(other_decision.ticket,GpuRecoveryOutcome::accepted,true), "new qualified config blocked");
      require(choose(blocked,e).reason == GpuRouteReason::configuration_blocked, "A B A forgot bad configuration");
    }
    GpuRecoveryPolicy capacity;
    e = evidence();
    for(unsigned i = 1; i <= 9; ++i) {
      e.configuration[0] = static_cast<std::byte>(i); advance(e);
      decision = choose(capacity,e);
      require(decision.try_gpu(), "quarantine capacity shrank unexpectedly");
      require(capacity.finish(decision.ticket,GpuRecoveryOutcome::integrity_failure,true), "quarantine fill");
    }
    e.configuration[0] = std::byte{10}; advance(e);
    require(choose(capacity,e).reason == GpuRouteReason::exhausted, "unsafe quarantine eviction");

    // Clock rollback, changed adapter under same identity, sequence rollback,
    // and an invalid budget break health accumulation rather than bypassing it.
    GpuRecoveryPolicy stale;
    e = evidence(); decision = choose(stale,e);
    require(stale.finish(decision.ticket,GpuRecoveryOutcome::temporary_pressure,true), "stale test report");
    require(!stale.consider(true,true,e,batch(),99).try_gpu(), "clock rollback");
    bad = e; bad.memory.luid[0] = std::byte{9}; advance(bad);
    require(!choose(stale,bad).try_gpu(), "adapter changed without configuration identity");
    require(!stale.consider(true,true,e,batch(),1000).try_gpu(), "old telemetry");
    std::cout << "PASS: " << checks << " GPU recovery/fallback policy checks (CPU only, no runtime loaded)\n";
    return 0;
  } catch(const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
