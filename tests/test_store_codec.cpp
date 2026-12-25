#include "store_codec.hpp"
#include "extent_codec.hpp"
#include "flitzfs/gpu_lz4_verify.hpp"
#include "lz4_version.hpp"
#include "zstd_frame.hpp"
#include "repeat_bytes.hpp"
#include "native_group_codec.hpp"
#include "native_indexed_volume.hpp"
#include "native_corpus_fixture.hpp"
#include "native_fs_fixture.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <ctime>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <string_view>
#ifdef FLITZFS_TEST_HAS_LZ4
#include <lz4.h>
#endif
#ifdef FLITZFS_TEST_HAS_ZSTD
#define ZSTD_STATIC_LINKING_ONLY
#include <zstd.h>
#include <zstd_errors.h>
#include "store_zstd_budget.hpp"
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
  for(std::size_t i=0;i<n;++i)b[i]=motif[i%period];
  return b;
}
// Frozen full extent pairs only. Unrelated choices use lexicographic
// prior paths, not the resulting compression sizes.
struct PrefixModelPair {
  std::array<std::uint32_t,2> independent;
  std::optional<std::array<std::uint32_t,3>> group;
};
struct PrefixModel {
  std::vector<PrefixModelPair> pairs;
  unsigned exact_duplicates=0;
};
std::string digest_text(std::span<const std::byte> input) {
  constexpr std::string_view hex="0123456789abcdef";
  std::string text;
  for(const auto byte:record_digest(input)) {
    const auto value=std::to_integer<unsigned>(byte);
    text.push_back(hex[value>>4]);text.push_back(hex[value&15]);
  }
  return text;
}
std::uint32_t group_member_control(std::span<const std::byte> member,std::span<const std::byte> base) {
  constexpr auto id=kNativeGroupBaseBit+1;
  auto best=static_cast<std::uint32_t>(kNativeExtentBytes);
  const auto consider=[&](const std::optional<Bytes>& frame) {
    if(!frame)return;
    require(std::ranges::equal(decode_native_group_member(*frame,base,NativeGroupMethod::prefixed_zstd),member),
        "aligned group control changed member bytes");
    best=(std::min)(best,static_cast<std::uint32_t>(frame->size()));
  };
  consider(encode_native_group_member(member,base,id,1));
  consider(encode_native_group_xor(member,base,id,1,best));
  consider(encode_native_group_sparse_xor(member,base,id,1,best));
  consider(encode_native_group_delta(member,base,id,1,best));
  return best;
}
std::uint32_t strong_independent_payload(std::span<const std::byte> input,StoreCodecEncoder& encoder,StoreCodecDecoder& decoder) {
  auto selected=encoder.encode(input);
  const auto verify=[&](const EncodedStoreObject& result) {
    require(std::ranges::equal(decoder.decode(result.codec,result.payload,static_cast<std::uint32_t>(input.size()),
        store_codec_features(result.codec)),input),"independent strong payload control changed bytes");
  };
  verify(selected);
  if(const auto cold=encoder.try_cold_encoding(input,selected.payload.size());cold.smaller) {
    verify(*cold.smaller);
    if(cold.smaller->payload.size()<selected.payload.size())selected=*cold.smaller;
  }
  return static_cast<std::uint32_t>(selected.payload.size());
}
PrefixModelPair prefix_model_pair(std::uint32_t base_payload,std::uint32_t member_payload,
    std::uint32_t representative_frame,std::uint32_t member_frame) {
  PrefixModelPair result{{static_cast<std::uint32_t>(kIndexedExtentHeaderBytes+base_payload),
      static_cast<std::uint32_t>(kIndexedExtentHeaderBytes+member_payload)},{}};
  if(member_frame<kNativeExtentBytes) {
    // Model the existing base marker and outer extent headers as raw bytes.
    // The group member body is already a checked frame; do not guess savings
    // from another outer codec layer.
    result.group=std::array{base_payload+8,static_cast<std::uint32_t>(kIndexedExtentHeaderBytes+representative_frame),
        static_cast<std::uint32_t>(kIndexedExtentHeaderBytes+member_frame)};
  }
  return result;
}
void price_prefix_model(std::string_view kind,std::string_view role,const PrefixModel& model) {
  std::vector<std::size_t> eligible;
  for(std::size_t i=0;i<model.pairs.size();++i)if(model.pairs[i].group)eligible.push_back(i);
  const auto delta=[&](auto i) {
    const auto& pair=model.pairs[i];
    return std::accumulate(pair.group->begin(),pair.group->end(),std::int64_t{})-
        std::accumulate(pair.independent.begin(),pair.independent.end(),std::int64_t{});
  };
  std::ranges::sort(eligible,[&](auto a,auto b){return std::pair{delta(a),a}<std::pair{delta(b),b};});
  // For a fixed number of groups, the lowest total stored bytes are
  // attained by the smallest deltas. Price every count under the actual
  // mirrored packed estimator, rather than rounding each pair.
  for(const auto unit:{4096U,65536U}) {
    auto backing=std::make_shared<native_fixture::Ram>();backing->failure_unit=unit;
    auto writer=PagedObjectStoreWriter::create_mirrored(backing,native_fixture::identity(),{kStoreMaxPhysicalBytes},
        {StoreCompressionMode::raw,1,false},PagedStoreBankLayout::compact);
    const auto pages=writer.snapshot();
    std::vector<bool> selected(model.pairs.size());
    const auto price=[&] {
      std::vector<StoreObjectInfo> records;
      const auto add=[&](std::uint32_t bytes){records.push_back({records.size()+1,1,bytes,bytes});};
      for(std::size_t i=0;i<selected.size();++i) {
        const auto& pair=model.pairs[i];
        if(selected[i])for(const auto bytes:*pair.group)add(bytes);
        else for(const auto bytes:pair.independent)add(bytes);
      }
      return pages.rebuilt_size(records);
    };
    const auto ordinary=price();
    auto best=ordinary;std::size_t groups=0;
    for(std::size_t k=0;k<eligible.size();++k) {
      selected[eligible[k]]=true;
      const auto bytes=price();
      if(bytes<best){best=bytes;groups=k+1;}
    }
    std::cout<<"prefix_model kind="<<kind<<" role="<<role<<" unit="<<unit<<" pairs="<<model.pairs.size()
        <<" exact_duplicates_excluded="<<model.exact_duplicates<<" eligible="<<eligible.size()
        <<" independent_bytes="<<ordinary<<" selected_bytes="<<best<<" selected_groups="<<groups<<'\n';
  }
}
// Test-only oracle: each preset has the same real allocator and frame limits
// as the production encoder. No candidate is installed as a product policy.
std::uint32_t prefix_portfolio(std::span<const std::byte> member,std::span<const std::byte> base,
    unsigned pair,std::uint32_t incumbent) {
#ifdef FLITZFS_TEST_HAS_ZSTD
  for(const int level:{3,6,9,13,16,19})for(const unsigned clip:{0U,16U,17U,18U}) {
    if(level==3 && clip)continue;
    ZstdAllocationBudget budget{kStorePrefixEncoderMemoryCap};
    auto params=ZSTD_getCParams(level,member.size(),base.size());
    params.windowLog=17;
    if(clip) {
      params.hashLog=(std::min)(params.hashLog,clip);
      params.chainLog=(std::min)(params.chainLog,clip);
    }
    const auto estimate=clip?ZSTD_estimateCCtxSize_usingCParams(params):0;
    Bytes payload(kNativeExtentBytes-kNativeGroupMemberHeaderBytes-1);
    std::string_view outcome="context";
    std::size_t bytes=0;
    {
      std::unique_ptr<ZSTD_CCtx,decltype(&ZSTD_freeCCtx)> context(
          ZSTD_createCCtx_advanced(budget.callbacks()),&ZSTD_freeCCtx);
      if(context) {
        auto* ctx=context.get();
        outcome="parameters";
        const auto settings=clip?ZSTD_CCtx_setCParams(ctx,params):ZSTD_CCtx_setParameter(ctx,ZSTD_c_compressionLevel,level);
        if((!clip || !ZSTD_isError(ZSTD_checkCParams(params))) && !ZSTD_isError(settings) &&
            !ZSTD_isError(ZSTD_CCtx_setParameter(ctx,ZSTD_c_windowLog,17)) &&
            !ZSTD_isError(ZSTD_CCtx_setParameter(ctx,ZSTD_c_nbWorkers,0)) &&
            !ZSTD_isError(ZSTD_CCtx_setParameter(ctx,ZSTD_c_contentSizeFlag,1)) &&
            !ZSTD_isError(ZSTD_CCtx_setParameter(ctx,ZSTD_c_checksumFlag,1)) &&
            !ZSTD_isError(ZSTD_CCtx_refPrefix(ctx,base.data(),base.size()))) {
          const auto result=ZSTD_compress2(ctx,payload.data(),payload.size(),member.data(),member.size());
          if(ZSTD_isError(result)) {
            switch(ZSTD_getErrorCode(result)) {
              case ZSTD_error_memory_allocation:outcome="memory";break;
              case ZSTD_error_dstSize_tooSmall:outcome="size";break;
              default:outcome="codec";break;
            }
          } else {
            require(result && result<=payload.size(),"portfolio returned invalid payload size");
            payload.resize(result);
            require(store_prefix_frame(payload,member.size()),"portfolio frame differs from product contract");
            require(std::ranges::equal(decode_store_prefix(payload,base),member),"portfolio changed member bytes");
            bytes=result;outcome="encoded";
            incumbent=(std::min)(incumbent,static_cast<std::uint32_t>(bytes+kNativeGroupMemberHeaderBytes));
          }
        }
      }
    }
    require(!budget.used && budget.peak<=kStorePrefixEncoderMemoryCap,"portfolio retained or exceeded allocator grant");
    std::cout<<"prefix_trial pair="<<pair<<" level="<<level<<" clip="<<clip
        <<" outcome="<<outcome<<" encoded_bytes="<<bytes<<" peak_bytes="<<budget.peak
        <<" estimated_bytes="<<(ZSTD_isError(estimate)?0:estimate)
        <<" digest="<<(bytes?digest_text(payload):"none")<<" exact_decode="<<(bytes!=0)<<'\n';
  }
#else
  (void)member;(void)base;(void)pair;
#endif
  return incumbent;
}
void profile_prefix_baseline(const std::filesystem::path& path,bool portfolio) {
  require(store_zstd_available(),"prefix profile requires the pinned CPU codec");
  const native_fixture::NamedCorpusFixture corpus(path);
  std::map<std::string,Bytes> earlier;
  for(const auto& file:corpus.files())if(file.path.starts_with("prior/"))
    earlier.emplace(file.path,corpus.read(file));
  PrefixModel aligned,unrelated,strong_aligned,strong_unrelated,oracle_aligned,oracle_unrelated;
  StoreCodecEncoder independent({StoreCompressionMode::automatic,3,true});
  StoreCodecDecoder decoder;
  unsigned pair=0;
  const auto measure=[&](std::string_view role,std::string_view member_path,std::size_t extent_index,
      std::string_view base_path,std::span<const std::byte> member,std::span<const std::byte> base,PrefixModel& raw,PrefixModel& strong) {
    const bool exact=std::ranges::equal(member,base);
    const auto control=group_member_control(member,base);
    const auto payload=encode_store_prefix(member,base,kNativeExtentBytes-kNativeGroupMemberHeaderBytes);
    if(payload)require(std::ranges::equal(decode_store_prefix(*payload,base),member),"baseline prefix changed bytes");
    const auto member_bytes=payload?(std::min)(control,static_cast<std::uint32_t>(payload->size()+kNativeGroupMemberHeaderBytes)):control;
    const auto base_payload=strong_independent_payload(base,independent,decoder);
    const auto member_payload=strong_independent_payload(member,independent,decoder);
    auto& oracle=role=="aligned"?oracle_aligned:oracle_unrelated;
    const auto proposed=portfolio?prefix_portfolio(member,base,pair,member_bytes):member_bytes;
    if(exact){++raw.exact_duplicates;++strong.exact_duplicates;++oracle.exact_duplicates;}
    else {
      const auto representative=encode_native_group_member(base,base,kNativeGroupBaseBit+1,1);
      require(representative && std::ranges::equal(decode_native_group_member(*representative,base),base),
          "representative group frame changed its base");
      const auto rep=static_cast<std::uint32_t>(representative->size());
      raw.pairs.push_back(prefix_model_pair(kNativeExtentBytes,kNativeExtentBytes,rep,member_bytes));
      strong.pairs.push_back(prefix_model_pair(base_payload,member_payload,rep,member_bytes));
      if(portfolio)oracle.pairs.push_back(prefix_model_pair(base_payload,member_payload,rep,proposed));
    }
    std::cout<<"prefix_baseline pair="<<pair++<<" role="<<role<<" path="<<member_path<<" extent="<<extent_index
        <<" base_path="<<base_path<<" exact="<<exact<<" member_digest="<<digest_text(member)<<" base_digest="<<digest_text(base)
        <<" control_frame_bytes="<<control<<" prefix_payload_bytes="<<(payload?payload->size():0)
        <<" prefix_digest="<<(payload?digest_text(*payload):"none")<<" best_member_frame_bytes="<<member_bytes
        <<" independent_base_payload_bytes="<<base_payload<<" independent_member_payload_bytes="<<member_payload
        <<" exact_decode=1\n";
  };
  for(const auto& file:corpus.files())if(file.path.starts_with("current/")) {
    const auto prior_path="prior/"+file.path.substr(8);
    const auto found=earlier.find(prior_path);
    if(found==earlier.end())continue;
    const auto current=corpus.read(file);
    const auto extent_count=(std::min)(current.size(),found->second.size())/kNativeExtentBytes;
    for(std::size_t i=0;i<extent_count;++i) {
      const auto member=std::span(current).subspan(i*kNativeExtentBytes,kNativeExtentBytes);
      const auto base=std::span(found->second).subspan(i*kNativeExtentBytes,kNativeExtentBytes);
      measure("aligned",file.path,i,prior_path,member,base,aligned,strong_aligned);
      const auto other=std::ranges::find_if(earlier,[&](const auto& entry) {
        return entry.first!=prior_path && entry.second.size()>=kNativeExtentBytes;
      });
      if(other!=earlier.end())measure("unrelated",file.path,i,other->first,member,
          std::span(other->second).first(kNativeExtentBytes),unrelated,strong_unrelated);
      else {
        const auto control=native_fixture::data(kNativeExtentBytes,71019+pair);
        measure("unrelated",file.path,i,"fixed-noise",member,control,unrelated,strong_unrelated);
      }
    }
  }
  require(pair && aligned.pairs.size()+aligned.exact_duplicates==unrelated.pairs.size()+unrelated.exact_duplicates,
      "prefix profile did not pair the frozen full extents");
  price_prefix_model("raw","aligned",aligned);price_prefix_model("raw","unrelated",unrelated);
  price_prefix_model("strong","aligned",strong_aligned);price_prefix_model("strong","unrelated",strong_unrelated);
  if(portfolio){price_prefix_model("oracle","aligned",oracle_aligned);price_prefix_model("oracle","unrelated",oracle_unrelated);}
  std::cout<<"PASS prefix_baseline pairs="<<pair<<" exact_decode=1\n";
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
  if(!native_lz4_versions_supported(LZ4_VERSION_NUMBER,LZ4_versionNumber())){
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
  ColdTrialObservation observation;
  const auto no_gain=encoder.try_cold_encoding(source,source.size(),&observation);
  require(no_gain.evaluated==store_zstd_available() && !no_gain.smaller && !observation.winning,
      "cold trial did not distinguish a full output from unavailable encoding");
  require(observation.output_buffer_growths<=observation.preset_calls && observation.output_buffer_growths<=1 &&
      observation.peak_output_buffer_capacity<=source.size(),
      "no-gain cold presets did not reuse one output buffer");
  require(!encoder.try_cold_encoding({},0).evaluated,"invalid input advanced cold accounting");
  if(!store_zstd_available())return;
  const auto repeated_source=repeated(65536,16384);
  const auto smaller=encoder.try_cold_encoding(repeated_source,repeated_source.size(),&observation);
  StoreCodecDecoder decoder;
  require(smaller.evaluated && smaller.smaller &&
      decoder.decode(smaller.smaller->codec,smaller.smaller->payload,65536)==repeated_source,
      "successful cold trial did not complete with exact bytes");
  require(observation.winning && observation.preset_calls>0,"missing complete winning recipe");
  require(observation.output_buffer_growths && observation.output_buffer_growths<=3 &&
      observation.output_buffer_growths<=observation.preset_calls &&
      observation.peak_output_buffer_capacity<=2*repeated_source.size(),"winning cold output buffer bound");
  const auto recipe=*observation.winning;
  // Interleave a different record to exercise full context reset.
  (void)encoder.try_cold_encoding(source,source.size(),&observation);
  const auto replay=encoder.replay_cold_encoding(repeated_source,repeated_source.size(),recipe);
  require(replay && replay->codec==smaller.smaller->codec && replay->payload==smaller.smaller->payload &&
      replay->decoded_digest==smaller.smaller->decoded_digest,"exact winning recipe replay drift");
  for(unsigned i=0;i<5;++i) {
    auto bad=recipe;
    if(i==0)bad.codec=kStoreRaw;
    if(i==1)bad.level=0;
    if(i==2)bad.exclusive_limit=bad.stored;
    if(i==3)bad.stored=0;
    if(i==4)bad.encoded_digest[0]^=std::byte{1};
    require(!encoder.replay_cold_encoding(repeated_source,repeated_source.size(),bad),"invalid recipe admitted");
    const auto fallback=encoder.try_cold_encoding(repeated_source,repeated_source.size());
    require(fallback.evaluated && fallback.smaller && fallback.smaller->payload==smaller.smaller->payload,
        "ordinary search changed after refused recipe");
  }
  StoreCodecEncoder denied(StoreCompressionOptions{},1);
  require(!denied.replay_cold_encoding(repeated_source,repeated_source.size(),recipe),"denied recipe memory admitted");
  auto changed=repeated_source;changed[17]^=std::byte{1};
  require(!encoder.replay_cold_encoding(changed,changed.size(),recipe),"recipe accepted different decoded source");
  StoreCodecEncoder raw({StoreCompressionMode::raw,3,false});
  require(!raw.replay_cold_encoding(repeated_source,repeated_source.size(),recipe) &&
      !raw.try_cold_encoding(repeated_source,repeated_source.size(),&observation).evaluated && !observation.winning,
      "raw codec accepted a cold recipe");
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
  ColdTrialObservation observation;
  const auto result=encoder.try_cold_encoding(plain,plain.size(),&observation);
  require(control.smaller && result.evaluated && result.smaller &&
      result.smaller->codec==kStoreZstdBytePlanes &&
      result.smaller->payload.size()<control.smaller->payload.size(),"cold byte planes did not beat the ordinary trial");
  StoreCodecDecoder decoder;
  const auto logical=static_cast<std::uint32_t>(plain.size());
  const auto& payload=result.smaller->payload;
  require(observation.winning && observation.winning->codec==kStoreZstdBytePlanes,"missing byte-plane recipe");
  const auto replay=encoder.replay_cold_encoding(plain,plain.size(),*observation.winning);
  require(replay && replay->payload==payload && replay->decoded_digest==result.smaller->decoded_digest &&
      !normal.replay_cold_encoding(plain,plain.size(),*observation.winning),"byte-plane recipe or feature scope drift");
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
void lz4_safety_floor() {
  // Synthetic version numbers do not execute any old or mismatched library.
  constexpr std::array versions{-1,0,10904,11101,11199,11200,11201,11300};
  unsigned accepted=0,refused=0;
  for(std::size_t i=0;i<versions.size();++i)
    for(std::size_t j=0;j<versions.size();++j) {
      const auto allowed=i==j && i>=5;
      require(native_lz4_versions_supported(versions[i],versions[j])==allowed,
          "LZ4 header/runtime version-boundary classification");
      if(allowed)++accepted;else ++refused;
    }
  require(accepted==3 && refused==61,"LZ4 version matrix coverage");
  // The independent public block grammar oracle predates this supplier update.
  const Bytes block{std::byte{0x1b},std::byte{'A'},std::byte{1},std::byte{0},std::byte{0x50},
      std::byte{'A'},std::byte{'A'},std::byte{'A'},std::byte{'A'},std::byte{'A'}};
  const Bytes plain(21,std::byte{'A'});
  Bytes dictionary{std::byte{0},std::byte{0},std::byte{0},std::byte{0},
      std::byte{10},std::byte{0},std::byte{0},std::byte{0}};
  dictionary.insert(dictionary.end(),block.begin(),block.end());
  StoreCodecDecoder decoder;
  require(decoder.decode(kStoreRaw,plain,21)==plain,"LZ4 guard changed raw recovery");
  Bytes scratch(plain.size(),std::byte{0xa5});
#ifdef FLITZFS_TEST_HAS_LZ4
  require(native_lz4_versions_supported(LZ4_VERSION_NUMBER,LZ4_versionNumber()) &&
      store_lz4_available() && extent_codec_available(6) && gpu_lz4_cpu_verification_available(),
      "actual qualified LZ4 runtime unavailable");
  independent_lz4_record_oracle();
  decode_extent(6,0,dictionary,scratch);
  require(scratch==plain,"independent dictionary extent oracle");
  std::fill(scratch.begin(),scratch.end(),std::byte{0xa5});
  require(verify_gpu_lz4_candidate(plain,block,scratch)==GpuLz4Verification::verified && scratch==plain,
      "independent GPU candidate CPU verification");
  std::cout<<"PASS LZ4 runtime guard: 64 numeric controls, runtime="<<LZ4_versionNumber()
      <<", store/dictionary/verifier and raw recovery.\n";
#else
  const auto original=scratch;
  require(!store_lz4_available() && !extent_codec_available(6) && !gpu_lz4_cpu_verification_available(),
      "disabled LZ4 capability");
  independent_lz4_record_oracle();
  bool unsupported=false;
  try{decode_extent(6,0,dictionary,scratch);}
  catch(const ExtentCodecError& e){unsupported=e.code()==ExtentCodecErrorCode::unsupported_codec;}
  require(unsupported && scratch==original,"disabled dictionary changed output or refusal");
  require(verify_gpu_lz4_candidate(plain,block,scratch)==GpuLz4Verification::unavailable &&
      scratch==original,"disabled GPU verifier changed output or refusal");
  std::cout<<"PASS LZ4 runtime guard: 64 numeric controls, runtime=0, unavailable and raw recovery.\n";
#endif
}
void zstd_safety_floor() {
  // Synthetic numeric controls are not executions of old or mismatched
  // libraries. The real codec arm below uses only the qualified dependency.
  constexpr std::array versions{0U,10504U,10507U,10599U,10600U,10601U,10700U};
  unsigned accepted=0,refused=0;
  for(std::size_t i=0;i<versions.size();++i)
    for(std::size_t j=0;j<versions.size();++j) {
      const auto allowed=i==j && i>=4;
      require(native_zstd_versions_supported(versions[i],versions[j])==allowed,
          "Zstandard header/runtime version-boundary classification");
      if(allowed)++accepted;else ++refused;
    }
  require(accepted==3 && refused==46,"version matrix coverage");
  StoreCodecDecoder decoder;
  const auto raw=noise(32768);
  require(decoder.decode(kStoreRaw,raw,static_cast<std::uint32_t>(raw.size()))==raw,
      "raw recovery must not depend on Zstandard availability");
  auto member=raw;member[64]^=std::byte{0x3f};member[32766]^=std::byte{0x55};
#ifdef FLITZFS_TEST_HAS_ZSTD
  require(native_zstd_versions_supported(ZSTD_VERSION_NUMBER,ZSTD_versionNumber()) &&
      store_zstd_available() && store_zstd_version()==ZSTD_VERSION_NUMBER,
      "actual safe transactional Zstandard runtime unavailable");
  const auto prefixed=encode_store_prefix(member,raw,member.size());
  require(prefixed && store_prefix_frame(*prefixed,member.size()) &&
      decode_store_prefix(*prefixed,raw)==member,"actual qualified prefixed frame recovery");
  auto plain=repeated(8192,127);
  Bytes frame(ZSTD_compressBound(plain.size()));
  const auto actual=ZSTD_compress(frame.data(),frame.size(),plain.data(),plain.size(),3);
  require(!ZSTD_isError(actual) && actual<plain.size(),"independent safe Zstandard frame construction");
  frame.resize(actual);
  require(decoder.decode(kStoreZstd,frame,static_cast<std::uint32_t>(plain.size()))==plain,
      "actual independent safe Zstandard frame recovery");
  std::cout<<"PASS Zstandard runtime guard: 49 numeric controls, runtime="<<store_zstd_version()
      <<", qualified prefixed and independent frames, raw recovery.\n";
#else
  require(!store_zstd_available() && !store_zstd_version() && !store_match_sequences_available(),
      "disabled Zstandard availability");
  require(!encode_store_prefix(member,raw,member.size()) && !store_prefix_frame(member,member.size()),
      "disabled prefix candidate");
  rejects([&]{(void)decode_store_prefix(member,raw);},"disabled prefixed recovery accepted");
  rejects([&]{StoreCodecEncoder unavailable({StoreCompressionMode::automatic,6,true});},
      "disabled required transactional codec admitted");
  std::cout<<"PASS Zstandard runtime guard: 49 numeric controls, runtime=0, disabled codec refusals, raw recovery.\n";
#endif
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
#ifdef FLITZFS_TEST_HAS_ZSTD
    // Also protect the independent public-library oracles used by this test.
    if(!native_zstd_versions_supported(ZSTD_VERSION_NUMBER,ZSTD_versionNumber()))
      throw std::runtime_error("unsafe or mismatched Zstandard test runtime");
#endif
    if(argc==2 && std::string_view(argv[1])=="--lz4-safety-floor") {
      lz4_safety_floor();
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--zstd-safety-floor") {
      zstd_safety_floor();
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--pattern-scan-profile") {
      profile_pattern_scan();
      return 0;
    }
    if(argc==3 && (std::string_view(argv[1])=="--profile-prefix-baseline" ||
        std::string_view(argv[1])=="--profile-prefix-portfolio")) {
      profile_prefix_baseline(argv[2],std::string_view(argv[1])=="--profile-prefix-portfolio");
      return 0;
    }
    require(argc==1,"unknown store codec test option");
    independent_lz4_record_oracle();repeated_copy_guards();policies_and_patterns();pattern_probe_boundaries();
    malformed_and_budget();cold_trial_outcomes();cold_byte_planes();
    std::cout<<"PASS: "<<checks<<" native store compression checks; exact patterns, raw fallback, CPU frames and allocator caps.\n";return 0;
  }catch(const std::exception& e){std::cerr<<"store codec failure after "<<checks<<": "<<e.what()<<'\n';return 1;}
}
