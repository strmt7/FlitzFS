// Private original C4a deterministic source qualification. No provider, file,
// process, native journal, mount, ownership or physical interruption action.
#include "h10_c4_durable_receipt.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string_view>

namespace c=flitzfs::detail::c4;
[[noreturn]] void fail(const char* role){std::fprintf(stderr,"C4a HOLD %s\n",role);std::exit(1);}
void require(bool ok,const char* role){if(!ok)fail(role);}
template<std::size_t N> std::array<c::Byte,N> pattern(unsigned first){
  std::array<c::Byte,N> a{};for(std::size_t i=0;i<N;++i)a[i]=static_cast<c::Byte>((first+i)&255U);return a;
}
c::Digest hex(std::string_view s){
  require(s.size()==64,"golden extent");c::Digest d{};
  const auto nibble=[](char a)->unsigned{
    if(a>='0'&&a<='9')return static_cast<unsigned>(a-'0');
    if(a>='a'&&a<='f')return static_cast<unsigned>(a-'a'+10);
    fail("golden digit");
  };
  for(std::size_t i=0;i<32;++i)d[i]=static_cast<c::Byte>((nibble(s[2*i])<<4)|nibble(s[2*i+1]));
  return d;
}
c::Anchor anchor(){
  c::Anchor a{};a.journal=pattern<16>(1);
  a.directory={7,pattern<16>(11)};a.slot0={7,pattern<16>(31)};a.slot1={7,pattern<16>(51)};
  a.carrier={7,pattern<16>(71)};a.parent={7,pattern<16>(91)};
  a.directory_created=101;a.slot0_created=102;a.slot1_created=103;a.carrier_created=104;return a;
}
c::Seal seal(bool changed=false){
  c::Seal s{};s.written=changed?202:201;s.changed=changed?302:301;s.extent=changed?196608:131072;
  s.attributes=128;s.event_closes=2;s.parent_closed=s.backing_closed=s.flush_persists=true;
  s.capacity=2097152;s.maximum_extent=4294967296ULL;s.allocation_unit=4096;
  s.logical_sector=512;s.atomicity=s.performance=s.effective_atomicity=4096;s.alignment_flags=3;
  s.profile_failure_unit=s.contract_failure_unit=4096;s.image=pattern<16>(111);s.inode=19;
  s.sequence=changed?20:17;s.generation=changed?39:33;s.data_bytes=4194304;
  s.footer=pattern<512>(7);s.raw=pattern<32>(changed?121:120);s.logical=pattern<32>(changed?141:140);
  s.read_calls=changed?55:44;s.read_bytes=changed?333333:222222;
  s.raw_pieces=changed?3:2;s.logical_pieces=5;return s;
}
c::RecordBytes encode_fixture(const c::Record& r){
  const auto p=c::encode(r);require(p.has_value(),"encode");return *p;
}
c::Record decode(const c::RecordBytes& p){
  const auto r=c::decode(p);require(r.has_value(),"decode");return *r;
}
void resign(c::RecordBytes& p){
  const auto d=c::body_digest(p);require(c::nonzero(d),"digest");c::wire::put<c::body_bytes>(p,d);
}
struct Sequence{
  c::Anchor trusted=anchor();
  c::RecordBytes boot{},clean{},intent{},next{},later{};
  Sequence(){
    c::Record b{};b.anchor=trusted;boot=encode_fixture(b);
    b.slot=1;b.phase=c::Phase::clean;b.journal_generation=1;b.previous=c::full_link(boot);b.seal=seal();
    clean=encode_fixture(b);
    const auto a=c::evaluate(boot,clean,trusted);
    require(a.state()==c::PairState::clean_candidate,"bootstrap pair");
    const auto r=c::proposed_intent(a,'R',pattern<16>(160));require(r.has_value(),"intent candidate");intent=encode_fixture(*r);
    const auto i=c::evaluate(intent,clean,trusted);
    require(i.state()==c::PairState::recovery_only,"intent pair");
    const auto k=c::proposed_clean(i,seal(true));require(k.has_value(),"clean candidate");next=encode_fixture(*k);
    const auto n=c::evaluate(intent,next,trusted);
    require(n.state()==c::PairState::clean_candidate,"next pair");
    const auto l=c::proposed_intent(n,'R',pattern<16>(161));require(l.has_value(),"next intent candidate");later=encode_fixture(*l);
    require(c::evaluate(later,next,trusted).state()==c::PairState::recovery_only,"next intent pair");
  }
};
void golden(const Sequence& q){
  constexpr std::array<std::string_view,5> digest{
    "40816902f2c4f44aa36066cb1abdd4e8a06ddc6a3cc5c43803099935eac2c6b1",
    "38128e98ccbe0b2ef3251cf03807485201fd848059447b3388a8909d5b12be56",
    "294a3d6a84ad917cd7e8a5e8eff5422a9c0d3839d1b43bc2f3a213cbb2f5fd91",
    "74554695a0d1f4379fe0551f8c5a6a0e9fad7251cb7ef1bde24701ec6239b0b7",
    "4c1537f9ddca5dba2a2477bbf526e4d654b74e7244bc248c4f7aecfb29386700"};
  constexpr std::array<std::string_view,5> link{
    "8741b3cc470d778af6a0e6edec5ad0d511d5f100e151a02a27938ec8328c39cc",
    "df55bd2a2a62df4686ba68e5d207a2078646637a8cbbb753603b02998c4dd31e",
    "daa72c4e23c460bdd948ad280e882678f029da316aa4a4deb23806080cc41d71",
    "8b860ae5cff3f160ba8c4a197172cc741907433384355db077aade9336ddaa2f",
    "700606908588c18b1305dc5fa8a5951a2ee8d80c259fbe8cfb649226adbdfe83"};
  const std::array<const c::RecordBytes*,5> records{&q.boot,&q.clean,&q.intent,&q.next,&q.later};
  for(std::size_t i=0;i<records.size();++i){
    const auto& p=*records[i];const auto d=decode(p);
    require(d.journal_generation==i&&d.slot==i%2&&d.anchor==q.trusted,"golden geometry");
    require(c::body_digest(p)==hex(digest[i])&&c::full_link(p)==hex(link[i]),"independent fixed SHA256 vectors");
    require(encode_fixture(d)==p,"canonical inverse");
    if(i)require(d.previous==hex(link[i-1]),"complete prior link");
  }
  require(decode(q.boot).seal==c::Seal{}&&decode(q.clean).seal==seal()&&decode(q.intent).seal==seal()&&
      decode(q.next).seal==seal(true)&&decode(q.later).seal==seal(true),"seal equality");
}
std::size_t malformed(const Sequence& q){
  std::size_t count=0;
  auto bad=[&](c::RecordBytes p,std::size_t at,c::Byte value){
    require(p[at]!=value,"semantic mutation differs");p[at]=value;resign(p);
    require(!c::decode(p),"semantic malformed accepted");++count;
  };
  // Each reserved region boundary and every canonical boolean.
  for(auto at:{271U,324U,327U,985U,991U,1008U,4063U})bad(q.clean,at,1);
  for(std::size_t at=264;at<=270;++at)bad(q.clean,at,2);
  // Magic, version, extent, slot, phase, generation parity, active/clean fields.
  for(auto at:{0U,8U,12U,16U,20U})bad(q.clean,at,7);
  bad(q.clean,24,2);
  bad(q.clean,984,'R');bad(q.clean,992,1);bad(q.intent,984,'C');bad(q.intent,984,'r');
  bad(q.boot,232,1);bad(q.boot,984,'R');bad(q.boot,48,1);
  // Must fail a real missing or bad integrity record, even when older slot clean.
  for(auto at:{0U,88U,376U,952U,4064U,4095U}){
    auto p=q.clean;p[at]^=1;require(!c::decode(p),"raw bit corruption");++count;
  }
  for(std::size_t at=1008;at<4064;++at){
    auto p=q.clean;p[at]=1;resign(p);
    require(!c::decode(p),"zero tail refused");++count;
  }
  return count;
}
std::size_t typed(const Sequence& q){
  auto clean=decode(q.clean);std::size_t count=0;
  auto refuse=[&](const c::Record& r){require(!c::encode(r),"typed invalid record");++count;};
  for(std::size_t i=0;i<10;++i){
    auto r=clean;std::array<c::Identity*,5> ids{&r.anchor.directory,&r.anchor.slot0,&r.anchor.slot1,&r.anchor.carrier,&r.anchor.parent};
    std::size_t n=0;
    for(std::size_t j=0;j<ids.size();++j)for(std::size_t k=j+1;k<ids.size();++k)if(n++==i)*ids[k]=*ids[j];
    refuse(r);
  }
  for(std::size_t i=0;i<5;++i){
    auto r=clean;std::array<c::Identity*,5> ids{&r.anchor.directory,&r.anchor.slot0,&r.anchor.slot1,&r.anchor.carrier,&r.anchor.parent};
    ids[i]->volume=8;refuse(r);r=clean;
    ids={&r.anchor.directory,&r.anchor.slot0,&r.anchor.slot1,&r.anchor.carrier,&r.anchor.parent};
    ids[i]->file={};refuse(r);
  }
  for(std::uint32_t attr:{1U,16U,64U,512U,1024U,2048U,4096U,16384U,65536U,262144U,4194304U}){
    auto r=clean;r.seal.attributes|=attr;refuse(r);
  }
  for(std::size_t i=0;i<24;++i){
    auto r=clean;auto& s=r.seal;
    switch(i){
      case 0:r.anchor.journal={};break;
      case 1:r.anchor.directory_created=0;break;
      case 2:r.anchor.carrier_created=c::max_generation;break;
      case 3:s.written=0;break;
      case 4:s.changed=c::max_generation;break;
      case 5:s.extent=c::raw_cap+1;break;
      case 6:s.event_closes=3;break;
      case 7:s.parent_closed=false;break;
      case 8:s.backing_closed=false;break;
      case 9:s.flush_persists=false;break;
      case 10:s.isolated_tail=true;break;
      case 11:s.removable=true;break;
      case 12:s.sparse=true;break;
      case 13:s.capacity=0;break;
      case 14:s.maximum_extent=s.capacity-1;break;
      case 15:s.allocation_unit=3;break;
      case 16:s.atomicity=8192;break;
      case 17:s.alignment_flags=4;break;
      case 18:s.contract_failure_unit=512;break;
      case 19:s.image={};break;
      case 20:s.data_bytes+=1;break;
      case 21:s.logical={};break;
      case 22:s.raw_pieces+=1;break;
      case 23:s.read_calls=c::read_calls_cap+1;break;
      default:fail("case");
    }
    refuse(r);
  }
  return count;
}
std::size_t relations(const Sequence& q){
  std::size_t n=0;
  auto bad=[&](const c::RecordBytes& a,const c::RecordBytes& b,const c::Anchor& trusted){
    const auto pair=c::evaluate(a,b,trusted);require(pair.state()==c::PairState::refused&&!pair.latest(),"pair refused");++n;
  };
  c::RecordBytes missing{};bad(missing,q.clean,q.trusted);bad(q.intent,missing,q.trusted);bad(q.clean,q.intent,q.trusted);
  auto wrong=q.trusted;wrong.journal[0]^=1;bad(q.boot,q.clean,wrong);
  auto damaged=q.intent;damaged[980]^=1;bad(damaged,q.clean,q.trusted);
  auto r=decode(q.intent);r.previous[0]^=1;bad(encode_fixture(r),q.clean,q.trusted);
  r=decode(q.intent);r.journal_generation=4;bad(encode_fixture(r),q.clean,q.trusted);
  r=decode(q.intent);r.seal.raw[0]^=1;bad(encode_fixture(r),q.clean,q.trusted);
  r=decode(q.next);r.anchor.carrier.file[0]^=1;bad(q.intent,encode_fixture(r),q.trusted);
  for(std::size_t i=0;i<6;++i){
    r=decode(q.next);
    switch(i){
      case 0:r.seal.sequence=16;break;
      case 1:r.seal.generation=33;break;
      case 2:r.seal.footer[0]^=1;break;
      case 3:r.seal.image[0]^=1;break;
      case 4:r.seal.maximum_extent+=4096;break;
      case 5:r.seal.sequence+=8193;break;
      default:fail("relation case");
    }
    bad(q.intent,encode_fixture(r),q.trusted);
  }
  const auto proposed=c::evaluate(q.intent,q.clean,q.trusted);
  require(!c::proposed_intent(proposed,'R',pattern<16>(4)),"active no writable successor");++n;
  const auto repeated=c::evaluate(q.intent,q.next,q.trusted);
  require(!c::proposed_intent(repeated,'R',pattern<16>(160)),"repeated adjacent attempt ID");++n;
  const auto cp=c::evaluate(q.boot,q.clean,q.trusted);
  require(!c::proposed_intent(cp,'C',pattern<16>(4))&&!c::proposed_intent(cp,'R',{}),"intent role refusal");n+=2;
  const auto same=c::proposed_clean(proposed,seal());
  require(same&&c::evaluate(q.intent,encode_fixture(*same),q.trusted).state()==c::PairState::clean_candidate,"no-write exact successor");
  auto false_same=seal();false_same.raw[0]^=1;
  require(!c::proposed_clean(proposed,false_same),"no-write raw change");++n;
  auto high=decode(q.intent);high.journal_generation=c::max_generation-1;
  auto high_bytes=encode_fixture(high);auto end=decode(q.next);end.journal_generation=c::max_generation;end.previous=c::full_link(high_bytes);
  const auto saturated=c::evaluate(high_bytes,encode_fixture(end),q.trusted);
  require(saturated.state()==c::PairState::clean_candidate&&!c::proposed_intent(saturated,'R',pattern<16>(4)),"generation saturation");++n;
  return n;
}
struct CutCounts{std::size_t all=0,previous=0,next=0,refused=0;};
void cuts(const c::RecordBytes& old,const c::RecordBytes& next,const c::RecordBytes& other,
          bool slot0,c::PairState prior_state,c::PairState next_state,const c::Anchor& a,CutCounts& total){
  for(bool suffix:{false,true})for(std::size_t cut=0;cut<=old.size();++cut){
    auto observed=old;
    if(suffix)std::copy(next.end()-static_cast<std::ptrdiff_t>(cut),next.end(),observed.end()-static_cast<std::ptrdiff_t>(cut));
    else std::copy_n(next.begin(),cut,observed.begin());
    const auto p=slot0?c::evaluate(observed,other,a):c::evaluate(other,observed,a);
    const auto state=observed==old?prior_state:(observed==next?next_state:c::PairState::refused);
    require(p.state()==state,"torn replacement wrong pair state");++total.all;
    if(state==c::PairState::refused)++total.refused;
    else if(observed==old)++total.previous;
    else ++total.next;
  }
}
std::size_t publication(const Sequence& q){
  std::size_t count=0;
  for(std::size_t i=0;i<9;++i){
    c::Publication p(q.intent);
    switch(i){
      case 0:require(!p.written(false,4096),"write uncertain");break;
      case 1:require(!p.written(true,4095),"short write");break;
      case 2:require(!p.flushed(true),"wrong order");break;
      case 3:require(p.written(true,4096)&&!p.flushed(false),"flush uncertain");break;
      case 4:require(p.written(true,4096)&&p.flushed(true)&&!p.repeated(false,q.intent),"authority repeat uncertain");break;
      case 5:require(p.written(true,4096)&&p.flushed(true)&&!p.repeated(true,q.clean),"wrong readback");break;
      case 6:require(p.written(true,4096)&&!p.written(true,4096),"second write");break;
      case 7:require(!p.repeated(true,q.intent),"early repeat");break;
      case 8:p.uncertain();break;
      default:fail("publication case");
    }
    require(p.state()==c::PublicationState::unknown&&!p.accepted()&&!p.written(true,4096),"sticky publication refusal");
    // Full bytes may nevertheless be present. Current operation remains unknown.
    require(c::evaluate(q.intent,q.clean,q.trusted).state()==c::PairState::recovery_only,"bytes at rest distinct");++count;
  }
  c::Publication intent(q.intent);
  require(intent.written(true,4096)&&intent.flushed(true)&&intent.repeated(true,q.intent)&&intent.accepted(),"known intent publication");
  c::Publication clean(q.next);
  require(clean.written(true,4096)&&clean.flushed(true)&&clean.repeated(true,q.next)&&clean.accepted(),"known clean publication");
  clean.uncertain();
  require(!clean.accepted()&&c::evaluate(q.intent,q.next,q.trusted).state()==c::PairState::clean_candidate,
      "known physical clean later unknown present close");++count;
  return count;
}
int main(){
  const Sequence q;golden(q);const auto malformed_count=malformed(q),typed_count=typed(q),relation_count=relations(q);
  CutCounts all{};const c::RecordBytes none{};
  cuts(none,q.clean,q.boot,false,c::PairState::refused,c::PairState::clean_candidate,q.trusted,all);
  cuts(q.boot,q.intent,q.clean,true,c::PairState::clean_candidate,c::PairState::recovery_only,q.trusted,all);
  cuts(q.clean,q.next,q.intent,false,c::PairState::recovery_only,c::PairState::clean_candidate,q.trusted,all);
  cuts(q.intent,q.later,q.next,true,c::PairState::clean_candidate,c::PairState::recovery_only,q.trusted,all);
  const auto pub=publication(q);
  require(all.all==32776&&all.previous+all.next+all.refused==all.all,"cut geometry");
  std::printf("FLITZ_H10_C4A state=PASS record_bytes=4096 golden=5 malformed=%zu typed=%zu relations=%zu cuts=%zu previous=%zu next=%zu refused=%zu publication=%zu native=NO provider=NO mount=NO physical=UNASSESSED\n",
      malformed_count,typed_count,relation_count,all.all,all.previous,all.next,all.refused,pub);
}
