// Driver-free fixture compiled against both sides of packed inode activation.
#include "flitzfs/native_volume_file.hpp"
#include "flitzfs/read_only_file.hpp"
#include "native_fs_fixture.hpp"
#include <charconv>
#include <iostream>
#include <string_view>

namespace {
using namespace flitzfs;
using native_fixture::Bytes;
using native_fixture::Ram;
constexpr auto capacity=64ULL*1024*1024;
constexpr PagedStoreLimits limits{8ULL*1024*1024};
constexpr StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
constexpr unsigned files=24;
constexpr auto sparse_offset=2*kNativeExtentBytes-19;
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
void verify(const NativeFilesystemSnapshot& view) {
  view.verify_all();
  const auto listed=view.list("Data");
  require(listed.size()==files+1 && view.stat("Data").directory && view.stat("Data").inode==2,
      "fixture directory inventory differs");
  for(unsigned i=0;i<files;++i) {
    const auto& file=listed[i];
    require(file.path==path(i) && file.inode==3+i && !file.directory && view.basic_metadata(file.inode)==basic,
        "short-file name, identity or basic metadata differs");
    const auto expected=short_file(i);
    require(file.logical_bytes==expected.size() && view.read_inode(file.inode,0,128)==expected,
        "short-file payload differs");
  }
  const auto& sparse=listed.back();
  require(sparse.path=="Data/sparse" && sparse.inode==3+files && view.basic_metadata(sparse.inode)==basic,
      "sparse-file identity or metadata differs");
  const auto expected=sparse_file();
  require(sparse.logical_bytes==expected.size() && view.read(sparse.path,0,512*1024)==expected,
      "sparse payload or hole differs");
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
  require(!backing.stable.empty() && backing.stable.size()<=capacity,"invalid durable fixture size");
  std::cout.write(reinterpret_cast<const char*>(backing.stable.data()),
      static_cast<std::streamsize>(backing.stable.size()));
  require(bool(std::cout),"writing durable fixture failed");
}
void make(unsigned unit,std::string_view layout) {
  require(layout=="linear" || layout=="packed","invalid fixture layout");
  auto backing=std::make_shared<Ram>();
  backing->capacity=capacity;
  backing->failure_unit=unit;
  {
    auto session=layout=="packed"?NativeVolumeFile::create_dense(backing,capacity,volume_id(),native_fixture::identity(),limits,raw):
        NativeVolumeFile::create(backing,volume_id(),native_fixture::identity(),limits,raw);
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
    verify(session.snapshot());
  }
  emit(*backing);
}
void inspect(unsigned unit,std::string_view fixture,bool refuse) {
  const auto backing=load(fixture,unit);
  try {
    const auto view=NativeVolumeFile::inspect(backing,volume_id());
    require(!refuse,"older reader accepted a packed-inode checkpoint");
    verify(view.filesystem());
    const auto storage=view.filesystem().storage_info();
    std::cout<<"exact generation="<<storage.generation<<" checkpoint="<<storage.checkpoint_generation
        <<" sequence="<<view.filesystem().sequence()<<" files="<<files+1;
  }catch(const NativeFsError& error) {
    if(!refuse || error.code()!=NativeFsErrorCode::corrupt ||
        std::string_view{error.what()}!="unsupported indexed native volume root")throw;
    std::cout<<"unsupported_indexed_root";
  }
  require(!backing->calls && backing->live==backing->stable,"independent read changed its fixture");
  std::cout<<" writes="<<backing->writes<<" fences="<<backing->flushes<<'\n';
}
#ifdef FLITZFS_COMPAT_MIGRATE
void migrate(unsigned unit,std::string_view fixture,std::string_view stop) {
  const auto backing=load(fixture,unit);
  const bool cut=stop!="first" && stop!="all";
  std::uint64_t before_checkpoint=0,before_sequence=0,committed_checkpoint=0;
  std::size_t calls=0,steps=0,packed=0;
  {
    auto session=NativeVolumeFile::resume(backing,volume_id(),raw);
    const auto prior=session.snapshot();
    verify(prior);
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
    verify(prior);
  }
  const auto durable=native_fixture::image(backing->stable,unit);
  const auto view=NativeVolumeFile::inspect(durable,volume_id());
  const auto storage=view.filesystem().storage_info();
  require(view.filesystem().sequence()==before_sequence && storage.checkpoint_generation>=before_checkpoint &&
      (cut || storage.checkpoint_generation==committed_checkpoint),
      "migration changed namespace sequence or opened another checkpoint");
  verify(view.filesystem());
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
    require(argc==4 || argc==5,"invalid compatibility fixture arguments");
    const std::string_view action=argv[1];
    const auto unit=integer(argv[2]);
    require(unit==4096 || unit==65536,"invalid failure unit");
    if(action=="make" && argc==4)make(unit,argv[3]);
    else if(action=="inspect" && argc==5) {
      const std::string_view expected=argv[4];
      require(expected=="accept" || expected=="refuse","invalid expected compatibility result");
      inspect(unit,argv[3],expected=="refuse");
    }
#ifdef FLITZFS_COMPAT_MIGRATE
    else if(action=="migrate" && argc==5)migrate(unit,argv[3],argv[4]);
#endif
    else require(false,"invalid compatibility fixture action");
  }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
