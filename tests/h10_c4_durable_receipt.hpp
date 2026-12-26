#pragma once
// Original private engineering receipt model. Copyrightable new expression
// owned by Efstratios Mitridis is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt; prior material, standard algorithms,
// dependencies, interfaces, historical grants and combined products retain
// their applicable terms. No publication or commercial approval is asserted.
// No file, device, provider, process or user-path authority is acquired here.

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

namespace flitzfs::detail::c4 {
using Byte=std::uint8_t;
using Id=std::array<Byte,16>;
using Digest=std::array<Byte,32>;
using RecordBytes=std::array<Byte,4096>;
constexpr std::size_t body_bytes=4064;
constexpr std::uint64_t raw_cap=128ULL*1024*1024,logical_cap=64ULL*1024*1024;
constexpr std::uint64_t capacity_cap=2ULL*1024*1024*1024,read_cap=768ULL*1024*1024;
constexpr std::uint64_t raw_piece=65536,logical_piece=1024*1024,read_calls_cap=65536;
constexpr auto max_generation=std::numeric_limits<std::uint64_t>::max();
constexpr std::array<Byte,8> magic{'F','L','T','Z','H','C','4','1'};
constexpr std::string_view body_domain="FLTZ-H10-C4-RECEIPT-v1";
constexpr std::string_view link_domain="FLTZ-H10-C4-LINK-v1";
static_assert(body_bytes+32==4096&&1008+3056==body_bytes);

template<std::size_t N> constexpr bool nonzero(const std::array<Byte,N>& a)noexcept {
  for(auto b:a)if(b)return true;
  return false;
}
constexpr bool positive_time(std::uint64_t n)noexcept {
  return n&&n<=static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
}
constexpr bool power2(std::uint64_t n)noexcept{return n&&!(n&(n-1));}
constexpr std::uint64_t pieces(std::uint64_t extent,std::uint64_t unit)noexcept {
  return extent/unit+static_cast<std::uint64_t>(extent%unit!=0);
}
struct Identity {
  std::uint64_t volume=0;Id file{};
  bool operator==(const Identity&)const noexcept=default;
};
struct Anchor {
  Id journal{};
  Identity directory{},slot0{},slot1{},carrier{},parent{};
  std::uint64_t directory_created=0,slot0_created=0,slot1_created=0,carrier_created=0;
  bool operator==(const Anchor&)const noexcept=default;
};
constexpr bool anchor_admitted(const Anchor& a)noexcept {
  if(!nonzero(a.journal)||!positive_time(a.directory_created)||!positive_time(a.slot0_created)||
     !positive_time(a.slot1_created)||!positive_time(a.carrier_created))return false;
  const std::array<Identity,5> ids{a.directory,a.slot0,a.slot1,a.carrier,a.parent};
  for(std::size_t i=0;i<ids.size();++i){
    if(!ids[i].volume||!nonzero(ids[i].file)||ids[i].volume!=ids[0].volume)return false;
    for(std::size_t j=0;j<i;++j)if(ids[i]==ids[j])return false;
  }
  return true;
}
struct Seal {
  std::uint64_t written=0,changed=0,extent=0;
  std::uint32_t attributes=0,event_closes=0;
  bool parent_closed=false,backing_closed=false,flush_persists=false,isolated_range=false,
       isolated_tail=false,removable=false,sparse=false;
  std::uint64_t capacity=0,maximum_extent=0,allocation_unit=0;
  std::uint32_t logical_sector=0,atomicity=0,performance=0,effective_atomicity=0,
       alignment_flags=0,profile_failure_unit=0,contract_failure_unit=0;
  Id image{};
  std::uint64_t inode=0,sequence=0,generation=0,data_bytes=0;
  std::array<Byte,512> footer{};
  Digest raw{},logical{};
  std::uint64_t read_calls=0,read_bytes=0,raw_pieces=0,logical_pieces=0;
  bool operator==(const Seal&)const noexcept=default;
};
// Windows FILE_ATTRIBUTE_* numeric deny set from currently qualified dense
// fixed local C3 close contract, including overlapping EA/recall-on-open.
constexpr std::uint32_t forbidden_attributes=0x1U|0x10U|0x40U|0x200U|0x400U|0x800U|
    0x1000U|0x4000U|0x10000U|0x40000U|0x400000U;
constexpr bool seal_admitted(const Seal& s)noexcept {
  const auto small_unit=[](std::uint32_t n){return power2(n)&&n<=4096U;};
  return positive_time(s.written)&&positive_time(s.changed)&&s.extent&&s.extent<=raw_cap&&
      s.attributes&&!(s.attributes&forbidden_attributes)&&(s.event_closes==1||s.event_closes==2)&&
      s.parent_closed&&s.backing_closed&&s.flush_persists&&!s.isolated_range&&!s.isolated_tail&&
      !s.removable&&!s.sparse&&s.capacity&&s.capacity<=capacity_cap&&s.extent<=s.capacity&&
      s.maximum_extent>=s.capacity&&power2(s.allocation_unit)&&small_unit(s.logical_sector)&&
      small_unit(s.atomicity)&&s.performance&&small_unit(s.effective_atomicity)&&
      (s.alignment_flags&~3U)==0&&s.profile_failure_unit==4096&&s.contract_failure_unit==4096&&
      nonzero(s.image)&&s.inode&&s.sequence&&s.generation>1&&s.data_bytes>=4ULL*1024*1024&&
      s.data_bytes<=logical_cap&&s.data_bytes%512==0&&nonzero(s.footer)&&nonzero(s.raw)&&
      nonzero(s.logical)&&s.raw_pieces==pieces(s.extent,raw_piece)&&
      s.logical_pieces==pieces(s.data_bytes,logical_piece)+1&&s.read_calls>=s.raw_pieces&&
      s.read_calls<=read_calls_cap&&s.read_bytes>=s.extent&&s.read_bytes<=read_cap;
}
constexpr bool same_geometry(const Seal& a,const Seal& b)noexcept {
  return a.capacity==b.capacity&&a.maximum_extent==b.maximum_extent&&a.allocation_unit==b.allocation_unit&&
      a.logical_sector==b.logical_sector&&a.atomicity==b.atomicity&&a.performance==b.performance&&
      a.effective_atomicity==b.effective_atomicity&&a.alignment_flags==b.alignment_flags&&
      a.profile_failure_unit==b.profile_failure_unit&&a.contract_failure_unit==b.contract_failure_unit&&
      a.flush_persists==b.flush_persists&&a.isolated_range==b.isolated_range&&
      a.isolated_tail==b.isolated_tail&&a.removable==b.removable&&a.sparse==b.sparse&&
      a.image==b.image&&a.inode==b.inode&&a.data_bytes==b.data_bytes&&a.footer==b.footer;
}
constexpr bool observed_successor(const Seal& old,const Seal& now)noexcept {
  if(!seal_admitted(old)||!seal_admitted(now)||!same_geometry(old,now)||
      now.sequence<old.sequence||now.generation<old.generation)return false;
  const auto writes=now.sequence-old.sequence;
  if(writes>8192||writes>max_generation/2||now.generation-old.generation!=2*writes)return false;
  return writes||(old.extent==now.extent&&old.raw==now.raw&&old.logical==now.logical);
}
enum class Phase:std::uint32_t { bootstrap=0,clean=1,intent=2 };
struct Record {
  std::uint32_t slot=0;Phase phase=Phase::bootstrap;
  std::uint64_t journal_generation=0;
  Anchor anchor{};Digest previous{};Seal seal{};
  Byte root=0;Id attempt{};
  bool operator==(const Record&)const noexcept=default;
};
constexpr bool root_admitted(Byte root)noexcept{return root>='D'&&root<='Z';}
constexpr bool record_admitted(const Record& r)noexcept {
  if(!anchor_admitted(r.anchor))return false;
  if(r.phase==Phase::bootstrap)return r.slot==0&&!r.journal_generation&&!nonzero(r.previous)&&
      r.seal==Seal{}&&!r.root&&!nonzero(r.attempt);
  if(!seal_admitted(r.seal)||!r.journal_generation||!nonzero(r.previous))return false;
  if(r.phase==Phase::clean)return r.slot==1&&(r.journal_generation&1U)&&!r.root&&!nonzero(r.attempt);
  return r.phase==Phase::intent&&r.slot==0&&!(r.journal_generation&1U)&&
      root_admitted(r.root)&&nonzero(r.attempt);
}

// Fixed bounded SHA-256 integrity implementation, FIPS 180-4 sections
// 4.2.2, 5.1.1, 5.3.3, 6.2. No external cryptographic authority is inferred.
// Only two compile-time exact message roles are exposed; NUL domain separator.
namespace integrity {
constexpr std::array<std::uint32_t,64> constants{
  0x428a2f98U,0x71374491U,0xb5c0fbcfU,0xe9b5dba5U,0x3956c25bU,0x59f111f1U,0x923f82a4U,0xab1c5ed5U,
  0xd807aa98U,0x12835b01U,0x243185beU,0x550c7dc3U,0x72be5d74U,0x80deb1feU,0x9bdc06a7U,0xc19bf174U,
  0xe49b69c1U,0xefbe4786U,0x0fc19dc6U,0x240ca1ccU,0x2de92c6fU,0x4a7484aaU,0x5cb0a9dcU,0x76f988daU,
  0x983e5152U,0xa831c66dU,0xb00327c8U,0xbf597fc7U,0xc6e00bf3U,0xd5a79147U,0x06ca6351U,0x14292967U,
  0x27b70a85U,0x2e1b2138U,0x4d2c6dfcU,0x53380d13U,0x650a7354U,0x766a0abbU,0x81c2c92eU,0x92722c85U,
  0xa2bfe8a1U,0xa81a664bU,0xc24b8b70U,0xc76c51a3U,0xd192e819U,0xd6990624U,0xf40e3585U,0x106aa070U,
  0x19a4c116U,0x1e376c08U,0x2748774cU,0x34b0bcb5U,0x391c0cb3U,0x4ed8aa4aU,0x5b9cca4fU,0x682e6ff3U,
  0x748f82eeU,0x78a5636fU,0x84c87814U,0x8cc70208U,0x90befffaU,0xa4506cebU,0xbef9a3f7U,0xc67178f2U};
template<std::size_t Extent> Digest fixed(std::string_view domain,
      std::span<const Byte,Extent> bytes)noexcept {
  static_assert(Extent==body_bytes||Extent==4096);
  constexpr std::size_t scratch_bytes=4160;
  std::array<Byte,scratch_bytes> message{};
  if(domain!=body_domain&&domain!=link_domain)return {};
  if((Extent==body_bytes)!=(domain==body_domain))return {};
  const auto length=domain.size()+1+Extent;
  const auto padded=((length+9+63)/64)*64;
  if(padded>message.size())return {};
  for(std::size_t i=0;i<domain.size();++i)message[i]=static_cast<Byte>(domain[i]);
  std::copy(bytes.begin(),bytes.end(),message.begin()+static_cast<std::ptrdiff_t>(domain.size()+1));
  message[length]=0x80;
  const auto bits=static_cast<std::uint64_t>(length)*8;
  for(std::size_t i=0;i<8;++i)message[padded-1-i]=static_cast<Byte>(bits>>(8*i));
  std::array<std::uint32_t,8> sum{0x6a09e667U,0xbb67ae85U,0x3c6ef372U,0xa54ff53aU,
      0x510e527fU,0x9b05688cU,0x1f83d9abU,0x5be0cd19U};
  for(std::size_t base=0;base<padded;base+=64){
    std::array<std::uint32_t,64> word{};
    for(std::size_t j=0;j<16;++j){
      const auto at=base+j*4;
      for(std::size_t k=0;k<4;++k)word[j]=(word[j]<<8)|message[at+k];
    }
    for(std::size_t j=16;j<64;++j){
      const auto x=word[j-15],y=word[j-2];
      word[j]=word[j-16]+(std::rotr(x,7)^std::rotr(x,18)^(x>>3))+word[j-7]+
          (std::rotr(y,17)^std::rotr(y,19)^(y>>10));
    }
    auto work=sum;
    for(std::size_t j=0;j<64;++j){
      const auto a=work[0],b=work[1],c=work[2],e=work[4],f=work[5],g=work[6];
      const auto t=work[7]+(std::rotr(e,6)^std::rotr(e,11)^std::rotr(e,25))+
          ((e&f)^(~e&g))+constants[j]+word[j];
      const auto u=(std::rotr(a,2)^std::rotr(a,13)^std::rotr(a,22))+((a&b)^(a&c)^(b&c));
      work={t+u,a,b,c,work[3]+t,e,f,g};
    }
    for(std::size_t i=0;i<8;++i)sum[i]+=work[i];
  }
  Digest result{};
  for(std::size_t j=0;j<8;++j)for(std::size_t k=0;k<4;++k)
    result[j*4+k]=static_cast<Byte>(sum[j]>>(24-8*k));
  return result;
}
} // namespace integrity
inline Digest body_digest(const RecordBytes& p)noexcept {
  return integrity::fixed(body_domain,std::span<const Byte,4096>(p).first<body_bytes>());
}
inline Digest full_link(const RecordBytes& p)noexcept {
  return integrity::fixed(link_domain,std::span<const Byte,4096>(p));
}

namespace wire {
template<std::size_t At,std::size_t N> constexpr void put(RecordBytes& p,const std::array<Byte,N>& a)noexcept{
  static_assert(At+N<=4096);std::copy(a.begin(),a.end(),p.begin()+At);
}
template<std::size_t At,std::size_t N> constexpr std::array<Byte,N> get(const RecordBytes& p)noexcept{
  static_assert(At+N<=4096);std::array<Byte,N> a{};std::copy_n(p.begin()+At,N,a.begin());return a;
}
template<std::size_t At,std::size_t N> constexpr void le(RecordBytes& p,std::uint64_t n)noexcept{
  static_assert(N>=1&&N<=8&&At+N<=body_bytes);for(std::size_t i=0;i<N;++i)p[At+i]=static_cast<Byte>(n>>(8*i));
}
template<std::size_t At,std::size_t N> constexpr std::uint64_t le(const RecordBytes& p)noexcept{
  static_assert(N>=1&&N<=8&&At+N<=body_bytes);std::uint64_t n=0;
  for(std::size_t i=0;i<N;++i)n|=static_cast<std::uint64_t>(p[At+i])<<(8*i);
  return n;
}
template<std::size_t At> constexpr void id(RecordBytes& p,const Identity& v)noexcept{le<At,8>(p,v.volume);put<At+8>(p,v.file);}
template<std::size_t At> constexpr Identity id(const RecordBytes& p)noexcept{return {le<At,8>(p),get<At+8,16>(p)};}
} // namespace wire
inline std::optional<RecordBytes> encode(const Record& r)noexcept {
  if(!record_admitted(r))return {};
  RecordBytes p{};const auto& a=r.anchor;const auto& s=r.seal;using namespace wire;
  put<0>(p,magic);le<8,4>(p,1);le<12,4>(p,4096);le<16,4>(p,r.slot);
  le<20,4>(p,static_cast<std::uint32_t>(r.phase));le<24,8>(p,r.journal_generation);
  put<32>(p,a.journal);put<48>(p,r.previous);id<80>(p,a.directory);le<104,8>(p,a.directory_created);
  id<112>(p,a.slot0);le<136,8>(p,a.slot0_created);id<144>(p,a.slot1);le<168,8>(p,a.slot1_created);
  id<176>(p,a.carrier);id<200>(p,a.parent);le<224,8>(p,a.carrier_created);
  le<232,8>(p,s.written);le<240,8>(p,s.changed);le<248,8>(p,s.extent);
  le<256,4>(p,s.attributes);le<260,4>(p,s.event_closes);
  p[264]=s.parent_closed;p[265]=s.backing_closed;p[266]=s.flush_persists;p[267]=s.isolated_range;
  p[268]=s.isolated_tail;p[269]=s.removable;p[270]=s.sparse;
  le<272,8>(p,s.capacity);le<280,8>(p,s.maximum_extent);le<288,8>(p,s.allocation_unit);
  le<296,4>(p,s.logical_sector);le<300,4>(p,s.atomicity);le<304,4>(p,s.performance);
  le<308,4>(p,s.effective_atomicity);le<312,4>(p,s.alignment_flags);
  le<316,4>(p,s.profile_failure_unit);le<320,4>(p,s.contract_failure_unit);
  put<328>(p,s.image);le<344,8>(p,s.inode);le<352,8>(p,s.sequence);
  le<360,8>(p,s.generation);le<368,8>(p,s.data_bytes);put<376>(p,s.footer);
  put<888>(p,s.raw);put<920>(p,s.logical);le<952,8>(p,s.read_calls);le<960,8>(p,s.read_bytes);
  le<968,8>(p,s.raw_pieces);le<976,8>(p,s.logical_pieces);p[984]=r.root;put<992>(p,r.attempt);
  const auto digest=body_digest(p);if(!nonzero(digest))return {};
  put<body_bytes>(p,digest);return p;
}
inline std::optional<Record> decode(const RecordBytes& p)noexcept {
  using namespace wire;
  const auto digest=body_digest(p);
  if(!nonzero(digest)||digest!=get<body_bytes,32>(p)||get<0,8>(p)!=magic||
      le<8,4>(p)!=1||le<12,4>(p)!=4096||le<20,4>(p)>2)return {};
  Record r{};auto& a=r.anchor;auto& s=r.seal;
  r.slot=static_cast<std::uint32_t>(le<16,4>(p));r.phase=static_cast<Phase>(le<20,4>(p));
  r.journal_generation=le<24,8>(p);a.journal=get<32,16>(p);r.previous=get<48,32>(p);
  a.directory=id<80>(p);a.directory_created=le<104,8>(p);a.slot0=id<112>(p);a.slot0_created=le<136,8>(p);
  a.slot1=id<144>(p);a.slot1_created=le<168,8>(p);a.carrier=id<176>(p);a.parent=id<200>(p);
  a.carrier_created=le<224,8>(p);s.written=le<232,8>(p);s.changed=le<240,8>(p);s.extent=le<248,8>(p);
  s.attributes=static_cast<std::uint32_t>(le<256,4>(p));s.event_closes=static_cast<std::uint32_t>(le<260,4>(p));
  for(std::size_t i=264;i<=270;++i)if(p[i]>1)return {};
  s.parent_closed=p[264]!=0;s.backing_closed=p[265]!=0;s.flush_persists=p[266]!=0;
  s.isolated_range=p[267]!=0;s.isolated_tail=p[268]!=0;s.removable=p[269]!=0;s.sparse=p[270]!=0;
  s.capacity=le<272,8>(p);s.maximum_extent=le<280,8>(p);s.allocation_unit=le<288,8>(p);
  s.logical_sector=static_cast<std::uint32_t>(le<296,4>(p));s.atomicity=static_cast<std::uint32_t>(le<300,4>(p));
  s.performance=static_cast<std::uint32_t>(le<304,4>(p));s.effective_atomicity=static_cast<std::uint32_t>(le<308,4>(p));
  s.alignment_flags=static_cast<std::uint32_t>(le<312,4>(p));s.profile_failure_unit=static_cast<std::uint32_t>(le<316,4>(p));
  s.contract_failure_unit=static_cast<std::uint32_t>(le<320,4>(p));s.image=get<328,16>(p);
  s.inode=le<344,8>(p);s.sequence=le<352,8>(p);s.generation=le<360,8>(p);s.data_bytes=le<368,8>(p);
  s.footer=get<376,512>(p);s.raw=get<888,32>(p);s.logical=get<920,32>(p);
  s.read_calls=le<952,8>(p);s.read_bytes=le<960,8>(p);s.raw_pieces=le<968,8>(p);s.logical_pieces=le<976,8>(p);
  r.root=p[984];r.attempt=get<992,16>(p);
  // Complete canonical inverse rejects all reserved bytes and any alternate representation.
  const auto canonical=encode(r);if(!canonical||*canonical!=p)return {};
  return r;
}
enum class PairState { refused,clean_candidate,recovery_only };
class Pair final {
 public:
  Pair()noexcept=default;
  PairState state()const noexcept{return state_;}
  const std::optional<Record>& latest()const noexcept{return latest_;}
  const Digest& latest_link()const noexcept{return latest_link_;}
  const Id& preceding_attempt()const noexcept{return preceding_attempt_;}
 private:
  Pair(PairState state,const Record& latest,const Digest& link,const Id& prior={})noexcept:
      state_(state),latest_(latest),latest_link_(link),preceding_attempt_(prior){}
  friend Pair evaluate(const RecordBytes&,const RecordBytes&,const Anchor&)noexcept;
  PairState state_=PairState::refused;
  std::optional<Record> latest_{};
  Digest latest_link_{};
  Id preceding_attempt_{};
};
// No native authority: the caller separately holds exact objects and trusted
// immutable anchor, not one learned from these two unkeyed records.
inline Pair evaluate(const RecordBytes& slot0,const RecordBytes& slot1,const Anchor& trusted)noexcept {
  if(!anchor_admitted(trusted))return {};
  const auto a=decode(slot0),b=decode(slot1);
  if(!a||!b||a->slot!=0||b->slot!=1||a->anchor!=trusted||b->anchor!=trusted)return {};
  const auto& lo=a->journal_generation<b->journal_generation?*a:*b;
  const auto& hi=a->journal_generation<b->journal_generation?*b:*a;
  const auto& lo_bytes=lo.slot==0?slot0:slot1;const auto& hi_bytes=hi.slot==0?slot0:slot1;
  if(lo.journal_generation==max_generation||hi.journal_generation!=lo.journal_generation+1||
      hi.previous!=full_link(lo_bytes))return {};
  if(hi.phase==Phase::intent&&lo.phase==Phase::clean&&hi.seal==lo.seal)
    return {PairState::recovery_only,hi,full_link(hi_bytes)};
  if(hi.phase==Phase::clean&&(lo.phase==Phase::bootstrap||
       (lo.phase==Phase::intent&&observed_successor(lo.seal,hi.seal))))
    return {PairState::clean_candidate,hi,full_link(hi_bytes),lo.attempt};
  return {};
}
inline std::optional<Record> proposed_intent(const Pair& pair,Byte root,const Id& attempt)noexcept {
  if(pair.state()!=PairState::clean_candidate||!pair.latest()||!record_admitted(*pair.latest())||
      pair.latest()->phase!=Phase::clean||pair.latest()->journal_generation>max_generation-2||
      !nonzero(pair.latest_link())||!root_admitted(root)||!nonzero(attempt)||attempt==pair.preceding_attempt())return {};
  auto r=*pair.latest();r.slot=0;r.phase=Phase::intent;++r.journal_generation;
  r.previous=pair.latest_link();r.root=root;r.attempt=attempt;return r;
}
// Mathematical successor only. A recoverable on-disk intent alone is NEVER a
// native retirement receipt. The actual owner must separately prove it was
// this live admitted attempt and all native/provider/worker/cold obligations.
inline std::optional<Record> proposed_clean(const Pair& admitted_intent,const Seal& retired)noexcept {
  if(admitted_intent.state()!=PairState::recovery_only||!admitted_intent.latest()||
      !record_admitted(*admitted_intent.latest())||admitted_intent.latest()->phase!=Phase::intent||
      admitted_intent.latest()->journal_generation==max_generation||!nonzero(admitted_intent.latest_link())||
      !observed_successor(admitted_intent.latest()->seal,retired))return {};
  auto r=*admitted_intent.latest();r.slot=1;r.phase=Phase::clean;++r.journal_generation;
  r.previous=admitted_intent.latest_link();r.seal=retired;r.root=0;r.attempt={};return r;
}
enum class PublicationState { fresh,written,flushed,repeated,unknown };
// Pure one-shot receipt transition model. Booleans are synthetic observations,
// not OS acknowledgements. Actual native owner is future scope.
class Publication final {
 public:
  explicit Publication(const RecordBytes& expected)noexcept:expected_(expected){
    const auto r=decode(expected_);if(!r||r->phase==Phase::bootstrap)state_=PublicationState::unknown;
  }
  Publication(const Publication&)=delete;Publication& operator=(const Publication&)=delete;
  PublicationState state()const noexcept{return state_;}
  bool written(bool known,std::size_t extent)noexcept{
    if(state_!=PublicationState::fresh||!known||extent!=expected_.size())return fail();
    state_=PublicationState::written;return true;
  }
  bool flushed(bool known)noexcept{
    if(state_!=PublicationState::written||!known)return fail();
    state_=PublicationState::flushed;return true;
  }
  bool repeated(bool same_authority,const RecordBytes& actual)noexcept{
    if(state_!=PublicationState::flushed||!same_authority||actual!=expected_)return fail();
    state_=PublicationState::repeated;return true;
  }
  bool accepted()const noexcept{return state_==PublicationState::repeated;}
  void uncertain()noexcept{state_=PublicationState::unknown;}
 private:
  bool fail()noexcept{uncertain();return false;}
  const RecordBytes expected_;
  PublicationState state_=PublicationState::fresh;
};

} // namespace flitzfs::detail::c4
