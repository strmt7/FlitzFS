#pragma once
// Private H10 C4d hosted nonprovider protected-witness owner. Only newly
// authored original expression owned by Efstratios Mitridis is designated
// under LICENSES/Flitz-Noncommercial-1.0.txt. Existing and derived helpers,
// standard interfaces, dependencies and historical grants retain their
// applicable terms. No publication, commercial or combined-work claim.
//
// This fixture protects synthetic canonical witness bytes using the stock
// current-user DPAPI route. No user path, owner credential, cross-user,
// machine-scope, impersonation, provider, driver or mount operation.
#include "h10_c4d_witness_model.hpp"
#include "h10_c4b_native_journal.hpp"
#include <dpapi.h>
#include <cstring>
#include <limits>
#include <memory>
#include <type_traits>

namespace flitzfs::detail::h10_c4d {
namespace c=c4;namespace d=c4d;namespace n=h10_c4b;namespace a=h10_a;
namespace b=h10_b1;namespace w=worker_transport;namespace fs=std::filesystem;
constexpr std::size_t protected_bytes=32768,header_bytes=64,cipher_cap=protected_bytes-header_bytes;
using Protected=std::array<c::Byte,protected_bytes>;
using Deadline=b::Deadline;
constexpr std::array<c::Byte,8> protected_magic{'F','L','T','Z','D','P','R','1'};
constexpr std::string_view owner_domain="FLTZ-H10-C4D-PRIMARY-SID-v1";
constexpr std::string_view entropy_domain="FLTZ-H10-C4D-DPAPI-ENTROPY-v1";
static_assert(sizeof(c::Byte)==sizeof(BYTE)&&protected_bytes<=65536&&sizeof(wchar_t)==2);
static_assert(!std::is_copy_constructible_v<a::ExplicitHandle>);

// This buffer is a temporary private input/output of the OS protection
// operation only. Erasure is process-memory hygiene, not evidence that
// the OS, compiler or machine has erased all copies of synthetic bytes.
template<class T> struct Scratch final {
  T value{};
  Scratch()=default;Scratch(const Scratch&)=delete;Scratch& operator=(const Scratch&)=delete;
  ~Scratch(){SecureZeroMemory(&value,sizeof(value));}
};
inline c::Digest domain_hash(std::string_view domain,std::span<const unsigned char> bytes)noexcept{
  if(domain!=owner_domain&&domain!=entropy_domain)return {};
  if(bytes.empty()||bytes.size()>65536||domain.size()>63)return {};
  Scratch<std::array<unsigned char,64>> tag;
  for(std::size_t i=0;i<domain.size();++i)tag.value[i]=static_cast<unsigned char>(domain[i]);
  w::Sha256 sha;Digest digest{};
  if(!sha.start()||!sha.add(std::span<unsigned char>(tag.value).first(domain.size()+1)))return {};
  Scratch<std::array<unsigned char,4096>> copy;
  if(bytes.size()>copy.value.size())return {};
  std::copy(bytes.begin(),bytes.end(),copy.value.begin());
  if(!sha.add(std::span<unsigned char>(copy.value).first(bytes.size()))||
     !sha.finish(digest)||!w::nonzero(digest))return {};
  return n::octets(digest);
}
inline c::Digest ciphertext_hash(std::span<const c::Byte> bytes)noexcept{
  if(bytes.empty()||bytes.size()>cipher_cap)return {};
  Scratch<std::array<unsigned char,cipher_cap>> scratch;
  std::copy(bytes.begin(),bytes.end(),scratch.value.begin());
  w::Sha256 sha;Digest digest{};
  return sha.start()&&sha.add(std::span<unsigned char>(scratch.value).first(bytes.size()))&&
     sha.finish(digest)&&w::nonzero(digest)?n::octets(digest):c::Digest{};
}

inline c::Digest owner_scope_sid(std::span<const unsigned char> sid)noexcept{
  if(sid.size()<8||sid.size()>SECURITY_MAX_SID_SIZE||sid[0]!=SID_REVISION||
     sid[1]>SID_MAX_SUB_AUTHORITIES||sid.size()!=8U+4U*static_cast<unsigned>(sid[1]))return {};
  Scratch<std::array<unsigned char,4+SECURITY_MAX_SID_SIZE>> framed;
  const auto length=static_cast<std::uint32_t>(sid.size());
  for(std::size_t i=0;i<4;++i)framed.value[i]=static_cast<unsigned char>(length>>(8*i));
  std::copy(sid.begin(),sid.end(),framed.value.begin()+4);
  return domain_hash(owner_domain,std::span<const unsigned char>(framed.value).first(4+length));
}

// No impersonation token can enter this route. Read only the current primary
// TokenUser, not credentials, privileges, account name or groups. SID bytes
// never leave this temporary buffer. The digest identifies a scope, not a key
// or an independent authentication/authorization oracle. It intentionally
// does not bind a transient PID, logon session ID or token LUID.
inline std::optional<c::Digest> current_owner(const Deadline& limit)noexcept{
  if(!limit.live())return {};
  HANDLE thread=nullptr;
  SetLastError(ERROR_SUCCESS);
  if(OpenThreadToken(GetCurrentThread(),TOKEN_QUERY,TRUE,&thread)){
    a::ExplicitHandle unexpected;if(unexpected.take(thread))(void)unexpected.close();return {};
  }
  if(GetLastError()!=ERROR_NO_TOKEN)return {};
  a::ExplicitHandle token;HANDLE raw=nullptr;
  if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw)||!token.take(raw)||
     !w::flag_exact(token.get(),false))return {};
  TOKEN_TYPE type{};DWORD type_extent=0;
  const bool primary=GetTokenInformation(token.get(),TokenType,&type,static_cast<DWORD>(sizeof(type)),&type_extent)&&
      type_extent==sizeof(type)&&type==TokenPrimary;
  DWORD extent=0;SetLastError(ERROR_SUCCESS);
  const bool sized=primary&&GetTokenInformation(token.get(),TokenUser,nullptr,0,&extent)==FALSE&&
      GetLastError()==ERROR_INSUFFICIENT_BUFFER&&extent>=sizeof(TOKEN_USER)&&extent<=4096;
  alignas(TOKEN_USER) Scratch<std::array<unsigned char,4096>> storage;
  std::optional<c::Digest> result;
  if(sized&&limit.live()){
    DWORD actual=0;
    if(GetTokenInformation(token.get(),TokenUser,storage.value.data(),extent,&actual)&&
       actual>=sizeof(TOKEN_USER)&&actual<=extent){
      TOKEN_USER user{};std::memcpy(&user,storage.value.data(),sizeof(user));
      const auto base=reinterpret_cast<std::uintptr_t>(storage.value.data());
      const auto sid=reinterpret_cast<std::uintptr_t>(user.User.Sid);
      // The fixed SID prefix is eight bytes; check subauthority count and
      // complete extent before asking native SID functions to read it.
      if(sid>=base&&sid-base>=sizeof(TOKEN_USER)&&sid-base<=actual&&
         sid%alignof(DWORD)==0&&actual-(sid-base)>=8){
        const auto offset=static_cast<std::size_t>(sid-base);
        const auto sub=storage.value[offset+1];
        const auto length=8U+4U*static_cast<unsigned>(sub);
        if(sub<=SID_MAX_SUB_AUTHORITIES&&length<=actual-offset&&
           IsValidSid(user.User.Sid)&&GetLengthSid(user.User.Sid)==length){
          const auto digest=owner_scope_sid(
              std::span<const unsigned char>(storage.value).subspan(offset,length));
          if(c::nonzero(digest))result=digest;
        }
      }
      SecureZeroMemory(&user,sizeof(user));
    }
  }
  if(!token.close()||!limit.live())return {};
  return result;
}
inline c::Digest entropy(const d::WitnessAuthority& expected,std::uint32_t slot)noexcept{
  const auto header=d::expected_header(expected,slot);
  if(!header)return {};
  // All independent anchor/slot identities including the complete carrier
  // anchor enter this domain. The full canonical capsule header includes
  // owner scope, authority and slot. The C4 anchor is reconstructed explicitly
  // into a valid bootstrap record rather than copying a padded C++ struct.
  c::Record bootstrap{};bootstrap.anchor=expected.carrier;
  const auto canonical=c::encode(bootstrap);
  if(!canonical)return {};
  std::array<unsigned char,224> material{};
  std::copy_n(header->begin(),192,material.begin());
  const auto link=c::full_link(*canonical);
  std::copy(link.begin(),link.end(),material.begin()+192);
  return domain_hash(entropy_domain,material);
}
inline void put32(Protected& p,std::size_t at,std::uint32_t v)noexcept{
  for(std::size_t i=0;i<4;++i)p[at+i]=static_cast<c::Byte>(v>>(8*i));
}
inline std::uint32_t get32(const Protected& p,std::size_t at)noexcept{
  std::uint32_t v=0;for(std::size_t i=0;i<4;++i)v|=static_cast<std::uint32_t>(p[at+i])<<(8*i);return v;
}
inline std::optional<Protected> outer(std::uint32_t slot,std::span<const c::Byte> cipher)noexcept{
  if(slot>1||cipher.empty()||cipher.size()>cipher_cap)return {};
  const auto hash=ciphertext_hash(cipher);if(!c::nonzero(hash))return {};
  Protected result{};
  std::copy(protected_magic.begin(),protected_magic.end(),result.begin());
  put32(result,8,1);put32(result,12,static_cast<std::uint32_t>(protected_bytes));
  put32(result,16,slot);put32(result,20,static_cast<std::uint32_t>(cipher.size()));
  std::copy(hash.begin(),hash.end(),result.begin()+24);
  std::copy(cipher.begin(),cipher.end(),result.begin()+header_bytes);
  return result;
}
enum class OuterStatus { valid,refused,unknown };
struct OuterExtent {OuterStatus status=OuterStatus::refused;std::size_t bytes=0;};
inline OuterExtent outer_extent(const Protected& p,std::uint32_t slot)noexcept{
  if(slot>1||!std::equal(protected_magic.begin(),protected_magic.end(),p.begin())||
     get32(p,8)!=1||get32(p,12)!=protected_bytes||get32(p,16)!=slot)return {};
  const auto size=static_cast<std::size_t>(get32(p,20));
  if(!size||size>cipher_cap||
     std::ranges::any_of(std::span<const c::Byte>(p).subspan(56,8),[](c::Byte x){return x!=0;})||
     std::ranges::any_of(std::span<const c::Byte>(p).subspan(header_bytes+size),[](c::Byte x){return x!=0;}))return {};
  const auto hash=ciphertext_hash(std::span<const c::Byte>(p).subspan(header_bytes,size));
  if(!c::nonzero(hash))return {OuterStatus::unknown,0};
  if(!std::equal(hash.begin(),hash.end(),p.begin()+24))return {};
  return {OuterStatus::valid,size};
}

