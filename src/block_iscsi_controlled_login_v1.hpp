#pragma once
// Original restricted in-process LOGIN/TEXT control model. No real credentials,
// hashing, key generation, listener, Full Feature capability, or block owner.
#include "block_iscsi_frame_v1.hpp"
#include <charconv>
#include <memory>
#include <string_view>
#include <utility>

namespace flitzfs::iscsi_controlled_login_v1 {
namespace w=iscsi_frame_v1;
using Byte=std::byte;
using In=w::In;
using View=std::string_view;
inline constexpr w::Policy inbound{w::Sender::initiator,w::Phase::login,
  w::Digest::none,w::Digest::none,8192};
inline constexpr w::Policy outbound{w::Sender::target,w::Phase::login,
  w::Digest::none,w::Digest::none,8192};
inline constexpr std::size_t text_cap=8192,field_cap=32,fragment_cap=4,exchange_cap=16;
inline constexpr std::uint32_t pdu_limit=8192,burst_limit=16384;
inline unsigned octet(Byte v) noexcept{return w::octet(v);}
inline bool equal(In a,In b) noexcept{
  return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin());
}
inline View chars(In bytes) noexcept{
  return bytes.empty()?View{}:View(reinterpret_cast<const char*>(bytes.data()),bytes.size());
}
inline In bytes(View value) noexcept{return std::as_bytes(std::span(value.data(),value.size()));}
inline std::uint32_t be(In v,std::size_t off,unsigned n) noexcept{
  std::uint32_t r=0;for(unsigned i=0;i<n;++i)r=(r<<8)|octet(v[off+i]);return r;
}
inline void put(w::Header& v,std::size_t off,unsigned n,std::uint32_t x) noexcept{
  for(unsigned i=0;i<n;++i)v[off+n-1-i]=static_cast<Byte>((x>>(8*i))&255U);
}
inline bool zero(In v) noexcept{
  return std::all_of(v.begin(),v.end(),[](Byte b){return b==Byte{};});
}
inline bool letter(char c) noexcept{return (c>='a'&&c<='z')||(c>='A'&&c<='Z');}
inline bool digit(char c) noexcept{return c>='0'&&c<='9';}
inline bool label(View s) noexcept{
  if(s.empty()||s.size()>63||s.front()<'A'||s.front()>'Z')return false;
  return std::all_of(s.begin(),s.end(),[](char c){
    return letter(c)||digit(c)||c=='.'||c=='-'||c=='+'||c=='@'||c=='_';});
}
inline bool text_value(View s) noexcept{
  return !s.empty() && s.size()<=255 &&
    std::all_of(s.begin(),s.end(),[](char c){
      return letter(c)||digit(c)||c=='.'||c=='-'||c=='+'||c=='@'||c=='_'||
        c=='/'||c=='['||c==']'||c==':';});
}
inline bool fixture_name(View s) noexcept{
  return !s.empty()&&s.size()<=223 &&
    std::all_of(s.begin(),s.end(),[](char c){
      return (c>='a'&&c<='z')||digit(c)||c=='.'||c=='-'||c==':';});
}
struct FixedName {
  std::array<char,224> data{};std::size_t length=0;
  static std::optional<FixedName> make(View s) noexcept{
    if(!fixture_name(s))return std::nullopt;
    FixedName out;out.length=s.size();std::copy(s.begin(),s.end(),out.data.begin());return out;
  }
  View view() const noexcept{
    return length<=223?View(data.data(),length):View{};
  }
};
struct Fields {
  struct Pair {View key{},value{};};
  std::array<Pair,field_cap> rows{};std::size_t count=0;
  std::optional<View> get(View key) const noexcept{
    if(count>rows.size())return std::nullopt;
    for(std::size_t i=0;i<count;++i)if(rows[i].key==key)return rows[i].value;
    return std::nullopt;
  }
};
// Views into the caller's retained LTDS: neither this nor a Pair may escape
// the synchronous parsing decision or refer to text after the LTDS is reset.
inline std::optional<Fields> parse(In data) noexcept{
  if(data.size()>text_cap)return std::nullopt;
  const auto s=chars(data);Fields out;std::size_t pos=0;
  while(pos<s.size()){
    const auto end=s.find('\0',pos);
    if(end==View::npos||end==pos||out.count==field_cap)return std::nullopt;
    const auto pair=s.substr(pos,end-pos);
    const auto sep=pair.find('=');
    if(sep==View::npos)return std::nullopt;
    const auto k=pair.substr(0,sep),v=pair.substr(sep+1);
    if(!label(k)||v.size()>2048||out.get(k))return std::nullopt;
    if(!std::all_of(v.begin(),v.end(),[](char c){return c>=0x20 && c<=0x7e;}))
      return std::nullopt; // selected ASCII profile, not general UTF-8
    out.rows[out.count++]={k,v};pos=end+1;
  }
  return out;
}
inline int hex(char c) noexcept{
  if(digit(c))return c-'0';
  if(c>='a'&&c<='f')return c-'a'+10;
  if(c>='A'&&c<='F')return c-'A'+10;
  return -1;
}
inline std::optional<std::uint32_t> number(View s,std::uint32_t low,
                                          std::uint32_t high) noexcept{
  unsigned radix=10;
  if(s.size()>2&&s[0]=='0'&&(s[1]=='x'||s[1]=='X')){radix=16;s.remove_prefix(2);}
  else if(s.size()>1&&s.front()=='0')return std::nullopt;
  if(s.empty()||low>high)return std::nullopt;
  std::uint32_t v=0;
  for(char c:s){
    const int d=hex(c);
    if(d<0||static_cast<unsigned>(d)>=radix||
       static_cast<unsigned>(d)>high||v>(high-static_cast<unsigned>(d))/radix)
      return std::nullopt;
    v=v*radix+static_cast<unsigned>(d);
  }
  if(v<low)return std::nullopt;
  return v;
}
inline bool bool_value(View s) noexcept{return s=="Yes"||s=="No";}
inline bool list_offers(View s,View wanted,bool numeric=false) noexcept{
  std::array<View,32> seen{};std::size_t n=0,pos=0;bool found=false;
  while(pos<s.size()){
    auto end=s.find(',',pos);if(end==View::npos)end=s.size();
    const auto item=s.substr(pos,end-pos);
    if(!text_value(item)||n==seen.size()||
       std::find(seen.begin(),seen.begin()+static_cast<std::ptrdiff_t>(n),item)!=
       seen.begin()+static_cast<std::ptrdiff_t>(n))return false;
    seen[n++]=item;
    if(numeric){
      const auto val=number(item,0,UINT32_MAX);
      if(!val)return false;
      found=found||*val==5;
    }else found=found||item==wanted;
    if(end==s.size())return found;
    pos=end+1;
  }
  return false;
}
struct Binary {
  std::array<Byte,32> data{};std::size_t length=0;
  In view() const noexcept{return length<=data.size()?In(data).first(length):In{};}
  friend bool operator==(const Binary&,const Binary&)=default;
};
inline int b64(char c) noexcept{
  if(c>='A'&&c<='Z')return c-'A';
  if(c>='a'&&c<='z')return c-'a'+26;
  if(digit(c))return c-'0'+52;
  if(c=='+')return 62;
  if(c=='/')return 63;
  return -1;
}
inline std::optional<Binary> binary(View s,std::size_t lo,std::size_t hi) noexcept{
  if(s.size()<3||s[0]!='0'||lo>hi||hi>32)return std::nullopt;
  const auto kind=s[1];s.remove_prefix(2);Binary out;
  if(kind=='x'||kind=='X'){
    if(s.size()>2*hi)return std::nullopt;
    out.length=(s.size()+1)/2;
    std::size_t i=0,j=0;
    if(s.size()%2){
      const int v=hex(s[i++]);if(v<0)return std::nullopt;
      out.data[j++]=static_cast<Byte>(v);
    }
    while(i<s.size()){
      if(s.size()-i<2||j>=out.length)return std::nullopt;
      const int a=hex(s[i]),b=hex(s[i+1]);
      if(a<0||b<0)return std::nullopt;
      i+=2;
      out.data[j++]=static_cast<Byte>((a<<4)|b);
    }
    if(i!=s.size()||j!=out.length)return std::nullopt;
  }else if(kind=='b'||kind=='B'){
    if(s.size()%4||s.size()>4*((hi+2)/3))return std::nullopt;
    for(std::size_t i=0;i<s.size();i+=4){
      const bool final=i+4==s.size(),pad2=s[i+2]=='=',pad3=s[i+3]=='=';
      const int a=b64(s[i]),b=b64(s[i+1]),c=pad2?0:b64(s[i+2]),
        d=pad3?0:b64(s[i+3]);
      if(a<0||b<0||c<0||d<0||(pad2&&!pad3)||
         ((pad2||pad3)&&!final)||(pad2&&(b&15))||(!pad2&&pad3&&(c&3)))
        return std::nullopt;
      const auto n=pad2?1U:pad3?2U:3U;
      if(n>hi-out.length)return std::nullopt;
      out.data[out.length++]=static_cast<Byte>((a<<2)|(b>>4));
      if(n>1)out.data[out.length++]=static_cast<Byte>(((b&15)<<4)|(c>>2));
      if(n>2)out.data[out.length++]=static_cast<Byte>(((c&3)<<6)|d);
    }
  }else return std::nullopt;
  if(out.length<lo||out.length>hi)return std::nullopt;
  return out;
}
struct Text {
  std::array<Byte,text_cap> data{};std::size_t used=0;
  In view() const noexcept{return used<=data.size()?In(data).first(used):In{};}
  bool add(View key,View value) noexcept{
    if(used>data.size()||!label(key)||key.size()+2>data.size()-used||
       value.size()>data.size()-used-key.size()-2)return false;
    auto copy=[&](View s){for(char c:s)data[used++]=static_cast<Byte>(c);};
    copy(key);data[used++]=static_cast<Byte>('=');copy(value);data[used++]=Byte{};
    return true;
  }
  bool add_number(View key,std::uint32_t v) noexcept{
    std::array<char,16> buffer{};const auto r=std::to_chars(buffer.data(),buffer.data()+buffer.size(),v);
    return r.ec==std::errc{}&&add(key,View(buffer.data(),static_cast<std::size_t>(r.ptr-buffer.data())));
  }
  bool add_binary(View key,const Binary& v) noexcept{
    if(v.length>v.data.size())return false;
    std::array<char,66> buf{};buf[0]='0';buf[1]='x';
    constexpr View alphabet="0123456789abcdef";
    for(std::size_t j=0;j<v.length;++j){
      const auto x=octet(v.data[j]);buf[j*2+2]=alphabet[x>>4];buf[j*2+3]=alphabet[x&15];
    }
    return add(key,View(buf.data(),2+2*v.length));
  }
};
// Test-only immutable enrollment, not proof of legal target-name authority.
struct Enrollment {
  const FixedName initiator,target,initiator_chap,target_chap;
  const std::uint64_t epoch;
  const std::uint16_t portal_group,assigned_tsih;
};
template<class T> inline bool live(const std::shared_ptr<T>& p) noexcept{
  return p && p.use_count()>0;
}
template<class A,class B> inline bool same(const std::shared_ptr<A>& a,
                                          const std::shared_ptr<B>& b) noexcept{
  return live(a)&&live(b)&&static_cast<const void*>(a.get())==static_cast<const void*>(b.get())&&
    !a.owner_before(b)&&!b.owner_before(a);
}
template<class A,class B> inline bool separate(const std::shared_ptr<A>& a,
                                              const std::shared_ptr<B>& b) noexcept{
  return live(a)&&live(b)&&static_cast<const void*>(a.get())!=static_cast<const void*>(b.get())&&
    (a.owner_before(b)||b.owner_before(a));
}
enum class Step {identity,algorithm,proof,security_end,operational,operational_end,
                 controlled_done,fenced};
