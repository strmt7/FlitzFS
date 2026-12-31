#pragma once
// Original bounded RFC7143 envelope proof. No socket, login, task, SCSI,
// authentication, endpoint, or target. A framed PDU is not an accepted command.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace flitzfs::iscsi_frame_v1 {
using Byte=std::byte;
using In=std::span<const Byte>;
using Header=std::array<Byte,48>;
inline constexpr std::size_t bhs=48,digest_bytes=4,segment_cap=16384;
inline constexpr std::size_t login_limit=8192;
inline constexpr std::size_t wire_cap=bhs+digest_bytes+segment_cap+digest_bytes;
static_assert(segment_cap%4==0 && segment_cap<=0xffffff);
enum class Sender {initiator,target};
enum class Phase {login,full};
enum class Digest {none,crc32c};
struct Policy {
  Sender sender=Sender::initiator;Phase phase=Phase::login;
  Digest header=Digest::none,data=Digest::none;
  std::size_t receive_limit=login_limit;
};
inline bool valid(Policy p) noexcept {
  if((p.sender!=Sender::initiator && p.sender!=Sender::target) ||
     (p.phase!=Phase::login && p.phase!=Phase::full) ||
     (p.header!=Digest::none && p.header!=Digest::crc32c) ||
     (p.data!=Digest::none && p.data!=Digest::crc32c) ||
     p.receive_limit<512 || p.receive_limit>segment_cap)return false;
  // This private login framing cohort is fixed to the pre-negotiation
  // default limit, without any digest. It does not negotiate or transition.
  return p.phase!=Phase::login ||
     (p.receive_limit==login_limit && p.header==Digest::none && p.data==Digest::none);
}
inline unsigned octet(Byte v) noexcept{return std::to_integer<unsigned>(v);}
#if defined(FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE)
// Explicit bounded protocol research opt-in only: define
// FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE=1 (-D on GCC/Clang, /D on MSVC)
// consistently for every translation unit using this header in one executable.
// The ordinary build retains the bitwise CRC. CRC32C is not authentication.
#if FLITZFS_PRIVATE_ISCSI_CRC32C_TABLE != 1
#error "Private iSCSI CRC32C table requires exact definition 1"
#endif
inline constexpr std::array<std::uint32_t,256> crc32c_private_table=[]() constexpr {
  std::array<std::uint32_t,256> t{};
  for(std::size_t n=0;n<t.size();++n) {
    auto value=static_cast<std::uint32_t>(n);
    for(unsigned i=0;i<8;++i)
      value=(value>>1)^((value&1)?UINT32_C(0x82f63b78):UINT32_C(0));
    t[n]=value;
  }
  return t;
}();
static_assert(sizeof(crc32c_private_table)==1024);
inline std::uint32_t crc32c(In data) noexcept {
  std::uint32_t value=UINT32_C(0xffffffff);
  for(Byte b:data)
    value=(value>>8)^crc32c_private_table[(value^static_cast<std::uint32_t>(octet(b)))&255U];
  return value^UINT32_C(0xffffffff);
}
#else
inline std::uint32_t crc32c(In data) noexcept {
  // Reflected Castagnoli register; complement first/last and map explicitly
  // to the RFC7143 Appendix A.4 wire octets, not host integer byte order.
  std::uint32_t value=UINT32_C(0xffffffff);
  for(Byte b:data) {
    value^=static_cast<std::uint32_t>(octet(b));
    for(unsigned i=0;i<8;++i)
      value=(value>>1)^((value&1)?UINT32_C(0x82f63b78):UINT32_C(0));
  }
  return value^UINT32_C(0xffffffff);
}
#endif
inline std::array<Byte,4> digest(In data) noexcept {
  const auto value=crc32c(data);
  std::array<Byte,4> result{};
  for(unsigned i=0;i<4;++i)result[i]=static_cast<Byte>((value>>(8*i))&255U);
  return result;
}
inline bool matches_digest(In content,In proposed) noexcept {
  const auto expected=digest(content);
  return proposed.size()==expected.size() &&
    std::equal(expected.begin(),expected.end(),proposed.begin());
}
enum class Code {need,frame,busy,closed,fenced,policy,opcode,sender,phase,
  unsupported,length,budget,header_digest,data_digest,truncated};
