#if defined(FLITZFS_NAMED_GO_READ_TRACE_QA_R0)
#if FLITZFS_NAMED_GO_READ_TRACE_QA_R0 != 1
#error "The standalone Go read-trace QA requires the exact test-only opt-in value 1"
#endif
// Standalone opt-in Go revision QA; no fixture payload is compiled in.
#include "native_corpus_fixture.hpp"
#include "native_read_trace_fixture.hpp"
#include "store_codec.hpp"
#include "clean_generation.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Opt-in Go revision QA: fixed scalar trace geometry, no fixture payload or expected data bytes.
namespace named_go_trace_qa {
using native_fixture::ReadTraceRequest;
struct FileSpec {std::string_view path; std::uint32_t bytes;};
struct TraceSpec {std::string_view name; std::span<const ReadTraceRequest> requests; std::uint64_t bytes;};
struct CorpusSpec {std::string_view name; std::uint64_t fixture_bytes, logical_bytes; std::span<const FileSpec> files; std::array<TraceSpec,3> traces;};
inline constexpr std::array<FileSpec, 10> go_files{{
  {"prior/go/parser/parser.go", 75256U},
  {"current/go/parser/parser.go", 74811U},
  {"prior/go/types/decl.go", 29561U},
  {"current/go/types/decl.go", 27844U},
  {"prior/go/types/resolver.go", 25913U},
  {"current/go/types/resolver.go", 25627U},
  {"prior/text/template/exec.go", 34130U},
  {"current/text/template/exec.go", 34130U},
  {"noise-small/00.bin", 24576U},
  {"noise-small/01.bin", 24576U},
}};
inline constexpr std::array<ReadTraceRequest, 2> go_t0{{
  {0U, 0U, 65536U},
  {1U, 0U, 65536U},
}};
inline constexpr std::array<ReadTraceRequest, 85> go_t1{{
  {0U, 4096U, 4096U},
  {1U, 8192U, 4096U},
  {2U, 20480U, 4096U},
  {3U, 0U, 4096U},
  {4U, 16384U, 4096U},
  {5U, 20480U, 4096U},
  {6U, 4096U, 4096U},
  {7U, 4096U, 4096U},
  {8U, 8192U, 4096U},
  {9U, 20480U, 4096U},
  {0U, 8192U, 4096U},
  {1U, 28672U, 4096U},
  {2U, 24576U, 4096U},
  {3U, 12288U, 4096U},
  {4U, 0U, 4096U},
  {5U, 0U, 4096U},
  {6U, 0U, 4096U},
  {7U, 8192U, 4096U},
  {8U, 4096U, 4096U},
  {9U, 12288U, 4096U},
  {0U, 20480U, 4096U},
  {1U, 69632U, 4096U},
  {2U, 16384U, 4096U},
  {3U, 16384U, 4096U},
  {4U, 12288U, 4096U},
  {5U, 16384U, 4096U},
  {6U, 8192U, 4096U},
  {7U, 0U, 4096U},
  {8U, 20480U, 4096U},
  {9U, 4096U, 4096U},
  {0U, 57344U, 4096U},
  {1U, 61440U, 4096U},
  {2U, 4096U, 4096U},
  {3U, 8192U, 4096U},
  {4U, 4096U, 4096U},
  {5U, 8192U, 4096U},
  {6U, 20480U, 4096U},
  {7U, 20480U, 4096U},
  {8U, 16384U, 4096U},
  {9U, 0U, 4096U},
  {0U, 69632U, 4096U},
  {1U, 65536U, 4096U},
  {2U, 12288U, 4096U},
  {3U, 20480U, 4096U},
  {4U, 8192U, 4096U},
  {5U, 4096U, 4096U},
  {6U, 12288U, 4096U},
  {7U, 28672U, 4096U},
  {8U, 12288U, 4096U},
  {9U, 8192U, 4096U},
  {0U, 36864U, 4096U},
  {1U, 40960U, 4096U},
  {2U, 0U, 4096U},
  {3U, 4096U, 4096U},
  {4U, 20480U, 4096U},
  {5U, 12288U, 4096U},
  {6U, 16384U, 4096U},
  {7U, 12288U, 4096U},
  {8U, 0U, 4096U},
  {9U, 16384U, 4096U},
  {0U, 28672U, 4096U},
  {1U, 57344U, 4096U},
  {2U, 8192U, 4096U},
  {6U, 28672U, 4096U},
  {7U, 16384U, 4096U},
  {0U, 53248U, 4096U},
  {1U, 0U, 4096U},
  {6U, 24576U, 4096U},
  {7U, 24576U, 4096U},
  {0U, 45056U, 4096U},
  {1U, 36864U, 4096U},
  {0U, 0U, 4096U},
  {1U, 49152U, 4096U},
  {0U, 49152U, 4096U},
  {1U, 24576U, 4096U},
  {0U, 24576U, 4096U},
  {1U, 45056U, 4096U},
  {0U, 16384U, 4096U},
  {1U, 20480U, 4096U},
  {0U, 32768U, 4096U},
  {1U, 12288U, 4096U},
  {0U, 40960U, 4096U},
  {1U, 4096U, 4096U},
  {0U, 12288U, 4096U},
  {1U, 16384U, 4096U},
}};
inline constexpr std::array<ReadTraceRequest, 10> go_t2{{
  {0U, 65536U, 9720U},
  {1U, 65536U, 9275U},
  {2U, 0U, 29561U},
  {3U, 0U, 27844U},
  {4U, 0U, 25913U},
  {5U, 0U, 25627U},
  {6U, 0U, 34130U},
  {7U, 0U, 34130U},
  {8U, 0U, 24576U},
  {9U, 0U, 24576U},
}};
inline constexpr CorpusSpec go_spec{"go", 376760ULL, 376424ULL, go_files, {{{"standard-shaped-seq64k", go_t0, 131072ULL}, {"standard-shaped-rand4k", go_t1, 348160ULL}, {"short-and-tail-exact", go_t2, 245352ULL}}}};
}

namespace {
using namespace native_fixture;
using namespace named_go_trace_qa;
constexpr std::uint64_t capacity=64ULL*1024*1024;
constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,capacity};
// Fixture path is supplied explicitly to this standalone QA executable.

