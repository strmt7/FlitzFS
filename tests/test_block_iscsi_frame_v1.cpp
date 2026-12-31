#include "block_iscsi_frame_v1.hpp"
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
namespace w=flitzfs::iscsi_frame_v1;
using w::Byte;using w::Code;using w::Digest;using w::Frame;using w::Header;
using w::In;using w::Phase;using w::Policy;using w::Receiver;using w::Sender;
using Bytes=std::vector<Byte>;
void require(bool v,const char* why){if(!v)throw std::runtime_error(why);}
bool equal(In a,In b) {
  return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin());
}
unsigned hex_digit(char v) {
  if(v>='0' && v<='9')return static_cast<unsigned>(v-'0');
  if(v>='a' && v<='f')return static_cast<unsigned>(v-'a'+10);
  throw std::runtime_error("fixture hex");
}
Bytes hex(std::string_view text) {
  require(text.size()%2==0,"fixture hex length");Bytes result;
  for(std::size_t i=0;i<text.size();i+=2)
    result.push_back(static_cast<Byte>(16*hex_digit(text[i])+hex_digit(text[i+1])));
  return result;
}
Bytes pattern(std::size_t n,unsigned salt) {
  Bytes data(n);for(std::size_t i=0;i<n;++i)data[i]=static_cast<Byte>((i*31+i/7+salt)%256);
  return data;
}
// An independent MSB polynomial register, fed low bit first from each
// octet and explicitly bit-reversed at output. Not the producer's reflected
// shift or digest function. Both are checked against published wire examples.
std::array<Byte,4> reference_crc(In data) {
  std::uint32_t r=UINT32_C(0xffffffff);
  for(const auto b:data)for(unsigned bit=0;bit<8;++bit) {
    const auto incoming=(std::to_integer<unsigned>(b)>>bit)&1U;
    const auto high=(r>>31)&1U;
    r<<=1;
    if(high!=incoming)r^=UINT32_C(0x1edc6f41);
  }
  r^=UINT32_C(0xffffffff);
  std::uint32_t reflected=0;
  for(unsigned i=0;i<32;++i){reflected=(reflected<<1)|(r&1U);r>>=1;}
  return {static_cast<Byte>(reflected&255U),static_cast<Byte>((reflected>>8)&255U),
          static_cast<Byte>((reflected>>16)&255U),static_cast<Byte>((reflected>>24)&255U)};
}
#if defined(FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE)
void crc_table_basis() {
  std::array<Byte,2> pair{};
  std::size_t singles=0,pairs=0;
  for(unsigned first=0;first<256;++first) {
    pair[0]=static_cast<Byte>(first);
    const auto one=std::span<const Byte>(pair).first(1);
    require(equal(w::digest(one),reference_crc(one)),"CRC32C single octet");
    ++singles;
    for(unsigned second=0;second<256;++second) {
      pair[1]=static_cast<Byte>(second);
      require(equal(w::digest(pair),reference_crc(pair)),"CRC32C two octets");
      ++pairs;
    }
  }
  require(singles==256 && pairs==65536,"CRC32C basis roster");
}
#endif
void append(Bytes& out,In data){out.insert(out.end(),data.begin(),data.end());}
Header header(unsigned op) {
  Header h{};h[0]=static_cast<Byte>(op==3?67U:op);
  h[1]=Byte{128};h[16]=Byte{9}; // illustrative envelope only, no login/task admission
  return h;
}
Header declared(Header h,std::size_t n) {
  h[5]=static_cast<Byte>((n/65536)%256);h[6]=static_cast<Byte>((n/256)%256);
  h[7]=static_cast<Byte>(n%256);return h;
}
Bytes oracle(Policy p,Header h,In data,Byte pad=Byte{}) {
  h=declared(h,data.size());
  Bytes expected(h.begin(),h.end());
  if(p.header==Digest::crc32c)append(expected,reference_crc(h));
  const auto at=expected.size();
  if(!data.empty())append(expected,data);
  while(expected.size()%4)expected.push_back(pad);
  if(!data.empty() && p.data==Digest::crc32c) {
    const auto checksum=reference_crc(std::span(expected).subspan(at));append(expected,checksum);
  }
  return expected;
}
struct Counts {unsigned vectors=0,splits=0,crc=0,coalesced=0,wire_controls=0,
  bad_policy=0,bad_header=0,bad_digest=0,bad_emit=0,truncated=0;};
