#include "store_codec.hpp"
#include "lz4_version.hpp"
#include "native_fs_fixture.hpp"
#include "native_lz4_fixture.hpp"
#include "flitzfs/native_session.hpp"
#include "flitzfs/gpu_lz4_verify.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>
#ifdef FLITZFS_TEST_HAS_LZ4
#include <lz4.h>
#endif
namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
using Bytes=std::vector<std::byte>;
unsigned checks=0;
void require(bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);}
template<class F>void rejects(F&& f,const char* why){
  ++checks;try{f();}catch(const std::exception&){return;}throw std::runtime_error(why);
}
Bytes input(std::size_t count,bool compressible){
  Bytes prefix(8192);std::uint64_t x=0x679a210fed44c3abULL;
  for(auto& b:prefix){x^=x<<13;x^=x>>7;x^=x<<17;b=static_cast<std::byte>(x>>21);}
  Bytes out(count);
  for(std::size_t i=0;i<count;++i){
    if(compressible)out[i]=prefix[i%prefix.size()];
    else {x^=x<<13;x^=x>>7;x^=x<<17;out[i]=static_cast<std::byte>(x>>21);}
  }return out;
}
void policies(){
  require(store_lz4_available()==bool(
#ifdef FLITZFS_TEST_HAS_LZ4
      native_lz4_versions_supported(LZ4_VERSION_NUMBER,LZ4_versionNumber())
#else
      false
#endif
      ),"CPU LZ4 capability disagrees with actual linking");
  StoreCodecEncoder fast({StoreCompressionMode::fast,6,false});
  StoreCodecEncoder raw({StoreCompressionMode::raw,6,false});
  StoreCodecDecoder reader;
  for(const auto n:{0U,1U,2U,63U,64U,4095U,4096U,8193U,65535U,65536U,65537U,1048576U})
    for(const bool patterned:{false,true}){
      const auto plain=input(n,patterned);
      const auto coded=fast.encode(plain);
      require(coded.payload.size()<=plain.size() &&
          reader.decode(coded.codec,coded.payload,n)==plain,"fast CPU exact recovery");
      require(coded.codec==kStoreRaw?coded.decoded_digest==Digest{}:
          coded.decoded_digest==record_digest(plain),"fast CPU digest binding");
      require(fast.peak_bytes()<=65536,"fast library state exceeded 64 KiB");
      const auto historical=raw.encode(plain);
      require(historical.codec==kStoreRaw && historical.payload==plain &&
          historical.decoded_digest==Digest{},"historical raw encoding changed");
    }
  require(fast.encode(Bytes(65537)).codec==kStoreZero,"fast zero representation lost");
  const auto motif=fast.encode(Bytes(65537,std::byte{0x51}));
  require(motif.codec==kStorePattern && motif.payload.size()==1,"fast motif representation lost");
  const auto plain=input(65536,true);
  const auto coded=fast.encode(plain);
  require(store_lz4_available()?coded.codec==kStoreLz4 && coded.payload.size()<plain.size():
      coded.codec==kStoreRaw,"fast data did not use independent LZ4 or explicit raw fallback");
  StoreCodecEncoder starved({StoreCompressionMode::fast,6,false},1);
  const auto fallback=starved.encode(plain);
  require(fallback.codec==kStoreRaw && fallback.payload==plain && starved.peak_bytes()==0,
      "fast CPU state pressure did not keep raw bytes");
  rejects([&]{StoreCodecEncoder bad({StoreCompressionMode::fast,6,true});},
      "fast profile claimed mandatory Zstandard");
}
void advisory(){
  const auto plain=input(65536,true);
  StoreCodecEncoder fast({StoreCompressionMode::fast,6,false});
  StoreCodecEncoder automatic({});
  StoreCodecDecoder reader;
#ifdef FLITZFS_TEST_HAS_LZ4
  if(store_lz4_available()){
  Bytes candidate(static_cast<std::size_t>(LZ4_compressBound(static_cast<int>(plain.size()))));
  const auto n=LZ4_compress_default(reinterpret_cast<const char*>(plain.data()),
      reinterpret_cast<char*>(candidate.data()),static_cast<int>(plain.size()),static_cast<int>(candidate.size()));
  require(n>0 && static_cast<std::size_t>(n)<plain.size(),"independent candidate encode");
  candidate.resize(static_cast<std::size_t>(n));
  const auto retained=plain,encoded_copy=candidate;
  const auto picked=fast.encode_with_lz4(plain,candidate);
  require(picked.codec==kStoreLz4 && picked.payload==candidate &&
      reader.decode(picked.codec,picked.payload,static_cast<std::uint32_t>(plain.size()))==plain,
      "verified advisory did not enter fast native representation");
  require(fast.peak_bytes()==0,"valid fast advisory redundantly ran CPU compressor");
  require(plain==retained && candidate==encoded_copy,"advisory modified source or candidate");
  const auto base=automatic.encode(plain),selected=automatic.encode_with_lz4(plain,candidate);
  require(selected.payload.size()<=base.payload.size() &&
      reader.decode(selected.codec,selected.payload,static_cast<std::uint32_t>(plain.size()))==plain,
      "automatic advisory exceeded ordinary CPU baseline");
  candidate[0]^=std::byte{0x10};
  const auto expected=fast.encode(plain),bad=fast.encode_with_lz4(plain,candidate);
  require(bad.codec==expected.codec && bad.payload==expected.payload,"invalid advisory changed CPU encoding");
  auto wrong=plain;wrong[0]^=std::byte{1};
  const auto stale=fast.encode_with_lz4(wrong,encoded_copy);
  require(reader.decode(stale.codec,stale.payload,static_cast<std::uint32_t>(wrong.size()))==wrong,
      "stale advisory replaced the current CPU source");
  const auto small=Bytes(100,std::byte{0x41});
  // Use the independent encoder for the complete inferior-but-valid block.
  Bytes uniform(128);const auto u=LZ4_compress_default(reinterpret_cast<const char*>(small.data()),
      reinterpret_cast<char*>(uniform.data()),100,128);require(u>0,"uniform oracle");uniform.resize(static_cast<std::size_t>(u));
  const auto smaller=fast.encode_with_lz4(small,uniform);
  require(smaller.codec==kStorePattern && smaller.payload.size()==1,"advisory displaced a smaller motif");
  }
#endif
  for(const auto& candidate:std::array<Bytes,3>{Bytes{},Bytes(plain.size()),Bytes{std::byte{0xff}}}){
    const auto expected=fast.encode(plain),bad=fast.encode_with_lz4(plain,candidate);
    require(bad.codec==expected.codec && bad.payload==expected.payload,"malformed/non-saving advisory changed fallback");
  }
  StoreCodecEncoder raw({StoreCompressionMode::raw,6,false});
  const auto no_advice=raw.encode_with_lz4(plain,Bytes{std::byte{0xff}});
  require(no_advice.codec==kStoreRaw && no_advice.payload==plain,"raw mode processed advisory bytes");
}
void native_file_readback(){
  using namespace native_fixture;
  auto ram=std::make_shared<Ram>();
  auto volume=NativeFilesystemWriter::initialize(ObjectStoreWriter::create(ram,identity(),
      {StoreCompressionMode::fast,6,false}));
  auto original=input(131073,true),expected=original;
  const std::array<NativeFileMutation,2> create{file_create("content.bin"),
      file_write("content.bin",0,original)};
  volume.apply(create);auto pinned=volume.snapshot();
  require(pinned.read("CONTENT.BIN",0,static_cast<std::uint32_t>(original.size()))==original,
      "native extent reader failed fast CPU representation");
  if(store_lz4_available())require(pinned.storage_info().stored_payload_bytes<original.size(),
      "native fast fixture did not store compressed extents");
  const auto patch=input(31,false);
  file_apply(volume,file_write("content.bin",65530,patch));
  std::copy(patch.begin(),patch.end(),expected.begin()+65530);
  require(volume.snapshot().read("content.bin",0,static_cast<std::uint32_t>(expected.size()))==expected &&
      pinned.read("content.bin",0,static_cast<std::uint32_t>(original.size()))==original,
      "fast cross-extent overwrite changed current or retained bytes");
  file_apply(volume,file_truncate("content.bin",70000));expected.resize(70000);
  auto reopened=NativeFilesystemSnapshot::open(ObjectStoreSnapshot::open(ram));
  require(reopened.read("content.bin",0,131073)==expected,
      "independent native reopen did not preserve fast truncate/read semantics");
  reopened.verify_all();
}

