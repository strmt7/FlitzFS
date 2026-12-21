#include "flitzfs/container.hpp"
#include "flitzfs/ordinary_inspection.hpp"
#include "flitzfs/native_volume_file.hpp"
#include "native_fs_fixture.hpp"
#include "new_file_writer.hpp"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <string_view>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {
namespace fs=std::filesystem;
using namespace flitzfs;
using Bytes=std::vector<std::byte>;

// Only author-controlled check labels are printable. Never print OS exception text.
struct FailedCheck { const char* label; };
void require(bool ok,const char* why){if(!ok)throw FailedCheck{why};}
template<class F> void rejects(F&& f,const char* why) {
  try{f();}catch(const std::exception&){return;}throw FailedCheck{why};
}
// Only individually recorded names in a newly created directory are removable.
struct Fixtures {
  fs::path root;
  struct Entry {fs::path path; bool created=false;};
  std::vector<Entry> names;
  bool retired=false;
  Fixtures(const Fixtures&)=delete;
  Fixtures& operator=(const Fixtures&)=delete;
  Fixtures(){
    const auto now=std::chrono::steady_clock::now().time_since_epoch().count();
    for(unsigned i=0;i<64;++i){
      auto p=fs::temp_directory_path()/("flitzfs-pinned-fixture-"+std::to_string(now)+"-"+std::to_string(i));
      if(fs::create_directory(p)){root=std::move(p);return;}
    }
    throw std::runtime_error("cannot create owned fixture directory");
  }
  fs::path name(const char* leaf){
    const fs::path p=root/leaf;
    require(p.parent_path()==root && !p.filename().empty(),"invalid fixture leaf");
    for(const auto& entry:names)require(entry.path!=p,"duplicate fixture leaf");
    names.push_back({p,false});return p;
  }
  void created(const fs::path& p) {
    for(auto& e:names)if(e.path==p){require(!e.created,"duplicate fixture ownership");e.created=true;return;}
    throw FailedCheck{"unregistered fixture leaf"};
  }
  // Remove only confirmed creations, never an unknown/missing/replaced kind or an unexpected child.
  // An entry whose exclusive create did not succeed is not ours to delete.
  bool cleanup() noexcept {
    if(retired)return true;
    try {
      std::error_code ec;
      if(!fs::is_directory(fs::symlink_status(root,ec))||ec)return false;
      bool ok=true;
      for(auto& e:names){
        if(!e.created)continue;
        ec.clear();
        if(!fs::is_regular_file(fs::symlink_status(e.path,ec))||ec){ok=false;continue;}
        if(!fs::remove(e.path,ec)||ec){ok=false;continue;}
        e.created=false;
      }
      if(!ok||!fs::remove(root,ec)||ec)return false;
      const auto remaining=fs::symlink_status(root,ec);
      if(remaining.type()!=fs::file_type::not_found ||
         (ec && ec!=std::errc::no_such_file_or_directory))return false;
      retired=true;
      return true;
    } catch(...) {return false;}
  }
  ~Fixtures(){if(!retired)(void)cleanup();}
};

