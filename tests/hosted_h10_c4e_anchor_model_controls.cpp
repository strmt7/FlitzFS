// Private H10 C4e independent persisted anchor controls. Only newly
// authored owned expression is designated under the existing Flitz-NC
// notice; prior C4/C4d controls and standard algorithms retain their
// applicable terms. Pure authored bytes, no filesystem, token, DPAPI,
// provider, mount, device, user path, physical cut, or authority.
#include "h10_c4e_anchor_model.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

namespace c=flitzfs::detail::c4;
namespace d=flitzfs::detail::c4d;
namespace e=flitzfs::detail::c4e;
namespace {
[[noreturn]] void fail(const char* role){
  std::fprintf(stderr,"C4e HOLD %s\n",role);std::exit(1);
}
void required(bool condition,const char* role){if(!condition)fail(role);}
template<std::size_t N> std::array<c::Byte,N> pattern(unsigned first){
  std::array<c::Byte,N> result{};
  for(std::size_t i=0;i<N;++i)result[i]=static_cast<c::Byte>((first+i)&255U);
  return result;
}
c::Digest digest_text(std::string_view text){
  required(text.size()==64,"digest extent");c::Digest result{};
  const auto nibble=[](char code)->unsigned{
    if(code>='0'&&code<='9')return static_cast<unsigned>(code-'0');
    if(code>='a'&&code<='f')return static_cast<unsigned>(code-'a'+10);
    fail("digest digit");
  };
  for(std::size_t i=0;i<result.size();++i)
    result[i]=static_cast<c::Byte>((nibble(text[i*2])<<4)|nibble(text[i*2+1]));
  return result;
}
d::WitnessAuthority synthetic_witness(){
  d::WitnessAuthority a{};
  a.carrier.journal=pattern<16>(17);
  a.carrier.directory={7,pattern<16>(33)};a.carrier.slot0={7,pattern<16>(49)};
  a.carrier.slot1={7,pattern<16>(65)};a.carrier.carrier={7,pattern<16>(81)};
  a.carrier.parent={7,pattern<16>(97)};
  a.carrier.directory_created=1011;a.carrier.slot0_created=1012;
  a.carrier.slot1_created=1013;a.carrier.carrier_created=1014;
  a.authority=pattern<16>(161);a.owner_scope=pattern<32>(177);
  a.directory={11,pattern<16>(113)};a.slot0={11,pattern<16>(129)};a.slot1={11,pattern<16>(145)};
  a.directory_created=2011;a.slot0_created=2012;a.slot1_created=2013;a.carrier_parent_created=1015;
  return a;
}
c::Seal synthetic_seal(std::uint64_t total_writes,unsigned content,unsigned observation){
  c::Seal s{};s.written=500+content;s.changed=600+content;
  s.extent=131075+65536ULL*content;s.attributes=128;s.event_closes=2;
  s.parent_closed=s.backing_closed=s.flush_persists=true;
  s.capacity=16ULL*1024*1024;s.maximum_extent=64ULL*1024*1024;s.allocation_unit=4096;
  s.logical_sector=512;s.atomicity=s.performance=s.effective_atomicity=4096;s.alignment_flags=3;
  s.profile_failure_unit=s.contract_failure_unit=4096;s.image=pattern<16>(211);s.inode=31;
  s.sequence=9+total_writes;s.generation=23+2*total_writes;s.data_bytes=8ULL*1024*1024;
  s.footer=pattern<512>(239);s.raw=pattern<32>(13+content);s.logical=pattern<32>(51+content);
  s.read_calls=100+observation;s.read_bytes=s.extent+65536+observation;
  s.raw_pieces=c::pieces(s.extent,c::raw_piece);s.logical_pieces=9;
  return s;
}
e::Path path_value(std::u16string_view text){
  const auto result=e::make_path(text);
  required(result.has_value(),"fixture path");return *result;
}
c::RecordBytes record_bytes(const c::Record& value){
  const auto result=c::encode(value);required(result.has_value(),"record encode");return *result;
}
d::WitnessPair witness_bytes(const d::WitnessAuthority& a,const d::JournalPair& j){
  const auto result=d::encode_witness(a,j);required(result.has_value(),"witness encode");return *result;
}
e::AnchorBytes anchor_bytes(const e::Anchor& a){
  const auto result=e::encode(a);required(result.has_value(),"anchor encode");return *result;
}
struct Sample {
  d::WitnessAuthority witness=synthetic_witness();
  std::array<c::RecordBytes,6> records{};
  e::Anchor anchor{};
  e::Expected expected{};
  e::AnchorBytes encoded{};
  std::array<d::JournalPair,5> pairs{};
  std::array<d::WitnessPair,5> mirrors{};
  Sample(){
    c::Record first{};first.anchor=witness.carrier;records[0]=record_bytes(first);
    first.slot=1;first.phase=c::Phase::clean;first.journal_generation=1;
    first.previous=c::full_link(records[0]);first.seal=synthetic_seal(0,0,1);
    records[1]=record_bytes(first);
    constexpr std::array<c::Byte,2> roots{'R','U'};
    const std::array<c::Id,2> attempts{pattern<16>(7),pattern<16>(8)};
    const std::array<c::Seal,2> later{synthetic_seal(2,1,2),synthetic_seal(2,1,3)};
    for(std::size_t i=0;i<roots.size();++i){
      const auto prior=c::evaluate(records[i*2],records[i*2+1],witness.carrier);
      required(prior.state()==c::PairState::clean_candidate,"prior pair");
      const auto intent=c::proposed_intent(prior,roots[i],attempts[i]);
      required(intent.has_value(),"intent");records[i*2+2]=record_bytes(*intent);
      const auto active=c::evaluate(records[i*2+2],records[i*2+1],witness.carrier);
      required(active.state()==c::PairState::recovery_only,"intent pair");
      const auto clean=c::proposed_clean(active,later[i]);
      required(clean.has_value(),"clean");records[i*2+3]=record_bytes(*clean);
    }
    pairs={d::JournalPair{records[0],records[1]},d::JournalPair{records[2],records[1]},
        d::JournalPair{records[2],records[3]},d::JournalPair{records[4],records[3]},
        d::JournalPair{records[4],records[5]}};
    for(std::size_t i=0;i<pairs.size();++i)mirrors[i]=witness_bytes(witness,pairs[i]);
    anchor.id=pattern<16>(225);anchor.witness=witness;
    anchor.holder={c::Identity{19,pattern<16>(209)},c::Identity{19,pattern<16>(241)},
        3011,3012,witness.owner_scope};
    anchor.initial_bootstrap=c::full_link(records[0]);anchor.initial_clean=c::full_link(records[1]);
    anchor.paths={path_value(u"C:\\FlitzFixture\\carrier.flfc"),path_value(u"C:\\FlitzFixture\\journal"),
        path_value(u"D:\\FlitzWitness\\journal"),path_value(u"E:\\FlitzAnchor\\anchor.bin")};
    expected={anchor.holder,anchor.paths[0],anchor.paths[3]};
    encoded=anchor_bytes(anchor);
    required(e::decode_bound(encoded,expected)==std::optional<e::Anchor>{anchor},"anchor roundtrip");
  }
};
e::Protected protected_fixture(){
  const auto opaque=pattern<73>(5);
  const auto result=e::outer(opaque);
  required(result.has_value(),"outer encode");return *result;
}

std::size_t golden(const Sample& q,const e::Protected& outer){
  const auto ext=d::expected_header(q.witness,0);
  required(ext.has_value(),"header fixture");
  required(c::body_digest(q.records[0])==digest_text("1462873211b082d28713c3719e20c85a9e5653a80a987f151236dc9eccac0e1e"),"bootstrap digest");
  required(q.anchor.initial_bootstrap==digest_text("544194518e14026b5fdbc1752315c320b20e8ebb21ace1a565c4608c9850e805"),"bootstrap link");
  required(q.anchor.initial_clean==digest_text("2f77ffacc7d432a57350d25e54042dfcc5dd1f29ef5ce985c7731b5b136d6d0b"),"initial clean link");
  required(e::hash(e::HashRole::opaque_cipher,std::span<const c::Byte>(*ext).first(192))==
      digest_text("7634757e80056c7f30fe4dc282f869c50c22b9a85888b5377e6b1f7a5a12a58e"),"external header hash");
  required(c::wire::get<4064,32>(q.encoded)==digest_text("ea0b8c81aa1048b97465923116106764270fa1e3086d7f050f2b1ddbf6e13404"),"anchor digest");
  required(e::hash(e::HashRole::opaque_cipher,q.encoded)==digest_text("1820448ab47f2efa3686307a61596cb354cbf59cfeda3a71aa618897a8ff853f"),"anchor complete hash");
  required(e::entropy(q.anchor.holder)==digest_text("dfe29266d62685849d4e84e5701a258790a844cfff5303fe51ca9d676e515281"),"entropy hash");
  constexpr std::array<std::uint16_t,4> lengths{28,23,23,25};
  e::AnchorBytes independent{};
  const auto le=[&](std::size_t at,std::size_t n,std::uint64_t value){
    for(std::size_t i=0;i<n;++i)independent[at+i]=static_cast<c::Byte>(value>>(i*8));
  };
  const auto put=[&](std::size_t at,const auto& bytes){
    std::copy(bytes.begin(),bytes.end(),independent.begin()+static_cast<std::ptrdiff_t>(at));
  };
  const auto identity=[&](std::size_t at,const c::Identity& id){
    le(at,8,id.volume);put(at+8,id.file);
  };
  constexpr std::array<c::Byte,8> signature{'F','L','T','Z','C','4','E','1'};
  put(0,signature);le(8,4,1);le(12,4,4096);le(16,4,1);put(24,q.anchor.id);put(40,q.anchor.holder.owner_scope);
  identity(72,q.anchor.holder.file);identity(96,q.anchor.holder.parent);
  le(120,8,3011);le(128,8,3012);
  std::copy_n(q.records[0].begin(),232,independent.begin()+144);
  std::copy_n(q.records[0].begin()+4064,32,independent.begin()+376);
  std::copy_n(ext->begin(),192,independent.begin()+408);
  put(600,q.anchor.initial_bootstrap);put(632,q.anchor.initial_clean);
  for(std::size_t index=0;index<4;++index){
    required(q.anchor.paths[index].length==lengths[index],"path KAT extent");
    le(664+4*index,4,lengths[index]);
    for(std::size_t at=0;at<lengths[index];++at)
      le(680+512*index+2*at,2,static_cast<std::uint16_t>(q.anchor.paths[index].units[at]));
  }
  put(4064,digest_text("ea0b8c81aa1048b97465923116106764270fa1e3086d7f050f2b1ddbf6e13404"));
  required(independent==q.encoded,"independent anchor bytes");
  e::Protected other{};
  constexpr std::array<c::Byte,8> outer_signature{'F','L','T','Z','D','P','A','1'};
  std::copy(outer_signature.begin(),outer_signature.end(),other.begin());
  other[8]=1;other[13]=128;other[16]=1;other[20]=73;
  const auto hash=digest_text("1b5651371b2bd7f1926bcb85636ed758ffba7b9e424bf9852db5c1d78c34adb3");
  std::copy(hash.begin(),hash.end(),other.begin()+24);
  const auto opaque=pattern<73>(5);
  std::copy(opaque.begin(),opaque.end(),other.begin()+64);
  required(outer==other&&e::outer_extent(outer)==std::optional<std::size_t>{73},"independent outer bytes");
  return 9;
}

std::size_t paths(){
  std::size_t count=0;
  auto admitted=[&](std::u16string_view s){
    const auto value=e::make_path(s);
    required(value&&e::path_view(*value)==s,"positive path");++count;
  };
  auto refused=[&](std::u16string_view s){
    required(!e::make_path(s),"malformed path");++count;
  };
  for(auto s:{u"C:\\a",u"Z:\\foo\\bar.long",u"C:\\\u03b1\\\U0001f600",u"E:\\a..b",
      u"F:\\COM0",u"G:\\COM10.txt",u"H:\\LPT0",u"I:\\NULish",u"J:\\.a",u"K:\\ a"})
    admitted(s);
  for(auto s:{u"",u"C:",u"C:\\",u"c:\\a",u"1:\\a",u"C:/a",u"C:\\\\a",u"C:\\a\\",
      u"C:\\a\\\\b",u"C:\\.",u"C:\\..",u"C:\\a\\..\\b",u"C:\\a.",u"C:\\a ",
      u"C:\\a\\b.",u"C:\\a\\b ",u"C:\\a:b",u"\\\\server\\share\\a",
      u"\\\\?\\C:\\a",u"\\\\.\\C:\\a",u"\\??\\C:\\a",u"C:relative",
      u"C:\\CON .txt",u"C:\\nul...txt",u"C:\\a\\lpt9.doc"})
    refused(s);
  const std::array<std::u16string_view,6> singleton{u"CON",u"PRN",u"AUX",u"NUL",u"CONIN$",u"CONOUT$"};
  auto reserved=[&](std::u16string_view base){
    std::u16string name=u"C:\\";name+=base;refused(name);
    name+=u".txt";refused(name);
    for(auto& ch:name)if(ch>=u'A'&&ch<=u'Z')ch=static_cast<char16_t>(ch+(u'a'-u'A'));
    name[0]=u'C';refused(name);
  };
  for(auto base:singleton)reserved(base);
  for(auto root:{u"COM",u"LPT"}){
    for(auto digit:u"123456789\u00b9\u00b2\u00b3"){
      if(digit==0)continue;
      std::u16string name=root;name.push_back(digit);reserved(name);
    }
  }
  for(const auto ch:std::array<char16_t,12>{0,1,31,127,u'<',u'>',u':',u'"',u'/',u'|',u'?',u'*'}){
    std::u16string s=u"C:\\a";s.push_back(ch);s+=u"b";refused(s);
  }
  for(auto ch:{static_cast<char16_t>(0xd800),static_cast<char16_t>(0xdbff),
      static_cast<char16_t>(0xdc00),static_cast<char16_t>(0xdfff)}){
    std::u16string s=u"C:\\a";s.push_back(ch);refused(s);
    s+=u"b";refused(s);
  }
  std::u16string longest=u"C:\\";longest.append(252,u'a');admitted(longest);
  longest.push_back(u'a');refused(longest);
  std::u16string multi=u"C:\\a";
  for(std::size_t i=1;i<32;++i)multi+=u"\\a";
  admitted(multi);multi+=u"\\a";refused(multi);
  required(e::lexical_overlap(u"C:\\A",u"C:\\a\\child")&&
      e::lexical_overlap(u"C:\\a\\child",u"C:\\A")&&
      !e::lexical_overlap(u"C:\\abc",u"C:\\ab"),"component-boundary overlap");
  count+=3;
  return count;
}

void reseal(e::AnchorBytes& bytes){
  const auto digest=e::hash(e::HashRole::anchor,std::span<const c::Byte>(bytes).first(4064));
  c::wire::put<4064>(bytes,digest);
}
std::size_t anchor_bytes_refusals(const Sample& q){
  std::size_t count=0;
  for(std::size_t i=0;i<q.encoded.size();++i){
    auto bad=q.encoded;bad[i]^=c::Byte{1};
    required(!e::decode_bound(bad,q.expected),"single byte accepted");++count;
  }
  // Strongly recomputed checksum is not a MAC. Only actual malformed fields,
  // canonical geometry or independently expected mismatches are rejected here.
  const std::array<std::size_t,33> bad_offsets{0,8,12,16,20,23,40,72,80,96,104,120,128,136,143,
      144,152,168,184,375,376,408,416,420,424,428,448,576,667,2728,4063,736,1190};
  for(auto at:bad_offsets){
    auto bad=q.encoded;bad[at]^=c::Byte{1};reseal(bad);
    required(!e::decode_bound(bad,q.expected),"resealed malformed field");++count;
  }
  for(std::size_t which=0;which<4;++which){
    auto bad=q.encoded;
    std::fill_n(bad.begin()+static_cast<std::ptrdiff_t>(664+4*which),4,c::Byte{0});
    reseal(bad);required(!e::decode_bound(bad,q.expected),"zero path length");++count;
  }
  return count;
}
std::size_t authority_refusals(const Sample& q){
  std::size_t count=0;
  auto bad_expected=[&](auto change){
    auto expected=q.expected;change(expected);
    required(!e::decode_bound(q.encoded,expected)&&
        e::inspect_bound(q.encoded,expected,q.mirrors[0],q.pairs[0])==d::Inspection{},"wrong Expected");
    ++count;
  };
  bad_expected([](auto& v){v.holder.file.volume=0;});
  bad_expected([](auto& v){v.holder.file.file[0]^=1;});
  bad_expected([](auto& v){v.holder.parent.file[0]^=1;});
  bad_expected([](auto& v){v.holder.created+=1;});
  bad_expected([](auto& v){v.holder.parent_created+=1;});
  bad_expected([](auto& v){v.holder.owner_scope[0]^=1;});
  bad_expected([](auto& v){v.carrier=path_value(u"C:\\FlitzFixture\\other.flfc");});
  bad_expected([](auto& v){v.locator=path_value(u"E:\\FlitzAnchor\\other.bin");});
  bad_expected([](auto& v){v.holder.file=v.holder.parent;});
  bad_expected([](auto& v){v.holder.owner_scope={};});
  auto bad_anchor=[&](auto change){
    auto anchor=q.anchor;change(anchor);
    required(!e::encode(anchor),"wrong Anchor");++count;
  };
  bad_anchor([](auto& v){v.id={};});
  bad_anchor([](auto& v){v.id=v.witness.authority;});
  bad_anchor([](auto& v){v.id=v.witness.carrier.journal;});
  bad_anchor([](auto& v){v.holder.owner_scope[0]^=1;});
  bad_anchor([](auto& v){v.holder.created=0;});
  bad_anchor([](auto& v){v.holder.parent_created=0;});
  bad_anchor([](auto& v){v.holder.file.volume=v.holder.parent.volume+1;});
  bad_anchor([](auto& v){v.initial_bootstrap[0]^=1;});
  bad_anchor([](auto& v){v.initial_clean={};});
  bad_anchor([](auto& v){v.initial_clean=v.initial_bootstrap;});
  const auto& w=q.witness;const auto& a=w.carrier;
  const std::array prior{a.directory,a.slot0,a.slot1,a.carrier,a.parent,w.directory,w.slot0,w.slot1};
  for(auto id:prior){
    bad_anchor([&](auto& v){v.holder.file=id;v.holder.parent.volume=id.volume;});
    bad_anchor([&](auto& v){v.holder.parent=id;v.holder.file.volume=id.volume;});
  }
  bad_anchor([](auto& v){v.holder.parent=v.holder.file;});
  bad_anchor([](auto& v){v.paths[0].units[v.paths[0].length]=u'x';});
  bad_anchor([](auto& v){v.paths[1]=v.paths[0];});
  bad_anchor([](auto& v){v.paths[2]=v.paths[1];});
  bad_anchor([](auto& v){v.paths[2]=path_value(u"C:\\FlitzFixture\\x");});
  bad_anchor([](auto& v){v.paths[3]=path_value(u"C:\\FlitzFixture\\anchor.bin");});
  bad_anchor([](auto& v){v.paths[3]=path_value(u"D:\\FlitzWitness\\journal\\anchor.bin");});
  bad_anchor([](auto& v){v.paths[3].units[0]=u'e';});
  return count;
}

std::size_t inspections(const Sample& q){
  std::size_t count=0;
  for(std::size_t i=0;i<q.pairs.size();++i){
    for(std::size_t j=0;j<q.mirrors.size();++j){
      const auto got=e::inspect_bound(q.encoded,q.expected,q.mirrors[j],q.pairs[i]);
      const auto expected=i==j?d::Inspection{
          i%2==0?d::Disposition::clean_candidate:d::Disposition::recovery_only,
          static_cast<std::uint64_t>(i+1),c::full_link(q.records[i+1])}:
          d::Inspection{d::Disposition::mismatch_review,0,{}};
      required(got==expected,"exact matched/mismatched pair");++count;
      required(e::initial_pair_matches(q.anchor,q.mirrors[j],q.pairs[i])==(i==0&&j==0),
          "initial pair only");++count;
    }
  }
  auto broken=q.pairs[0];broken[0][0]^=1;
  required(e::inspect_bound(q.encoded,q.expected,q.mirrors[0],broken)==d::Inspection{},"bad journal");++count;
  auto bad_mirror=q.mirrors[0];bad_mirror[0][0]^=1;
  required(e::inspect_bound(q.encoded,q.expected,bad_mirror,q.pairs[0])==d::Inspection{},"bad mirror");++count;
  auto forged_genesis=q.anchor;forged_genesis.initial_clean[0]^=1;
  const auto changed=anchor_bytes(forged_genesis);
  // A non-keyed recoded anchor is not authenticated. This exercises the
  // additional retained genesis join, not a forged-DPAPI adversary.
  for(std::size_t i=0;i<5;++i){
    const auto got=e::inspect_bound(changed,q.expected,q.mirrors[i],q.pairs[i]);
    if(i<3)required(got==d::Inspection{},"initial link mismatch");
    else required(got.disposition==(i%2==0?d::Disposition::clean_candidate:d::Disposition::recovery_only)&&
        got.exact_generation==i+1,"rotated history unassessed");
    ++count;
  }
  required(!e::attempt_admitted(q.anchor,{})&&!e::attempt_admitted(q.anchor,q.anchor.id)&&
      !e::attempt_admitted(q.anchor,q.witness.authority)&&!e::attempt_admitted(q.anchor,q.witness.carrier.journal)&&
      e::attempt_admitted(q.anchor,pattern<16>(7)),"attempt roles");count+=5;
  for(const auto& collision:{q.anchor.id,q.witness.authority}){
    const auto prior=c::evaluate(q.records[0],q.records[1],q.witness.carrier);
    const auto intent=c::proposed_intent(prior,'R',collision);
    required(intent.has_value(),"C4 attempt fixture");
    const auto i=record_bytes(*intent);
    const d::JournalPair pair{i,q.records[1]};const auto mirror=witness_bytes(q.witness,pair);
    required(e::inspect_bound(q.encoded,q.expected,mirror,pair)==d::Inspection{},"bound active alias");++count;
    const auto active=c::evaluate(pair[0],pair[1],q.witness.carrier);
    const auto clean=c::proposed_clean(active,synthetic_seal(2,1,2));
    required(clean.has_value(),"C4 clean fixture");
    const d::JournalPair retired{i,record_bytes(*clean)};
    required(e::inspect_bound(q.encoded,q.expected,witness_bytes(q.witness,retired),retired)==d::Inspection{},
        "retained intent alias");++count;
  }
  return count;
}
std::size_t outer_refusals(const e::Protected& outer){
  std::size_t count=0;
  for(std::size_t i=0;i<137;++i){
    auto bad=outer;bad[i]^=c::Byte{1};
    required(!e::outer_extent(bad),"outer active-byte mutation");++count;
  }
  for(std::size_t i:{137U,4096U,32767U}){
    auto bad=outer;bad[i]=1;
    required(!e::outer_extent(bad),"outer zero tail");++count;
  }
  required(!e::outer(std::span<const c::Byte>{}),"empty ciphertext");++count;
  std::array<c::Byte,e::cipher_cap+1> oversized{};
  required(!e::outer(oversized),"oversized ciphertext");++count;
  const auto cap=pattern<e::cipher_cap>(31);
  const auto largest=e::outer(cap);
  required(largest&&e::outer_extent(*largest)==std::optional<std::size_t>{e::cipher_cap},"max exact ciphertext");++count;
  const std::array<c::Byte,1> one{13};
  const auto smallest=e::outer(one);
  required(smallest&&e::outer_extent(*smallest)==std::optional<std::size_t>{1},"min exact ciphertext");++count;
  required(e::hash(e::HashRole::anchor,one)==c::Digest{}&&
      e::hash(e::HashRole::entropy,one)==c::Digest{}&&
      e::hash(e::HashRole::opaque_cipher,{})==c::Digest{}&&
      e::hash(e::HashRole::opaque_cipher,oversized)==c::Digest{},"bounded digest roles");count+=4;
  return count;
}

struct Cuts {std::size_t total=0,candidate=0,refused=0;};
template<class Bytes,class Inspect>
Cuts cuts(const Bytes& exact,Inspect inspect){
  Cuts count{};
  for(bool suffix:{false,true}){
    Bytes candidate{};
    bool good=inspect(candidate);
    required(!good,"zero prior candidate");
    for(std::size_t n=0;n<=exact.size();++n){
      if(n){
        const auto at=suffix?exact.size()-n:n-1;
        if(exact[at]!=0){candidate[at]=exact[at];good=inspect(candidate);}
      }
      if(good){required(candidate==exact,"different canonical candidate");++count.candidate;}
      else ++count.refused;
      ++count.total;
    }
  }
  return count;
}

std::size_t publication(const Sample& q){
  using I=e::InitialObservation;using S=e::CreationState;
  using P=d::PublicationObservation;using C=d::CloseObservation;
  static_assert(!std::is_copy_constructible_v<e::Creation>&&!std::is_move_constructible_v<e::Creation>);
  constexpr auto ready=I::exact_creator_cold_and_both_initial_pairs_closed;
  constexpr auto repeat=P::written_flushed_repeated_same_held;
  std::size_t count=0;
  {
    e::Creation lifecycle(q.anchor,q.expected,q.mirrors[0],q.pairs[0],ready);
    required(lifecycle.state()==S::prepared&&lifecycle.proposed()&&*lifecycle.proposed()==q.encoded,"prepared publication");++count;
    required(lifecycle.acknowledge_publication(repeat,q.encoded,q.expected)&&lifecycle.state()==S::published&&!lifecycle.proposed(),"known publish");++count;
    required(lifecycle.acknowledge_close(C::known_all_owned)&&lifecycle.state()==S::retired_closed,"known close");++count;
    required(!lifecycle.acknowledge_close(C::known_all_owned)&&lifecycle.state()==S::unknown,"duplicate close");++count;
  }
  for(auto observed:{I::missing,I::creator_cold_only,I::pairs_closed_only}){
    e::Creation lifecycle(q.anchor,q.expected,q.mirrors[0],q.pairs[0],observed);
    required(lifecycle.state()==S::unknown&&!lifecycle.proposed()&&
        !lifecycle.acknowledge_publication(repeat,q.encoded,q.expected),"incomplete initialization");++count;
  }
  for(auto observed:{P::unknown,P::written_only,P::written_flushed}){
    e::Creation lifecycle(q.anchor,q.expected,q.mirrors[0],q.pairs[0],ready);
    required(!lifecycle.acknowledge_publication(observed,q.encoded,q.expected)&&
        lifecycle.state()==S::unknown&&!lifecycle.proposed()&&
        !lifecycle.acknowledge_publication(repeat,q.encoded,q.expected),"partial observation sticky");++count;
  }
  {
    e::Creation lifecycle(q.anchor,q.expected,q.mirrors[0],q.pairs[0],ready);
    auto bad=q.encoded;bad[0]^=1;
    required(!lifecycle.acknowledge_publication(repeat,bad,q.expected)&&lifecycle.state()==S::unknown,"wrong readback");++count;
  }
  {
    e::Creation lifecycle(q.anchor,q.expected,q.mirrors[0],q.pairs[0],ready);
    auto wrong=q.expected;wrong.holder.created+=1;
    required(!lifecycle.acknowledge_publication(repeat,q.encoded,wrong)&&lifecycle.state()==S::unknown,"wrong repeat holder");++count;
  }
  {
    e::Creation lifecycle(q.anchor,q.expected,q.mirrors[0],q.pairs[0],ready);
    required(!lifecycle.acknowledge_close(C::known_all_owned)&&lifecycle.state()==S::unknown&&
        !lifecycle.acknowledge_publication(repeat,q.encoded,q.expected),"close before publish");++count;
  }
  {
    e::Creation lifecycle(q.anchor,q.expected,q.mirrors[0],q.pairs[0],ready);
    required(lifecycle.acknowledge_publication(repeat,q.encoded,q.expected)&&
        !lifecycle.acknowledge_close(C::unknown)&&lifecycle.state()==S::unknown&&
        !lifecycle.acknowledge_close(C::known_all_owned)&&
        e::decode_bound(q.encoded,q.expected)==std::optional<e::Anchor>{q.anchor},
        "complete bytes but unknown close");++count;
  }
  {
    e::Creation lifecycle(q.anchor,q.expected,q.mirrors[1],q.pairs[0],ready);
    required(lifecycle.state()==S::unknown&&!lifecycle.proposed(),"mismatched initial");++count;
  }
  {
    e::Creation lifecycle(q.anchor,q.expected,q.mirrors[2],q.pairs[2],ready);
    required(lifecycle.state()==S::unknown&&!lifecycle.proposed(),"not bootstrap clean");++count;
  }
  return count;
}
} // namespace
int main(){
  const Sample sample;const auto outer=protected_fixture();
  const auto vectors=golden(sample,outer);
  const auto path_cases=paths();
  const auto anchor_cases=anchor_bytes_refusals(sample);
  const auto authority_cases=authority_refusals(sample);
  const auto pair_cases=inspections(sample);
  const auto opaque_cases=outer_refusals(outer);
  const auto publish_cases=publication(sample);
  const auto anchor_cuts=cuts(sample.encoded,[&](const auto& v){return e::decode_bound(v,sample.expected).has_value();});
  const auto outer_cuts=cuts(outer,[](const auto& v){return e::outer_extent(v).has_value();});
  required(vectors==9&&path_cases==152&&anchor_cases==4133&&authority_cases==44&&pair_cases==66&&
      opaque_cases==148&&publish_cases==16,"directed totals");
  required(anchor_cuts.total==8194&&anchor_cuts.candidate==2&&anchor_cuts.refused==8192&&
      outer_cuts.total==65538&&outer_cuts.candidate==32633&&outer_cuts.refused==32905,"modeled cuts totals");
  std::printf("FLITZ_H10_C4E_ANCHOR_MODEL state=PASS anchor_bytes=4096 protected_bytes=32768 golden=%zu path_controls=%zu anchor_refusals=%zu authority_refusals=%zu pair_controls=%zu opaque_controls=%zu publication_controls=%zu cuts=%zu candidates=%zu refused=%zu clean_candidate_only=YES coherent_rollback=UNASSESSED dpapi=NO native=NO provider=NO physical=NO\n",
      vectors,path_cases,anchor_cases,authority_cases,pair_cases,opaque_cases,publish_cases,
      anchor_cuts.total+outer_cuts.total,anchor_cuts.candidate+outer_cuts.candidate,anchor_cuts.refused+outer_cuts.refused);
  return 0;
}