void published(Counts& counts) {
  const std::array<Bytes,5> inputs{
    Bytes(32),Bytes(32,Byte{255}),
    hex("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f"),
    hex("1f1e1d1c1b1a191817161514131211100f0e0d0c0b0a09080706050403020100"),
    hex("01c000000000000000000000000000001400000000000400000000140000001828000000000000000200000000000000")
  };
  const std::array<std::string_view,5> expected{"aa36918a","43aba862","4e79dd46",
    "5cdb3f11","563a96d9"};
  for(std::size_t i=0;i<inputs.size();++i) {
    const auto wanted=hex(expected[i]);
    require(equal(w::digest(inputs[i]),wanted) && equal(reference_crc(inputs[i]),wanted),
      "public RFC7143 Appendix A.4 exact CRC octets");
    ++counts.crc;
  }
  Header h{};require(inputs.back().size()==48,"published BHS extent");
  std::copy(inputs.back().begin(),inputs.back().end(),h.begin());
  const Policy p{Sender::initiator,Phase::full,Digest::crc32c,Digest::crc32c,16384};
  const auto encoded=Frame::emit(p,h,{});
  auto expected_frame=inputs.back();append(expected_frame,hex(expected.back()));
  require(encoded && equal(encoded->wire(),expected_frame) && encoded->data().empty(),
    "published actual 48+4, no data digest for absent data");
  Receiver rx(p);const auto result=rx.feed(expected_frame);
  const auto got=rx.take();
  require(result.code==Code::frame && result.consumed==52 && got &&
    equal(got->wire(),expected_frame),"published header framing");
}
void verify(const Frame& f,Policy p,unsigned op,In raw,In payload,Byte pad) {
  const auto h=p.header==Digest::crc32c?52U:48U;
  const auto padding=(4-payload.size()%4)%4;
  const auto total=h+payload.size()+padding+
    (!payload.empty() && p.data==Digest::crc32c?4U:0U);
  const auto l=f.layout();
  require(f.opcode()==op && l.opcode==op && l.length==payload.size() && l.padding==padding &&
    l.data_offset==h && l.data_end==h+payload.size()+padding && l.total==total &&
    equal(f.wire(),raw) && equal(f.header(),raw.first(48)) && equal(f.data(),payload) &&
    f.padding().size()==padding && std::all_of(f.padding().begin(),f.padding().end(),
      [pad](Byte x){return x==pad;}),"exact frame/payload/pad/extent");
}
void split(Policy p,unsigned op,const Bytes& wire,In payload,std::size_t at,Counts& counts) {
  require(at<=wire.size(),"fixture split");
  Receiver rx(p);
  const auto one=rx.feed(std::span(wire).first(at));
  require(one.consumed==at && one.code==(at==wire.size()?Code::frame:Code::need),
    "prefix exact incomplete/complete");
  if(at!=wire.size()) {
    require(!rx.take(),"no partial take");
    const auto next=rx.feed(std::span(wire).subspan(at));
    require(next.code==Code::frame && next.consumed==wire.size()-at,"suffix consumed exactly");
  }
  const auto busy=rx.feed(wire);require(busy.code==Code::busy && busy.consumed==0 &&
    rx.end()==Code::busy,"no replacement of held original");
  const auto f=rx.take();require(f && !rx.take(),"one frame ownership");
  verify(*f,p,op,wire,payload,Byte{});
  const auto empty=rx.feed({});
  require(empty.code==Code::need && empty.consumed==0 && rx.end()==Code::closed &&
    rx.feed(wire).code==Code::closed && !rx.take(),"clean bounded end");
  ++counts.splits;
}
void vector(Policy p,unsigned op,std::size_t n,bool all,Counts& counts) {
  const auto h=header(op);
  const auto data=pattern(n,op+static_cast<unsigned>(n%53));
  const auto expected=oracle(p,h,data);
  const auto emitted=Frame::emit(p,h,data);
  require(emitted.has_value(),"bounded vector emit");
  verify(*emitted,p,op,expected,data,Byte{});
  ++counts.vectors;
  if(all)for(std::size_t cut=0;cut<=expected.size();++cut)
    split(p,op,expected,data,cut,counts);
  else for(const auto cut:std::array<std::size_t,7>{0,1,47,48,expected.size()/2,
                                                    expected.size()-1,expected.size()})
    split(p,op,expected,data,cut,counts);
}
void matrix(Counts& counts) {
  for(const auto side:{Sender::initiator,Sender::target}) {
    const auto op=side==Sender::initiator?5U:37U;
    for(const auto hd:{Digest::none,Digest::crc32c})
      for(const auto dd:{Digest::none,Digest::crc32c}) {
        const Policy policy{side,Phase::full,hd,dd,16384};
        for(const auto n:std::array<std::size_t,5>{0,1,2,3,7})vector(policy,op,n,true,counts);
        for(const auto n:std::array<std::size_t,6>{4,512,8191,8192,16383,16384})
          vector(policy,op,n,false,counts);
      }
    const Policy login{side,Phase::login,Digest::none,Digest::none,8192};
    const auto login_op=side==Sender::initiator?3U:35U;
    for(const auto n:std::array<std::size_t,3>{0,1,7})vector(login,login_op,n,true,counts);
    vector(login,login_op,8192,false,counts);
  }
}
void wire_controls(Counts& counts) {
  const Policy both{Sender::initiator,Phase::full,Digest::crc32c,Digest::crc32c,16384};
  const auto a=pattern(3,3),b=pattern(512,4),c=pattern(4,5);
  const auto wa=oracle(both,header(5),a),wb=oracle(both,header(5),b),wc=oracle(both,header(5),c);
  auto combined=wa;append(combined,wb);append(combined,std::span(wc).first(17));
  Receiver coalesced(both);
  const auto first=coalesced.feed(combined);
  require(first.code==Code::frame && first.consumed==wa.size(),"coalesced first exact");
  const auto remaining=std::span(combined).subspan(first.consumed);
  require(coalesced.feed(remaining).code==Code::busy,"coalesced no implicit dequeue");
  const auto fa=coalesced.take();require(fa.has_value(),"coalesced original");
  verify(*fa,both,5,wa,a,Byte{});
  const auto second=coalesced.feed(remaining);
  require(second.code==Code::frame && second.consumed==wb.size(),"coalesced second exact");
  const auto fb=coalesced.take();require(fb.has_value(),"coalesced second owned");
  verify(*fb,both,5,wb,b,Byte{});verify(*fa,both,5,wa,a,Byte{});
  require(coalesced.feed(remaining.subspan(second.consumed)).code==Code::need &&
    coalesced.end()==Code::truncated && !coalesced.take(),"coalesced partial third not consumed as frame");
  counts.coalesced=2;
  // Receiver ignores generic reserved bits and accepts actual pad octets
  // (not payload); a digest covers those exact received bytes.
  for(const auto side:{Sender::initiator,Sender::target}) {
    const Policy p{side,Phase::full,Digest::crc32c,Digest::crc32c,16384};
    const auto op=side==Sender::initiator?5U:37U;
    auto h=header(op);h[0]=static_cast<Byte>(op|(side==Sender::initiator?128U:192U));
    const auto data=pattern(3,8);
    const auto raw=oracle(p,h,data,Byte{165});
    Receiver rx(p);const auto result=rx.feed(raw);const auto f=rx.take();
    require(result.code==Code::frame && result.consumed==raw.size() && f,
      "received real reserved/pad covered");
    verify(*f,p,op,raw,data,Byte{165});++counts.wire_controls;
  }
  // With only HeaderDigest, altered payload is not authenticated by it.
  const Policy hd{Sender::initiator,Phase::full,Digest::crc32c,Digest::none,16384};
  auto changed_data=a;changed_data[0]^=Byte{1};
  auto raw=oracle(hd,header(5),a);raw[52]^=Byte{1};
  Receiver receiver(hd);const auto status=receiver.feed(raw);const auto frame=receiver.take();
  require(status.code==Code::frame && frame,"header digest only");
  verify(*frame,hd,5,raw,changed_data,Byte{});++counts.wire_controls;
  // With only DataDigest, unrelated header bytes have no digest protection.
  const Policy dd{Sender::initiator,Phase::full,Digest::none,Digest::crc32c,16384};
  raw=oracle(dd,header(5),a);raw[17]^=Byte{1};
  Receiver just_data(dd);const auto data_status=just_data.feed(raw);const auto held=just_data.take();
  require(data_status.code==Code::frame && held,"data digest only");
  verify(*held,dd,5,raw,a,Byte{});++counts.wire_controls;
  const Policy small{Sender::initiator,Phase::full,Digest::none,Digest::none,512};
  const auto exactly=oracle(small,header(5),b);
  Receiver small_rx(small);const auto full=small_rx.feed(exactly);const auto sm=small_rx.take();
  require(full.code==Code::frame && sm,"actual declared receiver limit512");
  verify(*sm,small,5,exactly,b,Byte{});++counts.wire_controls;
  for(const auto op:std::array<unsigned,5>{2,6,34,38,49}) {
    const Policy p{op<32?Sender::initiator:Sender::target,Phase::full,
                   Digest::crc32c,Digest::crc32c,16384};
    auto h=header(op);if(op==2)h[0]|=Byte{64};
    const auto expected=oracle(p,h,{});
    const auto emitted=Frame::emit(p,h,{});
    require(emitted && expected.size()==52,"management/R2T zero data envelope");
    verify(*emitted,p,op,expected,{},Byte{});
    Receiver rx(p);const auto result=rx.feed(expected);const auto f=rx.take();
    require(result.code==Code::frame && result.consumed==52 && f,"zero data framed");
    verify(*f,p,op,expected,{},Byte{});++counts.wire_controls;
  }
}
void bad_header(Policy p,Header h,Code why,Counts& counts) {
  Bytes stream(h.begin(),h.end());const auto suffix=pattern(70,13);append(stream,suffix);
  Receiver rx(p);const auto f=rx.feed(stream);
  require(f.code==why && f.consumed==48 && rx.failure()==why && !rx.take(),
    "invalid/unsupported header exact consumed BHS");
  const auto again=rx.feed(suffix);
  require(again.code==Code::fenced && again.consumed==0 && rx.end()==Code::fenced,
    "no guessed resync");
  ++counts.bad_header;
}
void bad_digest(Policy p,Bytes bytes,Code why,std::size_t consumed,Counts& counts) {
  const auto suffix=pattern(70,9);append(bytes,suffix);
  Receiver rx(p);const auto f=rx.feed(bytes);
  require(f.code==why && f.consumed==consumed && rx.failure()==why && !rx.take(),
    "failed digest consumes only actual invalid envelope stage");
  require(rx.feed(suffix).code==Code::fenced,"digest fence persists");
  ++counts.bad_digest;
}
void refusals(Counts& counts) {
  const Policy i{Sender::initiator,Phase::full,Digest::crc32c,Digest::crc32c,16384};
  const Policy t{Sender::target,Phase::full,Digest::crc32c,Digest::crc32c,16384};
  const Policy login{Sender::initiator,Phase::login,Digest::none,Digest::none,8192};
  const Policy small{Sender::initiator,Phase::full,Digest::none,Digest::none,512};
  const auto data=pattern(3,6);
  auto invalid=i;
  const auto bad_policy=[&](Policy p){
    Receiver rx(p);const auto f=rx.feed(data);
    require(rx.failure()==Code::policy && f.code==Code::fenced && f.consumed==0 &&
      !rx.take() && !Frame::emit(p,header(5),data),"invalid policy no byte admission");
    ++counts.bad_policy;
  };
  invalid.sender=static_cast<Sender>(9);bad_policy(invalid);invalid=i;
  invalid.phase=static_cast<Phase>(9);bad_policy(invalid);invalid=i;
  invalid.header=static_cast<Digest>(9);bad_policy(invalid);invalid=i;
  invalid.data=static_cast<Digest>(9);bad_policy(invalid);invalid=i;
  invalid.receive_limit=511;bad_policy(invalid);invalid=i;
  invalid.receive_limit=16385;bad_policy(invalid);invalid=login;
  invalid.header=Digest::crc32c;bad_policy(invalid);invalid=login;
  invalid.data=Digest::crc32c;bad_policy(invalid);invalid=login;
  invalid.receive_limit=4096;bad_policy(invalid);
  bad_header(i,header(7),Code::opcode,counts);
  bad_header(i,header(37),Code::sender,counts);
  bad_header(t,header(1),Code::sender,counts);
  bad_header(i,header(3),Code::phase,counts);
  bad_header(login,header(5),Code::phase,counts);
  bad_header(t,header(35),Code::phase,counts);
  auto ahs=header(1);ahs[4]=Byte{1};bad_header(i,ahs,Code::unsupported,counts);
  auto wrong=header(5);wrong[4]=Byte{1};bad_header(i,wrong,Code::length,counts);
  wrong=header(49);wrong[4]=Byte{255};bad_header(t,wrong,Code::length,counts);
  bad_header(i,header(16),Code::unsupported,counts);
  bad_header(i,header(28),Code::unsupported,counts);
  bad_header(t,header(62),Code::unsupported,counts);
  bad_header(i,declared(header(5),16385),Code::budget,counts);
  bad_header(i,declared(header(5),0xffffff),Code::budget,counts);
  bad_header(login,declared(header(3),8193),Code::budget,counts);
  bad_header(small,declared(header(5),513),Code::budget,counts);
  bad_header(i,declared(header(2),1),Code::length,counts);
  bad_header(t,declared(header(34),1),Code::length,counts);
  bad_header(i,declared(header(6),1),Code::length,counts);
  bad_header(t,declared(header(38),1),Code::length,counts);
  bad_header(t,declared(header(49),1),Code::length,counts);
  auto raw=oracle(i,header(5),data);const auto size=raw.size();
  raw[48]^=Byte{1};bad_digest(i,raw,Code::header_digest,52,counts);
  raw=oracle(i,header(5),data);raw.back()^=Byte{1};bad_digest(i,raw,Code::data_digest,size,counts);
  raw=oracle(i,header(5),data);raw[55]^=Byte{1};bad_digest(i,raw,Code::data_digest,size,counts);
  raw=oracle(i,header(5),data);raw[0]^=Byte{128};bad_digest(i,raw,Code::header_digest,52,counts);
  const Policy dd{Sender::initiator,Phase::full,Digest::none,Digest::crc32c,16384};
  raw=oracle(dd,header(5),data);raw[48]^=Byte{1};
  bad_digest(dd,raw,Code::data_digest,raw.size(),counts);
  const auto bad_emit=[&](Policy p,Header h,In payload){
    require(!Frame::emit(p,h,payload),"invalid emitter no frame");++counts.bad_emit;
  };
  wrong=header(5);wrong[0]|=Byte{128};bad_emit(i,wrong,data);
  wrong=header(37);wrong[0]|=Byte{64};bad_emit(t,wrong,data);
  wrong=header(37);wrong[0]|=Byte{128};bad_emit(t,wrong,data);
  bad_emit(i,declared(header(5),1),data);
  bad_emit(i,ahs,{});
  const Bytes oversized(16385);bad_emit(i,header(5),oversized);
  bad_emit(login,header(5),data);bad_emit(t,header(49),data);
  // One complete 64-byte envelope with header AND data digest: all 63
  // nonempty proper prefixes are genuinely incomplete and cannot be taken.
  const auto seven=pattern(7,1);
  raw=oracle(i,header(5),seven);require(raw.size()==64,"fixed truncation cohort");
  for(std::size_t n=1;n<raw.size();++n) {
    Receiver rx(i);const auto fed=rx.feed(std::span(raw).first(n));
    require(fed.code==Code::need && fed.consumed==n && !rx.take() &&
      rx.end()==Code::truncated && rx.failure()==Code::truncated &&
      rx.feed(std::span(raw).subspan(n)).code==Code::fenced && !rx.take(),
      "actual truncated frame no implicit resync");
    ++counts.truncated;
  }
}
} // namespace
int main(int argc,char**) {
  if(argc!=1)return 2;
  try {
    Counts c;published(c);matrix(c);wire_controls(c);refusals(c);
    require(c.crc==5 && c.vectors==96 && c.splits==2932 && c.coalesced==2 &&
      c.wire_controls==10 && c.bad_policy==9 && c.bad_header==21 && c.bad_digest==5 &&
      c.bad_emit==8 && c.truncated==63,"preregister frame matrix");
#if defined(FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE)
    crc_table_basis();
    std::cout<<"bounded iSCSI CRC32C table basis: single=256 pair=65536\n";
#endif
    std::cout<<"bounded iSCSI framing: RFC CRC=5; vectors=96; splits=2932; coalesced=2; wire controls=10; policy=9; header=21; digest=5; emit=8; truncated=63\n";
    return 0;
  } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
