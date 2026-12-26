#pragma once
// Private H10 C4e exact held-process command/terminal wire. Only newly
// authored copyrightable original expression owned by Efstratios Mitridis
// is designated under the existing Flitz-NC notice. Earlier C4b/Stage A
// transport helpers, standard interfaces, dependencies and historical
// grants retain independently applicable terms.
//
// The command intentionally contains NO C4/C4d journal/witness authority,
// slot bytes, generation, root selection or recovered status. Only the
// independently observed anchor holder, expected prior returned anchor
// hash, closed fixture kind and authenticated-by-custody process roles.
// Unkeyed packet SHA is integrity, not authentication.
#include "h10_c4e_native_anchor_scenario.hpp"
#include "h10_c4b_journal_transport.hpp"

namespace flitzfs::detail::h10_c4e::ipc {
using Packet=a::Authority;
constexpr std::array<std::byte,8> magic{std::byte{'F'},std::byte{'L'},std::byte{'T'},std::byte{'Z'},
    std::byte{'C'},std::byte{'4'},std::byte{'E'},std::byte{'1'}};
constexpr std::string_view sha_domain="FLTZ-H10-C4E-PERSISTED-ANCHOR-IPC-v1";
constexpr std::size_t holder_at=120,anchor_hash_at=216,latest_link_at=248,io_at=280,
    security_at=308,anchor_crypto_at=320,witness_crypto_at=332,observation_at=348,
    generation_at=352,retired_at=360,digest_at=2016;
static_assert(holder_at+96==anchor_hash_at&&anchor_hash_at+32==latest_link_at&&latest_link_at+32==io_at&&
    io_at+7*4==security_at&&security_at+3*4==anchor_crypto_at&&anchor_crypto_at+3*4==witness_crypto_at&&
    witness_crypto_at+4*4==observation_at&&observation_at+4==generation_at&&generation_at+8==retired_at&&
    retired_at+4<digest_at);
static_assert(a::side_at+sizeof(Packet)+1792==w::section_bytes);
enum class Direction:std::uint32_t { command=1,terminal=2 };
struct Envelope {
  Direction direction=Direction::command;Kind kind=Kind::clean;
  DWORD session=0;w::Attempt scenario{},invocation{};w::Birth parent{},child{};
  Digest command_join{};
  e::Holder expected_holder{};c::Digest expected_anchor_hash{};
  Receipt report{};
};
inline Digest digest(const Packet& p)noexcept{
  w::Sha256 sha;Digest out{};
  std::array<unsigned char,sha_domain.size()+1> domain{};
  for(std::size_t i=0;i<sha_domain.size();++i)domain[i]=static_cast<unsigned char>(sha_domain[i]);
  if(!sha.start()||!sha.add(domain)||!h10_b1::sha_add(sha,std::span<const std::byte>(p).first(digest_at))||
      !sha.finish(out)||!w::nonzero(out))return {};
  return out;
}
inline bool zero_security(const SecurityCounts& value)noexcept{
  return !value.owners&&!value.descriptors&&!value.known_frees;
}
inline bool zero_witness(const v::CryptoCounts& value)noexcept{
  return !value.owner_queries&&!value.protect_calls&&!value.unprotect_calls&&!value.known_frees;
}
inline bool zero_report(const Receipt& report)noexcept{
  return report.observation==Observed::none&&!report.generation&&!c::nonzero(report.anchor_hash)&&
      !c::nonzero(report.latest_link)&&report.io==Counts{}&&zero_security(report.security)&&
      anchor_crypto_exact(report.anchor_crypto,0,0,0)&&zero_witness(report.witness_crypto)&&
      !report.prior_creator_closed&&!report.retired;
}
inline bool expected_holder_admitted(Kind kind,const e::Holder& expected,const c::Digest& hash)noexcept{
  if(kind==Kind::wrong_acl)
    return expected.file==c::Identity{}&&expected.parent==c::Identity{}&&!expected.created&&!expected.parent_created&&
        c::nonzero(expected.owner_scope)&&!c::nonzero(hash);
  return e::holder_admitted(expected)&&c::nonzero(hash);
}
inline bool report_admitted(const Envelope& en)noexcept{
  const auto& report=en.report;
  if(report.observation!=expected_observation(en.kind)||report.prior_creator_closed)return false;
  if(en.kind==Kind::clean)
    return report.retired&&report.generation==1&&report.anchor_hash==en.expected_anchor_hash&&c::nonzero(report.latest_link)&&
        report.io==Counts{5,0,0,5,6,5,0}&&security_known(report.security)&&
        anchor_crypto_exact(report.anchor_crypto,0,1,1)&&witness_crypto_exact(report.witness_crypto,0,2,2);
  if(report.retired||report.generation||c::nonzero(report.anchor_hash)||c::nonzero(report.latest_link)||
     !zero_witness(report.witness_crypto))return false;
  if(en.kind==Kind::wrong_owner)
    return report.io==Counts{}&&zero_security(report.security)&&anchor_crypto_exact(report.anchor_crypto,0,0,0);
  if(!security_known(report.security))return false;
  if(en.kind==Kind::wrong_carrier)
    return report.io==Counts{1,0,0,1,0,0,0}&&anchor_crypto_exact(report.anchor_crypto,0,1,1);
  return (en.kind==Kind::wrong_holder||en.kind==Kind::wrong_acl)&&report.io==Counts{}&&
      anchor_crypto_exact(report.anchor_crypto,0,0,0);
}
inline bool admitted(const Envelope& en)noexcept{
  if((en.direction!=Direction::command&&en.direction!=Direction::terminal)||!kind_valid(en.kind)||
     !w::nonzero(en.scenario)||!w::nonzero(en.invocation)||en.scenario==en.invocation||
     !en.parent.pid||!en.parent.creation||!en.child.pid||!en.child.creation||
     en.parent==en.child||en.parent.pid==en.child.pid||
     !expected_holder_admitted(en.kind,en.expected_holder,en.expected_anchor_hash))return false;
  const auto terminal=en.direction==Direction::terminal;
  return w::nonzero(en.command_join)==terminal&&(terminal?report_admitted(en):zero_report(en.report));
}
inline void identity(Packet& p,std::size_t at,const c::Identity& id)noexcept{
  a::write_le(p,at,8,id.volume);
  a::copy_bytes(p,at+8,n::ipc::native(id.file));
}
inline c::Identity identity(const Packet& p,std::size_t at)noexcept{
  return {a::read_le(p,at,8),n::octets(a::bytes_at<16>(p,at+8))};
}
inline std::optional<Packet> encode(const Envelope& en)noexcept{
  if(!admitted(en))return {};
  Packet p{};a::copy_bytes(p,0,magic);
  a::write_le(p,8,4,1);a::write_le(p,12,4,static_cast<std::uint32_t>(en.direction));
  a::write_le(p,16,4,static_cast<std::uint32_t>(en.kind));a::write_le(p,20,4,en.session);
  a::copy_bytes(p,24,en.scenario);a::copy_bytes(p,40,en.invocation);
  a::write_le(p,56,4,en.parent.pid);a::write_le(p,64,8,en.parent.creation);
  a::write_le(p,72,4,en.child.pid);a::write_le(p,80,8,en.child.creation);
  a::copy_bytes(p,88,en.command_join);
  const auto& h=en.expected_holder;
  identity(p,holder_at,h.file);identity(p,holder_at+24,h.parent);
  a::write_le(p,holder_at+48,8,h.created);a::write_le(p,holder_at+56,8,h.parent_created);
  a::copy_bytes(p,holder_at+64,n::ipc::native(h.owner_scope));
  a::copy_bytes(p,anchor_hash_at,n::ipc::native(en.expected_anchor_hash));
  a::copy_bytes(p,latest_link_at,n::ipc::native(en.report.latest_link));
  const auto& r=en.report;
  const std::array io{r.io.reads,r.io.writes,r.io.flushes,r.io.events,r.io.files_closed,r.io.dirs_closed,r.io.share_conflicts};
  for(std::size_t i=0;i<io.size();++i)a::write_le(p,io_at+4*i,4,io[i]);
  const std::array security{r.security.owners,r.security.descriptors,r.security.known_frees};
  for(std::size_t i=0;i<security.size();++i)a::write_le(p,security_at+4*i,4,security[i]);
  const std::array anchor_crypto{r.anchor_crypto.protect,r.anchor_crypto.unprotect,r.anchor_crypto.known_frees};
  for(std::size_t i=0;i<anchor_crypto.size();++i)a::write_le(p,anchor_crypto_at+4*i,4,anchor_crypto[i]);
  const std::array witness_crypto{r.witness_crypto.owner_queries,r.witness_crypto.protect_calls,
      r.witness_crypto.unprotect_calls,r.witness_crypto.known_frees};
  for(std::size_t i=0;i<witness_crypto.size();++i)a::write_le(p,witness_crypto_at+4*i,4,witness_crypto[i]);
  a::write_le(p,observation_at,4,static_cast<std::uint32_t>(r.observation));
  a::write_le(p,generation_at,8,r.generation);a::write_le(p,retired_at,4,r.retired?1U:0U);
  const auto hash=digest(p);if(!w::nonzero(hash))return {};
  a::copy_bytes(p,digest_at,hash);return p;
}
inline std::optional<Envelope> decode(const Packet& p)noexcept{
  const auto hash=digest(p);
  if(!w::nonzero(hash)||hash!=a::bytes_at<32>(p,digest_at)||a::bytes_at<8>(p,0)!=magic||
      a::read_le(p,8,4)!=1||a::read_le(p,12,4)<1||a::read_le(p,12,4)>2||
      a::read_le(p,16,4)<1||a::read_le(p,16,4)>5||a::read_le(p,observation_at,4)>5||
      a::read_le(p,retired_at,4)>1)return {};
  Envelope en{};
  en.direction=static_cast<Direction>(a::read_le(p,12,4));en.kind=static_cast<Kind>(a::read_le(p,16,4));
  en.session=static_cast<DWORD>(a::read_le(p,20,4));en.scenario=a::bytes_at<16>(p,24);
  en.invocation=a::bytes_at<16>(p,40);
  en.parent={static_cast<DWORD>(a::read_le(p,56,4)),a::read_le(p,64,8)};
  en.child={static_cast<DWORD>(a::read_le(p,72,4)),a::read_le(p,80,8)};
  en.command_join=a::bytes_at<32>(p,88);
  auto& held=en.expected_holder;
  held.file=identity(p,holder_at);held.parent=identity(p,holder_at+24);
  held.created=a::read_le(p,holder_at+48,8);held.parent_created=a::read_le(p,holder_at+56,8);
  held.owner_scope=n::octets(a::bytes_at<32>(p,holder_at+64));
  en.expected_anchor_hash=n::octets(a::bytes_at<32>(p,anchor_hash_at));
  auto& r=en.report;r.latest_link=n::octets(a::bytes_at<32>(p,latest_link_at));
  const auto number=[&](std::size_t at){return static_cast<std::uint32_t>(a::read_le(p,at,4));};
  r.io={number(io_at),number(io_at+4),number(io_at+8),number(io_at+12),
      number(io_at+16),number(io_at+20),number(io_at+24)};
  r.security={number(security_at),number(security_at+4),number(security_at+8)};
  r.anchor_crypto={number(anchor_crypto_at),number(anchor_crypto_at+4),number(anchor_crypto_at+8)};
  r.witness_crypto={number(witness_crypto_at),number(witness_crypto_at+4),number(witness_crypto_at+8),number(witness_crypto_at+12)};
  r.observation=static_cast<Observed>(number(observation_at));r.generation=a::read_le(p,generation_at,8);
  r.retired=number(retired_at)==1;
  if(en.direction==Direction::terminal&&en.kind==Kind::clean)r.anchor_hash=en.expected_anchor_hash;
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
  const auto exact=encode(command);
  return exact&&*exact==packet&&command.direction==Direction::command&&report.direction==Direction::terminal&&
      command.kind==report.kind&&command.session==report.session&&command.scenario==report.scenario&&
      command.invocation==report.invocation&&command.parent==report.parent&&command.child==report.child&&
      command.expected_holder==report.expected_holder&&command.expected_anchor_hash==report.expected_anchor_hash&&
      report.command_join==a::bytes_at<32>(packet,digest_at)&&admitted(report);
}
inline bool exact_session(w::Birth parent,w::Birth child,DWORD expected)noexcept{
  return n::ipc::exact_session(parent,child,expected);
}
inline std::optional<DWORD> self_session(w::Birth self)noexcept{return n::ipc::self_session(self);}
} // namespace flitzfs::detail::h10_c4e::ipc
