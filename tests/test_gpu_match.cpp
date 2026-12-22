#include "flitzfs/gpu_match.hpp"
#include "flitzfs/gpu_match_kernel_api.hpp"
#include "flitzfs/match_worker_wire.hpp"
#include "gpu_match_canonical.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
namespace {
using namespace flitzfs;
using namespace flitzfs::match_detail;
using Bytes=std::vector<std::byte>;
unsigned checks=0;
void require(bool value,const char* why){++checks;if(!value)throw std::runtime_error(why);}
template<class F>void rejects(F&& fn){++checks;try{fn();}catch(const std::exception&){return;}throw std::runtime_error("invalid match result accepted");}
std::vector<Match> cpu(const PreparedGpuMatchSearch& plan) {
  std::vector<Match> result(plan.lanes());
  for(u32 lane=0;lane<plan.lanes();++lane)
    result[lane]=search(reinterpret_cast<const u8*>(plan.input().data()),static_cast<u32>(plan.input().size()),
        plan.predecessors().data(),static_cast<u32>(plan.predecessors().size()),lane);
  return result;
}
void independent_index(const PreparedGpuMatchSearch& plan) {
  const auto input=plan.input();
  for(std::size_t position=0;position+4<=input.size();++position) {
    u16 expected=no_previous;
    for(std::size_t candidate=0;candidate<position;++candidate)
      if(std::equal(input.begin()+candidate,input.begin()+candidate+4,input.begin()+position))
        expected=static_cast<u16>(candidate);
    require(plan.predecessors()[position]==expected,"sorted index differs from independent history scan");
  }
}
void small_oracle(const PreparedGpuMatchSearch& plan,const std::vector<Match>& found) {
  const auto input=plan.input();
  for(u32 lane=0;lane<plan.lanes();++lane) {
    const auto position=lane*anchor_stride;
    std::size_t longest=0;
    for(std::size_t candidate=0;candidate<position;++candidate) {
      std::size_t length=0;
      while(length<input.size()-position&&input[candidate+length]==input[position+length])++length;
      if(length>=4)longest=(std::max)(longest,length);
    }
    require(found[lane].length==longest,"bounded small search differs from exhaustive match oracle");
  }
}
void canonical_match_controls() {
  const auto same=[](const auto& a,const auto& b) {
    return std::ranges::equal(a,b,[](const auto& x,const auto& y) {
      return x.position==y.position && x.distance==y.distance && x.length==y.length;
    });
  };
  Bytes tie(48,std::byte{0x6a});
  constexpr std::array<std::byte,4> prefix{std::byte{0x41},std::byte{0x42},std::byte{0x43},std::byte{0x44}};
  for(std::size_t n=0;n<3;++n) {
    std::copy(prefix.begin(),prefix.end(),tie.begin()+static_cast<std::ptrdiff_t>(16*n));
    tie[16*n+4]=static_cast<std::byte>(0x58u+n);
  }
  const auto full=PreparedGpuMatchSearch::prepare(tie);
  const auto request=PreparedGpuMatchSearch::prepare_request(tie);
  const auto original=cpu(full);
  require(original[2]==Match{16,4,2,6},"wrong independent canonical tie fixture");
  require(!request.has_cpu_index(),"strict request-only control unexpectedly indexed");
  const auto proposals=full.verified_proposals(original);
  const auto frame=encode_match_worker_reply(full,71,original,WorkerExecution::cpu_semantics);
  require(same(detail::canonical_match_proposals(full,original),proposals),"indexed exact acceptance differs");
  require(same(detail::canonical_match_proposals(request,original),proposals),"request-only exact acceptance differs");
  require(same(detail::accept_canonical_match_worker_reply(frame,request,71,WorkerExecution::cpu_semantics),proposals),
      "strict reply changed canonical proposals");
  rejects([&]{detail::accept_canonical_match_worker_reply(frame,request,72,WorkerExecution::cpu_semantics);});
  rejects([&]{detail::accept_canonical_match_worker_reply(frame,request,71,WorkerExecution::hip);});

  auto wrong=original;
  wrong[2].distance=32; // Equal-length exact bytes, but not nearest predecessor.
  full.verify_matches(wrong);
  const auto wrong_frame=encode_match_worker_reply(full,71,wrong,WorkerExecution::cpu_semantics);
  require(!same(accept_match_worker_reply(wrong_frame,request,71,WorkerExecution::cpu_semantics),proposals),
      "legacy accepted tie did not distinguish strict proposals");
  rejects([&]{detail::canonical_match_proposals(full,wrong);});
  rejects([&]{detail::accept_canonical_match_worker_reply(wrong_frame,request,71,WorkerExecution::cpu_semantics);});
  wrong=original;
  ++wrong[2].compared; // Valid under the effort cap, not the canonical work result.
  full.verify_matches(wrong);
  require(same(full.verified_proposals(wrong),proposals),"counter-only control changed proposals");
  rejects([&]{detail::canonical_match_proposals(request,wrong);});
  wrong=original;
  wrong[2]={}; // An omitted match is legal structurally, but not canonical.
  full.verify_matches(wrong);
  require(!same(full.verified_proposals(wrong),proposals),"omission control did not change proposals");
  rejects([&]{detail::canonical_match_proposals(full,wrong);});

  const auto repeated=PreparedGpuMatchSearch::prepare(Bytes(4096,std::byte{0x61}));
  const auto maximum=cpu(repeated);
  require(maximum[1]==Match{1,1024,1,1024},"wrong independent effort ceiling fixture");
  wrong=maximum;
  --wrong[1].length;
  repeated.verify_matches(wrong); // Shorter identical bytes remain byte-valid.
  require(!same(repeated.verified_proposals(wrong),repeated.verified_proposals(maximum)),
      "shorter match control did not change proposals");
  rejects([&]{detail::canonical_match_proposals(repeated,wrong);});
  wrong=maximum;
  ++wrong[2].candidates; // Greedy parsing skips this lane, but strict equality cannot.
  repeated.verify_matches(wrong);
  require(same(repeated.verified_proposals(wrong),repeated.verified_proposals(maximum)),
      "skipped lane control changed ordered proposals");
  rejects([&]{detail::canonical_match_proposals(repeated,wrong);});
  wrong.pop_back();
  rejects([&]{detail::canonical_match_proposals(repeated,wrong);});

  for(const std::size_t bytes:{0U,1U,3U,4U,15U,16U,17U,65535U,65536U}) {
    Bytes input(bytes);
    for(std::size_t i=0;i<bytes;++i)input[i]=static_cast<std::byte>((i%31)*7);
    const auto indexed=PreparedGpuMatchSearch::prepare(input);
    const auto cold=PreparedGpuMatchSearch::prepare_request(input);
    const auto reference=cpu(indexed);
    require(same(detail::canonical_match_proposals(cold,reference),indexed.verified_proposals(reference)),
        "geometry boundary changed canonical acceptance");
  }
}
void preparation_measurement() {
  // Eight alternating CPU-only pairs. Diagnostic wall time has no pass/fail
  // threshold and is not a GPU/filesystem throughput comparison.
  Bytes input(input_limit);
  std::uint32_t state=0x12345678U;
  for(auto& b:input){state^=state<<13;state^=state>>17;state^=state<<5;b=static_cast<std::byte>(state);}
  std::array<std::int64_t,8> indexed{},request_only{};
  (void)PreparedGpuMatchSearch::prepare(input);
  (void)PreparedGpuMatchSearch::prepare_request(input);
  auto run=[&](bool request,std::int64_t& elapsed) {
    const auto start=std::chrono::steady_clock::now();
    const auto plan=request?PreparedGpuMatchSearch::prepare_request(input):PreparedGpuMatchSearch::prepare(input);
    elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
    require(plan.input().size()==input.size() && plan.has_cpu_index()!=request &&
        plan.device_buffer_bytes()==229376,"Preparation comparison changed input/device shape");
  };
  for(unsigned i=0;i<8;++i) {
    if(i%2){run(true,request_only[i]);run(false,indexed[i]);}
    else {run(false,indexed[i]);run(true,request_only[i]);}
  }
  std::sort(indexed.begin(),indexed.end());std::sort(request_only.begin(),request_only.end());
  std::cout<<"GPU match preparation CPU median wall ns: indexed="<<indexed[4]
      <<" request_only="<<request_only[4]<<" alternating_pairs=8 gpu_executed=false\n";
}
void fake(const u8*,u32,const u16*,u32,Match*,u32,u32) {}
}
int main(int argc,char** argv){try {
  if(argc==2 && std::string_view(argv[1])=="--canonical-only") {
    canonical_match_controls();
    std::cout<<"Canonical match strict gates: checks="<<checks<<" gpu_executed=false\n";
    return 0;
  }
  for(const std::size_t size:{0U,1U,3U,4U,16U,17U,63U,64U,513U,65536U}) {
    Bytes input(size);
    for(std::size_t i=0;i<size;++i)input[i]=static_cast<std::byte>((i%31)*7);
    const auto original=input;
    auto plan=PreparedGpuMatchSearch::prepare(input);
    std::fill(input.begin(),input.end(),std::byte{0xff});
    require(std::ranges::equal(plan.input(),original),"prepared match input is borrowed");
    require(plan.device_buffer_bytes()<=gpu_detail::max_batch_bytes,"match device buffers exceed the existing cap");
    auto request_plan=PreparedGpuMatchSearch::prepare_request(original);
    require(!request_plan.has_cpu_index() && plan.has_cpu_index(),"Explicit index ownership");
    require(std::ranges::equal(request_plan.input(),plan.input()) &&
        request_plan.device_buffer_bytes()==plan.device_buffer_bytes(),"Request-only source/budget differs");
    rejects([&]{(void)request_plan.predecessors();});
    if(size>=4) {
      const auto old_frame=encode_match_worker_request(plan,71);
      const auto fast_frame=encode_match_worker_request(request_plan,71);
      require(old_frame==fast_frame,"Request-only preparation changed wire bytes");
      const auto child=decode_match_worker_request(fast_frame);
      require(child.search.has_cpu_index() && std::ranges::equal(child.search.predecessors(),plan.predecessors()),
          "Worker did not independently rebuild the original CPU index");
      const auto old_matches=cpu(plan);
      const auto frame=encode_match_worker_reply(plan,71,old_matches,WorkerExecution::cpu_semantics);
      const auto fast_proposals=accept_match_worker_reply(frame,request_plan,71,WorkerExecution::cpu_semantics);
      const auto old_proposals=accept_match_worker_reply(frame,plan,71,WorkerExecution::cpu_semantics);
      auto corrupt=frame;corrupt[kMatchWorkerHeaderBytes]=std::byte{1};
      rejects([&]{accept_match_worker_reply(corrupt,request_plan,71,WorkerExecution::cpu_semantics);});
      rejects([&]{accept_match_worker_reply(frame,request_plan,72,WorkerExecution::cpu_semantics);});
      require(fast_proposals.size()==old_proposals.size(),"Request-only validation changed selected matches");
      for(std::size_t n=0;n<old_proposals.size();++n)
        require(fast_proposals[n].position==old_proposals[n].position &&
            fast_proposals[n].distance==old_proposals[n].distance &&
            fast_proposals[n].length==old_proposals[n].length,"Request-only proposal differs");
    }
    const auto result=cpu(plan);
    const auto proposals=plan.verified_proposals(result);
    std::uint32_t end=0;
    for(const auto& match:proposals) {
      require(match.position>=end&&match.length>=4&&match.distance<=match.position,
          "proposal ranges overlap or lack backward history");
      end=match.position+match.length;
    }
    if(size<=513)independent_index(plan);
    if(size<=64)small_oracle(plan,result);
    if(size==65536)require(plan.device_buffer_bytes()==229376&&!proposals.empty(),"full bounded search shape");
    if(size>3) {
      auto wrong=result;wrong.push_back({});
      rejects([&]{plan.verified_proposals(wrong);});
      wrong=result;wrong[0].distance=1;wrong[0].length=4;
      rejects([&]{plan.verified_proposals(wrong);});
      wrong=result;wrong.back().compared=comparison_limit+1;
      rejects([&]{plan.verified_proposals(wrong);});
    }
  }
  rejects([&]{PreparedGpuMatchSearch::prepare(Bytes(input_limit+1));});
  rejects([&]{PreparedGpuMatchSearch::prepare_request(Bytes(input_limit+1));});
  // Malformed index metadata remains bounded even when it has cycles or
  // plausible positions whose first bytes do not actually match.
  const std::array<u8,64> raw{1,2,3,4};
  std::array<u16,64> previous{};
  for(u32 i=0;i<64;++i)previous[i]=static_cast<u16>(i);
  require(search(raw.data(),64,previous.data(),64,1).length==0,"forward index accepted");
  previous[16]=8;previous[8]=8;
  auto bounded=search(raw.data(),64,previous.data(),64,1);
  require(bounded.candidates<=candidate_limit&&bounded.compared<=comparison_limit,"cyclic search exceeded work caps");
  require(search(nullptr,64,previous.data(),64,1)==Match{}&&
      search(raw.data(),64,nullptr,64,1)==Match{}&&
      search(raw.data(),65537,previous.data(),64,1)==Match{}&&
      search(raw.data(),64,previous.data(),63,1)==Match{}&&
      search(raw.data(),64,previous.data(),64,4096)==Match{},"malformed geometry reached source");
  // Validate an overlapping lane even if greedy parsing would skip it.
  const auto plan=PreparedGpuMatchSearch::prepare(Bytes(128,std::byte{81}));
  auto output=cpu(plan);
  output[2].distance=0;
  rejects([&]{plan.verified_proposals(output);});
  rejects([&]{plan.verify_matches(output);});
  rejects([&]{encode_match_worker_reply(plan,71,output,WorkerExecution::cpu_semantics);});
  auto api=make_kernel_api(fake);
  require(compatible_kernel_api(api),"typed match entry rejected");
  api.version++;require(!compatible_kernel_api(api),"foreign match entry accepted");
  api=make_kernel_api(nullptr);require(!compatible_kernel_api(api),"missing match entry accepted");
  preparation_measurement();
  std::cout<<"GPU match CPU semantics: checks="<<checks<<" device_bytes=229376 gpu_executed=false\n";
  return 0;
}catch(const std::exception& error){std::cerr<<"GPU match semantics failed: "<<error.what()<<'\n';return 1;}}