void require(bool ok,const char* message) {
  if(!ok)throw std::runtime_error(message);
}
// The only admitted cohort is the exact reproducible Go fixture.
void verify_geometry(const NamedCorpusFixture& fixture,const CorpusSpec& spec) {
  fixture.verify_held();
  require(fixture.fixture_bytes()==spec.fixture_bytes && fixture.logical_bytes()==spec.logical_bytes &&
      fixture.files().size()==spec.files.size(),"named fixture extent");
  for(std::size_t i=0;i<spec.files.size();++i)
    require(fixture.files()[i].path==spec.files[i].path &&
      fixture.files()[i].bytes==spec.files[i].bytes,"named fixture ordinal");
}
std::vector<Bytes> held_inputs(const NamedCorpusFixture& fixture,const CorpusSpec& spec) {
  verify_geometry(fixture,spec);
  std::vector<Bytes> inputs;
  inputs.reserve(spec.files.size());
  for(const auto& file:fixture.files())inputs.push_back(fixture.read(file));
  fixture.verify_held();
  return inputs;
}
void verify_fixture_digest(const CorpusSpec& spec,std::span<const Bytes> inputs) {
  namespace cg=flitzfs::clean_generation;
  require(inputs.size()==spec.files.size(),"named digest count");
  cg::Bytes canonical;
  canonical.reserve(static_cast<std::size_t>(spec.fixture_bytes));
  const auto append32=[&](std::uint32_t value) {
    for(unsigned i=0;i<4;++i)canonical.push_back(static_cast<cg::Byte>((value>>(8*i))&255U));
  };
  for(char c:std::string_view("FLSTREE1"))canonical.push_back(static_cast<cg::Byte>(c));
  append32(static_cast<std::uint32_t>(inputs.size()));
  for(std::size_t i=0;i<inputs.size();++i) {
    const auto& file=spec.files[i];
    require(file.path.size()<=1024 && inputs[i].size()==file.bytes,"named digest record geometry");
    append32(static_cast<std::uint32_t>(file.path.size()));
    append32(file.bytes);
    for(char c:file.path)canonical.push_back(static_cast<cg::Byte>(c));
    for(std::byte value:inputs[i])canonical.push_back(std::to_integer<cg::Byte>(value));
  }
  constexpr cg::Digest expected{0xc1U, 0x21U, 0x16U, 0xe3U, 0x43U, 0xffU, 0x51U, 0xd6U, 0x9bU, 0x4eU, 0xceU, 0xbdU, 0x07U, 0x21U, 0x60U, 0x64U, 0x3fU, 0xf9U, 0x42U, 0x93U, 0x13U, 0xd1U, 0x36U, 0x2aU, 0x71U, 0xdeU, 0xa7U, 0xb9U, 0x59U, 0x4eU, 0x48U, 0x3bU};
  require(canonical.size()==spec.fixture_bytes && cg::sha256(cg::View(canonical))==expected,
      "named fixture SHA-256");
}
void verify_held_inputs(const NamedCorpusFixture& fixture,const CorpusSpec& spec,
    std::span<const Bytes> inputs) {
  verify_geometry(fixture,spec);
  require(inputs.size()==spec.files.size(),"named retained count");
  for(std::size_t i=0;i<inputs.size();++i)
    require(fixture.read(fixture.files()[i])==inputs[i],"named held bytes changed");
  fixture.verify_held();
}
std::vector<ReadTrace> admitted_traces(const CorpusSpec& spec,std::span<const Bytes> inputs) {
  std::vector<ReadTrace> out;
  out.reserve(spec.traces.size());
  for(const auto& trace:spec.traces) {
    require(!trace.requests.empty() && trace.requests.size()<=1024,"named trace request count");
    ReadTrace dest{trace.name,{}};
    dest.requests.reserve(trace.requests.size());
    std::uint64_t total=0;
    for(const auto& r:trace.requests) {
      require(r.file<inputs.size() && r.bytes>0 &&
          r.offset<=inputs[r.file].size() && r.bytes<=inputs[r.file].size()-r.offset,
          "named trace range");
      require(total<=kNativeMaxReadBytes && r.bytes<=kNativeMaxReadBytes-total,"named trace byte cap");
      total+=r.bytes;
      dest.requests.push_back(r);
    }
    require(total==trace.bytes,"named trace exact logical bytes");
    out.push_back(std::move(dest));
  }
  return out;
}
void one_arm(const NamedCorpusFixture& fixture,const CorpusSpec& spec,
    std::span<const Bytes> inputs,std::span<const ReadTrace> traces,bool automatic) {
  const StoreCompressionOptions policy{automatic?StoreCompressionMode::automatic:StoreCompressionMode::raw,
      automatic?3:1,automatic,false};
  const std::string_view arm=automatic?"auto":"raw";
  auto source=std::make_shared<Ram>(Ram::FlushMode::written_ranges);
  source->failure_unit=65536;
  source->capacity=capacity;
  {
    auto writer=NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(source,identity(),{capacity},policy),
        NativeIndexedDataLayout::extents);
    for(const auto& directory:fixture.directories())
      (void)file_apply(writer,file_create(directory,true));
    for(std::size_t i=0;i<inputs.size();++i) {
      require(inputs[i].size()==spec.files[i].bytes,"named input size");
      const auto& path=fixture.files()[i].path;
      const std::array<NativeFileMutation,2> ops{file_create(path),file_write(path,0,inputs[i])};
      (void)writer.apply(ops);
    }
    auto snapshot=writer.snapshot();
    snapshot.verify_all();
    for(std::size_t i=0;i<inputs.size();++i) {
      const auto& path=fixture.files()[i].path;
      require(snapshot.stat(path).logical_bytes==inputs[i].size() &&
          snapshot.read(path,0,spec.files[i].bytes)==inputs[i],"named logical input mismatch");
    }
  }
  require(source->extent()>0 && source->extent()<=capacity && source->live==source->stable,
      "named stable backing");
  // These are RAM provider bytes, never elapsed/physical disk/OS queue measurements.
  std::cout<<"named_trace_begin corpus="<<spec.name<<" arm="<<arm
      <<" files="<<spec.files.size()<<" logical_bytes="<<spec.logical_bytes
      <<" image_bytes="<<source->extent()<<" zstd_version="<<store_zstd_version()<<"\n";
  profile_selected_reads(*source,inputs.size(),[&](std::size_t i){return fixture.files()[i].path;},
      [&](std::size_t i){return std::span<const std::byte>(inputs[i]);},traces,arm,policy,storage,true,true);
  verify_held_inputs(fixture,spec,inputs);
  std::cout<<"named_trace_end corpus="<<spec.name<<" arm="<<arm<<" receipts=9 exact=1\n";
}
} // namespace

