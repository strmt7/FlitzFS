#include "block_iscsi_controlled_login_v1.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace l=flitzfs::iscsi_controlled_login_v1;
namespace w=flitzfs::iscsi_frame_v1;
using Byte=std::byte;using In=l::In;using Bytes=std::vector<Byte>;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::shared_ptr<const l::Enrollment> make_source(std::uint64_t epoch=71,
                                                std::uint16_t tsih=19){
  return std::make_shared<const l::Enrollment>(l::Enrollment{
    *l::FixedName::make("iqn.2000-01.invalid.example:init"),
    *l::FixedName::make("iqn.2000-01.invalid.example:target"),
    *l::FixedName::make("fixture-initiator"),*l::FixedName::make("fixture-target"),epoch,7,tsih});
}
// Public arbitrary test vectors only; no CHAP secret, hash or actual RNG.
l::Binary vector(std::initializer_list<unsigned> in){
  require(in.size()<=32,"test vector cap");l::Binary a;a.length=in.size();std::size_t n=0;
  for(unsigned b:in)a.data[n++]=static_cast<Byte>(b);
  return a;
}
const auto target_challenge=vector({0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,
  0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff});
const auto reverse_challenge=vector({1,0x23,0x45,0x67,0x89,0xab,0xcd,0xef,
  1,0x23,0x45,0x67,0x89,0xab,0xcd,0xef});
const auto initiator_proof=vector({0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,
  0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa});
const auto reverse_proof=vector({0xbb,0xbb,0xbb,0xbb,0xbb,0xbb,0xbb,0xbb,
  0xbb,0xbb,0xbb,0xbb,0xbb,0xbb,0xbb,0xbb});
const l::PeerProof good_peer{initiator_proof,reverse_challenge,23};
Bytes fields(std::initializer_list<std::string_view> pairs){
  Bytes o;for(const auto v:pairs){
    for(char c:v){o.push_back(static_cast<Byte>(c));}
    o.push_back(Byte{});
  }return o;
}
const auto intro=fields({"TargetName=iqn.2000-01.invalid.example:target",
  "AuthMethod=None,CHAP","SessionType=Normal","InitiatorName=iqn.2000-01.invalid.example:init"});
const auto intro_result=fields({"AuthMethod=CHAP","TargetPortalGroupTag=7"});
const auto algorithm=fields({"CHAP_A=7,0x5"});
const auto algorithm_result=fields({"CHAP_A=5","CHAP_I=17",
  "CHAP_C=0x00112233445566778899aabbccddeeff"});
const auto proof=fields({"CHAP_N=fixture-initiator","CHAP_R=0xaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
  "CHAP_I=23","CHAP_C=0bASNFZ4mrze8BI0VniavN7w=="});
const auto proof_result=fields({"CHAP_N=fixture-target","CHAP_R=0xbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"});
const auto operational=fields({"HeaderDigest=None,CRC32C","DataDigest=CRC32C",
  "MaxConnections=15","InitialR2T=No","ImmediateData=Yes","MaxRecvDataSegmentLength=32768",
  "MaxBurstLength=262144","DefaultTime2Wait=8","DefaultTime2Retain=20","MaxOutstandingR2T=4",
  "DataPDUInOrder=No","DataSequenceInOrder=No","ErrorRecoveryLevel=2","FirstBurstLength=65536"});
const auto operational_result=fields({"HeaderDigest=CRC32C","DataDigest=CRC32C",
  "MaxConnections=1","InitialR2T=Yes","ImmediateData=No","MaxRecvDataSegmentLength=8192",
  "MaxBurstLength=16384","DefaultTime2Wait=8","DefaultTime2Retain=0","MaxOutstandingR2T=1",
  "DataPDUInOrder=Yes","DataSequenceInOrder=Yes","ErrorRecoveryLevel=0","FirstBurstLength=Irrelevant"});
