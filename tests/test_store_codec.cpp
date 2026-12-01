#include "store_codec.hpp"
#include "repeat_bytes.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <ctime>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#ifdef FLITZFS_TEST_HAS_LZ4
#include <lz4.h>
#endif
#ifdef FLITZFS_TEST_HAS_ZSTD
#include <zstd.h>
#endif
namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
using Bytes=std::vector<std::byte>;
unsigned checks=0;
void require(bool ok,const char* reason){++checks;if(!ok)throw std::runtime_error(reason);}
template<class F>void rejects(F&& f,const char* reason){
  ++checks;try{f();}catch(const std::exception&){return;}throw std::runtime_error(reason);
}
Bytes noise(std::size_t n) {
  Bytes b(n);std::uint64_t x=0x243f6a8885a308d3ULL;
  for(auto& value:b){x^=x<<13;x^=x>>7;x^=x<<17;value=static_cast<std::byte>(x>>19);}
  return b;
}
Bytes repeated(std::size_t n,std::size_t period) {
  auto motif=noise(period);Bytes b(n);
  for(std::size_t i=0;i<n;++i)b[i]=motif[i%period];return b;
}
void roundtrip(StoreCodecEncoder& encoder,StoreCodecDecoder& decoder,const Bytes& input) {
  const auto e=encoder.encode(input);
  require(e.payload.size()<=input.size(),"codec expanded stored payload");
  require(decoder.decode(e.codec,e.payload,static_cast<std::uint32_t>(input.size()))==input,"codec byte parity");
  require(e.codec==kStoreRaw?e.decoded_digest==Digest{}:e.decoded_digest==record_digest(input),"decoded digest binding");
  require(encoder.peak_bytes()<=kStoreEncoderMemoryCap && decoder.peak_bytes()<=kStoreDecoderMemoryCap,"codec exceeded memory cap");
}
void repeated_copy_guards() {
  for(auto period:{1U,2U,3U,17U,251U,4093U,4096U,16385U}) {
    const auto motif=noise(period);
    for(auto n:{0U,1U,31U,4095U,4096U,4097U,65537U}) {
      Bytes guarded(n+32,std::byte{0xa7});
      auto output=std::span<std::byte>(guarded).subspan(16,n);
      repeat_bytes(motif,output);
      for(std::size_t i=0;i<n;++i)require(output[i]==motif[i%period],"bulk repeat byte mismatch");
      require(std::all_of(guarded.begin(),guarded.begin()+16,[](auto b){return b==std::byte{0xa7};}) &&
              std::all_of(guarded.end()-16,guarded.end(),[](auto b){return b==std::byte{0xa7};}),"bulk repeat escaped output");
    }
  }
  Bytes untouched(17,std::byte{91});
  rejects([&]{repeat_bytes({},untouched);},"empty repeat motif accepted");
  require(untouched==Bytes(17,std::byte{91}),"invalid repeat changed output");
}
void policies_and_patterns() {
#ifdef FLITZFS_TEST_HAS_ZSTD
  require(store_zstd_available(),"required bounded Zstandard missing");
#else
  require(!store_zstd_available(),"raw-only build unexpectedly advertises Zstandard");
#endif
  for(int level:{1,6,9}) {
    StoreCodecEncoder encoder({StoreCompressionMode::automatic,level,false});
    StoreCodecDecoder decoder;
    for(auto n:{0U,1U,2U,63U,64U,4095U,4096U,4097U,65535U,65536U,65537U,1048576U}) {
      roundtrip(encoder,decoder,Bytes(n));
      roundtrip(encoder,decoder,Bytes(n,std::byte{73}));
      roundtrip(encoder,decoder,noise(n));
    }
    for(auto p:{2U,3U,17U,251U,4093U,4096U})roundtrip(encoder,decoder,repeated(131073,p));
    auto adversarial=repeated(131073,3);adversarial[8193]^=std::byte{1};
    auto e=encoder.encode(adversarial);
    require(e.codec!=kStorePattern,"sample-only period escaped full verification");
    roundtrip(encoder,decoder,adversarial);
    e=encoder.encode(Bytes(65537));
    require(e.codec==kStoreZero && e.payload.empty(),"zero extent not implicit");
    e=encoder.encode(Bytes(65537,std::byte{91}));
    require(e.codec==kStorePattern && e.payload.size()==1,"uniform extent not one-byte motif");
    e=encoder.encode(repeated(65537,3));
    require(e.codec==kStorePattern && e.payload.size()==3,"short motif not retained");
    e=encoder.encode(noise(65537));
    require(e.codec==kStoreRaw,"incompressible deterministic control expanded or misclassified");
  }
  StoreCodecEncoder raw({StoreCompressionMode::raw,6,false});StoreCodecDecoder decoder;
  for(const auto& b:{Bytes(4097),repeated(65537,3),noise(65537)}) {
    const auto e=raw.encode(b);require(e.codec==kStoreRaw && e.payload==b && e.decoded_digest==Digest{},"raw policy changed bytes");
    roundtrip(raw,decoder,b);
  }
  for(auto o:{StoreCompressionOptions{static_cast<StoreCompressionMode>(99),6,false},
              StoreCompressionOptions{StoreCompressionMode::automatic,0,false},
              StoreCompressionOptions{StoreCompressionMode::automatic,10,false},
              StoreCompressionOptions{StoreCompressionMode::raw,6,true}})
    rejects([&]{StoreCodecEncoder bad(o);},"invalid compression options accepted");
  if(!store_zstd_available())rejects([&]{StoreCodecEncoder bad({StoreCompressionMode::automatic,6,true});},"missing required codec accepted");
  rejects([&]{(void)raw.encode(Bytes(kStoreMaxObjectBytes+1));},"oversized encode admitted");
  rejects([&]{StoreCodecEncoder bad({},kStoreEncoderMemoryCap+1);},"encoder cap raised");
  rejects([&]{StoreCodecDecoder bad(kStoreDecoderMemoryCap+1);},"decoder cap raised");
}
void pattern_probe_boundaries() {
  StoreCodecEncoder encoder({StoreCompressionMode::automatic,3,false});
  StoreCodecDecoder decoder;
  const auto check=[&](const Bytes& input,std::span<const std::byte> motif) {
    const auto encoded=encoder.encode(input);
    require(decoder.decode(encoded.codec,encoded.payload,static_cast<std::uint32_t>(input.size()))==input,
        "period screening changed decoded bytes");
    if(!store_zstd_available())
      require(encoded.codec==kStorePattern && std::ranges::equal(encoded.payload,motif),
          "period screening lost the shortest raw-build motif");
  };
  for(const auto size:{4103U,4104U,8191U,8192U,8193U}) {
    const auto input=repeated(size,kStoreMaxPatternBytes);
    check(input,std::span(input).first<kStoreMaxPatternBytes>());
  }
  auto motif=noise(1024);
  for(std::size_t offset=2;offset<motif.size();offset+=2)motif[offset]=motif.front();
  Bytes input(65560);
  repeat_bytes(motif,input);
  check(input,motif);
  motif=noise(1024);
  std::copy_n(motif.begin(),8,motif.begin()+16);
  repeat_bytes(motif,input);
  check(input,motif);
}
void print_digest(const Digest& bytes) {
  for(const auto byte:bytes)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')<<std::to_integer<unsigned>(byte);
  std::cout<<std::dec;
}
void profile_pattern_scan() {
  constexpr std::size_t size=64*1024+24;
  constexpr unsigned repetitions=128;
  auto dense=noise(size),near=repeated(size,4096);
  dense[0]=std::byte{91};
  for(std::size_t offset=16;offset<dense.size();offset+=2)dense[offset]=dense.front();
  near.back()^=std::byte{1};
  const std::array<std::pair<std::string_view,Bytes>,6> cases{{
      {"entropy",noise(size)},{"zero",Bytes(size)},{"uniform",Bytes(size,std::byte{73})},
      {"periodic",repeated(size,17)},{"changed_tail",std::move(near)},{"dense_prefix",std::move(dense)}}};
  StoreCodecEncoder encoder({StoreCompressionMode::automatic,3,false});
  StoreCodecDecoder decoder;
  for(const auto& [label,input]:cases) {
    const auto expected=encoder.encode(input);
    for(unsigned trial=0;trial<5;++trial) {
      EncodedStoreObject last;
      const auto cpu=std::clock();
      const auto wall=std::chrono::steady_clock::now();
      for(unsigned i=0;i<repetitions;++i)last=encoder.encode(input);
      const auto elapsed=std::chrono::steady_clock::now()-wall;
      const auto ticks=std::clock()-cpu;
      require(last.codec==expected.codec && last.payload==expected.payload && last.decoded_digest==expected.decoded_digest &&
          decoder.decode(last.codec,last.payload,static_cast<std::uint32_t>(size))==input,
          "unstable or inexact codec profile output");
      std::cout<<"codec_scan label="<<label<<" trial="<<trial<<" cpu_ticks="<<ticks<<" clock_hz="<<CLOCKS_PER_SEC
          <<" wall_ns="<<std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count()<<" reps="<<repetitions
          <<" codec="<<last.codec<<" bytes="<<last.payload.size()<<" encoded=";
      print_digest(record_digest(last.payload));
      std::cout<<" decoded=";
      print_digest(last.decoded_digest);
      std::cout<<" exact=1\n";
    }
  }
}
void independent_lz4_record_oracle() {
  // Complete block: one literal, a 15-byte offset-one match, five final literals.
  // Derived from the pinned official block specification, not this encoder.
  const Bytes block{std::byte{0x1b},std::byte{'A'},std::byte{1},std::byte{0},std::byte{0x50},
      std::byte{'A'},std::byte{'A'},std::byte{'A'},std::byte{'A'},std::byte{'A'}};
  const Bytes source(21,std::byte{'A'});
  StoreCodecDecoder reader;
#ifdef FLITZFS_TEST_HAS_LZ4
  if(LZ4_versionNumber()<11101){
    rejects([&]{(void)reader.decode(4,block,21);},"unqualified old LZ4 returned stored bytes");return;
  }
  Bytes reference(source.size());
  require(LZ4_decompress_safe(reinterpret_cast<const char*>(block.data()),
      reinterpret_cast<char*>(reference.data()),static_cast<int>(block.size()),
      static_cast<int>(reference.size()))==21 && reference==source,"independent LZ4 block oracle");
  require(reader.decode(4,block,21)==source,"native LZ4 record CPU recovery");
  for(std::size_t n=1;n<block.size();++n)
    rejects([&]{(void)reader.decode(4,std::span(block).first(n),21);},"truncated LZ4 record admitted");
  auto trailing=block;trailing.push_back(std::byte{0});
  rejects([&]{(void)reader.decode(4,trailing,21);},"trailing LZ4 bytes admitted");
  rejects([&]{(void)reader.decode(4,block,20);},"undersized LZ4 output admitted");
  rejects([&]{(void)reader.decode(4,block,22);},"wrong LZ4 logical length admitted");
#else
  rejects([&]{(void)reader.decode(4,block,21);},"unavailable LZ4 recovery returned bytes");
#endif
}
void cold_trial_outcomes() {
  StoreCodecEncoder encoder(StoreCompressionOptions{});
  const auto source=noise(65536);
  const auto no_gain=encoder.try_cold_encoding(source,source.size());
  require(no_gain.evaluated==store_zstd_available() && !no_gain.smaller,
      "cold trial did not distinguish a full output from unavailable encoding");
  require(!encoder.try_cold_encoding({},0).evaluated,"invalid input advanced cold accounting");
  if(!store_zstd_available())return;
  const auto repeated_source=repeated(65536,16384);
  const auto smaller=encoder.try_cold_encoding(repeated_source,repeated_source.size());
  StoreCodecDecoder decoder;
  require(smaller.evaluated && smaller.smaller &&
      decoder.decode(smaller.smaller->codec,smaller.smaller->payload,65536)==repeated_source,
      "successful cold trial did not complete with exact bytes");
}
void cold_byte_planes() {
  constexpr StoreCompressionOptions planes{StoreCompressionMode::automatic,3,false,true};
  if(!store_zstd_available()) {
    rejects([&]{StoreCodecEncoder encoder(planes);},"byte planes admitted without their CPU decoder");
    return;
  }
  constexpr std::size_t prefix=24,body=65535;
  auto plain=noise(prefix+body);
  std::memcpy(plain.data(),"FLTXPE01",8);
  for(auto at=prefix;at+3<plain.size();at+=4) {
    plain[at+2]=std::byte{4};
    plain[at+3]=std::byte{7};
  }
  StoreCodecEncoder normal({StoreCompressionMode::automatic,3,true}),encoder(planes);
  const auto control=normal.try_cold_encoding(plain,plain.size());
  const auto result=encoder.try_cold_encoding(plain,plain.size());
  require(control.smaller && result.evaluated && result.smaller &&
      result.smaller->codec==kStoreZstdBytePlanes &&
      result.smaller->payload.size()<control.smaller->payload.size(),"cold byte planes did not beat the ordinary trial");
  StoreCodecDecoder decoder;
  const auto logical=static_cast<std::uint32_t>(plain.size());
  const auto& payload=result.smaller->payload;
  require(decoder.decode(kStoreZstdBytePlanes,payload,logical,kStoreBytePlaneFeature)==plain,
      "byte-plane decoding changed the prefix or incomplete final word");
  rejects([&]{(void)decoder.decode(kStoreZstdBytePlanes,payload,logical);},
      "byte planes decoded without required-feature admission");
  for(std::size_t field=0;field<4;++field) {
    auto changed=payload;
    changed[field]^=std::byte{1};
    rejects([&]{(void)decoder.decode(kStoreZstdBytePlanes,changed,logical,kStoreBytePlaneFeature);},
        "byte planes accepted an unrecognized envelope");
  }
  auto trailing=payload;
  trailing.push_back(std::byte{0});
  rejects([&]{(void)decoder.decode(kStoreZstdBytePlanes,trailing,logical,kStoreBytePlaneFeature);},
      "byte planes accepted trailing frame data");
  plain.front()=std::byte{0};
  const auto opaque=encoder.try_cold_encoding(plain,plain.size());
  require(!opaque.smaller || !store_codec_features(opaque.smaller->codec),
      "byte planes transformed a non-extent record");

  plain.front()=std::byte{'F'};
  for(std::size_t row=0;row<body/4;++row)
    for(std::size_t plane=0;plane<4;++plane)
      plain[prefix+4*row+plane]=static_cast<std::byte>((row*(17+plane*32)+plane*7)&255U);
  const auto delta=encoder.try_cold_encoding(plain,1024);
  require(delta.evaluated && delta.smaller && delta.smaller->codec==kStoreZstdDeltaPlanes &&
      delta.smaller->payload.size()<128,"plane prediction did not encode the stepped extent compactly");
  const auto& frame=delta.smaller->payload;
  require(decoder.decode(kStoreZstdDeltaPlanes,frame,logical,kStoreDeltaPlaneFeature)==plain,
      "delta planes changed the prediction anchor, header or partial word");
  rejects([&]{(void)decoder.decode(kStoreZstdDeltaPlanes,frame,logical,kStoreBytePlaneFeature);},
      "delta planes decoded with only the older transform capability");
  auto wrong_transform=frame;
  wrong_transform[3]=std::byte{0};
  rejects([&]{(void)decoder.decode(kStoreZstdDeltaPlanes,wrong_transform,logical,kStoreDeltaPlaneFeature);},
      "delta planes accepted the ordinary byte-plane envelope");
  rejects([&]{(void)decoder.decode(kStoreZstdBytePlanes,frame,logical,kStoreSupportedFeatures);},
      "ordinary byte planes accepted a delta envelope");
}
void malformed_and_budget() {
  StoreCodecDecoder decoder;
  for(auto codec:{4U,99U,255U})rejects([&]{(void)decoder.decode(codec,{},32);},"unknown codec admitted");
  rejects([&]{(void)decoder.decode(kStoreZero,Bytes(1),32);},"zero payload admitted");
  rejects([&]{(void)decoder.decode(kStoreZero,{},0);},"zero empty logical admitted");
  rejects([&]{(void)decoder.decode(kStorePattern,{},32);},"empty motif admitted");
  rejects([&]{(void)decoder.decode(kStorePattern,Bytes(4097),8192);},"oversized motif admitted");
  rejects([&]{(void)decoder.decode(kStoreRaw,Bytes(31),32);},"raw mismatch admitted");
  rejects([&]{(void)decoder.decode(kStoreRaw,{},kStoreMaxObjectBytes+1);},"oversized decode admitted");
  rejects([&]{(void)decoder.decode(kStoreZstd,Bytes(32),32);},"non-saving compressed bytes admitted");
  for(auto magic:{0xFD2FB51EU,0xFD2FB527U,0x184D2A50U,0U}) {
    Bytes legacy(8);for(unsigned i=0;i<4;++i)legacy[i]=static_cast<std::byte>(magic>>(8*i));
    rejects([&]{(void)decoder.decode(kStoreZstd,legacy,32);},"legacy/unknown frame entered native decoder");
  }
#ifdef FLITZFS_TEST_HAS_ZSTD
  // Independent public-library encoding supplies an external frame oracle.
  auto source=noise(65537);
  for(std::size_t i=16384;i<source.size();++i)source[i]=source[i%16384];
  Bytes frame(ZSTD_compressBound(source.size()));
  const auto count=ZSTD_compress(frame.data(),frame.size(),source.data(),source.size(),3);
  require(!ZSTD_isError(count) && count<source.size(),"reference frame construction");frame.resize(count);
  require(decoder.decode(kStoreZstd,frame,static_cast<std::uint32_t>(source.size()))==source,"independent Zstandard frame recovery");
  auto trailing=frame;trailing.push_back(std::byte{0});
  rejects([&]{(void)decoder.decode(kStoreZstd,trailing,static_cast<std::uint32_t>(source.size()));},"trailing frame byte accepted");
  auto joined=frame;joined.insert(joined.end(),frame.begin(),frame.end());
  rejects([&]{(void)decoder.decode(kStoreZstd,joined,static_cast<std::uint32_t>(source.size()));},"concatenated frames accepted");
  rejects([&]{(void)decoder.decode(kStoreZstd,frame,static_cast<std::uint32_t>(source.size()-1));},"wrong decoded-size declaration accepted");
  for(std::size_t n:{std::size_t{1},frame.size()/2,frame.size()-1}) {
    auto short_frame=frame;short_frame.resize(n);
    rejects([&]{(void)decoder.decode(kStoreZstd,short_frame,static_cast<std::uint32_t>(source.size()));},"truncated frame accepted");
  }
  std::unique_ptr<ZSTD_CCtx,decltype(&ZSTD_freeCCtx)> context(ZSTD_createCCtx(),&ZSTD_freeCCtx);
  require(bool(context),"independent frame context");
  require(!ZSTD_isError(ZSTD_CCtx_setParameter(context.get(),ZSTD_c_contentSizeFlag,0)),"unknown-size oracle parameter");
  auto unknown=Bytes(ZSTD_compressBound(source.size()));
  const auto unknown_size=ZSTD_compress2(context.get(),unknown.data(),unknown.size(),source.data(),source.size());
  require(!ZSTD_isError(unknown_size) && unknown_size<source.size(),"unknown-size frame construction");
  unknown.resize(unknown_size);
  rejects([&]{(void)decoder.decode(kStoreZstd,unknown,static_cast<std::uint32_t>(source.size()));},"unknown-size frame accepted");
  const Bytes skip{std::byte{0x50},std::byte{0x2a},std::byte{0x4d},std::byte{0x18},
                   std::byte{0},std::byte{0},std::byte{0},std::byte{0}};
  rejects([&]{(void)decoder.decode(kStoreZstd,skip,32);},"skippable frame accepted as object content");
  StoreCodecDecoder starved(1);
  rejects([&]{(void)starved.decode(kStoreZstd,frame,static_cast<std::uint32_t>(source.size()));},"decoder ignored allocator cap");
  require(starved.peak_bytes()<=1 && starved.decode(kStoreRaw,Bytes(3),3)==Bytes(3),"decoder failed after resource rejection");
  StoreCodecEncoder hungry({},1);
  rejects([&]{(void)hungry.encode(source);},"encoder ignored allocator cap");
  require(hungry.peak_bytes()<=1 && hungry.encode(Bytes(17)).codec==kStoreZero,"encoder failed after resource rejection");
#else
  rejects([&]{(void)decoder.decode(kStoreZstd,Bytes(8),32);},"missing codec returned bytes");
#endif
}
}
int main(int argc,char** argv){
  try{
    if(argc==2 && std::string_view(argv[1])=="--pattern-scan-profile") {
      profile_pattern_scan();
      return 0;
    }
    require(argc==1,"unknown store codec test option");
    independent_lz4_record_oracle();repeated_copy_guards();policies_and_patterns();pattern_probe_boundaries();
    malformed_and_budget();cold_trial_outcomes();cold_byte_planes();
    std::cout<<"PASS: "<<checks<<" native store compression checks; exact patterns, raw fallback, CPU frames and allocator caps.\n";return 0;
  }catch(const std::exception& e){std::cerr<<"store codec failure after "<<checks<<": "<<e.what()<<'\n';return 1;}
}
