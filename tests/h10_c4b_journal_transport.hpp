#pragma once
// Private C4b engineering authority. Existing Stage A exact bounded page and
// process-frame primitives retained, distinct canonical packet and phases.
// New original expression owned by Efstratios Mitridis is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt; existing/derived/standard interfaces
// and historical grants remain unaffected. No native mount or owner path.
#include "h10_c4b_native_journal.hpp"

namespace flitzfs::detail::h10_c4b::ipc {
using Packet=a::Authority;
constexpr std::size_t digest_at=2016,record_at=120,body_extent=1008,record_digest_at=1128,
    link_at=1160,counts_at=1192,flags_at=1224;
static_assert(record_at+body_extent==record_digest_at&&record_digest_at+32==link_at&&
    link_at+32==counts_at&&counts_at+32==flags_at&&flags_at+4<digest_at);
static_assert(a::side_at+sizeof(Packet)+1792==w::section_bytes);
enum class Direction:std::uint32_t { command=1,terminal=2 };
enum class Role:std::uint32_t { advance=1,leave_intent=2,verify_clean=3,verify_recovery=4,wrong_anchor=5,wrong_checkpoint=6 };
struct Envelope {
  Direction direction=Direction::command;Role role=Role::advance;
  DWORD session=0;w::Attempt scenario{},invocation{};w::Birth parent{},child{};
  Digest command_join{};
  c::RecordBytes latest{};
  std::array<NativeCounts,2> counts{};
  std::uint32_t flags=0;
};
constexpr std::array<std::byte,8> magic{std::byte{'F'},std::byte{'L'},std::byte{'T'},std::byte{'Z'},
    std::byte{'C'},std::byte{'4'},std::byte{'B'},std::byte{'1'}};
constexpr std::string_view sha_domain="FLTZ-H10-C4B-IPC-v1";
template<std::size_t N> std::array<std::byte,N> native(const std::array<c::Byte,N>& value)noexcept{
  std::array<std::byte,N> out{};for(std::size_t i=0;i<N;++i)out[i]=std::byte{value[i]};return out;
}
inline Digest digest(const Packet& p)noexcept{
  w::Sha256 sha;Digest out{};
  std::array<unsigned char,sha_domain.size()+1> domain{};
  for(std::size_t i=0;i<sha_domain.size();++i)domain[i]=static_cast<unsigned char>(sha_domain[i]);
  if(!sha.start()||!sha.add(domain)||!b::sha_add(sha,std::span<const std::byte>(p).first(digest_at))||
      !sha.finish(out)||!w::nonzero(out))return {};
  return out;
}
inline bool count_equal(const NativeCounts& a0,const NativeCounts& b0)noexcept{
  return a0.reads==b0.reads&&a0.writes==b0.writes&&a0.flushes==b0.flushes&&a0.event_closes==b0.event_closes;
}
inline std::array<NativeCounts,2> expected_counts(Role r)noexcept{
  constexpr NativeCounts changed{2,1,1,3},read{1,0,0,1};
  switch(r){
    case Role::advance:return {changed,changed};
    case Role::leave_intent:return {changed,read};
    case Role::verify_clean:case Role::verify_recovery:return {read,read};
    case Role::wrong_anchor:return {};
    case Role::wrong_checkpoint:return {read,read};
  }
  return {};
}
inline std::uint32_t expected_flags(Role r)noexcept{
  switch(r){
    case Role::advance:return 7;
    case Role::leave_intent:return 1;
    case Role::verify_clean:case Role::verify_recovery:return 5;
    case Role::wrong_anchor:return 8;
    case Role::wrong_checkpoint:return 16;
  }
  return 0;
}
inline bool record_role(const c::Record& r,Role role,Direction direction)noexcept{
  switch(role){
    case Role::advance:
      return r.phase==c::Phase::clean&&r.journal_generation==(direction==Direction::command?1U:3U);
    case Role::leave_intent:
      return direction==Direction::command?(r.phase==c::Phase::clean&&r.journal_generation==1):
                                            (r.phase==c::Phase::intent&&r.journal_generation==2);
    case Role::verify_clean:case Role::wrong_checkpoint:return r.phase==c::Phase::clean&&r.journal_generation==3;
    case Role::verify_recovery:case Role::wrong_anchor:return r.phase==c::Phase::intent&&r.journal_generation==2;
  }
  return false;
}
inline bool admitted(const Envelope& en)noexcept{
  if((en.direction!=Direction::command&&en.direction!=Direction::terminal)||
     !w::nonzero(en.scenario)||!w::nonzero(en.invocation)||en.scenario==en.invocation||
     !en.parent.pid||!en.parent.creation||!en.child.pid||!en.child.creation||
     en.parent==en.child||en.parent.pid==en.child.pid)return false;
  const auto r=c::decode(en.latest);
  if(!r||!record_role(*r,en.role,en.direction)||!c::nonzero(c::full_link(en.latest)))return false;
  const auto terminal=en.direction==Direction::terminal;
  if(w::nonzero(en.command_join)!=terminal||en.flags!=(terminal?expected_flags(en.role):0))return false;
  const auto counts=terminal?expected_counts(en.role):std::array<NativeCounts,2>{};
  for(std::size_t i=0;i<2;++i)if(!count_equal(en.counts[i],counts[i]))return false;
  return true;
}
inline std::optional<Packet> encode(const Envelope& en)noexcept{
  if(!admitted(en))return {};
  Packet p{};a::copy_bytes(p,0,magic);
  a::write_le(p,8,4,1);a::write_le(p,12,4,static_cast<std::uint32_t>(en.direction));
  a::write_le(p,16,4,static_cast<std::uint32_t>(en.role));a::write_le(p,20,4,en.session);
  a::copy_bytes(p,24,en.scenario);a::copy_bytes(p,40,en.invocation);
  a::write_le(p,56,4,en.parent.pid);a::write_le(p,64,8,en.parent.creation);
  a::write_le(p,72,4,en.child.pid);a::write_le(p,80,8,en.child.creation);
  a::copy_bytes(p,88,en.command_join);
  // Only the canonical zero tail is omitted on this closed wire. Reconstruct
  // all 4096 bytes; both stored body digest and full-link are exact.
  for(std::size_t i=0;i<body_extent;++i)p[record_at+i]=std::byte{en.latest[i]};
  for(std::size_t i=0;i<32;++i)p[record_digest_at+i]=std::byte{en.latest[c::body_bytes+i]};
  a::copy_bytes(p,link_at,native(c::full_link(en.latest)));
  for(std::size_t i=0;i<en.counts.size();++i){
    const auto at=counts_at+16*i;const auto& k=en.counts[i];
    a::write_le(p,at,4,k.reads);a::write_le(p,at+4,4,k.writes);
    a::write_le(p,at+8,4,k.flushes);a::write_le(p,at+12,4,k.event_closes);
  }
  a::write_le(p,flags_at,4,en.flags);
  const auto d=digest(p);if(!w::nonzero(d))return {};
  a::copy_bytes(p,digest_at,d);return p;
}
inline std::optional<Envelope> decode(const Packet& p)noexcept{
  const auto d=digest(p);
  if(!w::nonzero(d)||d!=a::bytes_at<32>(p,digest_at)||a::bytes_at<8>(p,0)!=magic||
      a::read_le(p,8,4)!=1||a::read_le(p,12,4)<1||a::read_le(p,12,4)>2||
      a::read_le(p,16,4)<1||a::read_le(p,16,4)>6)return {};
  Envelope en{};
  en.direction=static_cast<Direction>(a::read_le(p,12,4));en.role=static_cast<Role>(a::read_le(p,16,4));
  en.session=static_cast<DWORD>(a::read_le(p,20,4));en.scenario=a::bytes_at<16>(p,24);
  en.invocation=a::bytes_at<16>(p,40);en.parent={static_cast<DWORD>(a::read_le(p,56,4)),a::read_le(p,64,8)};
  en.child={static_cast<DWORD>(a::read_le(p,72,4)),a::read_le(p,80,8)};
  en.command_join=a::bytes_at<32>(p,88);
  for(std::size_t i=0;i<body_extent;++i)en.latest[i]=std::to_integer<c::Byte>(p[record_at+i]);
  for(std::size_t i=0;i<32;++i)en.latest[c::body_bytes+i]=std::to_integer<c::Byte>(p[record_digest_at+i]);
  if(native(c::full_link(en.latest))!=a::bytes_at<32>(p,link_at))return {};
  for(std::size_t i=0;i<2;++i){
    const auto at=counts_at+16*i;
    en.counts[i]={static_cast<std::uint32_t>(a::read_le(p,at,4)),
      static_cast<std::uint32_t>(a::read_le(p,at+4,4)),static_cast<std::uint32_t>(a::read_le(p,at+8,4)),
      static_cast<std::uint32_t>(a::read_le(p,at+12,4))};
  }
  en.flags=static_cast<std::uint32_t>(a::read_le(p,flags_at,4));
  const auto check=encode(en);if(!check||*check!=p)return {};
  return en;
}
inline w::Frame hello(const Envelope& en,const Packet& packet)noexcept{
  return w::frame(w::Kind::hello,en.invocation,en.parent,a::bytes_at<32>(packet,digest_at));
}
inline w::Frame terminal(const Envelope& en,const Packet& packet)noexcept{
  return w::frame(w::Kind::terminal,en.invocation,en.child,a::bytes_at<32>(packet,digest_at));
}
inline bool joined(const Envelope& command,const Packet& packet,const Envelope& report)noexcept{
  return command.direction==Direction::command&&report.direction==Direction::terminal&&
    command.role==report.role&&command.session==report.session&&command.scenario==report.scenario&&
    command.invocation==report.invocation&&command.parent==report.parent&&command.child==report.child&&
    report.command_join==a::bytes_at<32>(packet,digest_at)&&admitted(report);
}
inline std::optional<TransferOutputSeal> restore(const c::Record& r)noexcept{
  if(!c::record_admitted(r)||r.phase==c::Phase::bootstrap)return {};
  const auto& a0=r.anchor;const auto& s=r.seal;TransferOutputSeal out{};
  out.file={{a0.carrier.volume,native(a0.carrier.file)},{a0.parent.volume,native(a0.parent.file)},
      static_cast<std::int64_t>(a0.carrier_created),static_cast<std::int64_t>(s.written),
      static_cast<std::int64_t>(s.changed),s.extent,s.attributes};
  out.profile={s.maximum_extent,s.allocation_unit,s.logical_sector,s.atomicity,s.performance,s.effective_atomicity,
      s.alignment_flags,s.profile_failure_unit,s.removable,s.sparse};
  out.contract={s.contract_failure_unit,s.flush_persists,s.isolated_range,s.isolated_tail};
  out.checkpoint.accepted={native(s.image),s.inode,s.sequence,s.generation,s.data_bytes,native(s.footer)};
  out.checkpoint.logical=native(s.logical);out.checkpoint.capacity=s.capacity;out.raw=native(s.raw);
  out.read_calls=s.read_calls;out.read_bytes=s.read_bytes;out.raw_pieces=s.raw_pieces;
  out.logical_pieces=s.logical_pieces;out.event_closes=s.event_closes;
  out.parent_closed=s.parent_closed;out.backing_closed=s.backing_closed;
  const auto checked=convert(out);
  return checked&&*checked==s&&expected_carrier(a0,out)?std::optional<TransferOutputSeal>{out}:std::nullopt;
}
inline bool exact_session(w::Birth parent,w::Birth child,DWORD expected)noexcept{
  DWORD pa=0,ca=0;
  return parent.pid&&child.pid&&parent.pid!=child.pid&&
      ProcessIdToSessionId(parent.pid,&pa)&&ProcessIdToSessionId(child.pid,&ca)&&pa==expected&&ca==expected;
}
inline std::optional<DWORD> self_session(w::Birth self)noexcept{
  DWORD session=0;return self.pid&&ProcessIdToSessionId(self.pid,&session)?std::optional<DWORD>{session}:std::nullopt;
}
} // namespace flitzfs::detail::h10_c4b::ipc
