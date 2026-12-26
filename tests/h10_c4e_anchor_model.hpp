#pragma once
// Private H10 C4e independent persisted anchor model. Only newly authored
// original expression owned by Efstratios Mitridis is designated under the
// existing Flitz-NC notice. Earlier C4/C4d models, adapted integrity work,
// standard algorithms, Windows interfaces, dependencies and historical rights
// retain their applicable terms. No combined-work or commercial claim.
//
// Pure candidate bytes: no filesystem, token, process, DPAPI, actual backing
// or provider authority. An independently supplied actual holder and locator
// are mandatory for a future native open. A matching CLEAN is a candidate,
// never automatic writable admission or a coherent rollback guarantee.
#include "h10_c4d_witness_model.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace flitzfs::detail::c4e {
namespace c=c4;namespace d=c4d;
using c::Byte;using c::Id;using c::Digest;using c::Identity;
using AnchorBytes=c::RecordBytes;
constexpr std::size_t anchor_bytes=4096,anchor_body=4064,protected_bytes=32768,
    outer_header=64,cipher_cap=protected_bytes-outer_header,path_units=255,path_slot=512;
using Protected=std::array<Byte,protected_bytes>;
constexpr std::array<Byte,8> anchor_magic{'F','L','T','Z','C','4','E','1'};
constexpr std::array<Byte,8> protected_magic{'F','L','T','Z','D','P','A','1'};
constexpr std::string_view anchor_domain="FLTZ-H10-C4E-ANCHOR-v1";
constexpr std::string_view entropy_domain="FLTZ-H10-C4E-ANCHOR-ENTROPY-v1";
constexpr std::size_t entropy_bytes=100;
static_assert(680+4*path_slot==2728&&2728+1336==anchor_body&&anchor_body+32==anchor_bytes);
static_assert(outer_header+cipher_cap==protected_bytes&&path_units*2<path_slot);

