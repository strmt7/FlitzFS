#pragma once
#include "native_fs_fixture.hpp"
#include "native_corpus_fixture.hpp"
#include "flitzfs/native_session.hpp"
#include "flitzfs/native_maintenance.hpp"
#include "../src/native_indexed_volume.hpp"
#include "../src/native_name_index.hpp"
#include "../src/native_group_codec.hpp"
#include "../src/store_codec.hpp"
#include <iostream>

namespace transform_shadow {
using namespace flitzfs;
using namespace native_fixture;

enum class Residual {none,subtract,xor_words};
inline void checked(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}

inline std::uint64_t word(std::span<const std::byte> bytes,std::size_t start,unsigned width) {
  std::uint64_t value=0;
  for(unsigned i=0;i<width;++i)value|=std::uint64_t(std::to_integer<unsigned>(bytes[start+i]))<<(8*i);
  return value;
}

struct Mode {unsigned width=0;Residual residual=Residual::none;bool bits=false;};

// Transform exact frame bytes without changing the checked prefix or tail.
// A bit stream uses complete groups of eight words; byte streams use
// complete words. The predictor is confined to the processed prefix.
inline Bytes apply(std::span<const std::byte> frame,std::size_t prefix,Mode mode,bool inverse) {
  if(!mode.width)return Bytes(frame.begin(),frame.end());
  const auto width=mode.width;
  checked(prefix<=frame.size() && (width==2 || width==4 || width==8),"invalid transform geometry");
  Bytes out(frame.begin(),frame.end());
  const auto source=frame.subspan(prefix);
  auto target=std::span(out).subspan(prefix);
  const auto groups=source.size()/(width*8U);
  const auto words=mode.bits?groups*8:source.size()/width;
  const auto mask=width==8?(std::numeric_limits<std::uint64_t>::max)():(1ULL<<(8*width))-1;
  if(mode.bits && !inverse)std::fill_n(target.begin(),words*width,std::byte{});
  std::uint64_t previous=0;
  for(std::size_t i=0;i<words;++i) {
    if(!inverse) {
      const auto value=word(source,i*width,width);
      const auto residual=mode.residual==Residual::subtract?(value-previous)&mask:
          mode.residual==Residual::xor_words?value^previous:value;
      if(mode.bits) {
        for(unsigned lane=0;lane<width*8;++lane)
          if(residual&(1ULL<<lane))target[lane*groups+i/8]|=static_cast<std::byte>(1U<<(i%8));
      }else for(unsigned lane=0;lane<width;++lane)
        target[lane*words+i]=static_cast<std::byte>((residual>>(8*lane))&255);
      previous=value;
    }else {
      std::uint64_t residual=0;
      if(mode.bits) {
        for(unsigned lane=0;lane<width*8;++lane)
          if((std::to_integer<unsigned>(source[lane*groups+i/8])>>(i%8))&1U)residual|=1ULL<<lane;
      }else for(unsigned lane=0;lane<width;++lane)
        residual|=std::uint64_t(std::to_integer<unsigned>(source[lane*words+i]))<<(8*lane);
      const auto value=mode.residual==Residual::subtract?(previous+residual)&mask:
          mode.residual==Residual::xor_words?previous^residual:residual;
      for(unsigned lane=0;lane<width;++lane)target[i*width+lane]=static_cast<std::byte>((value>>(8*lane))&255);
      previous=value;
    }
  }
  return out;
}
inline constexpr std::array<Mode,18> modes=[] {
  std::array<Mode,18> result{};
  std::size_t i=0;
  for(bool bits:{false,true})for(unsigned width:{2U,4U,8U})
    for(auto method:{Residual::none,Residual::subtract,Residual::xor_words})result[i++]={width,method,bits};
  return result;
}();
inline void inverse_controls() {
  for(auto mode:modes)
    for(auto size:{0U,1U,7U,8U,9U,15U,16U,17U,31U,32U,33U,63U,64U,65U,65535U,65536U}) {
      const auto frame=data(24+size,123+size);
      const auto encoded=apply(frame,24,mode,false);
      checked(apply(encoded,24,mode,true)==frame,"inverse/tail control differs");
    }
}
// Input: exact independently verified selected ordinary mirrored backing.
// Output: complete rebuilt-size shadows and exact per-record candidate charges;
// no proposed codec is persisted and no allocator authority is supplied.
inline void inspect(const std::shared_ptr<Ram>& backing,std::uint64_t maximum) {
  inverse_controls();
  const auto store=PagedObjectStoreSnapshot::open(backing,{maximum});
  const auto info=store.info();
  std::vector<StoreObjectInfo> records;
  std::uint64_t cursor=0;
  for(;;) {
    const auto page=store.list_page(cursor,64);
    if(page.empty())break;
    checked(page.size()<=info.objects-records.size(),"transform census exceeds inventory");
    for(const auto& row:page){checked(row.id>cursor,"transform census stalled");cursor=row.id;}
    records.insert(records.end(),page.begin(),page.end());
  }
  checked(records.size()==info.objects && store.rebuilt_size(records)==info.physical_end,
      "transform shadow does not bind actual selected image");
  auto existing=records,proposed=records;
  detail::StoreCodecEncoder current({StoreCompressionMode::automatic,3,true,true});
  detail::StoreCodecEncoder candidate({StoreCompressionMode::automatic,3,true,false});
  detail::StoreCodecDecoder decoder;
  constexpr auto domain_mask=~(detail::kNativeIndexedInodeLimit-1);
  std::uint64_t eligible=0,bases=0,ordinary=0,existing_wins=0,transform_wins=0,refused=0,trial_count=0;
  std::uint64_t original_charge=0,existing_charge=0,proposed_charge=0,local_trial_count=0,local_wins=0,bit_wins=0;
  auto byte_only=records,global=records;
  for(std::size_t i=0;i<records.size();++i) {
    const auto& row=records[i];
    if((row.id&domain_mask)!=detail::kNativeIndexedDataObject)continue;
    const auto frame=store.read(row.id,kNativeExtentBytes+detail::kIndexedExtentHeaderBytes);
    checked(frame.size()>=8,"selected transform record short");
    const std::string_view magic(reinterpret_cast<const char*>(frame.data()),8);
    const auto base=magic=="FLTXPA01",plain=magic=="FLTXPE01";
    if(!base && !plain) {
      if(magic=="FLTXPD01" || magic=="FLTXPD02") {
        checked(frame.size()>detail::kIndexedExtentHeaderBytes,"selected dependency frame short");
        const auto dependency=magic=="FLTXPD01"?detail::read_native_group_header(
            std::span(frame).subspan(detail::kIndexedExtentHeaderBytes),detail::NativeGroupMethod::prefixed_zstd).base_id:
            word(frame,24,8);
        std::cout<<"transform_dependency object="<<row.id<<" inode="<<word(frame,8,8)
            <<" block="<<word(frame,16,8)<<" base="<<dependency<<'\n';
      }
      continue;
    }
    const std::size_t prefix=base?8:detail::kIndexedExtentHeaderBytes;
    checked(frame.size()>=prefix,"transform record prefix short");
    ++eligible;bases+=base;ordinary+=plain;
    original_charge+=row.stored_payload_bytes;
    auto baseline=row.stored_payload_bytes;
    bool baseline_evaluated=true;
    if(baseline>16) {
      const auto trial=current.try_cold_encoding(frame,baseline);
      if(trial.smaller) {
        const auto& e=*trial.smaller;
        checked(decoder.decode(e.codec,e.payload,static_cast<std::uint32_t>(frame.size()),
            detail::store_codec_features(e.codec))==frame,"existing cold control changed bytes");
        if(trial.evaluated)baseline=static_cast<std::uint32_t>(e.payload.size());
      }
      baseline_evaluated=trial.evaluated;
      refused+=!trial.evaluated;
    }
    existing[i].stored_payload_bytes=baseline;existing_charge+=baseline;existing_wins+=baseline<row.stored_payload_bytes;
    std::uint32_t best=baseline,byte_best=baseline,bit_best=baseline,local_best=baseline;
    unsigned best_width=0,best_residual=0,best_bits=0,best_local=0;
    std::array<std::uint32_t,18> charges{};
    unsigned examined=0,local_trials=0,local_blocks=0;
    if(baseline_evaluated && baseline>20 && frame.size()-prefix>=8)for(auto mode:modes) {
      const auto transformed=apply(frame,prefix,mode,false);
      const auto trial=candidate.try_cold_encoding(transformed,baseline-4);
      ++trial_count;
      if(!trial.evaluated)++refused;
      if(trial.smaller) {
        const auto& e=*trial.smaller;
        checked(e.codec==detail::kStoreZstd,"new shadow used an unqualified outer codec");
        const auto decoded=decoder.decode(e.codec,e.payload,static_cast<std::uint32_t>(frame.size()));
        const auto restored=apply(decoded,prefix,mode,true);
        checked(restored==frame && detail::record_digest(restored)==detail::record_digest(frame),
            "candidate transformed payload differed");
        const auto charge=static_cast<std::uint32_t>(e.payload.size()+4);
        if(trial.evaluated) {
          charges[examined]=charge;
          auto& separate=mode.bits?bit_best:byte_best;separate=(std::min)(separate,charge);
          if(charge<best){best=charge;best_width=mode.width;best_residual=static_cast<unsigned>(mode.residual);best_bits=mode.bits;}
        }
      }
      ++examined;
    }
    // Local hints cost one byte per block. Only the actual whole compressed
    // transformed frame can win; independent block prices are nominations.
    constexpr std::size_t block_bytes=4096;
    if(baseline_evaluated && best>32 && frame.size()-prefix>block_bytes) {
      Bytes assembled=frame;
      std::vector<Mode> selected;
      bool complete=true;
      for(std::size_t at=prefix;at<frame.size();at+=block_bytes) {
        const auto length=(std::min)(block_bytes,frame.size()-at);
        const auto input=std::span(frame).subspan(at,length);
        if(length<=16){selected.push_back({});continue;}
        auto bound=length;
        auto plain=candidate.try_cold_encoding(input,bound);++local_trials;
        if(!plain.evaluated){complete=false;++refused;break;}
        if(plain.smaller)bound=plain.smaller->payload.size();
        Mode choice{};
        for(auto mode:modes) {
          if(bound<=16)break;
          const auto transformed=apply(input,0,mode,false);
          const auto trial=candidate.try_cold_encoding(transformed,bound);++local_trials;
          if(!trial.evaluated){complete=false;++refused;break;}
          if(trial.smaller){bound=trial.smaller->payload.size();choice=mode;}
        }
        if(!complete)break;
        selected.push_back(choice);
        const auto transformed=apply(input,0,choice,false);
        std::ranges::copy(transformed,assembled.begin()+static_cast<std::ptrdiff_t>(at));
        local_blocks+=choice.width!=0;
      }
      const auto overhead=4+selected.size();
      if(complete && best>overhead+16 && local_blocks) {
        const auto trial=candidate.try_cold_encoding(assembled,best-overhead);++local_trials;
        if(!trial.evaluated)++refused;
        if(trial.smaller && trial.evaluated) {
          const auto& e=*trial.smaller;
          checked(e.codec==detail::kStoreZstd,"local shadow used an unqualified outer codec");
          const auto decoded=decoder.decode(e.codec,e.payload,static_cast<std::uint32_t>(frame.size()));
          Bytes restored=decoded;
          for(std::size_t i=0;i<selected.size();++i) {
            const auto at=prefix+i*block_bytes,length=(std::min)(block_bytes,frame.size()-at);
            const auto part=apply(std::span(decoded).subspan(at,length),0,selected[i],true);
            std::ranges::copy(part,restored.begin()+static_cast<std::ptrdiff_t>(at));
          }
          checked(restored==frame && detail::record_digest(restored)==detail::record_digest(frame),"local transformed payload differed");
          local_best=static_cast<std::uint32_t>(e.payload.size()+overhead);
          if(local_best<best){best=local_best;best_local=1;best_width=best_residual=best_bits=0;}
        }
      }
    }
    local_trial_count+=local_trials;local_wins+=best_local;bit_wins+=best_bits;
    byte_only[i].stored_payload_bytes=byte_best;
    global[i].stored_payload_bytes=(std::min)(byte_best,bit_best);
    proposed[i].stored_payload_bytes=best;proposed_charge+=best;transform_wins+=best<baseline;
    std::cout<<"transform_trial object="<<row.id<<" base="<<base<<" logical="<<frame.size()
        <<" inode="<<(plain?word(frame,8,8):0)<<" block="<<(plain?word(frame,16,8):0)
        <<" original="<<row.stored_payload_bytes<<" existing="<<baseline<<" shadow="<<best
        <<" width="<<best_width<<" residual="<<best_residual<<" bits="<<best_bits<<" local="<<best_local
        <<" byte_best="<<byte_best<<" bit_best="<<bit_best<<" local_best="<<local_best
        <<" examined="<<examined<<" local_trials="<<local_trials<<" local_blocks="<<local_blocks
        <<" baseline_evaluated="<<baseline_evaluated;
    for(std::size_t j=0;j<charges.size();++j)std::cout<<" w"<<j<<'='<<charges[j];
    std::cout<<'\n';
  }
  checked(current.peak_bytes()<=detail::kStoreEncoderMemoryCap &&
      candidate.peak_bytes()<=detail::kStoreEncoderMemoryCap && decoder.peak_bytes()<=detail::kStoreDecoderMemoryCap,
      "transform shadow exceeded existing CPU codec limits");
  std::cout<<"transform_shadow image="<<info.physical_end<<" existing_image="<<store.rebuilt_size(existing)
      <<" byte_image="<<store.rebuilt_size(byte_only)<<" global_image="<<store.rebuilt_size(global)
      <<" shadow_image="<<store.rebuilt_size(proposed)<<" eligible="<<eligible<<" bases="<<bases<<" ordinary="<<ordinary
      <<" existing_wins="<<existing_wins<<" transform_wins="<<transform_wins<<" trials="<<trial_count
      <<" bit_wins="<<bit_wins<<" local_wins="<<local_wins<<" local_trials="<<local_trial_count<<" refused="<<refused
      <<" original_charge="<<original_charge<<" existing_charge="<<existing_charge<<" shadow_charge="<<proposed_charge
      <<" max_encoder="<<(std::max)(current.peak_bytes(),candidate.peak_bytes())
      <<" aggregate_encoder_peak_bound="<<current.peak_bytes()+candidate.peak_bytes()<<" max_decoder="<<decoder.peak_bytes()<<" exact=1\n";
}
namespace named {
constexpr std::uint64_t capacity=128ULL*1024*1024;
constexpr NativeImageStorage storage{NativeImageKind::indexed_paged,capacity};
constexpr StoreCompressionOptions codec{StoreCompressionMode::automatic,3,true,true};
inline auto ram(std::uint32_t unit) {
  auto result=std::make_shared<Ram>(Ram::FlushMode::written_ranges);
  result->capacity=capacity;result->failure_unit=unit;return result;
}
inline StoreIdentity id(unsigned n){auto result=identity();result[0]=static_cast<std::byte>(n);return result;}
inline void verify(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& snapshot) {
  snapshot.verify_all();
  for(const auto& f:corpus.files())
    transform_shadow::checked(snapshot.stat(f.path).logical_bytes==f.bytes &&
      snapshot.read(f.path,0,static_cast<std::uint32_t>(f.bytes))==corpus.read(f),"named transform selected bytes changed");
}
inline void inspect(const NamedCorpusFixture& corpus,const NativeFilesystemSnapshot& source,std::uint32_t unit,
    unsigned target_id,std::string_view arm) {
  auto target=ram(unit);
  (void)NativeFilesystemWriter::compact(source,target,id(target_id),codec);
  const auto snapshot=NativeFilesystemSnapshot::open_image(target,storage);
  verify(corpus,snapshot);
  const auto groups=snapshot.shared_base_info();
  std::cout<<"named_transform arm="<<arm<<" files="<<corpus.files().size()<<" logical="<<corpus.logical_bytes()
      <<" unit="<<unit<<" image="<<target->extent()<<" members="<<groups.members<<" bases="<<groups.bases<<'\n';
  for(const auto& f:corpus.files())
    std::cout<<"named_transform_file inode="<<snapshot.stat(f.path).inode<<" path="<<f.path<<'\n';
  transform_shadow::inspect(target,capacity);
  transform_shadow::checked(target->durable_matches_live(),"named transform diagnostic changed selected backing");
}

inline void profile(const std::filesystem::path& path,std::string_view unit) {
  checked(unit=="4096" || unit=="65536","named transform isolation unit");
  if(!store_zstd_available()) {std::cout<<"numeric_scale skipped=zstd_unavailable\n";return;}
  const auto bytes=unit=="4096"?4096U:65536U;
  const NamedCorpusFixture corpus(path);
  auto head=ram(bytes),backing=ram(bytes);
  std::optional<NativeFileSession> session;
  session.emplace(NativeFileSession::create_indexed_volume(head,id(90),backing,id(1),{capacity},codec,
    NativeDispositionPolicy::aggregate,{},NativeVolumePlacement::external,NativeIndexedDataLayout::inline_small_files,
    NativeVolumeHeadLayout::compact,PagedStoreBankLayout::compact));
  for(const auto& name:corpus.directories())session->create_entry(name,true);
  for(const auto& f:corpus.files()) {
    session->create_entry(f.path);
    auto handle=session->open(f.path,{true,true,false});
    checked(session->write(handle,0,corpus.read(f)).bytes==f.bytes,"named transform ingest length");
    session->cleanup(handle,false);session->close(handle);
  }
  session.reset();
  const auto prior=NativeFilesystemSnapshot::open_image(backing,storage);
  inspect(corpus,prior,bytes,2,"independent");
  session.emplace(NativeFileSession::resume_closed_indexed_volume(head,id(90),1,
    [&](const StoreIdentity& key)->std::shared_ptr<StoreByteIo>{return key==id(1)?backing:nullptr;},codec));
  NativeMaintenancePolicy policy;
  policy.ordinal_lane_nominations=true;
  policy.ordinal_lane_maximum_representatives=kOptimizationGroupRepresentatives;
  policy.ordinal_lane_defer_cross_window_publication=true;
  NativeMaintenanceProgress result;
  {
    NativeGroupMaintenance controller(*session,policy);
    NativeMaintenanceObservation observation{1,1000,16ULL<<30,12ULL<<30,32ULL<<30,24ULL<<30,1000,0,1000,true};
    for(unsigned i=0;i<12000;++i) {
      ++observation.sequence;observation.captured_ms+=1000;
      result=controller.advance(observation,observation.captured_ms);
      checked(result.phase!=NativeMaintenancePhase::failed,"named transform controller failed");
      if(result.phase==NativeMaintenancePhase::idle)break;
    }
  }
  checked(result.phase==NativeMaintenancePhase::idle && !result.ordinal_lane_retained_samples &&
    !result.ordinal_lane_retained_representatives,"named transform controller did not settle");
  session.reset();
  inspect(corpus,NativeFilesystemSnapshot::open_image(backing,storage),bytes,3,"grouped");
  verify(corpus,prior);
  std::cout<<"named_transform_complete retained_exact=1 selected_exact=1 published="<<result.published_groups<<'\n';
}
} // namespace named
} // namespace transform_shadow