int main(int argc,char** argv) {
  try {
    require(argc==2,"exact one external fixture path required");
    const auto& spec=go_spec;
    // Do not silently substitute a raw/no-Zstd AUTO cohort.
    require(store_zstd_available() && store_zstd_version()==10600U &&
        !store_lz4_available() && !flitzfs::detail::store_match_sequences_available(),
        "qualified Zstd160 provider required");
    const NamedCorpusFixture fixture{std::filesystem::path(argv[1]),true};
    const auto inputs=held_inputs(fixture,spec);
    verify_fixture_digest(spec,inputs);
    fixture.verify_held();
    const auto traces=admitted_traces(spec,inputs);
    one_arm(fixture,spec,inputs,traces,false);
    one_arm(fixture,spec,inputs,traces,true);
    fixture.verify_held();
    std::cout<<"NAMED_TRACE_MODEL PASS corpus="<<spec.name
        <<" receipts=18 external_fio=NO external_diskspd=NO native_volume=NO physical_timing=NO\n";
    return 0;
  }catch(const std::exception&) {
    // No path, external input or exception text is emitted.
    std::cerr<<"NAMED_TRACE_MODEL REFUSED\n";
    return 78;
  }
}
#else
#include "native_fs_fixture.hpp"
#include "native_scale_layout_fixture.hpp"
#include "native_read_trace_fixture.hpp"
#include "native_transform_shadow_fixture.hpp"
#include "native_cold_sampling_fixture.hpp"
#include "native_cold_success_capacity_fixture.hpp"
#include "native_cold_recipe_fixture.hpp"
#include "native_cold_output_buffers_fixture.hpp"
#include "native_group_section_placement_fixture.hpp"
#include "native_group_outer_price_fixture.hpp"
#include "native_group_settled_prefix_fixture.hpp"
#include "native_group_settled_cold_fixture.hpp"
#include "native_group_lane_mosaic_fixture.hpp"
#include "flitzfs/native_maintenance.hpp"
#include "flitzfs/native_session.hpp"
#include "../src/record_digest.hpp"
#include "../src/store_codec.hpp"
#include <charconv>
#include <iostream>
#include <numeric>
#include <set>

namespace {
using namespace native_fixture;
using Phase=NativeMaintenancePhase;
constexpr unsigned members=4;
// Explicit fixture capacity, not the legacy 64 MiB object-store default.
constexpr std::uint64_t capacity=512ULL*1024*1024;
constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,capacity};
constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic,3,true,true};

void require(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}
StoreIdentity id(unsigned n){auto result=identity();result[0]=static_cast<std::byte>(n);return result;}
auto ram(std::uint32_t unit) {
  auto result=std::make_shared<Ram>(Ram::FlushMode::written_ranges);
  result->failure_unit=unit;result->capacity=capacity;
  return result;
}
struct File {
  unsigned family,member;
  std::string name;
  Bytes bytes;
};

std::vector<File> inputs(std::string_view cohort,unsigned families,bool related,unsigned width=members) {
  const bool alternate=cohort=="crossed_alt",variable_stride=cohort=="stride8_var",variable_cross=cohort=="crossed_var";
  const bool final_cross=cohort=="crossed_final",dual_cross=cohort=="crossed_dual";
  const bool mosaic=cohort=="mosaic" || cohort=="mosaic_block",mosaic_block=cohort=="mosaic_block";
  const bool crossed=cohort=="crossed" || alternate || variable_cross || final_cross || dual_cross || mosaic;
  require(crossed || cohort=="stride8" || variable_stride,"unknown scale cohort");
  std::vector<File> result;
  result.reserve(families*(width?width:5));
  std::set<detail::Digest> distinct;
  for(unsigned f=0;f<families;++f) {
    const unsigned seed=719347+f*131071+1048573*(mosaic_block?8:mosaic?7:dual_cross?6:final_cross?5:variable_cross?4:variable_stride?3:alternate?2:crossed?1:0);
    const auto base=data(kNativeExtentBytes,seed);
    const auto count=width?width:2+f%4;
    for(unsigned m=0;m<count;++m) {
      auto bytes=related?base:data(kNativeExtentBytes,seed+1009*(m+1));
      if(related && (m || mosaic)) {
        const auto independent=crossed?data(kNativeExtentBytes,seed+7013*(mosaic?m+1:m)):Bytes{};
        for(std::size_t at=0;at<bytes.size();at+=8) {
          const auto row=at/8;
          if(mosaic) {
            const auto lane=(m+(mosaic_block?at/4096:0))%4;
            std::copy_n(independent.begin()+at+2*lane,2,bytes.begin()+at+2*lane);
          }else if(dual_cross) {
            add_little_endian(std::span(bytes).subspan(at+2,2),m*43+(3*row+2*m)%11);
            add_little_endian(std::span(bytes).subspan(at+6,2),m*61+(7*row+m)%13);
            std::copy_n(independent.begin()+at+4,2,bytes.begin()+at+4);
          }else if(final_cross) {
            add_little_endian(std::span(bytes).subspan(at+6,2),m*37+(5*row+m)%7);
            std::copy_n(independent.begin()+at,2,bytes.begin()+at);
          }else if(variable_cross) {
            add_little_endian(std::span(bytes).subspan(at+2,2),m*29+(7*row+m)%5);
            std::copy_n(independent.begin()+at+4,2,bytes.begin()+at+4);
          }else if(variable_stride) {
            add_little_endian(std::span(bytes).subspan(at,2),m*13+(3*row+m)%5);
            add_little_endian(std::span(bytes).subspan(at+4,2),m*31+(row+2*m)%7);
          }else if(alternate) {
            add_little_endian(std::span(bytes).subspan(at+4,2),m*23+(3*row+m)%7);
            std::copy_n(independent.begin()+at,2,bytes.begin()+at);
          }else {
            add_little_endian(std::span(bytes).subspan(at,2),m*11+(row+m)%7);
            if(crossed)std::copy_n(independent.begin()+at+2,2,bytes.begin()+at+2);
            else add_little_endian(std::span(bytes).subspan(at+4,2),m*19+(5*row+m)%7);
          }
        }
      }
      bytes.back()|=std::byte{0x80};
      require(distinct.insert(detail::record_digest(bytes)).second,"scale fixture contains duplicate files");
      result.push_back({f,m,"family-"+std::to_string(f)+"-member-"+std::to_string(m),std::move(bytes)});
    }
  }
  return result;
}