enum class CryptoStatus { accepted,refused,unknown };
struct CryptoCounts {std::uint32_t owner_queries=0,protect_calls=0,unprotect_calls=0,known_frees=0;};
// LocalAlloc output returned by DPAPI, not by an external data source.
// Only read/wipe a bounded extent after it is corroborated by LocalSize;
// an unexpected allocation/cleanup result is UNKNOWN, no repeated free.
class LocalOutput final {
 public:
  LocalOutput()=default;LocalOutput(const LocalOutput&)=delete;LocalOutput& operator=(const LocalOutput&)=delete;
  DATA_BLOB* target()noexcept{return &blob_;}
  bool empty()const noexcept{return !blob_.pbData&&!blob_.cbData;}
  std::optional<std::span<const c::Byte>> span()noexcept{
    if(entered_||!blob_.pbData||!blob_.cbData||blob_.cbData>cipher_cap)return {};
    entered_=true;
    const auto extent=LocalSize(blob_.pbData);
    if(extent<blob_.cbData||extent>protected_bytes)return {};
    extent_=extent;
    return std::span<const c::Byte>(blob_.pbData,blob_.cbData);
  }
  bool close()noexcept{
    if(!entered_||!extent_||!blob_.pbData||closed_)return false;
    closed_=true;auto ptr=std::exchange(blob_.pbData,nullptr);blob_.cbData=0;
    SecureZeroMemory(ptr,extent_);
    return LocalFree(ptr)==nullptr;
  }
 private:
  DATA_BLOB blob_{};SIZE_T extent_=0;bool entered_=false,closed_=false;
};
class Protection final {
 public:
  bool owner_is(const c::Digest& expected,const Deadline& limit)noexcept{
    if(unknown_||counts_.owner_queries>=64||!c::nonzero(expected))return fail();
    ++counts_.owner_queries;
    const auto owner=current_owner(limit);
    if(!owner)return fail();
    if(*owner!=expected){owner_mismatch_=true;return fail();}
    return true;
  }
  bool protect(const d::WitnessAuthority& expected,std::uint32_t slot,const c::RecordBytes& record,
      Protected& result,const Deadline& limit)noexcept{
    if(unknown_||counts_.protect_calls>=2||!owner_is(expected.owner_scope,limit))return fail();
    auto candidate=d::encode_plaintext(expected,slot,record);
    const auto ent=entropy(expected,slot);
    if(!candidate||!c::nonzero(ent)||!limit.live())return fail();
    Scratch<d::Plaintext> plaintext;plaintext.value=*candidate;
    SecureZeroMemory(candidate->data(),candidate->size());
    Scratch<c::Digest> salt;salt.value=ent;
    DATA_BLOB input{static_cast<DWORD>(plaintext.value.size()),plaintext.value.data()};
    DATA_BLOB optional{static_cast<DWORD>(salt.value.size()),salt.value.data()};
    LocalOutput output;++counts_.protect_calls;
    // Exact current-user DPAPI; no audit, local-machine, prompt, UI, key
    // derivation, account change or fallback. Optional entropy is public.
    if(!CryptProtectData(&input,nullptr,&optional,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,output.target()))return fail();
    const auto bytes=output.span();if(!bytes)return fail();
    const auto protected_slot=outer(slot,*bytes);
    if(!output.close())return fail();++counts_.known_frees;
    if(!protected_slot||!owner_is(expected.owner_scope,limit))return fail();
    result=*protected_slot;return true;
  }
  CryptoStatus open(const d::WitnessAuthority& expected,std::uint32_t slot,const Protected& protected_slot,
      c::RecordBytes& record,const Deadline& limit)noexcept{
    if(unknown_)return CryptoStatus::unknown;
    const auto extent=outer_extent(protected_slot,slot);
    // Closed format and exact expected slot before any DPAPI or token call.
    if(extent.status==OuterStatus::unknown)return bad();
    if(extent.status!=OuterStatus::valid)return CryptoStatus::refused;
    const auto ent=entropy(expected,slot);
    if(!c::nonzero(ent))return CryptoStatus::refused;
    if(counts_.unprotect_calls>=16||!owner_is(expected.owner_scope,limit))return bad();
    Scratch<std::array<c::Byte,cipher_cap>> cipher;
    std::copy_n(protected_slot.begin()+header_bytes,extent.bytes,cipher.value.begin());
    Scratch<c::Digest> salt;salt.value=ent;
    DATA_BLOB input{static_cast<DWORD>(extent.bytes),cipher.value.data()};
    DATA_BLOB optional{static_cast<DWORD>(salt.value.size()),salt.value.data()};
    LocalOutput output;++counts_.unprotect_calls;
    const auto ok=CryptUnprotectData(&input,nullptr,&optional,nullptr,nullptr,
        CRYPTPROTECT_UI_FORBIDDEN,output.target());
    if(!ok){
      // A known OS refusal (no allocated output) is not accepted data. Do
      // not infer exact error, other-user protection or successful cleanup
      // of unexpected allocations. No fallback or second unprotect.
      if(!output.empty()||!owner_is(expected.owner_scope,limit))return bad();
      return CryptoStatus::refused;
    }
    const auto bytes=output.span();if(!bytes)return bad();
    std::optional<c::RecordBytes> decoded;
    if(bytes->size()==d::capsule_bytes){
      Scratch<d::Plaintext> plaintext;
      std::copy(bytes->begin(),bytes->end(),plaintext.value.begin());
      decoded=d::decode_plaintext(expected,slot,plaintext.value);
    }
    if(!output.close())return bad();++counts_.known_frees;
    if(!owner_is(expected.owner_scope,limit))return bad();
    if(!decoded)return CryptoStatus::refused;
    record=*decoded;return CryptoStatus::accepted;
  }
  CryptoCounts counts()const noexcept{return counts_;}
  bool exact_owner_mismatch()const noexcept{return unknown_&&owner_mismatch_;}
 private:
  bool fail()noexcept{unknown_=true;return false;}
  CryptoStatus bad()noexcept{unknown_=true;return CryptoStatus::unknown;}
  CryptoCounts counts_{};bool unknown_=false,owner_mismatch_=false;
};