// Only these three bounded, fixed digest roles are exposed. SHA-256 follows
// the same standard arithmetic as the earlier C4 model, with the inherited
// FIPS round constants and a separate bounded block input projection. The
// opaque envelope digest and the two public domain digests are NOT MACs.
enum class HashRole { anchor,entropy,opaque_cipher };
inline Digest hash(HashRole role,std::span<const Byte> input)noexcept{
  std::string_view domain;
  switch(role){
    case HashRole::anchor:if(input.size()!=anchor_body)return {};domain=anchor_domain;break;
    case HashRole::entropy:if(input.size()!=entropy_bytes)return {};domain=entropy_domain;break;
    case HashRole::opaque_cipher:if(input.empty()||input.size()>cipher_cap)return {};break;
    default:return {};
  }
  const auto prefix=domain.empty()?std::size_t{0}:domain.size()+1;
  const auto length=prefix+input.size();
  const auto padded=((length+9+63)/64)*64;
  if(length>protected_bytes||padded>protected_bytes+64)return {};
  const auto bits=static_cast<std::uint64_t>(length)*8;
  const auto octet=[&](std::size_t at)noexcept->Byte{
    if(at<domain.size())return static_cast<Byte>(domain[at]);
    if(at<prefix)return 0;
    if(at<length)return input[at-prefix];
    if(at==length)return 0x80;
    if(at>=padded-8)return static_cast<Byte>(bits>>(8*(padded-1-at)));
    return 0;
  };
  std::array<std::uint32_t,8> state{0x6a09e667U,0xbb67ae85U,0x3c6ef372U,0xa54ff53aU,
      0x510e527fU,0x9b05688cU,0x1f83d9abU,0x5be0cd19U};
  for(std::size_t base=0;base<padded;base+=64){
    std::array<std::uint32_t,64> word{};
    for(std::size_t i=0;i<16;++i)
      for(std::size_t j=0;j<4;++j)word[i]=(word[i]<<8)|octet(base+i*4+j);
    for(std::size_t i=16;i<64;++i){
      const auto x=word[i-15],y=word[i-2];
      const auto s0=std::rotr(x,7)^std::rotr(x,18)^(x>>3);
      const auto s1=std::rotr(y,17)^std::rotr(y,19)^(y>>10);
      word[i]=word[i-16]+s0+word[i-7]+s1;
    }
    auto a=state[0],b=state[1],cc=state[2],dd=state[3],e=state[4],f=state[5],g=state[6],h=state[7];
    for(std::size_t i=0;i<64;++i){
      const auto s1=std::rotr(e,6)^std::rotr(e,11)^std::rotr(e,25);
      const auto t1=h+s1+((e&f)^((~e)&g))+c::integrity::constants[i]+word[i];
      const auto s0=std::rotr(a,2)^std::rotr(a,13)^std::rotr(a,22);
      const auto t2=s0+((a&b)^(a&cc)^(b&cc));
      h=g;g=f;f=e;e=dd+t1;dd=cc;cc=b;b=a;a=t1+t2;
    }
    const std::array round{a,b,cc,dd,e,f,g,h};
    for(std::size_t i=0;i<state.size();++i)state[i]+=round[i];
  }
  Digest result{};
  for(std::size_t i=0;i<state.size();++i)
    for(std::size_t j=0;j<4;++j)result[i*4+j]=static_cast<Byte>(state[i]>>(8*(3-j)));
  return result;
}
struct Path {
  std::uint16_t length=0;
  std::array<char16_t,path_units> units{};
  bool operator==(const Path&)const noexcept=default;
};
constexpr char16_t ascii_upper(char16_t ch)noexcept{
  return ch>=u'a'&&ch<=u'z'?static_cast<char16_t>(ch-(u'a'-u'A')):ch;
}
constexpr bool folded_equal(std::u16string_view a,std::u16string_view b)noexcept{
  if(a.size()!=b.size())return false;
  for(std::size_t i=0;i<a.size();++i)if(ascii_upper(a[i])!=ascii_upper(b[i]))return false;
  return true;
}
constexpr bool reserved_component(std::u16string_view component)noexcept{
  auto base=component.substr(0,component.find(u'.'));
  // Detect a reserved spelling conservatively; never alter admitted spelling.
  while(!base.empty()&&(base.back()==u' '||base.back()==u'.'))base.remove_suffix(1);
  if(folded_equal(base,u"CON")||folded_equal(base,u"PRN")||folded_equal(base,u"AUX")||
     folded_equal(base,u"NUL")||folded_equal(base,u"CONIN$")||folded_equal(base,u"CONOUT$"))return true;
  if(base.size()!=4||(!folded_equal(base.substr(0,3),u"COM")&&!folded_equal(base.substr(0,3),u"LPT")))return false;
  const auto last=base[3];
  return (last>=u'1'&&last<=u'9')||last==u'\u00b9'||last==u'\u00b2'||last==u'\u00b3';
}
constexpr bool component_admitted(std::u16string_view s)noexcept{
  if(s.empty()||s==u"."||s==u".."||s.back()==u' '||s.back()==u'.'||reserved_component(s))return false;
  for(std::size_t i=0;i<s.size();++i){
    const auto ch=s[i];
    if(ch<=0x1f||ch==0x7f||ch==u'<'||ch==u'>'||ch==u':'||ch==u'"'||
       ch==u'/'||ch==u'\\'||ch==u'|'||ch==u'?'||ch==u'*')return false;
    if(ch>=0xd800&&ch<=0xdbff){
      if(i+1==s.size()||s[i+1]<0xdc00||s[i+1]>0xdfff)return false;
      ++i;
    }else if(ch>=0xdc00&&ch<=0xdfff)return false;
  }
  return true;
}
constexpr bool path_admitted(const Path& p)noexcept{
  if(p.length<4||p.length>p.units.size())return false;
  for(std::size_t i=p.length;i<p.units.size();++i)if(p.units[i]!=0)return false;
  const std::u16string_view s(p.units.data(),p.length);
  if(s[0]<u'A'||s[0]>u'Z'||s[1]!=u':'||s[2]!=u'\\')return false;
  std::size_t parts=0,start=3;
  while(start<s.size()){
    const auto end=s.find(u'\\',start);
    const auto last=end==std::u16string_view::npos?s.size():end;
    if(++parts>32||!component_admitted(s.substr(start,last-start)))return false;
    if(last==s.size())return true;
    start=last+1;
  }
  return false;
}
inline std::optional<Path> make_path(std::u16string_view s)noexcept{
  if(s.size()>path_units)return {};
  Path p{};p.length=static_cast<std::uint16_t>(s.size());
  std::copy(s.begin(),s.end(),p.units.begin());
  return path_admitted(p)?std::optional<Path>{p}:std::nullopt;
}
constexpr std::u16string_view path_view(const Path& p)noexcept{
  return p.length<=p.units.size()?std::u16string_view(p.units.data(),p.length):std::u16string_view{};
}
constexpr std::u16string_view parent_view(const Path& p)noexcept{
  if(!path_admitted(p))return {};
  const auto s=path_view(p);const auto at=s.find_last_of(u'\\');
  return s.substr(0,at==2?3:at);
}
// Conservative ASCII component overlap for the pure model only. Native
// admission must additionally use ordinal ignore-case and actual held
// normalized names/complete ancestry/IDs; Unicode lexical equality is not
// file-object identity, and a spelling difference cannot establish separation.
constexpr bool lexical_overlap(std::u16string_view a,std::u16string_view b)noexcept{
  if(a.empty()||b.empty())return true;
  if(a.size()>b.size())std::swap(a,b);
  if(!folded_equal(a,b.substr(0,a.size())))return false;
  return a.size()==b.size()||a.back()==u'\\'||b[a.size()]==u'\\';
}
using Paths=std::array<Path,4>; // exact order: carrier, journal directory, external directory, anchor locator
constexpr bool paths_admitted(const Paths& p)noexcept{
  for(const auto& v:p)if(!path_admitted(v))return false;
  const auto carrier=path_view(p[0]),journal=path_view(p[1]),external=path_view(p[2]),anchor=path_view(p[3]);
  const auto cp=parent_view(p[0]),ap=parent_view(p[3]);
  return !lexical_overlap(carrier,journal)&&!lexical_overlap(carrier,external)&&
      !lexical_overlap(carrier,anchor)&&!lexical_overlap(external,cp)&&
      !lexical_overlap(external,journal)&&!lexical_overlap(ap,cp)&&
      !lexical_overlap(ap,journal)&&!lexical_overlap(ap,external);
}
struct Holder {
  Identity file{},parent{};
  std::uint64_t created=0,parent_created=0;
  Digest owner_scope{};
  bool operator==(const Holder&)const noexcept=default;
};
struct Expected {
  Holder holder{};Path carrier{},locator{};
  bool operator==(const Expected&)const noexcept=default;
};
struct Anchor {
  Id id{};Holder holder{};d::WitnessAuthority witness{};
  Digest initial_bootstrap{},initial_clean{};
  Paths paths{};
  bool operator==(const Anchor&)const noexcept=default;
};
constexpr bool holder_admitted(const Holder& h)noexcept{
  return h.file.volume&&h.file.volume==h.parent.volume&&c::nonzero(h.file.file)&&c::nonzero(h.parent.file)&&
      h.file!=h.parent&&c::positive_time(h.created)&&c::positive_time(h.parent_created)&&c::nonzero(h.owner_scope);
}
constexpr bool expected_admitted(const Expected& e)noexcept{
  return holder_admitted(e.holder)&&path_admitted(e.carrier)&&path_admitted(e.locator)&&
      !lexical_overlap(parent_view(e.carrier),parent_view(e.locator));
}
inline std::optional<AnchorBytes> bootstrap(const d::WitnessAuthority& witness)noexcept{
  c::Record first{};first.anchor=witness.carrier;return c::encode(first);
}
constexpr bool distinct_holder(const Anchor& a)noexcept{
  const auto& w=a.witness;const auto& carrier=w.carrier;
  const std::array prior{carrier.directory,carrier.slot0,carrier.slot1,carrier.carrier,carrier.parent,w.directory,w.slot0,w.slot1};
  for(const auto& id:prior)if(a.holder.file==id||a.holder.parent==id)return false;
  return true;
}
inline bool anchor_admitted(const Anchor& a)noexcept{
  if(!holder_admitted(a.holder)||!d::authority_admitted(a.witness)||!c::nonzero(a.id)||
     a.id==a.witness.authority||a.id==a.witness.carrier.journal||
     a.holder.owner_scope!=a.witness.owner_scope||!distinct_holder(a)||!paths_admitted(a.paths)||
     !c::nonzero(a.initial_bootstrap)||!c::nonzero(a.initial_clean)||a.initial_bootstrap==a.initial_clean)return false;
  const auto first=bootstrap(a.witness);
  return first&&c::full_link(*first)==a.initial_bootstrap;
}
constexpr bool expected_matches(const Anchor& a,const Expected& expected)noexcept{
  return expected_admitted(expected)&&a.holder==expected.holder&&
      a.paths[0]==expected.carrier&&a.paths[3]==expected.locator;
}
constexpr bool attempt_admitted(const Anchor& a,const Id& attempt)noexcept{
  return c::nonzero(attempt)&&attempt!=a.id&&attempt!=a.witness.authority&&attempt!=a.witness.carrier.journal;
}
inline Digest entropy(const Holder& holder)noexcept{
  if(!holder_admitted(holder))return {};
  std::array<Byte,entropy_bytes> bytes{};
  const auto le=[&](std::size_t at,std::size_t n,std::uint64_t v)noexcept{
    for(std::size_t i=0;i<n;++i)bytes[at+i]=static_cast<Byte>(v>>(8*i));
  };
  le(0,8,holder.file.volume);std::copy(holder.file.file.begin(),holder.file.file.end(),bytes.begin()+8);
  le(24,8,holder.parent.volume);std::copy(holder.parent.file.begin(),holder.parent.file.end(),bytes.begin()+32);
  le(48,8,holder.created);le(56,8,holder.parent_created);
  std::copy(holder.owner_scope.begin(),holder.owner_scope.end(),bytes.begin()+64);
  le(96,4,1);
  return hash(HashRole::entropy,bytes);
}
inline std::optional<AnchorBytes> encode(const Anchor& a)noexcept{
  if(!anchor_admitted(a))return {};
  const auto first=bootstrap(a.witness);const auto external=d::expected_header(a.witness,0);
  if(!first||!external)return {};
  AnchorBytes p{};using namespace c::wire;
  put<0>(p,anchor_magic);le<8,4>(p,1);le<12,4>(p,anchor_bytes);le<16,4>(p,1);
  put<24>(p,a.id);put<40>(p,a.holder.owner_scope);id<72>(p,a.holder.file);id<96>(p,a.holder.parent);
  le<120,8>(p,a.holder.created);le<128,8>(p,a.holder.parent_created);
  std::copy_n(first->begin(),232,p.begin()+144);
  std::copy_n(first->begin()+c::body_bytes,32,p.begin()+376);
  std::copy_n(external->begin(),192,p.begin()+408);
  put<600>(p,a.initial_bootstrap);put<632>(p,a.initial_clean);
  for(std::size_t i=0;i<a.paths.size();++i){
    const auto n=a.paths[i].length;
    // LE32 extent and explicit UTF16LE bytes; every unused byte remains zero.
    for(std::size_t j=0;j<4;++j)p[664+4*i+j]=static_cast<Byte>(static_cast<std::uint32_t>(n)>>(8*j));
    for(std::size_t j=0;j<n;++j){
      const auto u=static_cast<std::uint16_t>(a.paths[i].units[j]);
      p[680+path_slot*i+2*j]=static_cast<Byte>(u);
      p[681+path_slot*i+2*j]=static_cast<Byte>(u>>8);
    }
  }
  const auto digest=hash(HashRole::anchor,std::span<const Byte>(p).first(anchor_body));
  if(!c::nonzero(digest))return {};
  put<anchor_body>(p,digest);return p;
}
// This is the only public decode: exact independently supplied holder,
// owner context and selected carrier+anchor path are required. The parsed
// witness/record/path data are not an entitlement to open arbitrary objects.
inline std::optional<Anchor> decode_bound(const AnchorBytes& p,const Expected& expected)noexcept{
  using namespace c::wire;
  if(!expected_admitted(expected)||get<0,8>(p)!=anchor_magic||le<8,4>(p)!=1||
     le<12,4>(p)!=anchor_bytes||le<16,4>(p)!=1||
     hash(HashRole::anchor,std::span<const Byte>(p).first(anchor_body))!=get<anchor_body,32>(p))return {};
  Anchor a{};a.id=get<24,16>(p);a.holder.owner_scope=get<40,32>(p);
  a.holder.file=id<72>(p);a.holder.parent=id<96>(p);
  a.holder.created=le<120,8>(p);a.holder.parent_created=le<128,8>(p);
  if(a.holder!=expected.holder)return {};
  AnchorBytes first{},external{};
  std::copy_n(p.begin()+144,232,first.begin());
  std::copy_n(p.begin()+376,32,first.begin()+c::body_bytes);
  const auto decoded=c::decode(first);
  if(!decoded||decoded->phase!=c::Phase::bootstrap)return {};
  std::copy_n(p.begin()+408,192,external.begin());
  auto& w=a.witness;w.carrier=decoded->anchor;w.authority=get<24,16>(external);
  w.owner_scope=get<40,32>(external);
  w.directory=id<72>(external);w.slot0=id<96>(external);w.slot1=id<120>(external);
  w.directory_created=le<144,8>(external);w.slot0_created=le<152,8>(external);
  w.slot1_created=le<160,8>(external);w.carrier_parent_created=le<184,8>(external);
  const auto ext=d::expected_header(w,0);
  if(!ext||*ext!=external)return {};
  a.initial_bootstrap=get<600,32>(p);a.initial_clean=get<632,32>(p);
  for(std::size_t i=0;i<a.paths.size();++i){
    std::uint32_t n=0;
    for(std::size_t j=0;j<4;++j)n|=static_cast<std::uint32_t>(p[664+4*i+j])<<(8*j);
    if(!n||n>path_units)return {};
    auto& path=a.paths[i];path.length=static_cast<std::uint16_t>(n);
    for(std::size_t j=0;j<n;++j)path.units[j]=static_cast<char16_t>(
        static_cast<std::uint16_t>(p[680+path_slot*i+2*j])|
        (static_cast<std::uint16_t>(p[681+path_slot*i+2*j])<<8));
  }
  if(!expected_matches(a,expected))return {};
  const auto canonical=encode(a);
  return canonical&&*canonical==p?std::optional<Anchor>{a}:std::nullopt;
}
inline bool initial_pair_matches(const Anchor& a,const d::WitnessPair& external,
    const d::JournalPair& journal)noexcept{
  if(!anchor_admitted(a))return false;
  const auto first=bootstrap(a.witness);
  const auto current=d::inspect(a.witness,external,journal);
  return first&&journal[0]==*first&&current.disposition==d::Disposition::clean_candidate&&
      current.exact_generation==1&&c::full_link(journal[0])==a.initial_bootstrap&&
      c::full_link(journal[1])==a.initial_clean&&current.exact_latest_link==a.initial_clean;
}
inline d::Inspection inspect_bound(const AnchorBytes& bytes,const Expected& expected,
    const d::WitnessPair& external,const d::JournalPair& journal)noexcept{
  const auto a=decode_bound(bytes,expected);
  if(!a)return {};
  // Never pick the highest; a valid mismatch remains review only. For a
  // matched pair, corroborate the genesis evidence while it is still
  // actually retained; later rotations cannot prove the complete history.
  const auto current=d::inspect(a->witness,external,journal);
  if(current.disposition!=d::Disposition::clean_candidate&&
     current.disposition!=d::Disposition::recovery_only)return current;
  if(current.exact_generation==1)
    return initial_pair_matches(*a,external,journal)?current:d::Inspection{};
  const auto intent=c::decode(journal[0]);
  if(!intent||intent->phase!=c::Phase::intent||!attempt_admitted(*a,intent->attempt))return {};
  if(current.exact_generation==2&&c::full_link(journal[1])!=a->initial_clean)return {};
  if(current.exact_generation<=3&&intent->previous!=a->initial_clean)return {};
  return current; // even matching CLEAN is a candidate only
}
inline void put32(Protected& p,std::size_t at,std::uint32_t n)noexcept{
  for(std::size_t j=0;j<4;++j)p[at+j]=static_cast<Byte>(n>>(8*j));
}
inline std::uint32_t get32(const Protected& p,std::size_t at)noexcept{
  std::uint32_t n=0;for(std::size_t j=0;j<4;++j)n|=static_cast<std::uint32_t>(p[at+j])<<(8*j);return n;
}
inline std::optional<Protected> outer(std::span<const Byte> cipher)noexcept{
  if(cipher.empty()||cipher.size()>cipher_cap)return {};
  const auto digest=hash(HashRole::opaque_cipher,cipher);
  if(!c::nonzero(digest))return {};
  Protected p{};std::copy(protected_magic.begin(),protected_magic.end(),p.begin());
  put32(p,8,1);put32(p,12,static_cast<std::uint32_t>(protected_bytes));put32(p,16,1);
  put32(p,20,static_cast<std::uint32_t>(cipher.size()));
  std::copy(digest.begin(),digest.end(),p.begin()+24);std::copy(cipher.begin(),cipher.end(),p.begin()+outer_header);
  return p;
}
inline std::optional<std::size_t> outer_extent(const Protected& p)noexcept{
  if(!std::equal(protected_magic.begin(),protected_magic.end(),p.begin())||
     get32(p,8)!=1||get32(p,12)!=protected_bytes||get32(p,16)!=1)return {};
  const auto n=static_cast<std::size_t>(get32(p,20));
  if(!n||n>cipher_cap)return {};
  for(std::size_t i=56;i<outer_header;++i)if(p[i])return {};
  for(std::size_t i=outer_header+n;i<p.size();++i)if(p[i])return {};
  const auto digest=hash(HashRole::opaque_cipher,std::span<const Byte>(p).subspan(outer_header,n));
  if(!c::nonzero(digest)||!std::equal(digest.begin(),digest.end(),p.begin()+24))return {};
  return n; // opaque grammar only, never successful DPAPI or authentication
}