Bytes alternative_block(const Bytes& source){
  require(source.size()==65536,"alternative block extent");
  return native_lz4_fixture::alternative_block(source);
}

void prefixed_advice() {
  const auto source=input(65536,true),candidate=alternative_block(source);
  StoreCodecEncoder fast({StoreCompressionMode::fast,6,false});
  StoreCodecEncoder automatic({});
  StoreCodecDecoder reader;
  for(const auto prefix_bytes:{1U,24U,269U,270U,524U}) {
    const auto literal=input(prefix_bytes,false);
    auto frame=literal;
    frame.insert(frame.end(),source.begin(),source.end());
    const auto composed=prepend_lz4_literals(literal,candidate,source.size());
    require(!composed.empty(),"fixture prefix could not be composed");
    const auto accepted=fast.encode_with_lz4(frame,candidate,prefix_bytes);
    const auto ordinary=fast.encode_with_lz4(frame,composed);
    require(accepted.codec==ordinary.codec && accepted.payload==ordinary.payload &&
        accepted.decoded_digest==ordinary.decoded_digest &&
        reader.decode(accepted.codec,accepted.payload,static_cast<std::uint32_t>(frame.size()))==frame,
        "prefix changed the accepted store bytes");
    const auto reference=automatic.encode(frame);
    const auto chosen=automatic.encode_with_lz4(frame,candidate,prefix_bytes);
    require(chosen.payload.size()<=reference.payload.size() &&
        reader.decode(chosen.codec,chosen.payload,static_cast<std::uint32_t>(frame.size()))==frame,
        "prefix displaced a smaller CPU representation");

    auto changed=frame;changed[prefix_bytes+17]^=std::byte{1};
    const auto expected=fast.encode(changed);
    const auto stale=fast.encode_with_lz4(changed,candidate,prefix_bytes);
    require(stale.codec==expected.codec && stale.payload==expected.payload &&
        stale.decoded_digest==expected.decoded_digest,"stale suffix changed the ordinary encoding");
    const auto inconsistent=fast.encode_with_lz4(changed,candidate,static_cast<std::uint32_t>(changed.size()+1));
    require(inconsistent.codec==expected.codec && inconsistent.payload==expected.payload,
        "invalid prefix did not fall back to the original input");
  }
  if(store_lz4_available()) {
    auto literal=input(24,false);
    literal.back()=std::byte{0x78};
    Bytes frame=literal;
    frame.insert(frame.end(),27,std::byte{0x78});
    const Bytes final_literals{std::byte{0x61},std::byte{0x62},std::byte{0x63},std::byte{0x64},std::byte{0x65}};
    frame.insert(frame.end(),final_literals.begin(),final_literals.end());

    // This match can succeed only if the decoder is given prior history.
    Bytes dependent{std::byte{0x0f},std::byte{1},std::byte{0},std::byte{8},std::byte{0x50}};
    dependent.insert(dependent.end(),final_literals.begin(),final_literals.end());
    const auto composed=prepend_lz4_literals(literal,dependent,32);
    require(reader.decode(kStoreLz4,composed,static_cast<std::uint32_t>(frame.size()))==frame,
        "cross-prefix fixture should decode if metadata is used as history");
    StoreCodecEncoder starved({StoreCompressionMode::fast,6,false},1);
    const auto refused=starved.encode_with_lz4(frame,dependent,24);
    require(refused.codec==kStoreRaw && refused.payload==frame,
        "advice depended on native metadata for its first match");
  }
}