// One exclusive ordinary file, fixed extent, at most one write and flush.
// Exact held identity and stable stamp precede every read and known close.
// On ambiguous I/O retain heap cell/event and owning handle; no cancellation,
// destructor close, retry or successor. Native disk flush is not physical
// power-loss atomicity. This is separate from the C4b production-shaped
// owner; old 4096-byte journal behavior is never generalized or modified.
template<std::size_t N> class Slot final {
  static_assert(N==protected_bytes||N==sizeof(c::RecordBytes));
 public:
  using Body=std::array<c::Byte,N>;
  bool open(const fs::path& path,bool create,const Deadline& limit){
    if(entered_)return fail();entered_=true;
    if(!a::ordinary_local(path)||!limit.live())return fail();
    path_=path;created_=create;
    if(!owner_.take(CreateFileW(path.c_str(),create?(GENERIC_READ|GENERIC_WRITE):GENERIC_READ,0,
       nullptr,create?CREATE_NEW:OPEN_EXISTING,n::regular_flags,nullptr))||
       !w::flag_exact(owner_.get(),false)||!observe(stamp_)||stamp_.extent!=(create?0:N)||!limit.live())return fail();
    return true;
  }
  bool repeat(const Deadline& limit)noexcept{
    a::Stamp now{};
    if(!owner_.owned()||pending_||!limit.live()||!observe(now)||now!=stamp_)return fail();
    return true;
  }
  // During the one admitted write only extent and timestamps may change.
  // Re-observe actual held metadata, not merely the cached original stamp.
  bool repeat_identity(const Deadline& limit)noexcept{
    a::Stamp now{};
    if(!owner_.owned()||pending_||!limit.live()||!observe(now)||
       now.file!=stamp_.file||now.creation!=stamp_.creation||now.attrs!=stamp_.attrs||now.links!=stamp_.links||
       now.extent!=(created_&&counts_.writes?N:stamp_.extent)||!limit.live())return fail();
    return true;
  }
  bool read(Body& out,const Deadline& limit)noexcept{
    if(stamp_.extent!=N||counts_.reads||!repeat(limit))return fail();
    Body result{};
    if(!operation(false,result,limit)||!repeat(limit))return fail();
    out=result;return true;
  }
  template<class Authority> requires std::is_nothrow_invocable_r_v<bool,Authority&>
  bool publish(const Body& body,const Deadline& limit,Authority authority)noexcept{
    if(!created_||counts_.writes||counts_.flushes||stamp_.extent||!repeat(limit)||!authority())return fail();
    const auto old=stamp_;auto copy=body;
    if(!operation(true,copy,limit)||!authority())return fail();
    ++counts_.flushes;
    if(!owner_.owned()||pending_||!limit.live()||!FlushFileBuffers(owner_.get())||!limit.live()||!authority())return fail();
    a::Stamp next{};
    if(!observe(next)||next.file!=old.file||next.creation!=old.creation||next.attrs!=old.attrs||
       next.links!=old.links||next.extent!=N)return fail();
    stamp_=next;
    Body repeated{};
    return authority()&&read(repeated,limit)&&repeated==body&&authority()&&repeat(limit)?true:fail();
  }
  bool share_refused(const Deadline& limit)noexcept{
    if(conflict_probed_||!repeat(limit))return fail();conflict_probed_=true;
    SetLastError(ERROR_SUCCESS);
    const auto h=CreateFileW(path_.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_SHARING_VIOLATION&&repeat(limit)?true:fail();
    a::ExplicitHandle unexpected;if(unexpected.take(h))(void)unexpected.close();return fail();
  }
  bool close(const Deadline& limit)noexcept{if(!repeat(limit))return false;return owner_.close();}
  const a::Stamp& stamp()const noexcept{return stamp_;}
  n::NativeCounts counts()const noexcept{return counts_;}
 private:
  struct Cell {OVERLAPPED operation{};Body body{};a::ExplicitHandle event;};
  bool observe(a::Stamp& now)const noexcept{
    return owner_.owned()&&a::ordinary_stamp(owner_.get(),path_,now)&&now.attrs&&
      !(now.attrs&c::forbidden_attributes)&&now.links==1&&(now.extent==0||now.extent==N);
  }
  bool operation(bool write,Body& body,const Deadline& limit)noexcept{
    if(!owner_.owned()||pending_||!limit.live()||(write&&!created_))return fail();
    auto cell=std::unique_ptr<Cell>(new(std::nothrow) Cell);
    if(!cell)return fail();
    if(!cell->event.take(CreateEventW(nullptr,TRUE,FALSE,nullptr)))return fail();
    if(!w::flag_exact(cell->event.get(),false)){(void)cell.release();return fail();}
    cell->operation.hEvent=cell->event.get();if(write)cell->body=body;
    pending_=true;if(write)++counts_.writes;else ++counts_.reads;
    constexpr auto wanted=static_cast<DWORD>(N);
    const auto ok=write?WriteFile(owner_.get(),cell->body.data(),wanted,nullptr,&cell->operation):
                        ReadFile(owner_.get(),cell->body.data(),wanted,nullptr,&cell->operation);
    const auto first=ok?ERROR_SUCCESS:GetLastError();DWORD complete=0;const auto left=limit.left();
    if((!ok&&first!=ERROR_IO_PENDING)||!left||
        !GetOverlappedResultEx(owner_.get(),&cell->operation,&complete,left,FALSE)||complete!=wanted){
      (void)cell.release();return fail();
    }
    pending_=false;
    if(!cell->event.close()){(void)cell.release();return fail();}
    ++counts_.event_closes;
    if(!limit.live())return fail();
    if(!write)body=cell->body;
    return true;
  }
  bool fail()noexcept{owner_.unknown();return false;}
  a::ExplicitHandle owner_;fs::path path_;a::Stamp stamp_{};n::NativeCounts counts_{};
  bool entered_=false,created_=false,pending_=false,conflict_probed_=false;
};
static_assert(!std::is_copy_constructible_v<Slot<protected_bytes>>);
} // namespace flitzfs::detail::h10_c4d