std::string input_digest(std::span<const File> files) {
  Bytes hashes;
  hashes.reserve(files.size()*detail::Digest{}.size());
  for(const auto& file:files) {
    const auto digest=detail::record_digest(std::as_bytes(std::span(file.name)),file.bytes);
    hashes.insert(hashes.end(),digest.begin(),digest.end());
  }
  const auto root=detail::record_digest(hashes);
  constexpr std::string_view hex="0123456789abcdef";
  std::string result;
  for(auto b:root) {
    const auto value=std::to_integer<unsigned>(b);
    result.push_back(hex[value>>4]);result.push_back(hex[value&15]);
  }
  return result;
}

void put(NativeFileSession& session,const File& file) {
  session.create_entry(file.name);
  auto handle=session.open(file.name,{true,true,false});
  session.write(handle,0,file.bytes);
  session.cleanup(handle,false);session.close(handle);
}

void verify(const NativeFilesystemSnapshot& snapshot,std::span<const File> files) {
  snapshot.verify_all();
  for(const auto& file:files)
    require(snapshot.stat(file.name).logical_bytes==file.bytes.size() &&
        snapshot.read(file.name,0,static_cast<std::uint32_t>(file.bytes.size()))==file.bytes,
        "scale profile changed file bytes");
}
// Scale requests are frozen in canonical family order, independent of
// any actual selected base, physical object or member representation.
void profile_scale_reads(const Ram& source,std::span<const File> files,StoreCompressionOptions policy,bool mixed) {
  constexpr std::uint32_t extent=kNativeExtentBytes,range=128;
  std::vector<std::size_t> starts;
  for(std::size_t i=0;i<files.size();++i)
    if(!i || files[i].family!=files[i-1].family)starts.push_back(i);
  const auto families=starts.size();starts.push_back(files.size());
  require(families>0,"empty scale trace");
  const auto lanes=(std::min)(families,std::size_t{16});
  std::vector<ReadTrace> traces{{"whole",{}},{"hot",{}},{"family",{}},{"interleaved",{}}};
  for(std::size_t i=0;i<lanes;++i) {
    const auto f=i*families/lanes;
    require(starts[f+1]-starts[f]>=2,"scale family too short");
    for(std::size_t m=0;m<2;++m)traces[0].requests.push_back({starts[f]+m,0,extent});
  }
  std::uint32_t random=0x5e7a128bU;
  for(unsigned i=0;i<256;++i) {
    traces[1].requests.push_back({starts[0]+1,1234,range});
    traces[2].requests.push_back({starts[0]+i%(starts[1]-starts[0]),1234,range});
    const auto f=(i%lanes)*families/lanes;
    const auto member=(i/lanes)%(starts[f+1]-starts[f]);
    random=random*1664525U+1013904223U;
    const auto offset=(random>>9)%(extent-range+1);
    traces[3].requests.push_back({starts[f]+member,offset,range});
  }
  if(mixed) {
    // Freeze a phase-changing trace independently of cache or selected layout.
    ReadTrace phases{"mixed",{}};
    const auto append=[&](std::size_t trace,std::size_t first) {
      const auto& from=traces[trace].requests;
      phases.requests.insert(phases.requests.end(),from.begin()+first,from.begin()+first+64);
    };
    append(1,0);phases.requests.push_back({starts[0]+1,0,extent});
    append(3,0);append(2,0);phases.requests.push_back({starts[0],0,extent});append(3,64);
    traces.push_back(std::move(phases));
  }
  profile_selected_reads(source,files.size(),[&](std::size_t i){return files[i].name;},
      [&](std::size_t i){return std::span(files[i].bytes);},traces,"selected",policy,storage,false);
}

enum class ScaleDiagnostic {none,layout,trace,mixed,transform,mosaic};
struct ProtectedImage {
  std::uint64_t bytes;
  NativeSharedBaseInfo groups;
};
ProtectedImage compact(const NativeFilesystemSnapshot& source,std::span<const File> files,
    std::uint32_t unit,unsigned target_id,StoreCompressionOptions selected_encoding,ScaleDiagnostic diagnostic=ScaleDiagnostic::none) {
  auto target=ram(unit);
  (void)NativeFilesystemWriter::compact(source,target,id(target_id),selected_encoding);
  const auto snapshot=NativeFilesystemSnapshot::open_image(target,storage);
  verify(snapshot,files);
  require(target->durable_matches_live(),"scale target is not durably verified");
  if(diagnostic==ScaleDiagnostic::layout)scale_layout_fixture::inspect(target,snapshot,files,capacity);
  if(diagnostic==ScaleDiagnostic::trace || diagnostic==ScaleDiagnostic::mixed)
    profile_scale_reads(*target,files,selected_encoding,diagnostic==ScaleDiagnostic::mixed);
  if(diagnostic==ScaleDiagnostic::transform)transform_shadow::inspect(target,capacity);
  if(diagnostic==ScaleDiagnostic::mosaic)group_lane_mosaic::inspect(target,capacity,selected_encoding,unit);
  return {target->extent(),snapshot.shared_base_info()};
}