struct Session {
  std::array<Byte,6> isid{};std::uint32_t itt=0,cmdsn=0;std::uint16_t cid=0;
  friend bool operator==(const Session&,const Session&)=default;
};
struct Original {
  std::shared_ptr<const Enrollment> source;
  Session session{};std::uint32_t ordinal=0,statsn=0;Step step=Step::identity;
};
inline bool joins(const Original& a,const Original& b) noexcept{
  return same(a.source,b.source)&&a.session==b.session&&a.ordinal==b.ordinal&&
    a.statsn==b.statsn&&a.step==b.step;
}
struct Challenge {Original original{};std::uint8_t identifier=0;Binary value{};};
struct PeerProof {Binary response{},reverse{};std::uint8_t identifier=0;
  friend bool operator==(const PeerProof&,const PeerProof&)=default;};
struct ReverseProof {Original original{};PeerProof input{};Binary response{};};
// Only controlled fixture providers. No production verifier/factory exists.
class TargetModel {
 public:
  virtual ~TargetModel()=default;
  virtual std::optional<Challenge> issue(const Original&) noexcept=0;
  virtual std::optional<ReverseProof> check(const Original&,const Challenge&,
                                            const PeerProof&) noexcept=0;
};
struct WireCopy {
  std::array<Byte,w::wire_cap> data{};std::size_t length=0;
  In view() const noexcept{return length<=data.size()?In(data).first(length):In{};}
  static std::optional<WireCopy> from(In in) noexcept{
    if(in.size()>w::wire_cap)return std::nullopt;
    WireCopy x;x.length=in.size();std::copy(in.begin(),in.end(),x.data.begin());return x;
  }
};
struct Observation {Original original{};WireCopy wire{};};
class ObserverModel {
 public:
  virtual ~ObserverModel()=default;
  // Independently placed observation, not an echo of expected output.
  virtual std::optional<Observation> take(const Original&) noexcept=0;
};
struct ReverseObservation {Original original{};PeerProof input{};Binary response{};};
class InitiatorModel {
 public:
  virtual ~InitiatorModel()=default;
  virtual std::optional<ReverseObservation> check(const Original&,const PeerProof&,
                                                   In observed_wire) noexcept=0;
};
struct Selected {
  std::uint32_t peer_receive=0,time_wait=0;bool first_irrelevant=false;
};
inline std::optional<Selected> negotiate(const Fields& f,Text& out) noexcept{
  if(f.count>f.rows.size()||out.used>out.data.size())return std::nullopt;
  constexpr std::array<View,13> keys{"HeaderDigest","DataDigest","MaxConnections",
    "InitialR2T","ImmediateData","MaxRecvDataSegmentLength","MaxBurstLength",
    "DefaultTime2Wait","DefaultTime2Retain","MaxOutstandingR2T","DataPDUInOrder",
    "DataSequenceInOrder","ErrorRecoveryLevel"};
  std::array<View,keys.size()> values{};
  for(std::size_t i=0;i<keys.size();++i){
    const auto v=f.get(keys[i]);if(!v)return std::nullopt;values[i]=*v;
  }
  if(!list_offers(values[0],"CRC32C")||!list_offers(values[1],"CRC32C")||
     !number(values[2],1,65535)||!bool_value(values[3])||!bool_value(values[4])||
     !bool_value(values[10])||!bool_value(values[11])||
     !number(values[8],0,3600)||!number(values[9],1,65535)||
     !number(values[12],0,2))return std::nullopt;
  const auto peer=number(values[5],512,0xffffff);
  const auto burst=number(values[6],512,0xffffff);
  const auto wait=number(values[7],0,3600);
  if(!peer||*peer<pdu_limit||!burst||*burst<burst_limit||!wait)return std::nullopt;
  const auto first=f.get("FirstBurstLength");
  if(first&&!number(*first,512,0xffffff))return std::nullopt;
  for(std::size_t i=0;i<f.count;++i){
    const auto k=f.rows[i].key;
    if(std::find(keys.begin(),keys.end(),k)==keys.end()&&k!="FirstBurstLength")
      return std::nullopt; // all unknown/general extensions outside this profile
  }
  const auto chosen_wait=(std::max)(std::uint32_t{2},*wait);
  if(!(out.add("HeaderDigest","CRC32C")&&out.add("DataDigest","CRC32C")&&
       out.add_number("MaxConnections",1)&&out.add("InitialR2T","Yes")&&
       out.add("ImmediateData","No")&&out.add_number("MaxRecvDataSegmentLength",pdu_limit)&&
       out.add_number("MaxBurstLength",burst_limit)&&out.add_number("DefaultTime2Wait",chosen_wait)&&
       out.add_number("DefaultTime2Retain",0)&&out.add_number("MaxOutstandingR2T",1)&&
       out.add("DataPDUInOrder","Yes")&&out.add("DataSequenceInOrder","Yes")&&
       out.add_number("ErrorRecoveryLevel",0)&&
       (!first||out.add("FirstBurstLength","Irrelevant"))))return std::nullopt;
  return Selected{*peer,chosen_wait,first.has_value()};
}
struct Emission {Original original{};w::Frame frame;};
struct ControlledFinal {
  Original original{};Selected selected{};
  std::uint32_t first_full_cmdsn=0,next_full_statsn=0;std::uint16_t tsih=0;
};
// Model evidence only, not a credential and not transferable to any Bridge.
enum class IntakeCode {need,response,foreign,busy,fault,fenced};
struct Intake {IntakeCode code=IntakeCode::need;std::size_t consumed=0;};
class Login final {
 public:
  Login(std::shared_ptr<const Enrollment> owned,std::shared_ptr<TargetModel> target,
        std::shared_ptr<InitiatorModel> peer,std::shared_ptr<ObserverModel> observer,
        std::uint32_t initial_stat) noexcept:
    owned_(std::move(owned)),target_(std::move(target)),peer_(std::move(peer)),
    observer_(std::move(observer)),statsn_(initial_stat),receiver_(inbound) {
    if(!separate(owned_,target_)||!separate(owned_,peer_)||!separate(owned_,observer_)||
       !separate(target_,peer_)||!separate(target_,observer_)||!separate(peer_,observer_)||
       !owned_->epoch||!owned_->portal_group||!owned_->assigned_tsih||
       !fixture_name(owned_->initiator.view())||!fixture_name(owned_->target.view())||
       !fixture_name(owned_->initiator_chap.view())||!fixture_name(owned_->target_chap.view())||
       owned_->initiator.view()==owned_->target.view()||
       owned_->initiator_chap.view()==owned_->target_chap.view())step_=Step::fenced;
  }
  Login(const Login&)=delete;Login& operator=(const Login&)=delete;
  Step step() const noexcept{return step_;}
  std::uint32_t next_stat() const noexcept{return statsn_;}
  std::uint32_t exchanges() const noexcept{return ordinal_;}
  std::uint32_t observed() const noexcept{return observed_;}
  std::optional<Original> pending() const noexcept{
    return emission_?std::optional<Original>(emission_->original):std::nullopt;
  }
  std::optional<ControlledFinal> controlled_final() const noexcept{
    return step_==Step::controlled_done?final_:std::nullopt;
  }
  Intake feed(const std::shared_ptr<const Enrollment>& source,In in) noexcept{
    if(!same(owned_,source))return {IntakeCode::foreign,0};
    if(step_==Step::fenced)return {IntakeCode::fenced,0};
    if(active_){fence();return {IntakeCode::fault,0};}
    Guard guard(*this);
    if(step_==Step::controlled_done){fence();return {IntakeCode::fault,0};}
    if(emission_){if(in.empty())return {IntakeCode::busy,0};
      fence();return {IntakeCode::fault,0};}
    const auto got=receiver_.feed(in);
    if(got.code==w::Code::need)return {IntakeCode::need,got.consumed};
    if(got.code!=w::Code::frame){fence();return {IntakeCode::fault,got.consumed};}
    const auto frame=receiver_.take();
    if(!frame||got.consumed!=in.size()||!accept(*frame)){
      fence();return {IntakeCode::fault,got.consumed};
    }
    return {IntakeCode::response,got.consumed};
  }
  std::optional<Emission> claim(const Original& original) noexcept{
    if(step_==Step::fenced||!same(owned_,original.source))return std::nullopt;
    if(active_){fence();return std::nullopt;}
    if(!emission_||!joins(emission_->original,original)||claimed_){fence();return std::nullopt;}
    claimed_=true;return emission_;
  }
  bool confirm(const Original& original) noexcept{
    if(step_==Step::fenced||!same(owned_,original.source))return false;
    if(active_){fence();return false;}
    Guard guard(*this);
    if(!emission_||!claimed_||!joins(emission_->original,original)){
      fence();return false;
    }
    const auto actual=observer_->take(original);
    if(step_==Step::fenced||!actual||!joins(actual->original,original)||
       !equal(actual->wire.view(),emission_->frame.wire())){
      fence();return false;
    }
    if(reverse_){
      const auto checked=peer_->check(original,reverse_->input,actual->wire.view());
      if(step_==Step::fenced||!checked||!joins(checked->original,original)||
         checked->input!=reverse_->input||checked->response!=reverse_->response){
        fence();return false;
      }
    }
    ++statsn_;++observed_;
    const auto next=next_;reverse_.reset();emission_.reset();claimed_=false;step_=next;
    if(step_==Step::controlled_done){
      if(!selected_){fence();return false;}
      final_=ControlledFinal{original,*selected_,original.session.cmdsn,statsn_,owned_->assigned_tsih};
    }
    return true;
  }
  void end(const std::shared_ptr<const Enrollment>& source) noexcept{
    if(same(owned_,source)){(void)receiver_.end();fence();}
  }
 private:
  // Controlled provider callbacks are still external calls. A synchronous
  // reentry by the enrolled source cannot clear a fence when the outer
  // call later returns a superficially valid record.
  class Guard final {
   public:
    explicit Guard(Login& owner) noexcept:owner_(owner){owner_.active_=true;}
    Guard(const Guard&)=delete;Guard& operator=(const Guard&)=delete;
    ~Guard(){owner_.active_=false;}
   private:Login& owner_;
  };
  void fence() noexcept{step_=Step::fenced;text_.fill(Byte{});used_=0;fragments_=0;final_.reset();}
  unsigned csg() const noexcept{
    return step_==Step::operational||step_==Step::operational_end?1U:0U;
  }
  bool emit(const Original& original,Text& data,Step next,bool transit,unsigned nsg) noexcept{
    w::Header h{};h[0]=Byte{0x23};
    h[1]=static_cast<Byte>((transit?128U:0U)|(csg()<<2)|(transit?nsg:0U));
    std::copy(original.session.isid.begin(),original.session.isid.end(),h.begin()+8);
    if(next==Step::controlled_done)put(h,14,2,owned_->assigned_tsih);
    put(h,16,4,original.session.itt);put(h,24,4,statsn_);
    put(h,28,4,original.session.cmdsn);
    put(h,32,4,next==Step::controlled_done?original.session.cmdsn:original.session.cmdsn-1U);
    const auto made=w::Frame::emit(outbound,h,data.view());
    if(!made)return false;
    emission_=Emission{original,*made};next_=next;return true;
  }
  bool accept(const w::Frame& frame) noexcept{
    const auto h=frame.header(),data=frame.data();
    if(frame.opcode()!=3||h[0]!=Byte{0x43}||h[2]!=Byte{}||h[3]!=Byte{}||
       !zero(h.subspan(14,2))||!zero(h.subspan(22,2))||!zero(h.subspan(32,16))||
       !zero(frame.padding())||ordinal_>=exchange_cap)return false;
    const auto flags=octet(h[1]);const bool transit=(flags&128U)!=0,more=(flags&64U)!=0;
    const auto current=(flags>>2)&3U,nsg=flags&3U;
    if((flags&48U)||current!=csg()||(more&&transit)||(!transit&&nsg)||
       (transit&&((current==0&&nsg!=1)||(current==1&&nsg!=3))))return false;
    Session value;std::copy_n(h.begin()+8,6,value.isid.begin());
    value.itt=be(h,16,4);value.cid=static_cast<std::uint16_t>(be(h,20,2));value.cmdsn=be(h,24,4);
    if(value.itt==UINT32_MAX||(octet(value.isid[0])&192U)==192U||
       (session_&&*session_!=value))return false;
    if((!session_&&be(h,28,4)!=0)||(session_&&be(h,28,4)!=statsn_))return false;
    if(!session_)session_=value;
    if(fragments_>=fragment_cap||data.size()>text_.size()-used_)return false;
    ++fragments_;std::copy(data.begin(),data.end(),text_.begin()+static_cast<std::ptrdiff_t>(used_));
    used_+=data.size();const Original original{owned_,value,++ordinal_,statsn_,step_};
    Text out;
    if(more)return emit(original,out,step_,false,0);
    const auto fields=parse(In(text_).first(used_));
    if(!fields)return false;
    Step next;bool t=false;unsigned ns=0;
    const auto field=[&](View k,View v){return fields->get(k)==std::optional<View>(v);};
    switch(step_){
      case Step::identity:{
        const auto method=fields->get("AuthMethod");
        if(fields->count!=4||!field("InitiatorName",owned_->initiator.view())||
           !field("TargetName",owned_->target.view())||!field("SessionType","Normal")||
           !method||!list_offers(*method,"CHAP")||!out.add("AuthMethod","CHAP")||
           !out.add_number("TargetPortalGroupTag",owned_->portal_group))return false;
        next=Step::algorithm;break;
      }
      case Step::algorithm:{
        const auto alg=fields->get("CHAP_A");
        if(fields->count!=1||!alg||!list_offers(*alg,{},true))return false;
        const auto c=target_->issue(original);
        if(step_==Step::fenced||!c||!joins(c->original,original)||c->value.length<16||c->value.length>32||
           !out.add_number("CHAP_A",5)||!out.add_number("CHAP_I",c->identifier)||
           !out.add_binary("CHAP_C",c->value))return false;
        challenge_=*c;next=Step::proof;break;
      }
      case Step::proof:{
        const auto id=fields->get("CHAP_I"),c=fields->get("CHAP_C"),r=fields->get("CHAP_R");
        if(fields->count!=4||!field("CHAP_N",owned_->initiator_chap.view())||
           !id||!c||!r||!challenge_)return false;
        const auto identifier=number(*id,0,255);const auto raw=binary(*c,16,32);
        const auto response=binary(*r,16,16);
        if(!identifier||!raw||!response||equal(raw->view(),challenge_->value.view()))return false;
        const PeerProof input{*response,*raw,static_cast<std::uint8_t>(*identifier)};
        const auto result=target_->check(original,*challenge_,input);
        if(step_==Step::fenced||!result||!joins(result->original,original)||result->input!=input||
           result->response.length!=16||equal(result->response.view(),input.response.view())||
           !out.add("CHAP_N",owned_->target_chap.view())||
           !out.add_binary("CHAP_R",result->response))return false;
        reverse_=*result;next=transit?Step::operational:Step::security_end;
        t=transit;ns=1;break;
      }
      case Step::security_end:
        if(fields->count||!transit)return false;
        next=Step::operational;t=true;ns=1;break;
      case Step::operational:{
        const auto choice=negotiate(*fields,out);
        if(!choice)return false;
        selected_=*choice;next=transit?Step::controlled_done:Step::operational_end;
        t=transit;ns=3;break;
      }
      case Step::operational_end:
        if(fields->count||!transit)return false;
        next=Step::controlled_done;t=true;ns=3;break;
      default:return false;
    }
    text_.fill(Byte{});used_=0;fragments_=0;
    return emit(original,out,next,t,ns);
  }
  std::shared_ptr<const Enrollment> owned_;
  std::shared_ptr<TargetModel> target_;std::shared_ptr<InitiatorModel> peer_;
  std::shared_ptr<ObserverModel> observer_;std::uint32_t statsn_=0,ordinal_=0,observed_=0;
  w::Receiver receiver_;Step step_=Step::identity,next_=Step::identity;
  std::optional<Session> session_{};std::optional<Challenge> challenge_{};
  std::optional<ReverseProof> reverse_{};std::optional<Selected> selected_{};
  std::optional<Emission> emission_{};std::optional<ControlledFinal> final_{};
  bool claimed_=false,active_=false;
  std::array<Byte,text_cap> text_{};std::size_t used_=0,fragments_=0;
};
} // namespace flitzfs::iscsi_controlled_login_v1