void profile_prefixed_advice() {
  require(store_lz4_available(),"Prefix profile needs an independent LZ4 decoder");
  const StoreCompressionOptions options{StoreCompressionMode::fast,6,false};
  StoreCodecEncoder encoder(options);
  const auto body=input(65536,true),original=alternative_block(body),prefix=input(24,false);
  auto frame=prefix;frame.insert(frame.end(),body.begin(),body.end());
  auto reference=prepend_lz4_literals(prefix,original,body.size());
  Bytes scratch(body.size());
  constexpr unsigned iterations=500;
  const auto capture=[&](bool duplicate) {
    EncodedStoreObject result;
    const auto started=std::chrono::steady_clock::now();
    for(unsigned i=0;i<iterations;++i) {
      if(duplicate) {
        if(verify_gpu_lz4_candidate(body,original,scratch)!=GpuLz4Verification::verified)
          throw std::runtime_error("Reference suffix verification failed");
        const auto composed=prepend_lz4_literals(prefix,original,body.size());
        result=encoder.encode_with_lz4(frame,composed);
      } else {
        result=encoder.encode_with_lz4(frame,original,static_cast<std::uint32_t>(prefix.size()));
      }
    }
    const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-started);
    StoreCodecDecoder independent;
    require(result.codec==kStoreLz4 && result.payload==reference && result.decoded_digest==record_digest(frame) &&
        independent.decode(result.codec,result.payload,static_cast<std::uint32_t>(frame.size()))==frame,
        "Timed acceptance paths produced different bytes");
    return ns.count();
  };
  (void)capture(true);(void)capture(false);
  for(unsigned pair=0;pair<7;++pair) {
    const bool original_first=pair%2==0;
    const auto first=capture(original_first);
    const auto second=capture(!original_first);
    std::cout<<"prefix_profile pair="<<pair+1<<" original_first="<<original_first<<" iterations="<<iterations
        <<" two_decodes_ns="<<(original_first?first:second)<<" one_decode_ns="<<(original_first?second:first)
        <<" encoded_bytes="<<reference.size()<<'\n';
  }
}
void native_advisory_write(){
  using namespace native_fixture;
  auto ram=std::make_shared<Ram>();
  auto volume=NativeFilesystemWriter::initialize(ObjectStoreWriter::create(ram,identity(),
      {StoreCompressionMode::fast,6,false}));
  file_apply(volume,file_create("gpu-candidate.bin"));
  const auto inode=volume.snapshot().stat("gpu-candidate.bin").inode;
  const auto plain=input(65536,true),foreign=alternative_block(plain);
  StoreCodecEncoder cpu({StoreCompressionMode::fast,6,false});
  const auto baseline=cpu.encode(plain);
  const NativeLz4ExtentCandidate suggestion{0,foreign};
  const auto committed=volume.write_inode_storage_with_lz4(inode,0,plain,{&suggestion,1});
  require(committed.bytes==plain.size() && committed.offset==0 && committed.state.info.inode==inode,
      "advisory inode write lost commit-bound result");
  auto pinned=volume.snapshot();
  require(pinned.read("gpu-candidate.bin",0,65536)==plain,"advisory native write changed bytes");
  const auto stored_payload=[&](const Bytes& expected){
    auto objects=ObjectStoreSnapshot::open(ram);
    for(const auto& object:objects.list())
      if(object.logical_bytes==expected.size() && objects.read(object.id)==expected)
        return object.stored_payload_bytes;
    throw std::runtime_error("native extent record absent");
  };
  if(store_lz4_available()){
    StoreCodecDecoder independent;
    require(independent.decode(kStoreLz4,foreign,65536)==plain,"independent full-extent LZ4 oracle");
    require(foreign!=baseline.payload && foreign.size()!=baseline.payload.size(),
        "independent candidate did not differ from CPU representation");
    require(stored_payload(plain)==foreign.size(),"valid foreign candidate was not stored");
  }
  auto changed=plain;changed[17]^=std::byte{1};
  volume.write_inode_storage_with_lz4(inode,0,changed,{&suggestion,1});
  require(volume.snapshot().read("gpu-candidate.bin",0,65536)==changed &&
      pinned.read("gpu-candidate.bin",0,65536)==plain,
      "stale advisory changed current or pinned file");
  require(stored_payload(changed)==cpu.encode(changed).payload.size(),"stale advisory displaced CPU result");
  const std::array duplicates{suggestion,suggestion};
  volume.write_inode_storage_with_lz4(inode,0,plain,duplicates);
  require(stored_payload(plain)==baseline.payload.size(),"ambiguous advisory was selected");
  const auto patch=input(31,false);
  volume.write_inode_storage_with_lz4(inode,65530,patch,{&suggestion,1});
  auto expected=plain;expected.resize(65561);
  std::copy(patch.begin(),patch.end(),expected.begin()+65530);
  require(volume.snapshot().read("gpu-candidate.bin",0,65561)==expected,
      "stale full-extent hint corrupted partial cross-extent write");
  const auto writes=ram->writes;
  NativeInodeWriteOptions constrained;constrained.constrained=true;
  const auto no_op=volume.write_inode_storage_with_lz4(inode,
      (std::numeric_limits<std::uint64_t>::max)(),patch,{&suggestion,1},constrained);
  require(no_op.bytes==0 && ram->writes==writes,"zero accepted write consumed an advisory or wrote storage");
  std::vector<NativeLz4ExtentCandidate> excessive(64);
  rejects([&]{volume.write_inode_storage_with_lz4(inode,0,plain,excessive);},
      "advisory extent count ignored");
  Bytes oversized(kStoreMaxObjectBytes+1);
  const NativeLz4ExtentCandidate too_big{0,oversized};
  rejects([&]{volume.write_inode_storage_with_lz4(inode,0,plain,{&too_big,1});},
      "advisory per-block budget ignored");
  require(ram->writes==writes && !volume.poisoned(),"advisory admission wrote or poisoned native volume");
}