// Direct full-cohort publication isolates same-base representation pricing
// from discovery order. The pinned independent selection must remain exact.
void compatible_group() {
  if(!store_zstd_available()) {
    std::cout<<"numeric_scale skipped=zstd_unavailable\n";
    return;
  }
  const auto files=inputs("crossed_var",1,true,3);
  auto head=ram(4096),backing=ram(4096);
  {
    auto session=NativeFileSession::create_indexed_volume(head,id(90),backing,id(1),
        {capacity},encoding,NativeDispositionPolicy::aggregate,{},NativeVolumePlacement::external,
        NativeIndexedDataLayout::inline_small_files,NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
    for(const auto& file:files)put(session,file);
  }
  const auto pinned=NativeFilesystemSnapshot::open_image(backing,storage);
  const auto baseline=compact(pinned,files,4096,2,encoding);
  std::size_t prefix_count=0;
  {
    const auto frozen=PagedObjectStoreSnapshot::open(backing,{capacity});
    auto writer=PagedObjectStoreWriter::resume(backing,id(1),frozen.info().generation,{capacity},encoding);
    const auto source=writer.snapshot();
    const detail::IndexedVolumeView view(source,source.read(1));
    auto root=view.root();
    std::array<NativeExtentSelection,3> selected;
    for(std::size_t i=0;i<files.size();++i)selected[i]={view.resolve(files[i].name).inode,0};
    detail::IndexedSharedBasePreparation work(source,root,selected.front(),selected,{},false,false);
    work.admit_variants(true,true,true,true);
    require(!work.advance({},nullptr),"compatible cohort did not enter encoding");
    std::weak_ptr<const void> window;
    for(std::size_t peer=1;peer<selected.size();++peer)
      require(work.stage_search(selected.size()-1,window,NativeSharedBaseSearchPurpose::section_comparison),
          "compatible cohort did not stage checked inputs");
    bool ready=false;
    for(std::size_t step=0;step<8*selected.size() && !ready;++step)ready=work.advance({},nullptr);
    require(ready,"compatible cohort exceeded bounded preparation");
    const auto result=work.finish(writer,source,root);
    prefix_count=result.prefixed_zstd_members;
    require(result.applied && !result.packed_reference && result.members==files.size(),
        "compatible cohort did not publish a complete shared base");
    const auto store=writer.snapshot();
    const detail::NativeNameIndex names(store);
    std::array<detail::NativeGroupMethod,3> methods{};
    std::optional<detail::NativeGroupReference> first;
    for(std::size_t i=0;i<selected.size();++i) {
      const auto object=names.find(detail::native_extent_key(selected[i].inode,0));
      require(object.has_value(),"compatible member missing");
      const auto frame=store.read(*object,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
      const auto reference=detail::read_native_group_header(std::span(frame).subspan(detail::kIndexedExtentHeaderBytes),
          detail::NativeGroupMethod::prefixed_zstd);
      if(!first)first=reference;
      require(reference.base_id==first->base_id && reference.base_generation==first->base_generation &&
          reference.base_digest==first->base_digest && reference.decoded_digest==detail::record_digest(files[i].bytes),
          "compatible portfolio changed the shared base/member binding");
      methods[i]=reference.method;
    }
    require(methods[0]==detail::NativeGroupMethod::aligned_patches &&
        methods[1]==detail::NativeGroupMethod::modular_delta &&
        methods[2]==detail::NativeGroupMethod::prefixed_zstd && result.prefixed_zstd_members==1,
        "compatible group did not retain the smaller outer modular member and one prefix");
  }
  const auto current=NativeFilesystemSnapshot::open_image(backing,storage);
  const auto after=compact(current,files,4096,3,encoding,ScaleDiagnostic::layout);
  verify(pinned,files);verify(current,files);
  require(after.groups.members==files.size() && after.groups.bases==1 && after.bytes<baseline.bytes &&
      backing->durable_matches_live(),"compatible group failed exact protected allocation");
  std::cout<<"compatible_group prefixes="<<prefix_count<<" independent="<<baseline.bytes
      <<" grouped="<<after.bytes<<" cpu_exact=1 retained_exact=1\n";
}

void profile(std::string_view cohort,unsigned families,std::uint32_t unit,bool related,bool spread,bool ordinal,
    bool history=false,bool deferred=false,unsigned width=members,bool raw_mode=false,ScaleDiagnostic diagnostic=ScaleDiagnostic::none) {
  const auto files=inputs(cohort,families,related,width);
  const auto selected_encoding=raw_mode?StoreCompressionOptions{StoreCompressionMode::raw,1,false}:encoding;
  auto head=ram(unit),backing=ram(unit);
  std::optional<NativeFileSession> session;
  session.emplace(NativeFileSession::create_indexed_volume(head,id(90),backing,id(1),
      {capacity},selected_encoding,NativeDispositionPolicy::aggregate,{},NativeVolumePlacement::external,
      NativeIndexedDataLayout::inline_small_files,NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact));
  std::vector<std::size_t> order(files.size());
  std::iota(order.begin(),order.end(),std::size_t{0});
  if(spread)std::ranges::sort(order,[&](auto a,auto b) {
    return std::pair{files[a].member,files[a].family}<std::pair{files[b].member,files[b].family};
  });
  for(auto index:order)put(*session,files[index]);
  session.reset();
  const auto prior=NativeFilesystemSnapshot::open_image(backing,storage);
  const auto before=compact(prior,files,unit,2,selected_encoding);
  require(!before.groups.members && !before.groups.bases,"independent scale image has references");
  const auto before_head=head->extent(),ingested=backing->extent();
  session.emplace(NativeFileSession::resume_closed_indexed_volume(head,id(90),1,
      [&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?backing:nullptr;},selected_encoding));
  NativeMaintenancePolicy policy;policy.ordinal_lane_nominations=ordinal;
  if(history)policy.ordinal_lane_maximum_representatives=kOptimizationGroupRepresentatives;
  policy.ordinal_lane_defer_cross_window_publication=deferred;
  const auto before_reads=backing->read_bytes,before_calls=backing->read_calls,before_writes=backing->write_bytes;
  NativeMaintenanceProgress outcome;
  std::uint64_t peak_samples=0,peak_grant=0,peak_bytes=0,peak_history=0,peak_history_grant=0,peak_history_bytes=0;
  {
    NativeGroupMaintenance controller(*session,policy);
    NativeMaintenanceObservation o{1,1000,16ULL<<30,12ULL<<30,32ULL<<30,24ULL<<30,1000,0,1000,true};
    for(unsigned step=0;step<12000;++step) {
      ++o.sequence;o.captured_ms+=1000;
      outcome=controller.advance(o,o.captured_ms);
      require(outcome.phase!=Phase::failed && outcome.ordinal_lane_retained_samples<=outcome.ordinal_lane_granted_samples &&
          outcome.ordinal_lane_retained_representatives<=outcome.ordinal_lane_granted_representatives,
          "scale controller failed or exceeded grant");
      peak_samples=(std::max)(peak_samples,outcome.ordinal_lane_retained_samples);
      peak_grant=(std::max)(peak_grant,outcome.ordinal_lane_granted_samples);
      peak_bytes=(std::max)(peak_bytes,outcome.ordinal_lane_granted_bytes);
      peak_history=(std::max)(peak_history,outcome.ordinal_lane_retained_representatives);
      peak_history_grant=(std::max)(peak_history_grant,outcome.ordinal_lane_granted_representatives);
      peak_history_bytes=(std::max)(peak_history_bytes,outcome.ordinal_lane_granted_representative_bytes);
      if(outcome.phase==Phase::idle || (outcome.deferral==NativeMaintenanceDeferral::capacity && !controller.pending()))break;
    }
    if(outcome.phase!=Phase::idle || outcome.ordinal_lane_retained_samples)
      std::cerr<<"numeric_scale_unsettled phase="<<static_cast<unsigned>(outcome.phase)
          <<" deferral="<<static_cast<unsigned>(outcome.deferral)<<" sampled="<<outcome.sampled_extents
          <<" attempted="<<outcome.attempted_groups<<" published="<<outcome.published_groups
          <<" retained="<<outcome.ordinal_lane_retained_samples<<" grant="<<outcome.ordinal_lane_granted_samples
          <<" owned_payload="<<outcome.owned_payload_bytes<<" append_shortfall="<<outcome.append_shortfall_bytes
          <<" pending="<<controller.pending()<<'\n';
    require(outcome.phase==Phase::idle && !outcome.ordinal_lane_retained_samples &&
        !outcome.ordinal_lane_retained_representatives,"scale controller did not settle");
    if(!history)require(!outcome.ordinal_lane_history_samples && !outcome.ordinal_lane_history_groups &&
        !peak_history_grant,"current-only scale policy admitted prior ordinal observations");
    require(outcome.ordinal_lane_price_retries<=outcome.ordinal_lane_price_ties,
        "ordinal price retries exceed checked ties");
    if(!deferred || raw_mode || (unit!=4096 && unit!=65536))
      require(!outcome.ordinal_lane_deferred_groups && !outcome.ordinal_lane_history_only_groups &&
          !outcome.ordinal_lane_price_ties && !outcome.ordinal_lane_price_retries,
          "eager or unqualified scale policy unexpectedly delayed publication");
    const auto reads=backing->read_calls,writes=backing->writes;
    ++o.sequence;o.captured_ms+=1000;
    require(controller.advance(o,o.captured_ms).phase==Phase::idle && backing->read_calls==reads && backing->writes==writes,
        "settled scale controller performed more I/O");
  }
  const auto maintenance_reads=backing->read_bytes-before_reads;
  const auto maintenance_calls=backing->read_calls-before_calls;
  const auto maintenance_writes=backing->write_bytes-before_writes;
  session.reset();
  verify(prior,files);
  const auto current=NativeFilesystemSnapshot::open_image(backing,storage);
  const auto after=compact(current,files,unit,3,selected_encoding,diagnostic);
  const auto selected=current.shared_base_info();
  require(after.groups.members==selected.members && after.groups.bases==selected.bases &&
      backing->durable_matches_live() && head->durable_matches_live(),"scale compaction changed referenced inventory");
  if(!raw_mode && history && !deferred && related && spread && cohort=="stride8" && families==32 && width==members)
    require(selected.members==files.size() && selected.bases==families && outcome.ordinal_lane_history_groups,
        "cross-window training regression lost a related family");
  if(!raw_mode && deferred && related && spread && cohort=="crossed" && families==64 && width==members && unit==65536)
    require(selected.members==files.size() && selected.bases==families && outcome.published_groups==families &&
        outcome.ordinal_lane_deferred_groups && outcome.ordinal_lane_history_only_groups,
        "delayed settlement lost a family or published an intermediate base");
  if(!raw_mode && deferred && related && spread && cohort=="crossed_var" && families==64 && width==3 && unit==4096)
    require(selected.members==files.size() && selected.bases==families && outcome.published_groups==families &&
        outcome.ordinal_lane_deferred_groups && outcome.ordinal_lane_history_only_groups,
        "fine delayed settlement lost a complete compatible family");
  if(!raw_mode && deferred && related && !spread && cohort=="crossed_dual" && families==64 && !width && unit==65536)
    require(selected.members==171 && selected.bases==41 && after.bytes==22282240 &&
        outcome.ordinal_lane_price_retries && outcome.ordinal_lane_price_ties>=outcome.ordinal_lane_price_retries,
        "checked final price retry failed to recover the three lost dual-lane families");
  std::cout<<"numeric_scale cohort="<<cohort<<" families="<<families<<" members_per_family="<<width
      <<" unit="<<unit<<" capacity="<<capacity<<" related="<<related<<" order="<<(spread?"spread":"clustered")
      <<" policy="<<(deferred?"ordinal_deferred":history?"ordinal_history":ordinal?"ordinal":"default")<<" files="<<files.size()
      <<" logical_bytes="<<files.size()*kNativeExtentBytes<<" input_digest="<<input_digest(files);
  if(raw_mode)std::cout<<" encoding=raw";
  std::cout<<'\n';
  std::cout<<"numeric_scale_profile independent="<<before.bytes<<" independent_head="<<before_head
      <<" grouped="<<after.bytes<<" grouped_head="<<head->extent()
      <<" ingested="<<ingested<<" maintained="<<backing->extent()
      <<" members="<<selected.members<<" bases="<<selected.bases
      <<" published="<<outcome.published_groups<<" attempted="<<outcome.attempted_groups
      <<" sampled="<<outcome.sampled_extents<<" reused="<<outcome.reused_features
      <<" ordinal_samples="<<outcome.ordinal_lane_samples<<" postings="<<outcome.ordinal_lane_postings
      <<" nominations="<<outcome.ordinal_lane_groups<<" peak_samples="<<peak_samples
      <<" peak_grant="<<peak_grant<<" peak_granted_bytes="<<peak_bytes
      <<" maintenance_reads="<<maintenance_reads<<" maintenance_calls="<<maintenance_calls
      <<" maintenance_writes="<<maintenance_writes<<" minimum_saving="<<outcome.minimum_compacted_bytes_saved
      <<" cpu_exact=1 retained_exact=1 idle_io=0";
  if(history)std::cout<<" history_samples="<<outcome.ordinal_lane_history_samples
      <<" history_groups="<<outcome.ordinal_lane_history_groups<<" peak_history="<<peak_history
      <<" peak_history_grant="<<peak_history_grant<<" peak_history_bytes="<<peak_history_bytes;
  if(deferred)std::cout<<" deferred_groups="<<outcome.ordinal_lane_deferred_groups
      <<" history_only_groups="<<outcome.ordinal_lane_history_only_groups
      <<" price_ties="<<outcome.ordinal_lane_price_ties
      <<" price_retries="<<outcome.ordinal_lane_price_retries;
  std::cout<<'\n';
}
// Actual separated prior bindings, replay/foreground preservation, fresh
// refusal, narrow owner release, and a stale file mutation before the next
// window. No codec dependency or retained decoded data is required.
void history_pressure(bool deferred=false,bool fine=false) {
  constexpr unsigned families=64;
  constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  const auto width=deferred?3U:2U,unit=deferred && !fine?65536U:4096U;
  const bool delayed_admitted=deferred && store_zstd_available();
  const auto selected_encoding=delayed_admitted?encoding:raw;
  auto all=inputs("stride8",families,true);
  std::vector<File> files;
  for(unsigned f=0;f<families;++f)for(unsigned m=0;m<width;++m)
    files.push_back(std::move(all[f*members+m]));
  auto head=ram(unit),backing=ram(unit);
  auto session=NativeFileSession::create_indexed_volume(head,id(90),backing,id(1),
      {capacity},selected_encoding,NativeDispositionPolicy::aggregate,{},NativeVolumePlacement::external,
      NativeIndexedDataLayout::inline_small_files,NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact);
  for(unsigned m=0;m<width;++m)for(unsigned f=0;f<families;++f)put(session,files[width*f+m]);
  NativeMaintenancePolicy policy;policy.ordinal_lane_nominations=true;
  policy.ordinal_lane_maximum_representatives=kOptimizationGroupRepresentatives;
  policy.ordinal_lane_defer_cross_window_publication=deferred;
  for(unsigned variant=0;variant<3;++variant) {
    auto invalid=policy;
    if(variant==0)invalid.ordinal_lane_nominations=false;
    else if(variant==1)invalid.ordinal_lane_maximum_representatives=kOptimizationGroupRepresentatives+1;
    else {
      invalid.ordinal_lane_maximum_representatives=0;
      invalid.ordinal_lane_defer_cross_window_publication=true;
    }
    bool refused=false;
    try{NativeGroupMaintenance rejected(session,invalid);}
    catch(const NativeFsError& error){refused=error.code()==NativeFsErrorCode::invalid_operation;}
    require(refused,"invalid ordinal representative policy admitted");
  }
  NativeGroupMaintenance controller(session,policy);
  NativeMaintenanceObservation o{1,1000,16ULL<<30,12ULL<<30,32ULL<<30,24ULL<<30,1000,0,1000,true};
  const auto next=[&](std::uint64_t available=12ULL<<30,bool foreground=false) {
    ++o.sequence;o.captured_ms+=1000;o.physical_available=available;o.foreground_pending=foreground;
    const auto progress=controller.advance(o,o.captured_ms);
    require(progress.phase!=Phase::failed && progress.ordinal_lane_retained_representatives<=
        progress.ordinal_lane_granted_representatives,"history pressure controller failed");
    return progress;
  };
  const auto retain=[&] {
    const auto deferred_before=controller.progress().ordinal_lane_deferred_groups;
    for(unsigned step=0;step<2000;++step) {
      const auto progress=next();
      if(progress.ordinal_lane_retained_representatives &&
          (!delayed_admitted || progress.ordinal_lane_granted_representatives<families ||
           progress.ordinal_lane_deferred_groups>deferred_before))return progress;
      if(progress.phase==Phase::idle)break;
    }
    throw std::runtime_error("history pressure did not retain a prior window");
  };
  const auto retained=retain();
  const auto reads=backing->read_calls,writes=backing->calls;
  const auto foreground=next(12ULL<<30,true);
  require(foreground.deferral==NativeMaintenanceDeferral::foreground &&
      foreground.ordinal_lane_retained_representatives==retained.ordinal_lane_retained_representatives &&
      foreground.ordinal_lane_retained_samples==retained.ordinal_lane_retained_samples &&
      foreground.ordinal_lane_deferred_groups==retained.ordinal_lane_deferred_groups,
      "foreground deferral discarded admitted historical observations");
  auto replay=o;replay.physical_available=1;replay.foreground_pending=false;
  const auto replayed=controller.advance(replay,o.captured_ms);
  require(replayed.deferral==NativeMaintenanceDeferral::observation &&
      replayed.ordinal_lane_retained_representatives==retained.ordinal_lane_retained_representatives &&
      replayed.ordinal_lane_retained_samples==retained.ordinal_lane_retained_samples &&
      replayed.ordinal_lane_deferred_groups==retained.ordinal_lane_deferred_groups,
      "replayed resource refusal changed historical observations");
  const auto low=next(1);
  require(low.deferral==NativeMaintenanceDeferral::memory && !low.ordinal_lane_retained_representatives &&
      !low.ordinal_lane_granted_representatives && !low.ordinal_lane_retained_samples &&
      backing->read_calls==reads && backing->calls==writes,
      "fresh resource refusal retained history or did provider work");
  const auto admitted=retain();
  const auto release_reads=backing->read_calls,release_writes=backing->calls;
  controller.release_optional_discovery_hints();controller.release_optional_discovery_hints();
  const auto released=controller.progress();
  require(!released.ordinal_lane_retained_representatives && !released.ordinal_lane_granted_representatives &&
      !released.ordinal_lane_retained_samples && backing->read_calls==release_reads && backing->calls==release_writes &&
      released.published_groups==admitted.published_groups &&
      released.ordinal_lane_deferred_groups==admitted.ordinal_lane_deferred_groups,
      "narrow owner release changed historical authority or work");
  (void)next(1);
  (void)retain();
  const auto prior=session.snapshot();
  const auto original=files.front().bytes;
  auto replacement=data(kNativeExtentBytes,990173);
  auto handle=session.open(files.front().name,{true,true,false});
  session.write(handle,0,replacement);session.cleanup(handle,false);session.close(handle);
  files.front().bytes=std::move(replacement);
  NativeMaintenanceProgress done;
  for(unsigned step=0;step<12000;++step) {
    done=next();
    if(done.phase==Phase::idle)break;
  }
  require(done.phase==Phase::idle && !done.ordinal_lane_retained_representatives,"stale history did not settle");
  if(!deferred || (delayed_admitted && retained.ordinal_lane_granted_representatives>=families))
    require(done.ordinal_lane_history_groups && done.published_groups,"admitted historical work did not publish");
  if(delayed_admitted && retained.ordinal_lane_granted_representatives>=families)
    require(done.ordinal_lane_deferred_groups && done.ordinal_lane_history_only_groups,
        "admitted pair-only history did not settle retained deferred candidates");
  require(done.ordinal_lane_price_retries<=done.ordinal_lane_price_ties,"pressure retry exceeded checked ties");
  if(!delayed_admitted)require(!done.ordinal_lane_deferred_groups && !done.ordinal_lane_history_only_groups &&
      !done.ordinal_lane_price_ties && !done.ordinal_lane_price_retries,"eager fallback admitted delayed publication");
  require(prior.read(files.front().name,0,original.size())==original,"stale history changed a retained snapshot");
  verify(session.snapshot(),files);
  std::cout<<(deferred?(fine?"ordinal_deferred_pressure_fine":"ordinal_deferred_pressure"):"ordinal_history_pressure")
      <<" retained="<<retained.ordinal_lane_retained_representatives
      <<" grant="<<retained.ordinal_lane_granted_representatives<<" replay_preserved=1 fresh_shed=1 owner_shed=1"
      <<" history_groups="<<done.ordinal_lane_history_groups<<" published="<<done.published_groups<<" cpu_exact=1";
  if(deferred)std::cout<<" deferred_groups="<<done.ordinal_lane_deferred_groups
      <<" history_only_groups="<<done.ordinal_lane_history_only_groups
      <<" price_ties="<<done.ordinal_lane_price_ties<<" price_retries="<<done.ordinal_lane_price_retries;
  std::cout<<'\n';
}

unsigned number(std::string_view value) {
  unsigned result=0;const auto parsed=std::from_chars(value.data(),value.data()+value.size(),result);
  require(parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size(),"invalid scale number");
  return result;
}
} // namespace

int main(int argc,char** argv) {
  try {
    if(argc==2 && std::string_view(argv[1])=="--cold-byte-sampling-control") {
      native_fixture::cold_stage::byte_control();return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--cold-allocation-control") {
      native_fixture::cold_stage::control();return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-group-lane-mosaic") {
      group_lane_mosaic::named_profile(argv[2],argv[3]);return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-group-settled-cold") {
      group_settled_cold::profile(argv[2],argv[3]);return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-group-settled-prefix") {
      group_settled_prefix::profile(argv[2],argv[3]);return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-group-outer-price") {
      native_fixture::group_outer_price::profile(argv[2],argv[3]);return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-group-section-placement") {
      native_fixture::group_section_placement::profile(argv[2],argv[3]);return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-cold-output-buffers") {
      cold_output_buffers::profile(argv[2],argv[3]);return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-cold-recipe-shadow") {
      native_fixture::cold_recipe::profile(argv[2],argv[3]);return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-cold-success-capacity") {
      native_fixture::cold_success_capacity::profile(argv[2],argv[3]);return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-cold-sampling") {
      native_fixture::cold_sampling::profile(argv[2],argv[3]);return 0;
    }
    if(argc==4 && (std::string_view(argv[1])=="--named-cold-stage" ||
        std::string_view(argv[1])=="--named-cold-stage-timing")) {
      native_fixture::cold_stage::profile(argv[2],argv[3],std::string_view(argv[1])=="--named-cold-stage-timing");return 0;
    }
    if(argc==4 && std::string_view(argv[1])=="--named-transform-shadow") {
      transform_shadow::named::profile(argv[2],argv[3]);return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--compatible-group") {compatible_group();return 0;}
    if(argc==2 && (std::string_view(argv[1])=="--history-pressure" ||
        std::string_view(argv[1])=="--deferred-history-pressure" ||
        std::string_view(argv[1])=="--deferred-history-pressure-fine")) {
      const auto mode=std::string_view(argv[1]);
      history_pressure(mode!="--history-pressure",mode=="--deferred-history-pressure-fine");return 0;
    }
    require(argc>=7 && argc<=9,"usage: numeric-scale COHORT FAMILIES UNIT RELATION ORDER POLICY [MEMBERS [raw|layout|trace|mixed|transform|mosaic]]");
    const auto families=number(argv[2]),unit=number(argv[3]),width=argc>=8?number(argv[7]):members;
    const auto option=argc==9?std::string_view(argv[8]):std::string_view{};
    const bool raw_mode=option=="raw";
    const auto diagnostic=option=="layout"?ScaleDiagnostic::layout:
        option=="trace"?ScaleDiagnostic::trace:option=="mixed"?ScaleDiagnostic::mixed:
        option=="transform"?ScaleDiagnostic::transform:option=="mosaic"?ScaleDiagnostic::mosaic:ScaleDiagnostic::none;
    require(argc!=9 || raw_mode || diagnostic!=ScaleDiagnostic::none,"invalid scale mode");
    const std::string_view cohort=argv[1],relation=argv[4],order=argv[5],mode=argv[6];
    require((cohort=="stride8" || cohort=="crossed" || cohort=="crossed_alt" || cohort=="stride8_var" || cohort=="crossed_var" || cohort=="crossed_final" || cohort=="crossed_dual" || cohort=="mosaic" || cohort=="mosaic_block") &&
        (families==4 || families==8 || families==32 || families==64 || families==96)
        && (unit==4096 || unit==8192 || unit==16384 || unit==32768 || unit==65536) && (relation=="related" || relation=="unrelated")
        && (order=="clustered" || order=="spread") &&
        (mode=="default" || mode=="ordinal" || mode=="ordinal_history" || mode=="ordinal_deferred") &&
        (width==0 || (width>=2 && width<=5)),
        "invalid frozen scale scope");
    if(!raw_mode && !store_zstd_available()) {
      std::cout<<"numeric_scale skipped=zstd_unavailable\n";
      return 0;
    }
    profile(cohort,families,unit,relation=="related",order=="spread",mode!="default",
        mode=="ordinal_history" || mode=="ordinal_deferred",mode=="ordinal_deferred",width,raw_mode,diagnostic);
  } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
#endif // FLITZFS_NAMED_GO_READ_TRACE_QA_R0