enum class InitialObservation { missing,creator_cold_only,pairs_closed_only,
    exact_creator_cold_and_both_initial_pairs_closed };
enum class CreationState { unknown,prepared,published,retired_closed };
// One model of new immutable anchor publication LAST. Both initial pairs are
// already separately known-closed. No disk-derived authority or retry.
// Current-process unknown after close remains UNKNOWN even if bytes happened
// to be complete and a fresh reader could parse a candidate.
class Creation final {
 public:
  Creation(const Anchor& a,const Expected& e,const d::WitnessPair& witness,
      const d::JournalPair& journal,InitialObservation observed)noexcept:expected_(e){
    if(observed!=InitialObservation::exact_creator_cold_and_both_initial_pairs_closed||
       !expected_matches(a,e)||!initial_pair_matches(a,witness,journal))return;
    const auto bytes=encode(a);if(!bytes)return;
    proposed_=*bytes;state_=CreationState::prepared;
  }
  Creation(const Creation&)=delete;Creation& operator=(const Creation&)=delete;
  Creation(Creation&&)=delete;Creation& operator=(Creation&&)=delete;
  CreationState state()const noexcept{return state_;}
  const AnchorBytes* proposed()const noexcept{return state_==CreationState::prepared?&proposed_:nullptr;}
  bool acknowledge_publication(d::PublicationObservation observed,const AnchorBytes& repeated,
      const Expected& same_holder)noexcept{
    if(state_!=CreationState::prepared||
       observed!=d::PublicationObservation::written_flushed_repeated_same_held||
       same_holder!=expected_||repeated!=proposed_||!decode_bound(repeated,expected_))return fail();
    state_=CreationState::published;return true;
  }
  bool acknowledge_close(d::CloseObservation observed)noexcept{
    if(state_!=CreationState::published||observed!=d::CloseObservation::known_all_owned)return fail();
    state_=CreationState::retired_closed;return true;
  }
 private:
  bool fail()noexcept{state_=CreationState::unknown;return false;}
  Expected expected_{};AnchorBytes proposed_{};CreationState state_=CreationState::unknown;
};
} // namespace flitzfs::detail::c4e