void write_new(Fixtures& f,const fs::path& path,const Bytes& bytes){
  detail::NewFileWriter out(path);f.created(path);out.write(bytes.data(),bytes.size());out.flush();
}
Bytes read_bytes(const fs::path& path){
  auto f=ReadOnlyFile::open(path);
  require(f.size()<=16u*1024u*1024u,"fixture exceeds test memory budget");
  Bytes bytes(static_cast<std::size_t>(f.size()));
  f.read_exact_at(0,bytes.data(),bytes.size());return bytes;
}
ReadOnlyFile pin(const fs::path& path){
  auto f=ReadOnlyFile::open(path);f.lock_shared_nonblocking();return f;
}
#ifdef _WIN32
// Ask for write access without truncation or modification.
bool writer_available(const fs::path& path){
  std::fstream f(path,std::ios::binary|std::ios::in|std::ios::out);return f.is_open();
}
#endif
StoreIdentity identity(unsigned v){StoreIdentity id{};id[0]=static_cast<std::byte>(v);return id;}
template<class F> void rejects_as(F&& fn, FormatSelectionFailure expected) {
  try { fn(); }
  catch(const FormatSelectionError& error) { require(error.why == expected,"wrong format-selection failure"); return; }
  throw FailedCheck{"format-selection case did not refuse as expected"};
}
template<class F> void rejects_reason(F&& fn, std::string_view expected) {
  try { fn(); }
  catch(const std::exception& e) { require(e.what() == expected,"wrong inspection admission failure"); return; }
  throw FailedCheck{"inspection admission accepted invalid input"};
}
// A canonical one-chunk RAW container written independently of optional compressor availability.
Bytes raw_envelope(const Bytes& data) {
  constexpr std::size_t header=40, item=32, footer=32;
  require(data.size()==2*kStoreCommitUnit,"raw fixture size");
  const auto index_at=header+data.size(), tail=index_at+item;
  Bytes z(tail+footer);
  auto put=[&](std::size_t off, std::uint64_t v, unsigned n){
    for(unsigned i=0;i<n;++i) z[off+i]=static_cast<std::byte>((v>>(8*i))&255U);
  };
  auto crc=[](const std::byte* ptr,std::size_t n) {
    std::uint32_t state=0xffffffffU;
    for(std::size_t i=0;i<n;++i) {
      state^=std::to_integer<std::uint8_t>(ptr[i]);
      for(unsigned j=0;j<8;++j)state=(state>>1)^((state&1U)?0xedb88320U:0U);
    }
    return ~state;
  };
  std::memcpy(z.data(),"FLFS0001",8);put(8,1,4);put(12,data.size(),4);put(16,data.size(),8);put(24,1,8);
  std::copy(data.begin(),data.end(),z.begin()+header);
  put(index_at,header,8);put(index_at+8,data.size(),4);put(index_at+12,data.size(),4);put(index_at+16,crc(data.data(),data.size()),4);
  std::memcpy(z.data()+tail,"FLFSIDX1",8);put(tail+8,index_at,8);put(tail+16,item,8);put(tail+24,crc(z.data()+index_at,item),4);
  return z;
}
void container(Fixtures& f){
  const auto content=f.name("payload.bin"),archive=f.name("container.flfs");
  Bytes data(8193,std::byte{91});write_new(f,content,data);
  const auto expected=pack_new(content,archive);f.created(archive);const auto before=read_bytes(archive);
  auto file=pin(archive);
#ifdef _WIN32
  require(!writer_available(archive),"Windows permitted a writer on a held input");
#endif
  const auto checked=Reader::verify_pinned(std::move(file));
  require(checked.chunk_count==expected.chunk_count && checked.logical_bytes==data.size(),"pinned container result");
#ifdef _WIN32
  require(writer_available(archive),"container verification did not release its handle");
#endif
  rejects([&]{(void)Reader::verify_pinned(ReadOnlyFile::open(archive));},"unqualified container accepted");
  rejects([&]{(void)Reader::verify_pinned(pin(archive),data.size()-1);},"logical budget ignored");
  rejects([&]{(void)Reader::verify_pinned(pin(archive),data.size(),0);},"index budget ignored");
  rejects([&]{(void)NativeVolumeFile::inspect_recovery_pinned(pin(archive));},"container accepted as native");
  auto routed=inspect_ordinary_file(pin(archive));
  require(std::get<ContainerInfo>(routed).logical_bytes==data.size(),"container was misclassified");
  OrdinaryInspectionLimits budget; budget.physical_bytes=before.size()-1;
  rejects_reason([&]{(void)inspect_ordinary_file(pin(archive),budget);},"ordinary file exceeds physical admission");
  budget=OrdinaryInspectionLimits{};budget.source_read_bytes=16;
  rejects_reason([&]{(void)inspect_ordinary_file(pin(archive),budget);},"FlitzFS: ordinary-file inspection read budget exceeded");
  budget=OrdinaryInspectionLimits{};budget.source_read_calls=1;
  rejects_reason([&]{(void)inspect_ordinary_file(pin(archive),budget);},"FlitzFS: ordinary-file inspection read budget exceeded");
  rejects([&]{(void)inspect_ordinary_file(ReadOnlyFile::open(archive));},"unqualified ordinary input accepted");
  budget=OrdinaryInspectionLimits{};budget.source_read_calls=4;
  require(before.size()>112 && before.size()<kStoreCommitUnit,"classification-call boundary fixture");
  // Two container framing reads plus one linear and one dense prefix. The next read belongs to Reader.
  rejects_reason([&]{(void)inspect_ordinary_file(pin(archive),budget);},"FlitzFS: ordinary-file inspection read budget exceeded");
  std::byte one{};
  auto first=pin(archive);first.limit_reads(1,1);first.read_exact_at(0,&one,1);
  auto transferred=std::move(first);
  rejects_reason([&]{transferred.read_exact_at(0,&one,1);},"FlitzFS: ordinary-file inspection read budget exceeded");
  auto target=pin(archive);target=std::move(transferred);
  rejects_reason([&]{target.verify_shared_pin();},"FlitzFS: ordinary-file inspection read budget exhausted");
  rejects_reason([&]{target.read_exact_at(0,&one,1);},"FlitzFS: ordinary-file inspection read budget exceeded");
  require(read_bytes(archive)==before,"container was changed");
  auto damaged=before;
  require(damaged.size()>40,"payload fixture too short");
  damaged[40]^=std::byte{1};  // First stored payload byte after the fixed header.
  const auto broken=f.name("bad-container.flfs");write_new(f,broken,damaged);
  rejects([&]{(void)Reader::verify_pinned(pin(broken));},"corrupt payload reported clean");
  require(read_bytes(broken)==damaged,"verification repaired corrupt payload");
}
void native(Fixtures& f,bool dense){
  const auto path=f.name(dense?"dense.flfs":"linear.flfs");
  const auto original=Bytes(6113,std::byte{23});
  auto backing=std::make_shared<native_fixture::Ram>();backing->failure_unit=4096;
  constexpr PagedStoreLimits limits{8ULL*1024*1024};
  constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  {
    auto writer=dense?NativeVolumeFile::create_dense(backing,limits.maximum_physical_bytes,identity(7),identity(8),limits,raw):
                      NativeVolumeFile::create(backing,identity(7),identity(8),limits,raw);
    writer.create_entry("witness");const auto h=writer.open("witness",{true,true,false});
    writer.write(h,0,original);writer.cleanup(h,false);writer.close(h);
  }
  write_new(f,path,backing->stable);
  {
    auto file=pin(path);
    auto inspected=NativeVolumeFile::inspect_recovery_pinned(std::move(file),identity(7));
    require(inspected.packed_allocation_health.has_value()==dense,"native backing kind");
    require(inspected.view.filesystem().read("witness",0,static_cast<std::uint32_t>(original.size()))==original,"native recoverability");
#ifdef _WIN32
    require(!writer_available(path),"native view released owned file too early");
#endif
  }
#ifdef _WIN32
  require(writer_available(path),"native view did not release input");
#endif
  rejects([&]{(void)NativeVolumeFile::inspect_recovery_pinned(ReadOnlyFile::open(path));},"unqualified native accepted");
  rejects([&]{(void)NativeVolumeFile::inspect_recovery_pinned(pin(path),identity(6));},"wrong identity accepted");
  rejects([&]{(void)Reader::verify_pinned(pin(path));},"native accepted as container");
  {
    auto auto_view=inspect_ordinary_file(pin(path));
    require(std::get<NativeVolumeFileInspection>(auto_view).packed_allocation_health.has_value()==dense,"incorrect native routing");
#ifdef _WIN32
    require(!writer_available(path),"ordinary inspection lost its backing handle");
#endif
  }
  Bytes apparent(2*kStoreCommitUnit,std::byte{11});
  std::memcpy(apparent.data()+kStoreCommitUnit-40,dense?"FLTDENS1":"FLTVH001",8);
  const auto misleading=f.name(dense?"embedded-packed.flfs":"embedded-linear.flfs");
  write_new(f,misleading,raw_envelope(apparent));
  require(std::get<ContainerInfo>(inspect_ordinary_file(pin(misleading))).logical_bytes==apparent.size(),"bare payload marker treated as qualified peer");
  require(backing->stable.size()>=2*kStoreCommitUnit,"native fixture does not have a full secondary slot");
  std::copy_n(backing->stable.begin()+kStoreCommitUnit,kStoreCommitUnit,apparent.begin()+kStoreCommitUnit-40);
  const auto overlap=f.name(dense?"qualified-packed.flfs":"qualified-linear.flfs");write_new(f,overlap,raw_envelope(apparent));
  require(Reader::verify_pinned(pin(overlap)).logical_bytes==apparent.size(),"overlap was not an independently valid container");
  rejects_as([&]{(void)inspect_ordinary_file(pin(overlap));},FormatSelectionFailure::ambiguous);
  // Preserve the independently valid RAW container and native framing fields, tear only
  // the embedded secondary record's digest. This must not become a clean container.
  const auto embedded=kStoreCommitUnit-40;
  apparent[embedded+(dense?48:kStoreCommitUnit-1)]^=std::byte{1};
  const auto mixed=f.name(dense?"damaged-embedded-packed.flfs":"damaged-embedded-linear.flfs");
  write_new(f,mixed,raw_envelope(apparent));
  require(Reader::verify_pinned(pin(mixed)).logical_bytes==apparent.size(),"damaged overlap fixture container invalid");
  rejects_as([&]{(void)inspect_ordinary_file(pin(mixed));},FormatSelectionFailure::ambiguous);
  auto torn_container=read_bytes(overlap);
  std::fill_n(torn_container.end()-32,8,std::byte{});
  const auto mixed_peer=f.name(dense?"torn-container-packed.flfs":"torn-container-linear.flfs");
  write_new(f,mixed_peer,torn_container);
  rejects_as([&]{(void)inspect_ordinary_file(pin(mixed_peer));},FormatSelectionFailure::ambiguous);
  auto damaged_only=backing->stable;
  damaged_only[dense?48:kStoreCommitUnit-1]^=std::byte{1};
  damaged_only[kStoreCommitUnit+(dense?48:kStoreCommitUnit-1)]^=std::byte{1};
  const auto none=f.name(dense?"both-packed-damaged.flfs":"both-linear-damaged.flfs");
  write_new(f,none,damaged_only);
  rejects_as([&]{(void)inspect_ordinary_file(pin(none));},FormatSelectionFailure::damaged);
  auto retired_second=backing->stable;
  // Remove the second slot and plant only an OTHER-family marker there; position plus
  // unqualified bytes must not override an independently verified surviving first peer.
  std::fill_n(retired_second.begin()+kStoreCommitUnit,112,std::byte{});
  std::memcpy(retired_second.data()+kStoreCommitUnit,dense?"FLTVH001":"FLTDENS1",8);
  const auto first_only=f.name(dense?"first-packed-only.flfs":"first-linear-only.flfs");
  write_new(f,first_only,retired_second);
  {
    auto keep=inspect_ordinary_file(pin(first_only));auto& n=std::get<NativeVolumeFileInspection>(keep);
    if(dense)require(n.packed_allocation_health==NativePackedAllocationHealth::recovery_pending,"single first packed peer");
    else require(n.view.info().degraded,"single first selector");
    require(n.view.filesystem().read("witness",0,static_cast<std::uint32_t>(original.size()))==original,"first peer witness");
  }
  require(read_bytes(path)==backing->stable,"native source changed");
  auto single_peer=backing->stable;
  require(single_peer.size()>8,"native fixture too short");
  std::fill_n(single_peer.begin(),8,std::byte{});  // Damage only the first selector/anchor signature.
  const auto broken=f.name(dense?"one-packed-anchor.flfs":"one-linear-selector.flfs");
  write_new(f,broken,single_peer);
  {
    auto recovered=NativeVolumeFile::inspect_recovery_pinned(pin(broken),identity(7));
    require(recovered.view.filesystem().read("witness",0,static_cast<std::uint32_t>(original.size()))==original,
            "surviving peer did not restore data");
    if(dense)require(recovered.packed_allocation_health==NativePackedAllocationHealth::recovery_pending,
                     "missing packed anchor reported settled");
    else require(recovered.view.info().degraded,"missing selector reported healthy");
  }
  {
    auto routed=inspect_ordinary_file(pin(broken));
    auto& view=std::get<NativeVolumeFileInspection>(routed);
    if(dense)require(view.packed_allocation_health==NativePackedAllocationHealth::recovery_pending,"single packed anchor misclassified");
    else require(view.view.info().degraded,"single linear selector misclassified");
  }
  // This is a POST-return test on a genuinely degraded source. Opening the native view
  // must succeed first. A full stock audit forces source-backed reads; all retries use
  // that same retained file and must eventually fail instead of evading the lifetime cap.
  OrdinaryInspectionLimits limited;limited.source_read_calls=2048;
  {
    auto live=inspect_ordinary_file(pin(broken),limited);
    auto& snapshot=std::get<NativeVolumeFileInspection>(live).view.filesystem();
    bool denied=false;
    for(std::uint64_t i=0;i<=limited.source_read_calls && !denied;++i){
      try {snapshot.verify_all();}catch(const std::runtime_error&){denied=true;}
    }
    require(denied,"source read limit not enforced after inspection returned");
    rejects([&]{snapshot.verify_all();},"exhausted audit subsequently read through the surviving peer");
    rejects([&]{(void)snapshot.read("witness",0,1);},"exhausted source accepted witness retry");
#ifdef _WIN32
    require(!writer_available(broken),"exhaustion released the live source prematurely");
#endif
  }
#ifdef _WIN32
  require(writer_available(broken),"exhausted view did not release its source");
#endif
  {
    auto control=inspect_ordinary_file(pin(broken));
    auto& clean=std::get<NativeVolumeFileInspection>(control).view.filesystem();
    clean.verify_all();
    require(clean.read("witness",0,1)==Bytes{original.front()},"independent post-exhaustion control");
  }
  require(read_bytes(broken)==single_peer,"read-only recovery rewrote damaged primary");
}
}
int main(){
  std::optional<Fixtures> fixture;
  const char* stage="setup";
  bool passed=false;
  try{
    auto& f=fixture.emplace();
    stage="container";container(f);
    const auto empty=f.name("empty-input.bin"),empty_archive=f.name("empty-container.flfs");
    write_new(f,empty,{});(void)pack_new(empty,empty_archive);f.created(empty_archive);
    require(std::get<ContainerInfo>(inspect_ordinary_file(pin(empty_archive))).logical_bytes==0,"empty container misclassified");
    stage="linear native";native(f,false);
    stage="packed native";native(f,true);
    stage="format rejection";
    const auto bad=f.name("unknown.flfs");write_new(f,bad,{std::byte{77}});
    rejects([&]{(void)Reader::verify_pinned(pin(bad));},"unknown container accepted");
    rejects([&]{(void)NativeVolumeFile::inspect_recovery_pinned(pin(bad));},"unknown volume accepted");
    rejects_as([&]{(void)inspect_ordinary_file(pin(bad));},FormatSelectionFailure::unrecognized);
    passed=true;
  }catch(const FailedCheck& e){std::cerr<<"Pinned inspection failed in "<<stage<<": "<<e.label<<".\n";}
   catch(...){std::cerr<<"Pinned inspection failed in "<<stage<<".\n";}
  if(fixture && !fixture->cleanup()){
    std::cerr<<"Pinned inspection fixture cleanup incomplete.\n";
    passed=false;
  }
  if(!passed)return 1;
  std::cout<<"Pinned ordinary-file inspections passed (container, linear, dense, and rejection).\n";
  return 0;
}
