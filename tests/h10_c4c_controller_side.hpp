#pragma once
// Private C4c maintained controller terminal. The independently held
// supervisor's actual native proof is joined to the exact durable CLEAN
// and actual compact B2 report, then accepted only after natural exit.
// Original owned expression only under the existing Flitz-NC notice.
#include "h10_c4c_journal_process.hpp"

namespace flitzfs::detail::h10_c4c {
namespace ctl {
using Side=c::Packet;
constexpr std::size_t clean_at=160,report_at=1280,report_cap=2500;
static_assert(clean_at+ipc::record_bytes<report_at&&report_at+report_cap<Side{}.size());
constexpr std::array<std::byte,8> side_magic{std::byte{'F'},std::byte{'L'},std::byte{'T'},std::byte{'Z'},
    std::byte{'H'},std::byte{'4'},std::byte{'C'},std::byte{'S'}};
struct ReportProof {
  std::uint64_t writes=0,sequence=0,generation=0,initial_raw=0,final_raw=0;
  Digest trace{},seed{},raw{},logical{},decoded{};
};
inline std::optional<Digest> parse_digest(std::string_view value)noexcept{
  if(!c1::digest_text(value))return {};
  const auto nibble=[](char x){return static_cast<unsigned>(x<='9'?x-'0':x-'a'+10);};
  Digest out{};for(std::size_t i=0;i<out.size();++i)
    out[i]=static_cast<std::byte>((nibble(value[i*2])<<4U)|nibble(value[i*2+1]));
  return w::nonzero(out)?std::optional<Digest>{out}:std::nullopt;
}
inline std::optional<ReportProof> report_proof(std::string_view line)noexcept{
  if(line.size()>report_cap||!line.starts_with(c1::prefix)||!line.ends_with('\n'))return {};
  line.remove_prefix(c1::prefix.size());line.remove_suffix(1);
  std::array<std::string_view,70> values{};
  for(std::size_t i=0;i<values.size();++i){
    const auto at=line.find(' ');
    if((i+1==values.size())!=(at==line.npos))return {};
    const auto field=line.substr(0,at);
    const auto e=field.find('=');
    const auto key=i==21?std::string_view("independent_root_absence"):c1::report_keys[i];
    if(e==field.npos||field.substr(0,e)!=key)return {};
    const auto value=field.substr(e+1);
    if(value.empty()||!std::ranges::all_of(value,[](char x){
        return (x>='a'&&x<='z')||(x>='A'&&x<='Z')||(x>='0'&&x<='9')||x=='_';}))return {};
    auto fixed=c1::report_fixed[i];
    if(i==4)fixed="195";if(i==5)fixed="201328128";if(i==26)fixed="5";
    if(i==11){
      if(value.size()!=1||value[0]!=static_cast<char>(c::fixture_selected_root))return {};
    }else if(!fixed.empty()&&value!=fixed)return {};
    values[i]=value;
    if(at!=line.npos)line.remove_prefix(at+1);
  }
  std::array<std::uint64_t,22> nums{};
  for(unsigned i=29;i<=50;++i){
    const auto v=values[i];
    if(v.size()>10||(v.size()>1&&v.front()=='0')||
       !std::ranges::all_of(v,[](char x){return x>='0'&&x<='9';}))return {};
    auto& n=nums[i-29];
    const auto result=std::from_chars(v.data(),v.data()+v.size(),n);
    if(result.ec!=std::errc{}||result.ptr!=v.data()+v.size())return {};
  }
  const auto n=[&](unsigned i){return nums[i-29];};
  if(!(n(29)>0&&n(29)<=8192&&n(30)>0&&n(30)<=256&&n(31)<n(32)&&n(32)<=n(29)&&
    n(33)>0&&n(33)<=n(29)&&n(34)==n(33)&&n(35)==2*n(33)&&
    n(36)<n(37)&&n(37)<=n(38)&&n(39)<n(40)&&n(40)<=n(41)&&
    n(42)>0&&n(42)==n(43)&&n(43)<=n(30)&&n(44)>0&&n(44)<=n(33)&&
    n(45)>0&&n(45)<=67108864&&n(46)>0&&n(46)<=128ULL*1024*1024&&
    n(47)>0&&n(47)<=128ULL*1024*1024&&n(48)>0&&n(48)<=65536&&
    n(49)>=n(47)&&n(49)<=768ULL*1024*1024&&n(50)>0&&n(50)<=65536))return {};
  const auto trace=parse_digest(values[58]),seed=parse_digest(values[59]),raw=parse_digest(values[60]),
      logical=parse_digest(values[61]),decoded=parse_digest(values[62]),guest=parse_digest(values[63]);
  if(!trace||!seed||!raw||!logical||!decoded||!guest||*guest!=c::guest_final_sha)return {};
  return ReportProof{n(33),n(34),n(35),n(46),n(47),*trace,*seed,*raw,*logical,*decoded};
}
inline bool exact_retired(const ipc::Envelope& command,const PreparedReceipt& initial,
      const w::Attempt& worker,const RetiredReceipt& retired,const ReportProof& proof)noexcept{
  if(command.role!=ipc::Role::controller||command.direction!=ipc::Direction::command||
     !ipc::admitted(command)||!prepared_receipt(initial)||initial.pair!=command.pair||
     initial.seed.sha256!=command.seed_sha||initial.seed_stamp!=command.seed_stamp||
     !w::nonzero(worker)||worker==command.invocation||!w::nonzero(retired.trace)||
     !w::nonzero(retired.decoded_sha)||retired.decoded_sha==command.seed_sha||
     !retired.writes||retired.writes>c::trace_limit)return false;
  const auto old=d::convert(initial.closed),now=d::convert(retired.closed);
  const auto prior=c4::evaluate(initial.pair[0],initial.pair[1],initial.anchor);
  const auto expected_intent=c4::proposed_intent(prior,command.root,d::octets(worker));
  const auto intent=expected_intent?c4::encode(*expected_intent):std::nullopt;
  if(!old||!now||!intent||retired.intent!=*intent||!d::expected_carrier(initial.anchor,retired.closed)||
     !c4::observed_successor(*old,*now)||now->sequence-old->sequence!=retired.writes||
     now->generation-old->generation!=2*retired.writes)return false;
  const auto active=c4::evaluate(retired.intent,initial.pair[1],initial.anchor);
  const auto expected_clean=c4::proposed_clean(active,*now);
  const auto clean=expected_clean?c4::encode(*expected_clean):std::nullopt;
  return clean&&retired.clean==*clean&&proof.writes==retired.writes&&proof.sequence==retired.writes&&
      proof.generation==2*retired.writes&&proof.initial_raw==initial.closed.file.extent&&
      proof.final_raw==retired.closed.file.extent&&proof.trace==retired.trace&&proof.seed==command.seed_sha&&
      proof.raw==retired.closed.raw&&proof.logical==retired.closed.checkpoint.logical&&proof.decoded==retired.decoded_sha;
}
inline std::optional<Side> encode_report(std::string_view line,const ipc::Envelope& command,
      const ipc::Packet& authority,const PreparedReceipt& prepared,const w::Attempt& worker,
      const RetiredReceipt& retired)noexcept{
  const auto proof=report_proof(line);
  const auto expected=ipc::encode(command);
  if(!proof||!expected||*expected!=authority||!exact_retired(command,prepared,worker,retired,*proof))return {};
  Side side{};a::copy_bytes(side,0,side_magic);a::write_le(side,8,4,1);
  a::write_le(side,12,4,line.size());a::copy_bytes(side,16,ipc::digest(authority));
  a::copy_bytes(side,48,worker);a::copy_bytes(side,64,retired.trace);a::copy_bytes(side,96,retired.decoded_sha);
  a::copy_bytes(side,128,d::ipc::native(c4::full_link(retired.intent)));
  ipc::put_record(side,clean_at,retired.clean);
  for(std::size_t i=0;i<line.size();++i)side[report_at+i]=static_cast<std::byte>(static_cast<unsigned char>(line[i]));
  return side;
}
struct Report {
  std::string line;
  RetiredReceipt retired{};
  w::Attempt worker{};
};
inline std::optional<Report> decode_report(const Side& side,const ipc::Envelope& command,
      const ipc::Packet& authority,const PreparedReceipt& prepared){
  const auto n=a::read_le(side,12,4);
  if(a::bytes_at<8>(side,0)!=side_magic||a::read_le(side,8,4)!=1||!n||n>report_cap||
     a::bytes_at<32>(side,16)!=ipc::digest(authority))return {};
  Report result{};result.worker=a::bytes_at<16>(side,48);
  result.retired.trace=a::bytes_at<32>(side,64);result.retired.decoded_sha=a::bytes_at<32>(side,96);
  if(!ipc::get_record(side,clean_at,result.retired.clean))return {};
  const auto prior=c4::evaluate(prepared.pair[0],prepared.pair[1],prepared.anchor);
  const auto intent=c4::proposed_intent(prior,command.root,d::octets(result.worker));
  const auto intent_bytes=intent?c4::encode(*intent):std::nullopt;
  if(!intent_bytes||d::ipc::native(c4::full_link(*intent_bytes))!=a::bytes_at<32>(side,128))return {};
  result.retired.intent=*intent_bytes;
  const auto clean=c4::decode(result.retired.clean);
  const auto closed=clean?d::ipc::restore(*clean):std::nullopt;
  if(!closed||closed->checkpoint.accepted.sequence<prepared.closed.checkpoint.accepted.sequence)return {};
  result.retired.closed=*closed;
  result.retired.writes=closed->checkpoint.accepted.sequence-prepared.closed.checkpoint.accepted.sequence;
  result.line.resize(static_cast<std::size_t>(n));
  for(std::size_t i=0;i<result.line.size();++i)result.line[i]=static_cast<char>(std::to_integer<unsigned char>(side[report_at+i]));
  const auto canonical=encode_report(result.line,command,authority,prepared,result.worker,result.retired);
  if(!canonical||*canonical!=side)return {};
  return result;
}
inline Digest terminal_payload(const Side& side,const ipc::Packet& authority)noexcept{
  std::array<std::byte,32+Side{}.size()> joined{};
  a::copy_bytes(joined,0,ipc::digest(authority));a::copy_bytes(joined,32,side);
  return c::sha_domain(ipc::phase_terminal,joined);
}

} // namespace ctl
} // namespace flitzfs::detail::h10_c4c
