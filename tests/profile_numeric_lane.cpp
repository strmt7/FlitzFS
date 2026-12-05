#include "native_numeric_fixture.hpp"
#include "native_corpus_fixture.hpp"
#include "../src/native_group_codec.hpp"
#include "../src/native_indexed_volume.hpp"
#include "../src/store_codec.hpp"
#include <bit>
#include <cstring>
#include <iostream>
#include <optional>

namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
using namespace native_fixture;
void require(bool ok,const char* message) {if(!ok)throw std::runtime_error(message);}

// Shadow only. Each of six fixed aligned 16-bit lanes supplies four bands
// of 32 circular-difference signs. An exact match is a nomination, not proof.
using LaneKeys=std::array<std::uint32_t,24>;
std::uint16_t lane_word(std::span<const std::byte> bytes,std::size_t at) noexcept {
  return static_cast<std::uint16_t>(std::to_integer<unsigned>(bytes[at])|
      (std::to_integer<unsigned>(bytes[at+1])<<8));
}
LaneKeys ordinal_lanes(std::span<const std::byte> bytes) {
  require(bytes.size()==kNativeExtentBytes,"ordinal lane needs a complete extent");
  LaneKeys keys{};std::size_t next=0;
  for(const unsigned stride:{4U,8U})for(unsigned lane=0;lane<stride;lane+=2)for(unsigned band=0;band<4;++band) {
    std::uint64_t rng=0x9e3779b97f4a7c15ULL^(std::uint64_t(stride)<<32)^band;
    const auto sample=[&] {
      rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;
      return lane_word(bytes,(rng%(bytes.size()/stride))*stride+lane);
    };
    std::uint32_t bits=0,bins=0,near=0;
    for(unsigned i=0;i<32;++i) {
      const auto a=sample(),b=sample();
      bins|=1U<<(a>>12);bins|=1U<<(b>>12);
      const auto d=static_cast<std::uint16_t>(b-a);
      if(d<32768)bits|=1U<<i;
      if(d<256 || d>=65280 || (d>=32512 && d<33024))++near;
    }
    const auto ones=std::popcount(bits);
    if(ones>=8 && ones<=24 && std::popcount(bins)>=8 && near<=8)keys[next]=bits;
    ++next;
  }
  require(next==keys.size(),"ordinal lane geometry changed");
  return keys;
}
template<class Keys>unsigned match_count(const Keys& a,const Keys& b) {
  unsigned n=0;
  for(std::size_t i=0;i<a.size();++i)if(a[i] && a[i]==b[i])++n;
  return n;
}
unsigned matching_lane_pairs(const LaneKeys& a,const LaneKeys& b) noexcept {
  unsigned count=0;
  for(std::size_t lane=0;lane<a.size();lane+=4) {
    unsigned common=0;
    for(std::size_t band=0;band<4;++band)
      if(a[lane+band] && a[lane+band]==b[lane+band])++common;
    count+=common*(common?common-1:0)/2;
  }
  return count;
}
struct Sample {
  Bytes bytes;
  std::string family;
  std::string file;
  unsigned block=0;
};
std::array<Bytes,8> heldout_inputs(std::string_view cohort,bool related) {
  constexpr std::array<std::string_view,4> names{"stride8","crossed","degenerate","reordered"};
  const auto where=std::ranges::find(names,cohort);
  require(where!=names.end(),"unknown lane holdout");
  const auto kind=static_cast<unsigned>(where-names.begin());
  require(kind<2 || !related,"degenerate and reordered are negative-only controls");
  std::array<Bytes,8> inputs;
  for(unsigned i=0;i<inputs.size();++i)for(unsigned block=0;block<2;++block) {
    const auto seed=821873+kind*31991+block*113;
    auto bytes=data(kNativeExtentBytes,seed+((!related && kind!=3)?i*10181:0));
    const auto independent=data(kNativeExtentBytes,seed+77431+i*7013);
    for(std::size_t at=0;at<bytes.size();at+=8) {
      const auto row=at/8;
      if(kind==0 && related && i) {
        add_little_endian(std::span(bytes).subspan(at,2),i*11+(row+i)%7);
        add_little_endian(std::span(bytes).subspan(at+4,2),i*19+(5*row+i)%7);
      }else if(kind==1 && related && i) {
        add_little_endian(std::span(bytes).subspan(at,2),i*17+(row+i)%5);
        std::copy_n(independent.begin()+at+2,2,bytes.begin()+at+2);
      }else if(kind==2) {
        const auto value=static_cast<std::uint16_t>(row%64+i*3);
        bytes[at]=static_cast<std::byte>(value);
        bytes[at+1]=static_cast<std::byte>(value>>8);
        bytes[at+4]=bytes[at];bytes[at+5]=bytes[at+1];
      }else if(kind==3) {
        std::rotate(bytes.begin()+at,bytes.begin()+at+2*(i%4),bytes.begin()+at+8);
      }
    }
    if(kind==3)std::rotate(bytes.begin(),bytes.begin()+8*((i+1)*137),bytes.end());
    bytes.back()|=std::byte{0x80};
    inputs[i].insert(inputs[i].end(),bytes.begin(),bytes.end());
  }
  return inputs;
}
std::vector<Sample> synthetic(std::string_view cohort,bool related) {
  const bool training=cohort=="calibrated" || cohort=="sparse" || cohort=="quantized" || cohort=="mixed";
  auto inputs=training?numeric_collective_inputs(cohort,related):heldout_inputs(cohort,related);
  std::vector<Sample> samples;
  for(unsigned i=0;i<inputs.size();++i)for(unsigned b=0;b<2;++b) {
    const auto family=related?(cohort=="mixed"?i/4:0U):i;
    const auto extent=std::span(inputs[i]).subspan(b*kNativeExtentBytes,kNativeExtentBytes);
    samples.push_back({Bytes(extent.begin(),extent.end()),std::to_string(family),std::to_string(i),b});
  }
  return samples;
}
std::vector<Sample> named(const std::filesystem::path& path) {
  const NamedCorpusFixture corpus(path);
  std::vector<Sample> samples;
  for(const auto& file:corpus.files()) {
    const auto prefix=file.path.starts_with("prior/")?6U:file.path.starts_with("current/")?8U:0U;
    if(!prefix)continue;
    const auto bytes=corpus.read(file);
    for(unsigned block=0;block<bytes.size()/kNativeExtentBytes;++block) {
      const auto extent=std::span(bytes).subspan(block*kNativeExtentBytes,kNativeExtentBytes);
      samples.push_back({Bytes(extent.begin(),extent.end()),file.path.substr(prefix),file.path,block});
    }
  }
  require(samples.size()>=2 && samples.size()<=64,"named lane profile needs a bounded full-extent fixture");
  return samples;
}
struct Charge {std::uint32_t logical=0,stored=0;};
Bytes wrap(std::string_view magic,std::span<const std::byte> payload,std::uint64_t ordinal,unsigned block) {
  const auto prefix=magic=="FLTXPA01"?8U:static_cast<unsigned>(kIndexedExtentHeaderBytes);
  Bytes bytes(prefix+payload.size());
  std::memcpy(bytes.data(),magic.data(),8);
  if(prefix>8)for(unsigned i=0;i<8;++i) {
    bytes[8+i]=static_cast<std::byte>(ordinal>>(8*i));
    bytes[16+i]=static_cast<std::byte>(std::uint64_t(block)>>(8*i));
  }
  std::ranges::copy(payload,bytes.begin()+prefix);
  return bytes;
}
Charge strong(std::span<const std::byte> bytes,StoreCodecEncoder& encoder,StoreCodecDecoder& decoder) {
  auto selected=encoder.encode(bytes);
  if(const auto cold=encoder.try_cold_encoding(bytes,selected.payload.size());cold.smaller)selected=*cold.smaller;
  require(std::ranges::equal(decoder.decode(selected.codec,selected.payload,static_cast<std::uint32_t>(bytes.size()),
      store_codec_features(selected.codec)),bytes),"shadow record encoding changed bytes");
  return {static_cast<std::uint32_t>(bytes.size()),static_cast<std::uint32_t>(selected.payload.size())};
}
template<std::size_t N>std::uint64_t price(const PagedObjectStoreSnapshot& model,const std::array<Charge,N>& charges) {
  std::array<StoreObjectInfo,N> records{};
  for(std::size_t i=0;i<N;++i)records[i]={i+1,1,charges[i].logical,charges[i].stored};
  return model.rebuilt_size(records);
}
struct IndexRow {
  LaneKeys lanes{};
  NativeGroupDeltaSignatures modular{};
  std::array<std::uint64_t,kNativeGroupShiftFeatures> shifted{};
  std::array<Digest,8> positional{};
  Charge independent,base,representative;
};
void profile(std::string_view cohort,std::string_view relation,std::span<const Sample> samples) {
  require(store_zstd_available(),"lane shadow needs pinned CPU codec");
  auto model4=std::make_shared<Ram>(),model64=std::make_shared<Ram>();
  model4->failure_unit=4096;model64->failure_unit=65536;
  const StoreCompressionOptions raw{StoreCompressionMode::raw,1,false};
  auto writer4=PagedObjectStoreWriter::create_mirrored(model4,identity(),{kStoreMaxPhysicalBytes},raw,PagedStoreBankLayout::compact);
  auto writer64=PagedObjectStoreWriter::create_mirrored(model64,identity(),{kStoreMaxPhysicalBytes},raw,PagedStoreBankLayout::compact);
  const auto snapshot4=writer4.snapshot(),snapshot64=writer64.snapshot();
  StoreCodecEncoder encoder({StoreCompressionMode::automatic,3,true,true});
  StoreCodecDecoder decoder;
  std::vector<IndexRow> index(samples.size());
  std::cout<<"lane_shadow cohort="<<cohort<<" relation="<<relation<<" extents="<<samples.size()<<" grid=1\n";
  constexpr auto base_id=kNativeGroupBaseBit+1;
  for(std::size_t i=0;i<samples.size();++i) {
    const auto& sample=samples[i];auto& row=index[i];
    row.lanes=ordinal_lanes(sample.bytes);
    row.modular=native_group_delta_signatures(sample.bytes);
    row.shifted=native_group_shift_features(sample.bytes);
    for(std::size_t band=0;band<row.positional.size();++band)
      row.positional[band]=record_digest(std::span(sample.bytes).subspan(band*8192,8192));
    row.independent=strong(wrap("FLTXPE01",sample.bytes,i+1,sample.block),encoder,decoder);
    row.base=strong(wrap("FLTXPA01",sample.bytes,i+1,sample.block),encoder,decoder);
    const auto rep=encode_native_group_member(sample.bytes,sample.bytes,base_id,1);
    require(rep && decode_native_group_member(*rep,sample.bytes)==sample.bytes,"shadow representative changed bytes");
    row.representative=strong(wrap("FLTXPD01",*rep,i+1,sample.block),encoder,decoder);
    std::cout<<"lane_extent index="<<i<<" accepted="<<std::ranges::count_if(row.lanes,[](auto k){return k!=0;})
        <<" independent="<<row.independent.stored<<" base="<<row.base.stored<<" representative="<<row.representative.stored<<'\n';
  }
  const auto zero_band=record_digest(Bytes(8192));
  for(std::size_t a=0;a<samples.size();++a)for(std::size_t b=a+1;b<samples.size();++b) {
    const auto& x=index[a];const auto& y=index[b];const auto& base=samples[a];const auto& member=samples[b];
    const bool intended=base.family==member.family && base.block==member.block && base.file!=member.file;
    unsigned positional=0;
    for(std::size_t i=0;i<x.positional.size();++i)if(x.positional[i]!=zero_band && x.positional[i]==y.positional[i])++positional;
    const auto lanes=match_count(x.lanes,y.lanes),modular=match_count(x.modular,y.modular),shifted=match_count(x.shifted,y.shifted);
    const auto ordinary4=price(snapshot4,std::array{x.independent,y.independent});
    const auto ordinary64=price(snapshot64,std::array{x.independent,y.independent});
    std::int64_t saving4=0,saving64=0;std::uint32_t frame_bytes=0,stored=0;
    if(const auto delta=encode_native_group_delta(member.bytes,base.bytes,base_id,1,kNativeExtentBytes)) {
      require(decode_native_group_member(*delta,base.bytes,NativeGroupMethod::modular_delta)==member.bytes,
          "shadow numerical delta changed bytes");
      frame_bytes=static_cast<std::uint32_t>(delta->size());
      const auto charge=strong(wrap("FLTXPD01",*delta,b+1,member.block),encoder,decoder);stored=charge.stored;
      saving4=static_cast<std::int64_t>(ordinary4)-static_cast<std::int64_t>(price(snapshot4,std::array{x.base,x.representative,charge}));
      saving64=static_cast<std::int64_t>(ordinary64)-static_cast<std::int64_t>(price(snapshot64,std::array{x.base,x.representative,charge}));
    }
    std::cout<<"lane_pair a="<<a<<" b="<<b<<" intended="<<intended<<" modular="<<modular
        <<" shifted="<<shifted<<" positional="<<positional<<" lane="<<lanes
        <<" lane_pairs="<<matching_lane_pairs(x.lanes,y.lanes)<<" duplicate="<<(base.bytes==member.bytes)
        <<" delta_frame="<<frame_bytes
        <<" delta_stored="<<stored<<" independent4="<<ordinary4<<" independent64="<<ordinary64
        <<" saving4="<<saving4<<" saving64="<<saving64<<" exact="<<(frame_bytes!=0)<<'\n';
  }
  require(encoder.peak_bytes()<=kStoreEncoderMemoryCap && decoder.peak_bytes()<=kStoreDecoderMemoryCap,
      "lane shadow exceeded existing encoder or decoder grant");
  std::cout<<"PASS lane_shadow extents="<<samples.size()<<" pairs="<<samples.size()*(samples.size()-1)/2<<" exact=1\n";
}
void controls() {
  auto a=data(kNativeExtentBytes,91),b=a;
  for(std::size_t at=0;at<b.size();at+=4)add_little_endian(std::span(b).subspan(at,2),71+(at/4)%3);
  const auto x=ordinal_lanes(a),y=ordinal_lanes(b);
  require(match_count(x,y)>0,"small lane calibration produced no nomination");
  const auto zero=ordinal_lanes(Bytes(kNativeExtentBytes));
  require(std::ranges::none_of(zero,[](auto k){return k!=0;}),"degenerate zero lane admitted");
  require(match_count(x,ordinal_lanes(data(kNativeExtentBytes,93)))==0,"fixed unrelated control nominated");
  require(x==ordinal_lanes(a),"lane keys changed across repeated observation");
  std::cout<<"PASS lane ordinal controls\n";
}
} // namespace
int main(int argc,char** argv) {
  try {
    if(argc==1)controls();
    else if(argc==3) {
      const std::string_view cohort=argv[1],relation=argv[2];
      require(relation=="related" || relation=="unrelated","unknown lane relation");
      profile(cohort,relation,synthetic(cohort,relation=="related"));
    }else if(argc==4 && std::string_view(argv[1])=="--named")profile(argv[2],"named",named(argv[3]));
    else throw std::invalid_argument("unknown lane shadow option");
    return 0;
  }catch(const std::exception& e){std::cerr<<"lane shadow: "<<e.what()<<'\n';return 1;}
}