// Independent header/length/pad writer; never call Frame::emit for fixture input or oracle.
void put(Bytes& v,std::size_t at,unsigned n,std::uint32_t x){
  for(unsigned i=0;i<n;++i)v[at+i]=static_cast<Byte>((x>>(8*(n-1-i)))&255U);
}
Bytes wire(bool response,const l::Session& s,std::uint32_t stat,unsigned flags,
           In data,bool first=false,bool final=false,std::uint16_t tsih=19){
  Bytes b(48);b[0]=static_cast<Byte>(response?0x23:0x43);b[1]=static_cast<Byte>(flags);
  put(b,5,3,static_cast<std::uint32_t>(data.size()));
  std::copy(s.isid.begin(),s.isid.end(),b.begin()+8);put(b,16,4,s.itt);
  if(response){
    if(final)put(b,14,2,tsih);
    put(b,24,4,stat);put(b,28,4,s.cmdsn);put(b,32,4,final?s.cmdsn:s.cmdsn-1U);
  }else{
    put(b,20,2,s.cid);put(b,24,4,s.cmdsn);put(b,28,4,first?0U:stat);
  }
  b.insert(b.end(),data.begin(),data.end());
  b.resize((b.size()+3)/4*4);return b;
}
struct Auth final:l::TargetModel {
  std::optional<l::Challenge> issue_plan,prior;
  std::optional<l::ReverseProof> check_plan;
  unsigned issues=0,checks=0;
  std::shared_ptr<const l::Enrollment> wrong_return{};
  l::Login* reenter_issue=nullptr; l::Login* reenter_check=nullptr;
  std::optional<l::Challenge> issue(const l::Original& original) noexcept override{
    ++issues;auto r=std::exchange(issue_plan,std::nullopt);
    if(!r||!l::joins(r->original,original))return std::nullopt;
    prior=*r;if(reenter_issue)reenter_issue->end(original.source);return r;
  }
  std::optional<l::ReverseProof> check(const l::Original& original,
      const l::Challenge& challenge,const l::PeerProof& input) noexcept override{
    ++checks;auto r=std::exchange(check_plan,std::nullopt);
    if(!r||!l::joins(r->original,original)||!prior||
       !l::joins(prior->original,challenge.original)||prior->value!=challenge.value||
       prior->identifier!=challenge.identifier||r->input!=input)return std::nullopt;
    if(wrong_return)r->original.source=wrong_return;
    if(reenter_check)(void)reenter_check->claim(original);
    return r;
  }
};
struct Observe final:l::ObserverModel {
  std::optional<l::Observation> plan;unsigned calls=0;
  l::Login* reenter=nullptr; l::Login* reenter_end=nullptr;
  std::optional<l::Observation> take(const l::Original& original) noexcept override{
    ++calls;auto r=std::exchange(plan,std::nullopt);
    if(!r||!l::joins(r->original,original))return std::nullopt;
    if(reenter)(void)reenter->feed(original.source,{});
    if(reenter_end)reenter_end->end(original.source);
    return r;
  }
};
struct Peer final:l::InitiatorModel {
  std::optional<l::ReverseObservation> plan;std::optional<l::WireCopy> wire;
  unsigned calls=0;l::Login* reenter=nullptr;
  std::optional<l::ReverseObservation> check(const l::Original& original,
      const l::PeerProof& input,In received) noexcept override{
    ++calls;auto r=std::exchange(plan,std::nullopt);auto b=std::exchange(wire,std::nullopt);
    if(!r||!b||!l::joins(r->original,original)||r->input!=input||!l::equal(b->view(),received))
      return std::nullopt;
    if(reenter)(void)reenter->confirm(original);
    return r;
  }
};
struct Harness {
  std::shared_ptr<const l::Enrollment> source;
  std::shared_ptr<Auth> auth=std::make_shared<Auth>();
  std::shared_ptr<Peer> peer=std::make_shared<Peer>();
  std::shared_ptr<Observe> observer=std::make_shared<Observe>();
  l::Session session{{Byte{0x80},Byte{1},Byte{2},Byte{3},Byte{4},Byte{5}},17,0,9};
  l::Login login;
  std::uint32_t ordinal=0,stat;
  l::Step phase=l::Step::identity;
  explicit Harness(std::uint32_t initial_stat=100,std::uint32_t initial_cmd=123,
                   std::uint64_t epoch=71,std::uint16_t tsih=19):
    source(make_source(epoch,tsih)),login(source,auth,peer,observer,initial_stat),stat(initial_stat){
    session.cmdsn=initial_cmd;require(login.step()==phase,"valid independent roles");
  }
  l::Original key() const{return {source,session,ordinal+1,stat,phase};}
  Bytes request(unsigned flags,In data) const{
    return wire(false,session,stat,flags,data,ordinal==0);
  }
  Bytes response(unsigned flags,In data,bool final=false) const{
    return wire(true,session,stat,flags,data,false,final,source->assigned_tsih);
  }
  void stage_observation(const l::Original& id,In wanted){
    observer->plan=l::Observation{id,*l::WireCopy::from(wanted)};
  }
  void stage_auth(const l::Original& id,unsigned kind,In wanted){
    if(kind==1)auth->issue_plan=l::Challenge{id,17,target_challenge};
    if(kind==2){
      auth->check_plan=l::ReverseProof{id,good_peer,reverse_proof};
      peer->plan=l::ReverseObservation{id,good_peer,reverse_proof};
      peer->wire=l::WireCopy::from(wanted);
    }
  }
  void positive(unsigned ask,In in,unsigned answer,In out,l::Step next,
                unsigned kind=0,bool split=false){
    const auto id=key();const auto input=request(ask,in);
    const auto wanted=response(answer,out,next==l::Step::controlled_done);
    stage_auth(id,kind,wanted);stage_observation(id,wanted);
    if(split){
      for(std::size_t i=0;i+1<input.size();++i){
        const auto z=login.feed(source,In(input).subspan(i,1));
        require(z.code==l::IntakeCode::need&&z.consumed==1&&!login.pending(),"retained frame split");
      }
      const auto z=login.feed(source,In(input).last(1));
      require(z.code==l::IntakeCode::response&&z.consumed==1,"exact frame completion");
    }else{
      const auto z=login.feed(source,input);
      require(z.code==l::IntakeCode::response&&z.consumed==input.size(),"ready response");
    }
    const auto pending=login.pending();
    require(pending&&l::joins(*pending,id)&&login.step()==phase&&login.next_stat()==stat&&
            !login.controlled_final(),"no early transition");
    const auto sent=login.claim(id);
    require(sent&&l::joins(sent->original,id)&&l::equal(sent->frame.wire(),wanted),
            "independent exact response");
    require(login.confirm(id),"controlled exact observed confirmation");
    ++ordinal;++stat;phase=next;
    require(login.step()==phase&&login.next_stat()==stat&&login.exchanges()==ordinal&&
            login.observed()==ordinal&&!login.pending(),"exact observed step/sequence");
    if(next==l::Step::controlled_done){
      const auto f=login.controlled_final();
      require(f&&l::joins(f->original,id)&&f->first_full_cmdsn==session.cmdsn&&
              f->next_full_statsn==stat&&f->tsih==source->assigned_tsih&&
              f->selected.peer_receive==32768&&f->selected.time_wait==8&&
              f->selected.first_irrelevant,"controlled result only");
    }
  }
  void identity(){positive(0x81,intro,0,intro_result,l::Step::algorithm);}
  void algorithm_step(){positive(0,algorithm,0,algorithm_result,l::Step::proof,1);}
  void proof_step(){positive(0x81,proof,0x81,proof_result,l::Step::operational,2);}
  void seed(unsigned n){
    if(n>=1)identity();
    if(n>=2)algorithm_step();
    if(n>=3)proof_step();
  }
  void bad(In input){
    const auto z=login.feed(source,input);
    require(z.code==l::IntakeCode::fault&&login.step()==l::Step::fenced&&
            !login.controlled_final(),"bad original fenced");
    require(login.feed(source,input).code==l::IntakeCode::fenced,"fence monotone");
  }
};
Bytes replace_field(const Bytes& data,std::string_view before,std::string_view after){
  // Independent byte replacement confined to one whole fixture field.
  const auto needle=fields({before}),change=fields({after});
  const auto at=std::search(data.begin(),data.end(),needle.begin(),needle.end());
  require(at!=data.end(),"fixture exact field");
  Bytes out(data.begin(),at);out.insert(out.end(),change.begin(),change.end());
  out.insert(out.end(),at+static_cast<std::ptrdiff_t>(needle.size()),data.end());return out;
}
void binary_boundaries(){
  std::size_t positive=0,refused=0;
  const auto reject=[&](l::View value,std::size_t lo,std::size_t hi){
    require(!l::binary(value,lo,hi),"bounded hex refusal");++refused;
  };
  for(std::size_t n=1;n<=64;++n){
    std::string text="0x";
    for(std::size_t i=0;i<n;++i)text.push_back(i%2?'B':'a');
    l::Binary expected;expected.length=(n+1)/2;
    std::size_t first=0;
    if(n%2){expected.data[0]=Byte{0x0a};first=1;}
    for(std::size_t j=first;j<expected.length;++j)
      expected.data[j]=n%2?Byte{0xba}:Byte{0xab};
    require(l::binary(text,expected.length,expected.length)==expected,"bounded exact hex");
    ++positive;
    require(l::binary(text,1,32)==expected,"bounded maximum hex");
    ++positive;
    auto bad=text;bad[2]='z';reject(bad,1,32);
    if(n>1){bad=text;bad.back()='z';reject(bad,1,32);}
    reject(text,expected.length+1,32);
    reject(text,0,expected.length-1);
  }
  reject("0x",0,32);
  reject("0xa",0,0);
  reject("0x"+std::string(65,'a'),0,32);
  reject("0x"+std::string(66,'a'),0,32);
  require(positive==128&&refused==259,"bounded hex exact census");
}
// Direct aggregate-boundary tests only. Malformed public count/extent values
// exercise the guarded candidate; no malformed wire or provider admission.
void aggregate_bounds(){
  std::size_t fields_valid=0,fields_refused=0,text_valid=0,text_refused=0,
    views_refused=0,negotiation_valid=0,negotiation_refused=0;
  constexpr auto max_size=(std::numeric_limits<std::size_t>::max)();
  constexpr std::array<std::size_t,2> bad_counts{l::field_cap+1,max_size};
  constexpr std::array<std::size_t,2> bad_extents{l::text_cap+1,max_size};
  {
    const auto empty=l::parse(In{});
    require(empty&&empty->count==0&&!empty->get("K0"),"empty bounded fields");++fields_valid;
    Bytes full;
    for(std::size_t i=0;i<l::field_cap;++i){
      const auto item=fields({std::string("K")+std::to_string(i)+"=x"});
      full.insert(full.end(),item.begin(),item.end());
    }
    {
      const auto parsed=l::parse(full);
      require(parsed&&parsed->count==l::field_cap&&parsed->get("K0")==l::View("x")&&
        parsed->get("K31")==l::View("x")&&!parsed->get("Unknown"),"exact bounded fields");++fields_valid;
    }
    const auto extra=fields({"Extra=x"});full.insert(full.end(),extra.begin(),extra.end());
    require(!l::parse(full),"field count beyond capacity");++fields_refused;
  }
  const auto parsed=l::parse(operational);
  require(parsed&&parsed->count==14,"retained operational input");
  for(const auto count:bad_counts){
    auto forged=*parsed;forged.count=count;
    require(!forged.get("HeaderDigest")&&!forged.get("Unknown"),"invalid aggregate field count");
    ++fields_refused;
  }
  {
    l::Text t;const auto want=fields({"A="});
    require(t.view().empty()&&t.add("A","")&&t.used==want.size()&&
      l::equal(t.view(),want),"empty text append");++text_valid;
  }
  for(const auto n:std::array<std::size_t,2>{3,4}){
    l::Text t;t.used=l::text_cap-n;t.data.fill(Byte{0x5a});
    auto want=t.data;const auto suffix=n==3?fields({"A="}):fields({"A=B"});
    require(suffix.size()==n,"exact boundary suffix");
    std::copy(suffix.begin(),suffix.end(),want.end()-static_cast<std::ptrdiff_t>(n));
    require(t.add("A",n==3?"":"B")&&t.used==l::text_cap&&t.data==want&&
      l::equal(t.view(),In(want)),"exact text capacity append");++text_valid;
  }
  for(const auto used:std::array<std::size_t,2>{l::text_cap-2,l::text_cap}){
    l::Text t;t.used=used;t.data.fill(Byte{0x5a});const auto before=t.data;
    require(l::equal(t.view(),In(before).first(used))&&!t.add("A","")&&
      t.used==used&&t.data==before,"insufficient text extent unchanged");++text_refused;
  }
  for(const auto used:bad_extents){
    l::Text t;t.used=used;t.data.fill(Byte{0x5a});const auto before=t.data;
    require(t.view().empty()&&t.used==used&&t.data==before,"invalid extent view empty");++views_refused;
    require(!t.add("A","")&&t.used==used&&t.data==before,"invalid extent text unchanged");++text_refused;
    require(!t.add_number("A",1)&&t.used==used&&t.data==before,"invalid extent number unchanged");++text_refused;
    require(!t.add_binary("A",target_challenge)&&t.used==used&&t.data==before,
      "invalid extent binary unchanged");++text_refused;
  }
  for(const auto prefix:std::array<bool,2>{false,true}){
    l::Text t;Bytes want;
    if(prefix){require(t.add("Prior","x"),"valid existing text");want=fields({"Prior=x"});}
    want.insert(want.end(),operational_result.begin(),operational_result.end());
    std::array<Byte,l::text_cap> whole{};
    require(want.size()<=whole.size(),"fixed expected operational extent");
    std::copy(want.begin(),want.end(),whole.begin());
    const auto choice=l::negotiate(*parsed,t);
    require(choice&&choice->peer_receive==32768&&choice->time_wait==8&&choice->first_irrelevant&&
      t.used==want.size()&&t.data==whole&&l::equal(t.view(),want),"exact operational output");
    ++negotiation_valid;
  }
  for(const auto count:bad_counts){
    auto forged=*parsed;forged.count=count;l::Text t;
    require(t.add("Prior","x"),"valid existing text");const auto before=t;
    require(!l::negotiate(forged,t)&&t.used==before.used&&t.data==before.data,
      "invalid fields negotiation unchanged");++negotiation_refused;
  }
  for(const auto used:bad_extents){
    l::Text t;t.used=used;t.data.fill(Byte{0x5a});const auto before=t;
    require(!l::negotiate(*parsed,t)&&t.used==before.used&&t.data==before.data,
      "invalid text negotiation unchanged");++negotiation_refused;
  }
  require(fields_valid==2&&fields_refused==3&&text_valid==3&&text_refused==8&&
    views_refused==2&&negotiation_valid==2&&negotiation_refused==4,"aggregate exact census");
}
void grammar(){
  binary_boundaries();
  using l::parse;
  const auto p=fields({"CHAP_C=0bASNFZ4mrze8BI0VniavN7w==","TargetAlias="});
  const auto parsed=parse(p);
  require(parsed&&parsed->count==2&&parsed->get("TargetAlias")==std::optional<l::View>("")&&
          parsed->get("CHAP_C")==std::optional<l::View>("0bASNFZ4mrze8BI0VniavN7w=="),"first equals");
  auto no_end=p;no_end.pop_back();
  auto too_many=fields({"A=1"});for(unsigned i=0;i<32;++i){
    const auto item=fields({std::string("K")+std::to_string(i)+"=x"});
    too_many.insert(too_many.end(),item.begin(),item.end());
  }
  const std::array<Bytes,8> bad{no_end,fields({"bad=1"}),fields({"=x"}),
    fields({"NoEquals"}),fields({"Key=x","Key=y"}),fields({"Key=\x7f"}),
    fields({std::string(64,'K')+"=x"}),too_many};
  for(const auto& v:bad)require(!parse(v),"bad text grammar");
  require(l::number("0xFF",0,255)==255&&l::number("0",0,255)==0&&
          !l::number("01",0,255)&&!l::number("256",0,255)&&
          !l::number("42949672960",0,UINT32_MAX)&&!l::number("-1",0,255),"numeric bounds");
  require(l::binary("0bASNFZ4mrze8BI0VniavN7w==",16,32)==reverse_challenge&&
          l::binary("0xabc",2,2)==vector({0x0a,0xbc}),"base64 and legal odd hex");
  const std::array<l::View,8> bad_binary{"0bAB==","0bAA=A","0bAAA","0bA===",
    "0bAA==AAAA","0xzz","0x","0b////"};
  for(auto b:bad_binary)require(!l::binary(b,1,2),"binary strict shape/budget");
  require(l::list_offers("None,CHAP","CHAP")&&!l::list_offers("None,,CHAP","CHAP")&&
          !l::list_offers("CHAP,CHAP","CHAP")&&l::list_offers("7,0x5",{},true),"offered list");
}
void positive(){
  Harness a;a.seed(3);a.positive(0x87,operational,0x87,operational_result,l::Step::controlled_done);
  require(a.ordinal==4&&a.auth->issues==1&&a.auth->checks==1&&a.peer->calls==1,"first complete");
  Harness b(400,673,72,20);
  b.positive(0x40,In(intro).first(17),0,{},l::Step::identity,0,true);
  b.positive(0x40,In(intro).subspan(17,42),0,{},l::Step::identity,0,true);
  b.positive(0,In(intro).subspan(59),0,intro_result,l::Step::algorithm,0,true);
  b.positive(0,algorithm,0,algorithm_result,l::Step::proof,1,true);
  b.positive(0x81,proof,0x81,proof_result,l::Step::operational,2,true);
  b.positive(4,operational,4,operational_result,l::Step::operational_end,0,true);
  b.positive(0x87,{},0x87,{},l::Step::controlled_done,0,true);
  require(b.ordinal==7&&b.auth->issues==1&&b.auth->checks==1&&b.peer->calls==1,"split/auth once");
  Harness c(UINT32_MAX-1,UINT32_MAX,73,21);
  c.identity();c.algorithm_step();
  c.positive(0,proof,0,proof_result,l::Step::security_end,2);
  c.positive(0x81,{},0x81,{},l::Step::operational);
  c.positive(0x87,operational,0x87,operational_result,l::Step::controlled_done);
  require(c.ordinal==5&&c.stat==3&&c.auth->issues==1&&c.auth->checks==1&&c.peer->calls==1,
          "leading modular serials");
}
void bad_headers(){
  // Byte offsets mutate actual raw input header, not a decoded test key.
  constexpr std::array<std::pair<std::size_t,unsigned>,12> controls{{
    {0,0x03},{2,1},{3,1},{4,1},{1,0xc1},{1,4},{1,1},
    {14,1},{8,0xc0},{22,1},{32,1},{28,1}}};
  for(const auto& [offset,value]:controls){
    Harness a;auto input=a.request(0,intro);input[offset]=static_cast<Byte>(value);
    a.bad(input);require(a.auth->issues==0&&a.observer->calls==0,"header no verifier/emission");
  }
  {Harness a;auto input=a.request(0,intro);put(input,16,4,UINT32_MAX);
   a.bad(input);require(!a.login.pending(),"reserved ITT");}
  {Harness a;auto data=fields({"TargetName=iqn.2000-01.invalid.example:target",
    "AuthMethod=CHAP","SessionType=Normal","InitiatorName=iqn.2000-01.invalid.example:init"});
   // Add a legal list element if needed to guarantee nonzero actual alignment pad.
   if(data.size()%4==0)data=replace_field(data,"AuthMethod=CHAP","AuthMethod=A,CHAP");
   require(data.size()%4!=0,"actual padding");auto input=a.request(0,data);input.back()=Byte{1};
   a.bad(input);require(!a.login.pending(),"selected noncanonical pad");}
  const std::array<Bytes,6> bad_identity{
    replace_field(intro,"TargetName=iqn.2000-01.invalid.example:target","TargetName=fixture-wrong"),
    replace_field(intro,"InitiatorName=iqn.2000-01.invalid.example:init","InitiatorName=fixture-wrong"),
    replace_field(intro,"SessionType=Normal","SessionType=Discovery"),
    replace_field(intro,"AuthMethod=None,CHAP","AuthMethod=None"),
    fields({"TargetName=iqn.2000-01.invalid.example:target","AuthMethod=CHAP","SessionType=Normal"}),
    fields({"AuthMethod=CHAP","AuthMethod=CHAP","SessionType=Normal","InitiatorName=bad"})};
  for(const auto& data:bad_identity){
    Harness a;a.bad(a.request(0,data));require(a.auth->issues==0&&!a.login.pending(),"identity no proof");
  }
}
void bad_after_identity(){
  constexpr std::array<std::size_t,5> offsets{9,17,21,25,31};
  for(auto at:offsets){
    Harness a;a.identity();auto in=a.request(0,algorithm);in[at]^=Byte{1};
    a.bad(in);require(a.auth->issues==0&&a.observer->calls==1,"held correlation");
  }
  const std::array<Bytes,3> bad_alg{fields({"CHAP_A=7"}),fields({"CHAP_A=5,5"}),
    fields({"CHAP_A=5","ImmediateData=No"})};
  for(const auto& v:bad_alg){
    Harness a;a.identity();a.bad(a.request(0,v));require(a.auth->issues==0,"not offered/invalid");
  }
  {Harness a;a.identity();a.bad(a.request(0,algorithm));
   require(a.auth->issues==1&&a.auth->checks==0,"missing exact controlled issue");}
}
void bad_proofs(){
  const std::array<Bytes,5> bad{replace_field(proof,"CHAP_N=fixture-initiator","CHAP_N=other"),
    replace_field(proof,"CHAP_R=0xaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","CHAP_R=0xaa"),
    replace_field(proof,"CHAP_I=23","CHAP_I=256"),
    replace_field(proof,"CHAP_C=0bASNFZ4mrze8BI0VniavN7w==",
                  "CHAP_C=0x00112233445566778899aabbccddeeff"),
    fields({"CHAP_N=fixture-initiator","CHAP_R=0xaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"})};
  for(const auto& v:bad){
    Harness a;a.seed(2);a.bad(a.request(0x81,v));
    require(a.auth->issues==1&&a.auth->checks==0&&a.peer->calls==0,"proof preeffect");
  }
  {Harness a;a.seed(2);a.bad(a.request(0x81,proof));
   require(a.auth->checks==1&&a.peer->calls==0,"controlled target refusal");}
  {Harness a;a.seed(2);const auto id=a.key();
   a.auth->check_plan=l::ReverseProof{id,good_peer,reverse_proof};a.auth->wrong_return=make_source();
   a.bad(a.request(0x81,proof));require(a.auth->checks==1&&a.peer->calls==0,"separate returned original clone");}
  {Harness a;a.seed(2);const auto id=a.key();
   a.auth->check_plan=l::ReverseProof{id,good_peer,initiator_proof};
   a.bad(a.request(0x81,proof));require(a.auth->checks==1&&a.peer->calls==0,"reflected result");}
  {Harness a;a.seed(2);const auto id=a.key();const auto wanted=a.response(0x81,proof_result);
   a.stage_auth(id,2,wanted);a.stage_observation(id,wanted);a.peer->plan.reset();
   const auto r=a.login.feed(a.source,a.request(0x81,proof));
   require(r.code==l::IntakeCode::response&&a.login.claim(id)&&!a.login.confirm(id)&&
           a.login.step()==l::Step::fenced&&!a.login.controlled_final()&&a.peer->calls==1,
           "independent reverse refusal");}
}
void bad_operational(){
  const std::array<std::pair<std::string_view,std::string_view>,10> changes{{
    {"HeaderDigest=None,CRC32C","HeaderDigest=None"},{"DataDigest=CRC32C","DataDigest=None"},
    {"MaxConnections=15","MaxConnections=0"},{"ImmediateData=Yes","ImmediateData=Maybe"},
    {"MaxRecvDataSegmentLength=32768","MaxRecvDataSegmentLength=8191"},
    {"MaxBurstLength=262144","MaxBurstLength=8192"},{"ErrorRecoveryLevel=2","ErrorRecoveryLevel=3"},
    {"DefaultTime2Retain=20","UnknownKey=20"},{"FirstBurstLength=65536","FirstBurstLength=511"},
    {"DataSequenceInOrder=No","DataPDUInOrder=No"}}};
  for(const auto& [from,to]:changes){
    Harness a;a.seed(3);a.bad(a.request(0x87,replace_field(operational,from,to)));
    require(a.auth->issues==1&&a.auth->checks==1&&a.peer->calls==1&&
            a.observer->calls==3,"negotiation refusal no next status");
  }
}
void lifetimes(){
  {Harness a;auto foreign=make_source();
   const auto input=a.request(0,intro);const auto r=a.login.feed(foreign,input);
   require(r.code==l::IntakeCode::foreign&&r.consumed==0&&a.login.exchanges()==0,"equal numeric clone");
   auto same_address=std::shared_ptr<const l::Enrollment>(a.source.get(),[](const l::Enrollment*) noexcept{});
   const auto wrong=a.login.feed(same_address,input);
   require(wrong.code==l::IntakeCode::foreign&&wrong.consumed==0,"same address foreign owner");
   a.identity();}
  {Harness a;const auto id=a.key();const auto input=a.request(0,intro);
   require(a.login.feed(a.source,input).code==l::IntakeCode::response,"pending");
   require(a.login.feed(a.source,{}).code==l::IntakeCode::busy,"empty busy");
   require(a.login.feed(a.source,a.request(0,algorithm)).code==l::IntakeCode::fault&&
           a.login.step()==l::Step::fenced&&!a.login.claim(id),"premature separate arrival");}
  {Harness a;auto input=a.request(0,intro);const auto prefix=input.size();
   const auto other=a.request(0,algorithm);input.insert(input.end(),other.begin(),other.end());
   const auto r=a.login.feed(a.source,input);
   require(r.code==l::IntakeCode::fault&&r.consumed==prefix&&a.auth->issues==0&&
           !a.login.pending()&&a.login.step()==l::Step::fenced,"co-present bytes held not accepted");}
  {Harness a;const auto id=a.key();const auto result=a.login.feed(a.source,a.request(0,intro));
   require(result.code==l::IntakeCode::response&&a.login.claim(id)&&!a.login.claim(id)&&
           a.login.step()==l::Step::fenced,"same-source duplicate claim");}
  {Harness a;const auto id=a.key();a.identity();
   require(!a.login.confirm(id)&&a.login.step()==l::Step::fenced,"late observed replay");}
  {Harness a;const auto id=a.key();
   require(a.login.feed(a.source,a.request(0,intro)).code==l::IntakeCode::response&&a.login.claim(id)&&
           !a.login.confirm(id)&&a.observer->calls==1&&a.login.step()==l::Step::fenced,"lost observation");}
  {Harness a;const auto id=a.key();auto wanted=a.response(0,intro_result);wanted[25]^=Byte{1};
   a.stage_observation(id,wanted);
   require(a.login.feed(a.source,a.request(0,intro)).code==l::IntakeCode::response&&a.login.claim(id)&&
           !a.login.confirm(id)&&a.login.step()==l::Step::fenced,"contradictory observation");}
  {Harness a;const auto data=a.request(0,intro);
   require(a.login.feed(a.source,In(data).first(31)).code==l::IntakeCode::need,"partial input");
   a.login.end(a.source);require(a.login.step()==l::Step::fenced&&!a.login.controlled_final(),"truncated end");}
  {Harness a;a.seed(3);const auto id=a.key();const auto want=a.response(0x87,operational_result,true);
   a.stage_observation(id,want);
   require(a.login.feed(a.source,a.request(0x87,operational)).code==l::IntakeCode::response&&
           a.login.claim(id)&&!a.login.controlled_final(),"claimed final not observed");
   a.login.end(a.source);require(!a.login.confirm(id)&&!a.login.controlled_final(),"lost final no result");}
  {Harness a;a.seed(3);a.positive(0x87,operational,0x87,operational_result,l::Step::controlled_done);
   require(a.login.feed(a.source,{}).code==l::IntakeCode::fault&&!a.login.controlled_final(),
           "no Full Feature activation");}
}
void reentries(){
  {Harness a;a.identity();const auto id=a.key();
   a.stage_auth(id,1,{});a.auth->reenter_issue=&a.login;a.bad(a.request(0,algorithm));
   require(a.auth->issues==1&&a.login.observed()==1&&!a.login.pending(),"issue reentry end");}
  {Harness a;a.seed(2);const auto id=a.key();const auto want=a.response(0x81,proof_result);
   a.stage_auth(id,2,want);a.auth->reenter_check=&a.login;a.bad(a.request(0x81,proof));
   require(a.auth->checks==1&&a.peer->calls==0&&a.login.observed()==2&&!a.login.pending(),
           "check reentry claim");}
  {Harness a;const auto id=a.key();const auto want=a.response(0,intro_result);
   a.stage_observation(id,want);a.observer->reenter=&a.login;
   require(a.login.feed(a.source,a.request(0,intro)).code==l::IntakeCode::response&&
           a.login.claim(id)&&!a.login.confirm(id)&&a.login.step()==l::Step::fenced&&
           a.observer->calls==1&&a.login.observed()==0&&!a.login.controlled_final(),"observer reentry feed");}
  {Harness a;a.seed(2);const auto id=a.key();const auto want=a.response(0x81,proof_result);
   a.stage_auth(id,2,want);a.stage_observation(id,want);a.peer->reenter=&a.login;
   require(a.login.feed(a.source,a.request(0x81,proof)).code==l::IntakeCode::response&&
           a.login.claim(id)&&!a.login.confirm(id)&&a.login.step()==l::Step::fenced&&
           a.observer->calls==3&&a.peer->calls==1&&a.login.observed()==2&&!a.login.controlled_final(),
           "reverse observer reentry confirm");}
}
void final_reentry(){
  Harness a;a.seed(3);const auto id=a.key();
  const auto want=a.response(0x87,operational_result,true);
  a.stage_observation(id,want);a.observer->reenter_end=&a.login;
  require(a.login.feed(a.source,a.request(0x87,operational)).code==l::IntakeCode::response&&
          a.login.claim(id)&&!a.login.confirm(id)&&a.login.step()==l::Step::fenced&&
          a.observer->calls==4&&a.login.observed()==3&&a.login.next_stat()==a.stat&&
          !a.login.controlled_final(),"final observer reentry end cannot activate");
}
void role_aliases(){
  const auto source=make_source();auto auth=std::make_shared<Auth>();
  auto peer=std::make_shared<Peer>();auto observer=std::make_shared<Observe>();
  {
    auto alias=std::shared_ptr<l::TargetModel>(source,auth.get());
    l::Login a(source,alias,peer,observer,0);require(a.step()==l::Step::fenced,"source-owner alias");
  }
  {
    auto alias=std::shared_ptr<l::InitiatorModel>(auth,peer.get());
    l::Login a(source,auth,alias,observer,0);require(a.step()==l::Step::fenced,"auth-owner alias");
  }
  {
    auto alias=std::shared_ptr<l::ObserverModel>(auth,observer.get());
    l::Login a(source,auth,peer,alias,0);require(a.step()==l::Step::fenced,"observer-owner alias");
  }
  {
    auto alias=std::shared_ptr<l::ObserverModel>(observer,nullptr);
    l::Login a(source,auth,peer,alias,0);require(a.step()==l::Step::fenced,"owning null");
  }
  {
    auto alias=std::shared_ptr<l::TargetModel>(
      reinterpret_cast<l::TargetModel*>(const_cast<l::Enrollment*>(source.get())),
      [](l::TargetModel*) noexcept{});
    // Deliberate non-dereferenced cross-role pointer with a different owner.
    l::Login a(source,alias,peer,observer,0);require(a.step()==l::Step::fenced,"source-address alias");
  }
  {
    std::shared_ptr<l::TargetModel> empty;
    auto alias=std::shared_ptr<l::TargetModel>(empty,auth.get());
    l::Login a(source,alias,peer,observer,0);require(a.step()==l::Step::fenced,"ownerless alias");
  }
}
void fragment_bounds(){
  {Harness a;for(unsigned i=0;i<4;++i)a.positive(0x40,{},0,{},l::Step::identity);
   a.bad(a.request(0,intro));require(a.auth->issues==0&&a.login.observed()==4,"fragment cap");}
  {Harness a;Bytes data(l::text_cap,Byte{0x41});a.positive(0x40,data,0,{},l::Step::identity);
   a.bad(a.request(0,fields({"A=x"})));require(a.auth->issues==0,"aggregate overflow");}
  // Four exactly bounded fragments in each of four distinct completed LTDS
  // consume the entire exchange budget without granting any new session.
  {Harness a;
   for(unsigned i=0;i<3;++i)a.positive(0x40,{},0,{},l::Step::identity);
   a.positive(0,intro,0,intro_result,l::Step::algorithm);
   for(unsigned i=0;i<3;++i)a.positive(0x40,{},0,{},l::Step::algorithm);
   a.positive(0,algorithm,0,algorithm_result,l::Step::proof,1);
   for(unsigned i=0;i<3;++i)a.positive(0x40,{},0,{},l::Step::proof);
   a.positive(0x81,proof,0x81,proof_result,l::Step::operational,2);
   for(unsigned i=0;i<3;++i)a.positive(0x44,{},4,{},l::Step::operational);
   a.positive(4,operational,4,operational_result,l::Step::operational_end);
   require(a.ordinal==16&&a.login.observed()==16&&!a.login.controlled_final(),"exchange bound held");
   a.bad(a.request(0x87,{}));require(!a.login.controlled_final(),"no excess transition");}
}
}
int main(int argc,char** argv){
  try{
    if(argc==2&&std::string_view(argv[1])=="--aggregate-bounds"){
      aggregate_bounds();
      std::cout<<"bounded controlled aggregate invariants: fields=2/3; text=3/8; views=2; negotiation=2/4; no credentials or activation\n";
      return 0;
    }
    if(argc==2&&std::string_view(argv[1])=="--binary-boundaries"){
      binary_boundaries();
      std::cout<<"bounded controlled binary hex: valid=128; refused=259; lengths=1..64; no credentials or activation\n";
      return 0;
    }
    require(argc==1,"controlled login argument");
    grammar();aggregate_bounds();positive();bad_headers();bad_after_identity();bad_proofs();bad_operational();
    lifetimes();role_aliases();reentries();final_reentry();fragment_bounds();
    std::cout<<"bounded controlled iSCSI login: sessions=3; positive responses=16; grammar/binary=8/8; "
      "header/identity=20; later correlation=9; proof=9; negotiation=10; lifetime=10; roles=6; reentry=5; bounds=3; "
      "no credentials or activation\n";
    return 0;
  }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
