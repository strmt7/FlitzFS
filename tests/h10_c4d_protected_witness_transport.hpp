#pragma once
// Private H10 C4d process-wire authority for the separate synthetic DPAPI
// witness fixture. Only new authored original expression is designated
// under the existing Flitz-NC notice; prior C4b/Stage A transport primitives,
// interfaces and historical grants retain their applicable terms.
// No provider or mount. Unkeyed packet SHA is integrity, not authentication;
// only independently held peer image/birth/session and restricted IPC
// custody can establish this fixture's expected authority.
#include "h10_c4d_native_witness_scenario.hpp"
#include "h10_c4b_journal_transport.hpp"

namespace flitzfs::detail::h10_c4d::ipc {
using Packet=a::Authority;
constexpr std::array<std::byte,8> magic{std::byte{'F'},std::byte{'L'},std::byte{'T'},std::byte{'Z'},
    std::byte{'C'},std::byte{'4'},std::byte{'D'},std::byte{'1'}};
constexpr std::string_view sha_domain="FLTZ-H10-C4D-PROTECTED-IPC-v1";
constexpr std::size_t anchor_at=120,anchor_prefix=232,anchor_digest_at=352,external_at=384,
    external_prefix=192,links_at=576,attempt_at=704,counts_at=720,crypto_at=744,
    observation_at=760,generation_at=768,digest_at=2016;
static_assert(anchor_at+anchor_prefix==anchor_digest_at&&anchor_digest_at+32==external_at&&
    external_at+external_prefix==links_at&&links_at+4*32==attempt_at&&attempt_at+16==counts_at&&
    counts_at+24==crypto_at&&crypto_at+16==observation_at&&generation_at+8<digest_at);
static_assert(a::side_at+sizeof(Packet)+1792==w::section_bytes);
enum class Direction:std::uint32_t { command=1,terminal=2 };
struct Envelope {
  Direction direction=Direction::command;ScenarioKind kind=ScenarioKind::clean;
  DWORD session=0;w::Attempt scenario{},invocation{};w::Birth parent{},child{};
  Digest command_join{};
  d::WitnessAuthority authority{};PairLinks links{};c::Id model_attempt{};
  Counts counts{};CryptoCounts crypto{};StateObservation observed=StateObservation::none;
  std::uint64_t generation=0;
};
inline Digest digest(const Packet& p)noexcept{
  w::Sha256 sha;Digest out{};
  std::array<unsigned char,sha_domain.size()+1> domain{};
  for(std::size_t i=0;i<sha_domain.size();++i)domain[i]=static_cast<unsigned char>(sha_domain[i]);
  if(!sha.start()||!sha.add(domain)||!b::sha_add(sha,std::span<const std::byte>(p).first(digest_at))||
      !sha.finish(out)||!w::nonzero(out))return {};
  return out;
}
inline bool crypto_equal(CryptoCounts a0,CryptoCounts b0)noexcept{
  return a0.owner_queries==b0.owner_queries&&a0.protect_calls==b0.protect_calls&&
      a0.unprotect_calls==b0.unprotect_calls&&a0.known_frees==b0.known_frees;
}
inline Counts terminal_counts(ScenarioKind kind)noexcept{
  return kind==ScenarioKind::wrong_slot?Counts{}:Counts{4,0,0,4,5,0};
}
inline CryptoCounts terminal_crypto(ScenarioKind kind)noexcept{
  return kind==ScenarioKind::wrong_slot?CryptoCounts{1,0,0,0}:CryptoCounts{5,0,2,2};
}
constexpr std::uint64_t terminal_generation(ScenarioKind kind)noexcept{
  return kind==ScenarioKind::clean?1U:kind==ScenarioKind::active?2U:0U;
}
inline bool admitted(const Envelope& en)noexcept{
  if((en.direction!=Direction::command&&en.direction!=Direction::terminal)||!kind_valid(en.kind)||
     !w::nonzero(en.scenario)||!w::nonzero(en.invocation)||en.scenario==en.invocation||
     !en.parent.pid||!en.parent.creation||!en.child.pid||!en.child.creation||
     en.parent==en.child||en.parent.pid==en.child.pid||!d::authority_admitted(en.authority)||
     !c::nonzero(en.model_attempt)||!nonzero_links(en.links))return false;
  auto bound=en.authority;
  // A deliberate final metadata-negative command is still a valid model
  // snapshot. Only its one expected external slot identity is changed.
  if(en.kind==ScenarioKind::wrong_slot)bound.slot0.file.back()^=c::Byte{0x80};
  if(!d::authority_admitted(bound)||!expected_links(bound,en.kind,en.model_attempt,en.links))return false;
  const auto terminal=en.direction==Direction::terminal;
  return w::nonzero(en.command_join)==terminal&&
      en.counts==(terminal?terminal_counts(en.kind):Counts{})&&
      crypto_equal(en.crypto,terminal?terminal_crypto(en.kind):CryptoCounts{})&&
      en.observed==(terminal?observation(en.kind):StateObservation::none)&&
      en.generation==(terminal?terminal_generation(en.kind):0);
}
inline std::optional<Packet> encode(const Envelope& en)noexcept{
  if(!admitted(en))return {};
  c::Record bootstrap{};bootstrap.anchor=en.authority.carrier;
  const auto anchor=c::encode(bootstrap);
  const auto external=d::expected_header(en.authority,0);
  if(!anchor||!external)return {};
  Packet p{};a::copy_bytes(p,0,magic);
  a::write_le(p,8,4,1);a::write_le(p,12,4,static_cast<std::uint32_t>(en.direction));
  a::write_le(p,16,4,static_cast<std::uint32_t>(en.kind));a::write_le(p,20,4,en.session);
  a::copy_bytes(p,24,en.scenario);a::copy_bytes(p,40,en.invocation);
  a::write_le(p,56,4,en.parent.pid);a::write_le(p,64,8,en.parent.creation);
  a::write_le(p,72,4,en.child.pid);a::write_le(p,80,8,en.child.creation);
  a::copy_bytes(p,88,en.command_join);
  // Canonical bootstrap prefix excludes only known zero bytes and retains
  // its exact existing digest. External header is exactly its first192
  // bytes with the remaining known zero tail restored on decode.
  for(std::size_t i=0;i<anchor_prefix;++i)p[anchor_at+i]=std::byte{(*anchor)[i]};
  for(std::size_t i=0;i<32;++i)p[anchor_digest_at+i]=std::byte{(*anchor)[c::body_bytes+i]};
  for(std::size_t i=0;i<external_prefix;++i)p[external_at+i]=std::byte{(*external)[i]};
  for(std::size_t i=0;i<en.links.size();++i)
    a::copy_bytes(p,links_at+32*i,n::ipc::native(en.links[i]));
  a::copy_bytes(p,attempt_at,n::ipc::native(en.model_attempt));
  const std::array counters{en.counts.reads,en.counts.writes,en.counts.flushes,en.counts.events,
      en.counts.closed,en.counts.share_conflicts};
  for(std::size_t i=0;i<counters.size();++i)a::write_le(p,counts_at+4*i,4,counters[i]);
  const std::array crypto{en.crypto.owner_queries,en.crypto.protect_calls,en.crypto.unprotect_calls,en.crypto.known_frees};
  for(std::size_t i=0;i<crypto.size();++i)a::write_le(p,crypto_at+4*i,4,crypto[i]);
  a::write_le(p,observation_at,4,static_cast<std::uint32_t>(en.observed));
  a::write_le(p,generation_at,8,en.generation);
  const auto hash=digest(p);if(!w::nonzero(hash))return {};
  a::copy_bytes(p,digest_at,hash);return p;
}
inline std::optional<Envelope> decode(const Packet& p)noexcept{
  const auto hash=digest(p);
  if(!w::nonzero(hash)||hash!=a::bytes_at<32>(p,digest_at)||a::bytes_at<8>(p,0)!=magic||
      a::read_le(p,8,4)!=1||a::read_le(p,12,4)<1||a::read_le(p,12,4)>2||
      a::read_le(p,16,4)<1||a::read_le(p,16,4)>4||a::read_le(p,observation_at,4)>4)return {};
  Envelope en{};
  en.direction=static_cast<Direction>(a::read_le(p,12,4));en.kind=static_cast<ScenarioKind>(a::read_le(p,16,4));
  en.session=static_cast<DWORD>(a::read_le(p,20,4));en.scenario=a::bytes_at<16>(p,24);
  en.invocation=a::bytes_at<16>(p,40);
  en.parent={static_cast<DWORD>(a::read_le(p,56,4)),a::read_le(p,64,8)};
  en.child={static_cast<DWORD>(a::read_le(p,72,4)),a::read_le(p,80,8)};
  en.command_join=a::bytes_at<32>(p,88);
  c::RecordBytes anchor{},external{};
  for(std::size_t i=0;i<anchor_prefix;++i)anchor[i]=std::to_integer<c::Byte>(p[anchor_at+i]);
  for(std::size_t i=0;i<32;++i)anchor[c::body_bytes+i]=std::to_integer<c::Byte>(p[anchor_digest_at+i]);
  for(std::size_t i=0;i<external_prefix;++i)external[i]=std::to_integer<c::Byte>(p[external_at+i]);
  const auto carrier=c::decode(anchor);
  if(!carrier||carrier->phase!=c::Phase::bootstrap)return {};
  auto& authority=en.authority;authority.carrier=carrier->anchor;
  using namespace c::wire;
  authority.authority=get<24,16>(external);authority.owner_scope=get<40,32>(external);
  authority.directory=id<72>(external);authority.slot0=id<96>(external);authority.slot1=id<120>(external);
  authority.directory_created=le<144,8>(external);authority.slot0_created=le<152,8>(external);
  authority.slot1_created=le<160,8>(external);authority.carrier_parent_created=le<184,8>(external);
  const auto canonical=d::expected_header(authority,0);
  if(!canonical||*canonical!=external)return {};
  for(std::size_t i=0;i<en.links.size();++i)en.links[i]=n::octets(a::bytes_at<32>(p,links_at+32*i));
  en.model_attempt=n::octets(a::bytes_at<16>(p,attempt_at));
  en.counts={static_cast<std::uint32_t>(a::read_le(p,counts_at,4)),
    static_cast<std::uint32_t>(a::read_le(p,counts_at+4,4)),
    static_cast<std::uint32_t>(a::read_le(p,counts_at+8,4)),
    static_cast<std::uint32_t>(a::read_le(p,counts_at+12,4)),
    static_cast<std::uint32_t>(a::read_le(p,counts_at+16,4)),
    static_cast<std::uint32_t>(a::read_le(p,counts_at+20,4))};
  en.crypto={static_cast<std::uint32_t>(a::read_le(p,crypto_at,4)),
    static_cast<std::uint32_t>(a::read_le(p,crypto_at+4,4)),
    static_cast<std::uint32_t>(a::read_le(p,crypto_at+8,4)),
    static_cast<std::uint32_t>(a::read_le(p,crypto_at+12,4))};
  en.observed=static_cast<StateObservation>(a::read_le(p,observation_at,4));
  en.generation=a::read_le(p,generation_at,8);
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
      command.authority==report.authority&&command.links==report.links&&command.model_attempt==report.model_attempt&&
      report.command_join==a::bytes_at<32>(packet,digest_at)&&admitted(report);
}
inline bool exact_session(w::Birth parent,w::Birth child,DWORD expected)noexcept{
  return n::ipc::exact_session(parent,child,expected);
}
inline std::optional<DWORD> self_session(w::Birth self)noexcept{return n::ipc::self_session(self);}
} // namespace flitzfs::detail::h10_c4d::ipc