struct Layout {
  unsigned opcode=0;std::size_t data_offset=0,length=0,padding=0,
    data_end=0,total=0;
};
struct Planned {Code code=Code::policy;Layout layout{};};
inline bool request_code(unsigned op) noexcept {
  return op<=6 || op==0x10 || (op>=0x1c && op<=0x1e);
}
inline bool response_code(unsigned op) noexcept {
  return (op>=0x20 && op<=0x26) || op==0x31 || op==0x32 ||
    (op>=0x3c && op<=0x3f);
}
inline bool no_data(unsigned op) noexcept {
  // Explicit RFC length-zero envelope cases only. Other opcode-specific
  // semantics, flags and sense are later dispatch work.
  return op==0x02 || op==0x06 || op==0x22 || op==0x26 || op==0x31;
}
inline Planned plan(Policy p,In bytes) noexcept {
  if(!valid(p))return {};
  if(bytes.size()!=bhs)return {Code::length,{}};
  const auto op=octet(bytes[0])&63U; // receiver ignores generic reserved bits
  const auto request=request_code(op),response=response_code(op);
  if(!request && !response)return {Code::opcode,{}};
  if((p.sender==Sender::initiator)!=request)return {Code::sender,{}};
  const bool login=op==0x03 || op==0x23;
  if((p.phase==Phase::login)!=login)return {Code::phase,{}};
  // This envelope supports no AHS. Only a SCSI Command may legitimately
  // supply one here. Neither truncate a longer CDB nor consume its payload.
  if(bytes[4]!=Byte{})return {op==0x01?Code::unsupported:Code::length,{}};
  if(op==0x10 || (op>=0x1c && op<=0x1e) || (op>=0x3c && op<=0x3e))
    return {Code::unsupported,{}};
  const auto length=(std::size_t(octet(bytes[5]))<<16) |
                    (std::size_t(octet(bytes[6]))<<8) | std::size_t(octet(bytes[7]));
  if(no_data(op) && length!=0)return {Code::length,{}};
  if(length>p.receive_limit)return {Code::budget,{}};
  const auto padding=(4-length%4)%4;
  const auto data_offset=bhs+(p.header==Digest::crc32c?digest_bytes:0);
  const auto trailer=length && p.data==Digest::crc32c?digest_bytes:0;
  if(data_offset>wire_cap || length>wire_cap-data_offset ||
     padding>wire_cap-data_offset-length ||
     trailer>wire_cap-data_offset-length-padding)return {Code::budget,{}};
  const auto end=data_offset+length+padding;
  return {Code::frame,{op,data_offset,length,padding,end,end+trailer}};
}
class Receiver;
class Frame final {
 public:
  Frame(const Frame&)=default;Frame(Frame&&)=default;
  Frame& operator=(const Frame&)=default;Frame& operator=(Frame&&)=default;
  static std::optional<Frame> emit(Policy p,Header header,In data) noexcept {
    if(!valid(p) || data.size()>p.receive_limit)return std::nullopt;
    // Canonical generic header only. Caller owns the opcode-specific fields
    // and must supply zero generic reserved bits and no prewritten lengths.
    const auto reserved=p.sender==Sender::initiator?128U:192U;
    if((octet(header[0])&reserved) ||
       std::any_of(header.begin()+4,header.begin()+8,[](Byte b){return b!=Byte{};}))
      return std::nullopt;
    const auto n=data.size();
    header[5]=static_cast<Byte>((n>>16)&255);header[6]=static_cast<Byte>((n>>8)&255);
    header[7]=static_cast<Byte>(n&255);
    const auto proposed=plan(p,header);
    if(proposed.code!=Code::frame)return std::nullopt;
    Frame f;f.layout_=proposed.layout;
    std::copy(header.begin(),header.end(),f.wire_.begin());
    if(p.header==Digest::crc32c) {
      const auto d=digest(header);std::copy(d.begin(),d.end(),f.wire_.begin()+bhs);
    }
    const auto at=f.layout_.data_offset;
    if(n)std::copy(data.begin(),data.end(),f.wire_.begin()+static_cast<std::ptrdiff_t>(at));
    // The value-initialized owned storage provides exactly zero sender pad.
    if(n && p.data==Digest::crc32c) {
      const auto d=digest(std::span(f.wire_).subspan(at,n+f.layout_.padding));
      std::copy(d.begin(),d.end(),f.wire_.begin()+static_cast<std::ptrdiff_t>(f.layout_.data_end));
    }
    return f;
  }
  In wire() const & noexcept{return std::span(wire_).first(layout_.total);}
  In wire() const &&=delete;
  In header() const & noexcept{return std::span(wire_).first(bhs);}
  In header() const &&=delete;
  In data() const & noexcept{return std::span(wire_).subspan(layout_.data_offset,layout_.length);}
  In data() const &&=delete;
  In padding() const & noexcept{
    return std::span(wire_).subspan(layout_.data_offset+layout_.length,layout_.padding);}
  In padding() const &&=delete;
  unsigned opcode() const noexcept{return layout_.opcode;}
  Layout layout() const noexcept{return layout_;}
 private:
  friend class Receiver;
  Frame()=default;
  Layout layout_{};
  std::array<Byte,wire_cap> wire_{};
};
struct Fed {Code code=Code::need;std::size_t consumed=0;};
class Receiver final {
 public:
  explicit Receiver(Policy policy) noexcept:policy_(policy) {
    if(!valid(policy_)){stage_=Stage::failed;failure_=Code::policy;}
  }
  Receiver(const Receiver&)=delete;Receiver& operator=(const Receiver&)=delete;
  Code failure() const noexcept{return failure_;}
  // Each call consumes only a prefix bounded by the current frame; caller
  // retains unconsumed input. No frame queue, peer-sized allocation or magic
  // search/resynchronization. No socket or task/terminal authority.
  Fed feed(In bytes) noexcept {
    if(stage_==Stage::failed)return {Code::fenced,0};
    if(stage_==Stage::ended)return {Code::closed,0};
    if(stage_==Stage::held)return {Code::busy,0};
    std::size_t used=0;
    for(;;) {
      const auto n=(std::min)(goal_-received_,bytes.size()-used);
      if(n)std::copy_n(bytes.begin()+static_cast<std::ptrdiff_t>(used),n,
                       wire_.begin()+static_cast<std::ptrdiff_t>(received_));
      received_+=n;used+=n;
      if(received_!=goal_)return {Code::need,used};
      if(stage_==Stage::basic) {
        const auto p=plan(policy_,std::span(wire_).first(bhs));
        if(p.code!=Code::frame)return fail(p.code,used);
        layout_=p.layout;
        if(policy_.header==Digest::crc32c) {
          stage_=Stage::header_check;goal_=layout_.data_offset;
        } else {stage_=Stage::body;goal_=layout_.total;}
      } else if(stage_==Stage::header_check) {
        if(!matches_digest(std::span(wire_).first(bhs),
                          std::span(wire_).subspan(bhs,digest_bytes)))
          return fail(Code::header_digest,used);
        stage_=Stage::body;goal_=layout_.total;
      } else {
        const auto length=layout_.length;
        if(length && policy_.data==Digest::crc32c &&
           !matches_digest(std::span(wire_).subspan(layout_.data_offset,length+layout_.padding),
                           std::span(wire_).subspan(layout_.data_end,digest_bytes)))
          return fail(Code::data_digest,used);
        stage_=Stage::held;return {Code::frame,used};
      }
    }
  }
  std::optional<Frame> take() noexcept {
    if(stage_!=Stage::held)return std::nullopt;
    Frame frame;frame.layout_=layout_;
    std::copy_n(wire_.begin(),received_,frame.wire_.begin());
    wire_.fill(Byte{});layout_={};received_=0;goal_=bhs;stage_=Stage::basic;
    return frame; // separately owned immutable bytes, not a task receipt
  }
  Code end() noexcept {
    if(stage_==Stage::failed)return Code::fenced;
    if(stage_==Stage::ended)return Code::closed;
    if(stage_==Stage::held)return Code::busy; // no discard of a completed frame
    if(received_!=0)return fail(Code::truncated,0).code;
    stage_=Stage::ended;return Code::closed;
  }
 private:
  enum class Stage {basic,header_check,body,held,failed,ended};
  Fed fail(Code why,std::size_t used) noexcept {
    wire_.fill(Byte{});layout_={};received_=0;goal_=bhs;
    stage_=Stage::failed;failure_=why;return {why,used};
  }
  const Policy policy_;Stage stage_=Stage::basic;Code failure_=Code::need;
  std::size_t received_=0,goal_=bhs;Layout layout_{};
  std::array<Byte,wire_cap> wire_{};
};
} // namespace flitzfs::iscsi_frame_v1
