#pragma once

#include "native_fs_fixture.hpp"
#include "flitzfs/native_filesystem.hpp"
#include <iostream>

namespace native_fixture {

struct ReadTraceRequest {
  std::size_t file;
  std::uint32_t offset, bytes;
};
struct ReadTrace {
  std::string_view name;
  std::vector<ReadTraceRequest> requests;
};

// Frozen numerical family workload. Logical requests are independent of
// compression, selected image layout, provider geometry and read API.
inline std::vector<ReadTrace> numerical_read_traces(std::span<const Bytes> inputs) {
  using namespace flitzfs;
  constexpr std::uint32_t extent=kNativeExtentBytes, range=128;
  if(inputs.size()!=8 || !std::ranges::all_of(inputs,[](const auto& b){return b.size()==2*extent;}))
    throw std::runtime_error("unexpected numerical read trace input geometry");
  std::vector<ReadTrace> traces{{"whole",{}},{"hot",{}},{"same_block",{}},{"interleaved",{}}};
  for(std::size_t i=0;i<inputs.size();++i)traces[0].requests.push_back({i,0,2*extent});
  std::uint32_t random=0x5e7a128bU;
  for(unsigned i=0;i<256;++i) {
    traces[1].requests.push_back({0,1234,range});
    traces[2].requests.push_back({i%inputs.size(),1234,range});
    random=random*1664525U+1013904223U;
    const auto offset=((random>>9)%(extent-range+1));
    traces[3].requests.push_back({(i/2)%inputs.size(),(i%2)*extent+offset,range});
  }
  return traces;
}

// Provider counters are sampled outside all data verification and output.
// Opening and inode resolution (including writer admission) are separate.
struct ReadTraceCounters {
  std::uint64_t bytes,calls,writes,fences;
  static ReadTraceCounters sample(const Ram& r) {return {r.read_bytes,r.read_calls,r.write_bytes,r.flushes};}
  ReadTraceCounters operator-(const ReadTraceCounters& earlier) const {
    return {bytes-earlier.bytes,calls-earlier.calls,writes-earlier.writes,fences-earlier.fences};
  }
};

template<class Name>
void profile_numerical_reads(const Ram& source,std::span<const Bytes> inputs,Name name,
    std::string_view arm,flitzfs::StoreCompressionOptions policy) {
  using namespace flitzfs;
  constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,kStoreMaxPhysicalBytes};
  for(const auto& trace:numerical_read_traces(inputs))for(const std::string_view mode:{"direct","batch","retained"}) {
    auto backing=image(source.stable,source.failure_unit);
    std::optional<NativeFilesystemSnapshot> snapshot;
    snapshot.emplace(NativeFilesystemSnapshot::open_image(backing,storage));
    std::vector<std::uint64_t> inodes;
    for(std::size_t i=0;i<inputs.size();++i)inodes.push_back(snapshot->stat(name(i)).inode);
    std::optional<NativeFilesystemWriter> writer;
    if(mode=="retained") {
      const auto identity=snapshot->identity();
      const auto generation=snapshot->storage_info().generation;
      snapshot.reset();
      writer.emplace(NativeFilesystemWriter::resume(PagedObjectStoreWriter::resume(backing,identity,
          generation,{kStoreMaxPhysicalBytes},policy)));
    }
    std::vector<NativeInodeReadRange> ranges;
    std::uint64_t logical=0;
    for(const auto& request:trace.requests) {
      ranges.push_back({inodes[request.file],request.offset,request.bytes});
      logical+=request.bytes;
    }
    const auto open=ReadTraceCounters::sample(*backing);
    std::vector<Bytes> results;
    if(mode=="batch")results=snapshot->read_inode_ranges(ranges);
    else {
      results.reserve(ranges.size());
      for(const auto& r:ranges)results.push_back(writer?writer->read_inode(r.inode,r.offset,r.bytes):
          snapshot->read_inode(r.inode,r.offset,r.bytes));
    }
    const auto reads=ReadTraceCounters::sample(*backing)-open;
    if(results.size()!=trace.requests.size() || reads.writes || reads.fences || open.writes ||
        backing->live!=source.stable || backing->stable!=source.stable)
      throw std::runtime_error("read trace changed backing or returned wrong result count");
    for(std::size_t i=0;i<results.size();++i) {
      const auto& r=trace.requests[i];
      if(!std::ranges::equal(results[i],std::span(inputs[r.file]).subspan(r.offset,r.bytes)))
        throw std::runtime_error("read trace returned different logical bytes");
    }
    std::cout<<"read_trace arm="<<arm<<" mode="<<mode<<" trace="<<trace.name
        <<" requests="<<ranges.size()<<" logical_bytes="<<logical
        <<" open_read_bytes="<<open.bytes<<" open_read_calls="<<open.calls
        <<" open_write_bytes="<<open.writes<<" open_fences="<<open.fences
        <<" range_read_bytes="<<reads.bytes<<" range_read_calls="<<reads.calls
        <<" range_write_bytes="<<reads.writes<<" range_fences="<<reads.fences<<" exact=1\n";
  }
}
} // namespace native_fixture
