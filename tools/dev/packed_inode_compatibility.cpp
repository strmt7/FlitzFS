// Driver-free fixture compiled against both sides of packed inode activation.
#include "flitzfs/native_volume_file.hpp"
#include "flitzfs/read_only_file.hpp"
#include "native_fs_fixture.hpp"
#include <array>
#include <charconv>
#include <iostream>
#include <optional>
#include <string_view>
#ifdef _WIN32
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif

namespace {
using namespace flitzfs;
using native_fixture::Bytes;
using native_fixture::Ram;
constexpr auto capacity=64ULL*1024*1024;
constexpr PagedStoreLimits limits{8ULL*1024*1024};
constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
enum class CodecProfile {raw,zstd,lz4};
constexpr unsigned files=24;
constexpr auto sparse_offset=2*kNativeExtentBytes-19;
constexpr auto coded_offset=kNativeExtentBytes-3;
constexpr NativeBasicMetadata basic{100,200,300,400,0x20};

void require(bool condition,const char* message) {
  if(!condition)throw std::runtime_error(message);
}
unsigned integer(std::string_view text) {
  unsigned value=0;
  const auto [end,error]=std::from_chars(text.data(),text.data()+text.size(),value);
  require(error==std::errc{} && end==text.data()+text.size(),"invalid fixture integer");
  return value;
}
CodecProfile codec_profile(std::string_view name) {
  if(name=="raw")return CodecProfile::raw;
  if(name=="zstd")return CodecProfile::zstd;
  if(name=="lz4")return CodecProfile::lz4;
  throw std::runtime_error("invalid compatibility codec profile");
}
StoreCompressionOptions compression(CodecProfile profile) {
  if(profile==CodecProfile::raw)return raw;
  if(profile==CodecProfile::zstd) {
    require(store_zstd_available(),"compatibility Zstandard codec unavailable");
    return {StoreCompressionMode::automatic,3,true};
  }
  require(store_lz4_available(),"compatibility LZ4 codec unavailable");
  return {StoreCompressionMode::fast,1,false};
}
StoreIdentity volume_id() {
  auto id=native_fixture::identity();
  id[2]=std::byte{1};
  return id;
}
std::string path(unsigned index) {return "Data/f"+std::to_string(100+index);}
Bytes short_file(unsigned index) {return native_fixture::data(17+index%7,601+index);}
Bytes sparse_tail() {
  Bytes result(103);
  for(std::size_t i=0;i<result.size();++i)result[i]=static_cast<std::byte>((17*i+9)%251);
  return result;
}
Bytes sparse_file() {
  const auto contents=sparse_tail();
  Bytes result(sparse_offset);
  result.insert(result.end(),contents.begin(),contents.end());
  return result;
}
// Nonuniform, non-short-period bytes span two full extents and a tail.
// The Python extractor independently regenerates this exact data.
Bytes coded_file(bool edited=false) {
  Bytes result(2*kNativeExtentBytes+257);
  for(std::size_t i=0;i<result.size();++i)
    result[i]=static_cast<std::byte>(((i/32)^((i/4096)*17)^(i%7))%251);
  if(edited)for(std::size_t i=coded_offset;i<coded_offset+8;++i)result[i]^=std::byte{1};
  return result;
}
void verify(const NativeFilesystemSnapshot& view,CodecProfile profile,bool edited=false) {
  view.verify_all();
  const auto listed=view.list("Data");
  const bool coded=profile!=CodecProfile::raw;
  require(listed.size()==files+1+coded && view.stat("Data").directory && view.stat("Data").inode==2,
      "fixture directory inventory differs");
  for(unsigned i=0;i<files;++i) {
    const auto& file=listed[i];
    require(file.path==path(i) && file.inode==3+i && !file.directory && view.basic_metadata(file.inode)==basic,
        "short-file name, identity or basic metadata differs");
    const auto expected=short_file(i);
    require(file.logical_bytes==expected.size() && view.read_inode(file.inode,0,128)==expected,
        "short-file payload differs");
  }
  const auto& sparse=listed[files];
  require(sparse.path=="Data/sparse" && sparse.inode==3+files && view.basic_metadata(sparse.inode)==basic,
      "sparse-file identity or metadata differs");
  auto expected=sparse_file();
  if(edited)expected.back()^=std::byte{1};
  require(sparse.logical_bytes==expected.size() && view.read(sparse.path,0,512*1024)==expected,
      "sparse payload or hole differs");
  if(coded) {
    const auto& file=listed.back();
    const auto coded_expected=coded_file(edited);
    require(file.path=="Data/z-coded" && file.inode==4+files && view.basic_metadata(file.inode)==basic &&
        file.logical_bytes==coded_expected.size() && view.read(file.path,0,512*1024)==coded_expected,
        "codec-dependent payload, identity or metadata differs");
  }
}
std::shared_ptr<Ram> load(std::string_view path,unsigned unit) {
  auto input=ReadOnlyFile::open(std::filesystem::path{path});
  input.lock_shared_nonblocking();
  require(input.size() && input.size()<=capacity,"fixture image extent outside the owned model");
  Bytes bytes(static_cast<std::size_t>(input.size()));
  input.read_exact_at(0,bytes.data(),bytes.size());
  auto model=native_fixture::image(std::move(bytes),unit);
  model->capacity=capacity;
  return model;
}
void emit(const Ram& backing) {
#ifdef _WIN32
  // The serialized volume is binary even when standard output is redirected.
  require(_setmode(_fileno(stdout),_O_BINARY)!=-1,"cannot set binary fixture output");
#endif
  require(!backing.stable.empty() && backing.stable.size()<=capacity,"invalid durable fixture size");
  std::cout.write(reinterpret_cast<const char*>(backing.stable.data()),
      static_cast<std::streamsize>(backing.stable.size()));
  require(bool(std::cout),"writing durable fixture failed");
}
void make(unsigned unit,std::string_view layout,CodecProfile profile) {
  require(layout=="linear" || layout=="packed","invalid fixture layout");
  auto backing=std::make_shared<Ram>();
  backing->capacity=capacity;
  backing->failure_unit=unit;
  {
    const auto policy=compression(profile);
    auto session=layout=="packed"?NativeVolumeFile::create_dense(backing,capacity,volume_id(),native_fixture::identity(),limits,policy):
        NativeVolumeFile::create(backing,volume_id(),native_fixture::identity(),limits,policy);
    const auto foreground=session.managed_foreground();
    require(foreground && foreground->data_layout==NativeIndexedDataLayout::inline_small_files,
        "fixture producer did not use standalone inline inodes");
    session.create_entry("Data",true);
    for(unsigned i=0;i<=files;++i) {
      const auto name=i<files?path(i):std::string{"Data/sparse"};
      session.create_entry(name,false,basic);
      const auto handle=session.open(name,{true,true,false});
      if(i<files)session.write(handle,0,short_file(i));
      else session.write(handle,sparse_offset,sparse_tail());
      session.cleanup(handle,false);
      session.close(handle);
    }
    if(profile!=CodecProfile::raw) {
      session.create_entry("Data/z-coded",false,basic);
      const auto handle=session.open("Data/z-coded",{true,true,false});
      const auto bytes=coded_file();
      require(session.write(handle,0,bytes).bytes==bytes.size(),"compatibility codec write was short");
      session.cleanup(handle,false);session.close(handle);
    }
    verify(session.snapshot(),profile);
  }
  emit(*backing);
}
bool unsupported_indexed_root(const NativeFsError& error) {
  return error.code()==NativeFsErrorCode::corrupt &&
      std::string_view{error.what()}=="unsupported indexed native volume root";
}
void inspect(unsigned unit,std::string_view fixture,bool refuse,CodecProfile profile) {
  const auto backing=load(fixture,unit);
  try {
    const auto view=NativeVolumeFile::inspect(backing,volume_id());
    require(!refuse,"older reader accepted a packed-inode checkpoint");
    verify(view.filesystem(),profile);
    const auto storage=view.filesystem().storage_info();
    std::cout<<"exact generation="<<storage.generation<<" checkpoint="<<storage.checkpoint_generation
        <<" sequence="<<view.filesystem().sequence()<<" files="<<files+1+(profile!=CodecProfile::raw);
  }catch(const NativeFsError& error) {
    if(!refuse || !unsupported_indexed_root(error))throw;
    std::cout<<"unsupported_indexed_root";
  }
  require(!backing->calls && backing->live==backing->stable,"independent read changed its fixture");
  std::cout<<" writes="<<backing->writes<<" fences="<<backing->flushes<<'\n';
}
// The paired codec-enabled reader independently verifies the identical
// selected image. A same-source raw build must refuse without publishing
// or repairing any byte; otherwise the codec profile did not prove its need.
void refuse_codec(unsigned unit,std::string_view fixture,CodecProfile profile) {
  require(profile!=CodecProfile::raw && !store_zstd_available() && !store_lz4_available(),
      "codec refusal requires a raw-only reader");
  const auto backing=load(fixture,unit);
  const auto original=backing->stable;
  bool refused=false;
  try {
    const auto view=NativeVolumeFile::inspect(backing,volume_id());
    verify(view.filesystem(),profile);
  }catch(const NativeFsError& error) {
    if(error.code()!=NativeFsErrorCode::storage_failure ||
        std::string_view(error.what())!="native backing object verification failed")throw;
    refused=true;
  }
  require(refused && !backing->calls && backing->live==original && backing->stable==original,
      "raw-only reader accepted or changed the codec-dependent image");
  refused=false;
  try {
    auto session=NativeVolumeFile::resume(backing,volume_id(),raw);
  }catch(const NativeFsError& error) {
    if(error.code()!=NativeFsErrorCode::storage_failure ||
        std::string_view(error.what())!="native backing object verification failed")throw;
    refused=true;
  }
  require(refused && !backing->calls && backing->live==original && backing->stable==original,
      "raw-only writer accepted or changed the codec-dependent image");
  std::cout<<"codec_required writes=0 fences=0 attach_writes=0 attach_fences=0\n";
}
void writable(unsigned unit,std::string_view fixture,bool refuse,CodecProfile profile) {
  const auto backing=load(fixture,unit);
  const auto unmodified=backing->stable;
  NativeVolumeSelection before_selection{};
  std::uint64_t before_checkpoint=0,before_sequence=0;
  bool degraded=false;
  if(!refuse) {
    const auto before=NativeVolumeFile::inspect(backing,volume_id());
    const auto storage=before.filesystem().storage_info();
    before_checkpoint=storage.checkpoint_generation;
    before_sequence=before.filesystem().sequence();
    before_selection=before.info().selection;
    degraded=storage.degraded_checkpoint || before.info().degraded;
    require(!backing->calls,"writable reference inspection changed its fixture");
  }
  std::optional<NativeFileSession> session;
  try {
    session.emplace(NativeVolumeFile::resume(backing,volume_id(),compression(profile)));
  }catch(const NativeFsError& error) {
    if(!refuse || !unsupported_indexed_root(error))throw;
  }
  require(static_cast<bool>(session)!=refuse,"writable attach returned an unexpected activation result");
  const auto attach_writes=backing->writes,attach_fences=backing->flushes;
  if(!session) {
    require(!attach_writes && !attach_fences && backing->live==unmodified && backing->stable==unmodified,
        "refused writable attach changed its fixture");
    std::cout<<"unsupported_indexed_root attach_writes=0 attach_fences=0 mutation_writes=0 mutation_fences=0\n";
    return;
  }
  require(backing->live==backing->stable && (attach_writes?degraded:backing->stable==unmodified),
      "writable attach changed a healthy fixture");
  const auto held=session->snapshot();
  verify(held,profile);
  const auto storage=held.storage_info();
  const auto prior_checkpoint=storage.checkpoint_generation;
  const auto prior_sequence=held.sequence();
  const auto attached=session->volume_info();
  require(attached.selection.epoch==before_selection.epoch &&
      attached.selection.image_identity==before_selection.image_identity &&
      prior_checkpoint>=before_checkpoint && prior_sequence==before_sequence &&
      !attached.degraded && !storage.degraded_checkpoint,"writable attach changed its acknowledged selection or left it degraded");
  const auto handle=session->open("Data/sparse",{true,true,false});
  const auto tail=sparse_tail();
  const std::array change{tail.back()^std::byte{1}};
  require(session->write(handle,sparse_offset+tail.size()-1,change).bytes==change.size(),
      "writable compatibility check did not acknowledge the edit");
  session->flush(handle);
  session->cleanup(handle,false);
  session->close(handle);
  if(profile!=CodecProfile::raw) {
    const auto coded=session->open("Data/z-coded",{true,true,false});
    const auto patched=coded_file(true);
    const auto edit=std::span(patched).subspan(coded_offset,8);
    require(session->write(coded,coded_offset,edit).bytes==edit.size(),"compatibility cross-extent edit was short");
    session->flush(coded);session->cleanup(coded,false);session->close(coded);
  }
  verify(held,profile);
  session.reset();
  const auto durable=native_fixture::image(backing->stable,unit);
  const auto view=NativeVolumeFile::inspect(durable,volume_id());
  verify(view.filesystem(),profile,true);
  const auto checkpoint=view.filesystem().storage_info().checkpoint_generation;
  const auto sequence=view.filesystem().sequence();
  require(!durable->calls && checkpoint>prior_checkpoint && sequence>prior_sequence &&
      backing->writes>attach_writes && backing->flushes>attach_fences,"writable edit was not independently recovered");
  std::cout<<"writable_exact attach_writes="<<attach_writes<<" attach_fences="<<attach_fences
      <<" attach_checkpoint="<<prior_checkpoint<<" degraded_input="<<degraded
      <<" mutation_writes="<<backing->writes-attach_writes<<" mutation_fences="<<backing->flushes-attach_fences
      <<" checkpoint="<<checkpoint<<" sequence="<<sequence<<'\n';
}
#ifdef FLITZFS_COMPAT_MIGRATE
void migrate(unsigned unit,std::string_view fixture,std::string_view stop,CodecProfile profile) {
  const auto backing=load(fixture,unit);
  const bool cut=stop!="first" && stop!="all";
  std::uint64_t before_checkpoint=0,before_sequence=0,committed_checkpoint=0;
  std::size_t calls=0,steps=0,packed=0;
  {
    auto session=NativeVolumeFile::resume(backing,volume_id(),compression(profile));
    const auto prior=session.snapshot();
    verify(prior,profile);
    before_checkpoint=prior.storage_info().checkpoint_generation;
    before_sequence=prior.sequence();
    calls=backing->calls;
    const auto initial=session.managed_foreground();
    require(initial.has_value(),"resumed fixture has no managed indexed layout");
    const bool resumed=initial->data_layout==NativeIndexedDataLayout::packed_small_file_inodes;
    if(cut) {
      const auto separator=stop.find(':');
      require(separator!=std::string_view::npos && !resumed,"invalid activation cut");
      backing->failure=integer(stop.substr(0,separator));
      require(backing->failure<=1,"unsupported fixture cut mode");
      backing->fail_at=calls+integer(stop.substr(separator+1));
    }
    std::uint64_t cursor=0;
    try {
      for(;;) {
        require(++steps<=files+2,"migration did not terminate within the fixture inventory");
        const auto step=session.advance_packed_inode_migration(cursor,2ULL*1024*1024);
        packed+=step.packed_inodes;
        require(step.complete || step.scanned_through>cursor,"migration repeated its cursor");
        cursor=step.scanned_through;
        if(step.complete || stop!="all")break;
      }
      require(!cut,"migration cut missed all writes and fences");
      const auto complete=stop=="all" && (resumed?(packed>0 && packed<files):packed==files);
      require(complete || (stop=="first" && !resumed && packed && packed<files),
          "fixture did not establish the requested packed-inode coverage");
      const auto foreground=session.managed_foreground();
      require(foreground && foreground->data_layout==NativeIndexedDataLayout::packed_small_file_inodes,
          "migration did not activate packed inodes");
      committed_checkpoint=session.snapshot().storage_info().checkpoint_generation;
    }catch(const NativeFsError& error) {
      if(!cut || error.code()!=NativeFsErrorCode::storage_failure)throw;
      require(session.poisoned(),"interrupted migration did not fence the writer");
    }
    verify(prior,profile);
  }
  const auto durable=native_fixture::image(backing->stable,unit);
  const auto view=NativeVolumeFile::inspect(durable,volume_id());
  const auto storage=view.filesystem().storage_info();
  require(view.filesystem().sequence()==before_sequence && storage.checkpoint_generation>=before_checkpoint &&
      (cut || storage.checkpoint_generation==committed_checkpoint),
      "migration changed namespace sequence or opened another checkpoint");
  verify(view.filesystem(),profile);
  require(!durable->calls,"migration verification changed its selected checkpoint");
  std::cerr<<"verified activation="<<(storage.checkpoint_generation>before_checkpoint?"packed":"inline")
      <<" packed_rows="<<packed<<" calls="<<backing->calls-calls<<" steps="<<steps
      <<" generation="<<storage.generation<<" checkpoint="<<storage.checkpoint_generation
      <<" sequence="<<before_sequence<<'\n';
  emit(*backing);
}
#endif
}

int main(int argc,char** argv) {
  try {
    auto profile=CodecProfile::raw;
    if(argc>1 && std::string_view(argv[argc-1]).starts_with("--profile=")) {
      profile=codec_profile(std::string_view(argv[--argc]).substr(10));
    }
    require(argc==4 || argc==5,"invalid compatibility fixture arguments");
    const std::string_view action=argv[1];
    const auto unit=integer(argv[2]);
    require(unit==4096 || unit==65536,"invalid failure unit");
    if(action=="make" && argc==4)make(unit,argv[3],profile);
    else if(action=="codec-refusal" && argc==4)refuse_codec(unit,argv[3],profile);
    else if((action=="inspect" || action=="writable") && argc==5) {
      const std::string_view expected=argv[4];
      require(expected=="accept" || expected=="refuse","invalid expected compatibility result");
      if(action=="inspect")inspect(unit,argv[3],expected=="refuse",profile);
      else writable(unit,argv[3],expected=="refuse",profile);
    }
#ifdef FLITZFS_COMPAT_MIGRATE
    else if(action=="migrate" && argc==5)migrate(unit,argv[3],argv[4],profile);
#endif
    else require(false,"invalid compatibility fixture action");
  }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
