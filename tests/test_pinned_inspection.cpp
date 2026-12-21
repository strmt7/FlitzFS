#include "flitzfs/container.hpp"
#include "flitzfs/native_volume_file.hpp"
#include "native_fs_fixture.hpp"
#include "new_file_writer.hpp"

#include <algorithm>
#include <chrono>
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
    stage="linear native";native(f,false);
    stage="packed native";native(f,true);
    stage="format rejection";
    const auto bad=f.name("unknown.flfs");write_new(f,bad,{std::byte{77}});
    rejects([&]{(void)Reader::verify_pinned(pin(bad));},"unknown container accepted");
    rejects([&]{(void)NativeVolumeFile::inspect_recovery_pinned(pin(bad));},"unknown volume accepted");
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