void session_advisory_write(){
  using namespace native_fixture;
  const auto plain=native_lz4_fixture::source(),candidate=native_lz4_fixture::alternative_block(plain);
  for(const auto mode:{StoreCompressionMode::raw,StoreCompressionMode::fast}){
    auto ram=std::make_shared<Ram>();
    auto writer=NativeFilesystemWriter::initialize(ObjectStoreWriter::create(ram,identity(),{mode,6,false}));
    file_apply(writer,file_create("session.bin"));
    auto session=NativeFileSession::create(std::move(writer));
    const auto writable=session.open("session.bin",{true,true,true});
    const auto reader=session.open("session.bin",{true,false,false});
    const NativeLz4ExtentCandidate hint{0,candidate};
    const auto calls=ram->calls,reads=ram->read_calls;
    const auto denied=[&](const NativeFileHandle& handle,NativeSessionErrorCode code){
      bool matched=false;
      try{(void)session.write_storage_with_lz4_result(handle,0,plain,{&hint,1});}
      catch(const NativeSessionError& error){matched=error.code()==code;}
      require(matched,"advised session returned wrong ownership/grant failure");
    };
    denied(reader,NativeSessionErrorCode::access_denied);
    denied({},NativeSessionErrorCode::invalid_handle);
    require(ram->calls==calls && ram->read_calls==reads && !session.poisoned(),
        "advisory session admission touched backing or fenced healthy owner");
    const auto committed=session.write_storage_with_lz4_result(writable,0,plain,{&hint,1});
    require(committed.bytes==plain.size() && committed.offset==0 &&
        committed.state.info.inode==session.info(writable).info.inode,
        "session advice lost committed count/offset/inode");
    auto pinned=session.snapshot();
    require(session.read(reader,0,65536)==plain && pinned.read("session.bin",0,65536)==plain,
        "session advice did not preserve CPU-read data");
    auto objects=ObjectStoreSnapshot::open(ram);bool found=false;
    for(const auto& object:objects.list())if(object.logical_bytes==plain.size() && objects.read(object.id)==plain){
      found=true;
      require(object.stored_payload_bytes==(mode==StoreCompressionMode::fast && store_lz4_available()?
          candidate.size():plain.size()),"session advice did not reach native storage");
    }
    require(found,"session stored extent absent");
    session.cleanup(reader,false);session.close(reader);
    session.set_delete(writable,true);session.cleanup(writable,true);
    auto changed=plain;changed[31]^=std::byte{1};
    const auto late=session.write_storage_with_lz4_result(writable,0,changed,{&hint,1});
    require(late.bytes==changed.size() && session.read(writable,0,65536)==changed &&
        pinned.read("session.bin",0,65536)==plain,"late detached advice changed prior snapshot or inode identity");
    const auto before=ram->calls,before_reads=ram->read_calls;
    std::vector<NativeLz4ExtentCandidate> excessive(kNativeMaxDirtyExtents+1);
    rejects([&]{session.write_storage_with_lz4_result(writable,0,plain,excessive);},
        "session advisory descriptor budget ignored");
    require(ram->calls==before && ram->read_calls==before_reads && !session.poisoned(),
        "session advisory budget changed backing/health");
    session.close(writable);require(session.stats().contexts==0,"advisory session leaked a context");
  }
}

}
int main(int argc,char** argv) {
  try {
    if(argc==2 && std::string_view(argv[1])=="--profile-prefixed-advice") {
      profile_prefixed_advice();
      return 0;
    }
    require(argc==1,"Unknown ingestion fixture mode");
    policies();advisory();prefixed_advice();
    native_file_readback();native_advisory_write();session_advisory_write();
    std::cout<<"Fast native ingestion: "<<checks<<" checks; cpu_lz4="<<store_lz4_available()
        <<" gpu_executed=false\n";
    return 0;
  }catch(const std::exception& e){std::cerr<<"fast ingestion: "<<e.what()<<'\n';return 1;}
}
