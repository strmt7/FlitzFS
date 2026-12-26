#pragma once
// Private H10 C4c same-image preparation/read-only verification and
// controller authority packet. No process creation, native mount, or
// journal write in wire predicates. Unkeyed integrity, not authentication.
// Original owned expression only under the existing Flitz-NC notice.
#include "h10_c4c_mounted_journal.hpp"
#include "h10_c4b_journal_transport.hpp"

namespace flitzfs::detail::h10_c4c::ipc {
using Packet=c::Packet;
namespace prior=d::ipc;
constexpr std::size_t digest_at=3808,seed_stamp_at=280,record0_at=384,record_bytes=1072,record1_at=1456;
static_assert(seed_stamp_at+64<record0_at);
constexpr std::size_t record_prefix=1008,record_hash=1008,record_link=1040;
static_assert(record0_at+record_bytes==record1_at&&record1_at+record_bytes<digest_at);
static_assert(record_prefix==record_hash&&record_hash+32==record_link&&record_link+32==record_bytes);
static_assert(sizeof(Packet)==3840&&a::side_at+sizeof(Packet)==w::section_bytes);
constexpr std::string_view packet_domain="FLTZ-H10-C4C-HELD-JOURNAL-IPC-v1";
constexpr std::string_view input_domain="FLTZ-H10-C4C-HELD-INPUTS-v1";
constexpr std::string_view phase_ready="FLTZ-H10-C4C-CONTROLLER-READY-v1";
constexpr std::string_view phase_stop="FLTZ-H10-C4C-CONTROLLER-STOP-v1";
constexpr std::string_view phase_terminal="FLTZ-H10-C4C-CONTROLLER-TERMINAL-v1";
constexpr std::string_view process_terminal="FLTZ-H10-C4C-PREP-RECOVERY-TERMINAL-v1";
constexpr std::array<std::byte,8> magic{std::byte{'F'},std::byte{'L'},std::byte{'T'},std::byte{'Z'},
    std::byte{'H'},std::byte{'4'},std::byte{'C'},std::byte{'P'}};

struct Inputs {
  std::array<std::wstring,7> args; // stage, volume-id, disk, partition, length, guest, selected-root
  std::wstring volume,seed_hex;
};
inline bool seed_text_matches(std::wstring_view text,const Digest& value)noexcept{
  constexpr std::wstring_view alphabet=L"0123456789abcdef";
  if(text.size()!=2*value.size()||!w::nonzero(value))return false;
  for(std::size_t i=0;i<value.size();++i){
    const auto octet=std::to_integer<unsigned>(value[i]);
    if(text[2*i]!=alphabet[octet>>4U]||text[2*i+1]!=alphabet[octet&15U])return false;
  }
  return true;
}
inline std::optional<Digest> hash_inputs(const Inputs& in)noexcept{
  w::Sha256 sha;Digest result{};
  std::array<unsigned char,input_domain.size()+1> domain{};
  for(std::size_t i=0;i<input_domain.size();++i)domain[i]=static_cast<unsigned char>(input_domain[i]);
  if(!sha.start()||!sha.add(domain))return {};
  const auto add=[&](std::wstring_view value)noexcept{
    if(value.empty()||value.size()>1024)return false;
    std::array<std::byte,4> count{};
    const auto n=static_cast<std::uint32_t>(value.size());
    for(unsigned i=0;i<4;++i)count[i]=std::byte((n>>(8U*i))&255U);
    std::array<std::byte,2048> bytes{};
    for(std::size_t i=0;i<value.size();++i){
      const auto ch=static_cast<std::uint32_t>(value[i]);
      if(ch<L' '||ch==L'"'||ch>65535)return false;
      bytes[2*i]=std::byte(ch&255U);bytes[2*i+1]=std::byte(ch>>8U);
    }
    return b::sha_add(sha,count)&&b::sha_add(sha,std::span<const std::byte>(bytes).first(2*value.size()));
  };
  if(in.args.back().size()!=1||in.args.back()[0]!=static_cast<wchar_t>(c::fixture_selected_root))return {};
  for(const auto& v:in.args)if(!add(v))return {};
  if(!add(in.volume)||!add(in.seed_hex)||!sha.finish(result)||!w::nonzero(result))return {};
  return result;
}

enum class Direction:std::uint32_t { command=1,terminal=2 };
enum class Role:std::uint32_t { prepare=1,leave_intent=2,verify_clean=3,verify_recovery=4,refuse_writable=5,controller=6 };
struct Envelope {
  Direction direction=Direction::command;Role role=Role::prepare;
  DWORD session=0;w::Attempt invocation{};w::Birth parent{},child{};
  Digest input{},seed_sha{},command_join{},trace{},decoded_sha{};
  a::Stamp seed_stamp{};
  std::uint8_t root=c::fixture_selected_root,records=0;
  std::array<d::NativeCounts,2> counts{};
  std::uint32_t flags=0;
  std::array<c4::RecordBytes,2> pair{};
};
inline bool count_equal(const d::NativeCounts& x,const d::NativeCounts& y)noexcept{
  return x.reads==y.reads&&x.writes==y.writes&&x.flushes==y.flushes&&x.event_closes==y.event_closes;
}
inline std::array<d::NativeCounts,2> expected_counts(Role r,Direction direction)noexcept{
  if(direction!=Direction::terminal)return {};
  constexpr d::NativeCounts created{1,1,1,2},changed{2,1,1,3},read{1,0,0,1};
  switch(r){
    case Role::prepare:return {created,created};
    case Role::leave_intent:return {changed,read};
    case Role::verify_clean:case Role::verify_recovery:case Role::refuse_writable:return {read,read};
    case Role::controller:return {};
  }
  return {};
}
inline std::uint32_t expected_flags(Role r,Direction direction)noexcept{
  if(direction!=Direction::terminal)return 0;
  // Known journal close plus actual fixed initial or final cold, where
  // applicable. leave_intent explicitly has no carrier/provider reopen.
  switch(r){
    case Role::prepare:case Role::verify_recovery:return 3;
    case Role::leave_intent:return 1;
    case Role::verify_clean:return 5;
    case Role::refuse_writable:return 8; // observed refusal; journal retirement UNASSESSED
    case Role::controller:return 0;
  }
  return 0;
}
inline bool expected_pair(const Envelope& value)noexcept{
  const auto terminal=value.direction==Direction::terminal;
  if(value.role==Role::prepare&&!terminal){
    return value.records==0&&!c4::nonzero(value.pair[0])&&!c4::nonzero(value.pair[1]);
  }
  if(value.records!=2)return false;
  const auto r0=c4::decode(value.pair[0]),r1=c4::decode(value.pair[1]);
  if(!r0||!r1||r0->anchor!=r1->anchor)return false;
  const auto geometry=[](const c4::Record& row){return row.phase==c4::Phase::bootstrap||
      (row.seal.data_bytes==c::image_data&&row.seal.capacity==c::capacity);};
  if(!geometry(*r0)||!geometry(*r1)||r0->anchor.carrier.volume!=value.seed_stamp.file.volume||
     d::convert(value.seed_stamp.file)==r0->anchor.carrier||d::convert(value.seed_stamp.file)==r0->anchor.parent)return false;
  const auto pair=c4::evaluate(value.pair[0],value.pair[1],r0->anchor);
  if(!pair.latest())return false;
  switch(value.role){
    case Role::prepare:case Role::controller:
      return pair.state()==c4::PairState::clean_candidate&&pair.latest()->journal_generation==1;
    case Role::leave_intent:
      return terminal?(pair.state()==c4::PairState::recovery_only&&pair.latest()->journal_generation==2&&
                       pair.latest()->root==value.root&&pair.latest()->attempt==d::octets(value.invocation)):
                      (pair.state()==c4::PairState::clean_candidate&&pair.latest()->journal_generation==1);
    case Role::verify_clean:
      return pair.state()==c4::PairState::clean_candidate&&pair.latest()->journal_generation==3&&
             r0->root==value.root;
    case Role::verify_recovery:case Role::refuse_writable:
      return pair.state()==c4::PairState::recovery_only&&pair.latest()->journal_generation==2&&
             pair.latest()->root==value.root;
  }
  return false;
}
inline bool admitted(const Envelope& value)noexcept{
  if((value.direction!=Direction::command&&value.direction!=Direction::terminal)||
     value.role<Role::prepare||value.role>Role::controller||
     (value.role==Role::controller&&value.direction!=Direction::command)||
     !w::nonzero(value.invocation)||!value.parent.pid||!value.parent.creation||
     !value.child.pid||!value.child.creation||value.parent.pid==value.child.pid||
     value.root!=c::fixture_selected_root||!seed_stamp_admitted(value.seed_stamp)||!w::nonzero(value.input)||!w::nonzero(value.seed_sha)||
     !w::nonzero(value.decoded_sha)||w::nonzero(value.command_join)!=(value.direction==Direction::terminal)||
     value.flags!=expected_flags(value.role,value.direction)||!expected_pair(value))return false;
  if(value.role==Role::verify_clean){
    if(!w::nonzero(value.trace)||value.decoded_sha==value.seed_sha)return false;
  }else if(w::nonzero(value.trace)||value.decoded_sha!=value.seed_sha)return false;
  const auto counts=expected_counts(value.role,value.direction);
  for(std::size_t i=0;i<2;++i)if(!count_equal(value.counts[i],counts[i]))return false;
  return true;
}
inline void put_record(Packet& p,std::size_t at,const c4::RecordBytes& bytes)noexcept{
  for(std::size_t i=0;i<record_prefix;++i)p[at+i]=std::byte{bytes[i]};
  for(std::size_t i=0;i<32;++i)p[at+record_hash+i]=std::byte{bytes[c4::body_bytes+i]};
  a::copy_bytes(p,at+record_link,prior::native(c4::full_link(bytes)));
}
inline bool get_record(const Packet& p,std::size_t at,c4::RecordBytes& bytes)noexcept{
  for(std::size_t i=0;i<record_prefix;++i)bytes[i]=std::to_integer<c4::Byte>(p[at+i]);
  for(std::size_t i=0;i<32;++i)bytes[c4::body_bytes+i]=std::to_integer<c4::Byte>(p[at+record_hash+i]);
  return c4::decode(bytes).has_value()&&prior::native(c4::full_link(bytes))==a::bytes_at<32>(p,at+record_link);
}
inline std::optional<Packet> encode(const Envelope& value)noexcept{
  if(!admitted(value))return {};
  Packet p{};a::copy_bytes(p,0,magic);
  a::write_le(p,8,4,1);a::write_le(p,12,4,static_cast<std::uint32_t>(value.direction));
  a::write_le(p,16,4,static_cast<std::uint32_t>(value.role));a::write_le(p,20,4,value.session);
  a::copy_bytes(p,24,value.invocation);
  a::write_le(p,40,4,value.parent.pid);a::write_le(p,48,8,value.parent.creation);
  a::write_le(p,56,4,value.child.pid);a::write_le(p,64,8,value.child.creation);
  a::copy_bytes(p,72,value.input);a::copy_bytes(p,104,value.seed_sha);
  a::copy_bytes(p,136,value.command_join);a::write_le(p,168,1,value.root);
  a::write_le(p,169,1,value.records);
  for(std::size_t i=0;i<2;++i){
    const auto at=176+16*i;const auto& k=value.counts[i];
    a::write_le(p,at,4,k.reads);a::write_le(p,at+4,4,k.writes);
    a::write_le(p,at+8,4,k.flushes);a::write_le(p,at+12,4,k.event_closes);
  }
  a::copy_bytes(p,208,value.trace);a::copy_bytes(p,240,value.decoded_sha);a::write_le(p,272,4,value.flags);
  const auto& seed=value.seed_stamp;
  a::write_le(p,seed_stamp_at,8,seed.file.volume);a::copy_bytes(p,seed_stamp_at+8,seed.file.id);
  a::write_le(p,seed_stamp_at+24,8,seed.extent);a::write_le(p,seed_stamp_at+32,8,seed.creation);
  a::write_le(p,seed_stamp_at+40,8,seed.write);a::write_le(p,seed_stamp_at+48,8,seed.change);
  a::write_le(p,seed_stamp_at+56,4,seed.attrs);a::write_le(p,seed_stamp_at+60,4,seed.links);
  if(value.records==2){put_record(p,record0_at,value.pair[0]);put_record(p,record1_at,value.pair[1]);}
  const auto digest=c::sha_domain(packet_domain,std::span<const std::byte>(p).first(digest_at));
  if(!w::nonzero(digest))return {};
  a::copy_bytes(p,digest_at,digest);return p;
}
inline std::optional<Envelope> decode(const Packet& p)noexcept{
  if(a::bytes_at<8>(p,0)!=magic||a::read_le(p,8,4)!=1||
     a::read_le(p,12,4)<1||a::read_le(p,12,4)>2||
     a::read_le(p,16,4)<1||a::read_le(p,16,4)>6)return {};
  Envelope value{};
  value.direction=static_cast<Direction>(a::read_le(p,12,4));value.role=static_cast<Role>(a::read_le(p,16,4));
  value.session=static_cast<DWORD>(a::read_le(p,20,4));value.invocation=a::bytes_at<16>(p,24);
  value.parent={static_cast<DWORD>(a::read_le(p,40,4)),a::read_le(p,48,8)};
  value.child={static_cast<DWORD>(a::read_le(p,56,4)),a::read_le(p,64,8)};
  value.input=a::bytes_at<32>(p,72);value.seed_sha=a::bytes_at<32>(p,104);
  value.command_join=a::bytes_at<32>(p,136);value.root=static_cast<std::uint8_t>(a::read_le(p,168,1));
  value.records=static_cast<std::uint8_t>(a::read_le(p,169,1));
  for(std::size_t i=0;i<2;++i){
    const auto at=176+16*i;
    value.counts[i]={static_cast<std::uint32_t>(a::read_le(p,at,4)),static_cast<std::uint32_t>(a::read_le(p,at+4,4)),
      static_cast<std::uint32_t>(a::read_le(p,at+8,4)),static_cast<std::uint32_t>(a::read_le(p,at+12,4))};
  }
  value.trace=a::bytes_at<32>(p,208);value.decoded_sha=a::bytes_at<32>(p,240);
  value.flags=static_cast<std::uint32_t>(a::read_le(p,272,4));
  value.seed_stamp={{a::read_le(p,seed_stamp_at,8),a::bytes_at<16>(p,seed_stamp_at+8)},
    a::read_le(p,seed_stamp_at+24,8),a::read_le(p,seed_stamp_at+32,8),
    a::read_le(p,seed_stamp_at+40,8),a::read_le(p,seed_stamp_at+48,8),
    static_cast<DWORD>(a::read_le(p,seed_stamp_at+56,4)),static_cast<DWORD>(a::read_le(p,seed_stamp_at+60,4))};
  if(value.records==2&&(!get_record(p,record0_at,value.pair[0])||
       !get_record(p,record1_at,value.pair[1])))return {};
  const auto canonical=encode(value);if(!canonical||*canonical!=p)return {};
  return value;
}
inline Digest digest(const Packet& p)noexcept{return a::bytes_at<32>(p,digest_at);}
inline w::Frame hello(const Envelope& value,const Packet& p)noexcept{
  return w::frame(w::Kind::hello,value.invocation,value.parent,digest(p));
}
inline w::Frame ready(const Envelope& value,const Packet& p)noexcept{
  const auto d=c::sha_domain(phase_ready,digest(p));
  return w::nonzero(d)?w::frame(w::Kind::ready,value.invocation,value.child,d):w::Frame{};
}
inline w::Frame stop(const Envelope& value,const Packet& p)noexcept{
  const auto d=c::sha_domain(phase_stop,digest(p));
  return w::nonzero(d)?w::frame(w::Kind::stop,value.invocation,value.parent,d):w::Frame{};
}
inline w::Frame terminal(const Envelope& value,const Packet& p)noexcept{
  const auto d=c::sha_domain(process_terminal,p);
  return w::nonzero(d)?w::frame(w::Kind::terminal,value.invocation,value.child,d):w::Frame{};
}
inline bool joined(const Envelope& command,const Packet& p,const Envelope& report)noexcept{
  if(command.direction!=Direction::command||report.direction!=Direction::terminal||
     command.role!=report.role||command.session!=report.session||command.invocation!=report.invocation||
     command.parent!=report.parent||command.child!=report.child||command.input!=report.input||
     command.seed_sha!=report.seed_sha||command.seed_stamp!=report.seed_stamp||command.trace!=report.trace||
     command.decoded_sha!=report.decoded_sha||command.root!=report.root||
     report.command_join!=digest(p)||!admitted(report))return false;
  if(command.role==Role::verify_clean||command.role==Role::verify_recovery||command.role==Role::refuse_writable)
    return command.pair==report.pair;
  if(command.role==Role::leave_intent){
    const auto original=c4::decode(command.pair[1]);
    if(!original)return false;
    const auto prior_pair=c4::evaluate(command.pair[0],command.pair[1],original->anchor);
    const auto intent=c4::proposed_intent(prior_pair,command.root,d::octets(command.invocation));
    const auto bytes=intent?c4::encode(*intent):std::nullopt;
    return bytes&&report.pair[0]==*bytes&&report.pair[1]==command.pair[1];
  }
  return command.role==Role::prepare;
}
inline std::optional<PreparedReceipt> prepared(const Envelope& value)noexcept{
  if(!admitted(value)||(value.role!=Role::prepare&&value.role!=Role::controller&&
       !(value.role==Role::leave_intent&&value.direction==Direction::command))||value.records!=2)return {};
  const auto latest=c4::decode(value.pair[1]);
  const auto closed=latest?prior::restore(*latest):std::nullopt;
  if(!latest||!closed)return {};
  PreparedReceipt result{};
  result.closed=*closed;result.anchor=latest->anchor;result.pair=value.pair;result.seed_stamp=value.seed_stamp;
  result.seed={closed->checkpoint.logical,value.seed_sha,closed->checkpoint.accepted.trailer,65};
  return prepared_receipt(result)?std::optional<PreparedReceipt>{result}:std::nullopt;
}

} // namespace flitzfs::detail::h10_c4c::ipc
