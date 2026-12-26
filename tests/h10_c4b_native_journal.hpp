#pragma once
// Private original H10 C4b nonprovider native journal engineering owner.
// Only newly authored original expression owned by Efstratios Mitridis is
// designated under LICENSES/Flitz-Noncommercial-1.0.txt. Existing and derived
// helpers, interfaces, standard algorithms and historical grants retain
// their applicable terms; no combined-product or commercial approval.
// No arbitrary user path, driver, native mounted provider, or product route.
#include "h10_c4_durable_receipt.hpp"
#include "h10_transfer_output_stage_b1.hpp"
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
#include "h10_transfer_stage_b2_transport.hpp"
#endif
#include <new>
#include <memory>

namespace flitzfs::detail::h10_c4c { class MountedJournal; }
namespace flitzfs::detail::h10_c4b {
namespace a=h10_a;
namespace b=h10_b1;
namespace w=worker_transport;
namespace c=c4;
namespace fs=std::filesystem;
constexpr std::wstring_view journal_leaf=L"c4-state";
constexpr std::wstring_view slot0_leaf=L"slot0.receipt",slot1_leaf=L"slot1.receipt";
constexpr std::wstring_view backing_leaf=L"carrier.flfc";
constexpr DWORD directory_flags=FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT;
constexpr DWORD directory_share=FILE_SHARE_READ|FILE_SHARE_WRITE;
constexpr DWORD regular_flags=FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OVERLAPPED|FILE_FLAG_OPEN_REPARSE_POINT;
constexpr DWORD journal_forbidden_attributes=c::forbidden_attributes;
static_assert(sizeof(c::RecordBytes)==4096&&sizeof(wchar_t)==2);
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
// C4c supplies its existing absolute B2 phase deadline. Do not start a
// new timer or enlarge the previous B1 journal's 120-second cap. Each
// conversion retains the exact source birth and the smaller original cap.
class JournalDeadline final {
 public:
  JournalDeadline(const h10_b2::Deadline& source)noexcept
      :born_(source.born),cap_((std::min)(source.cap,b::stage_ms)){}
  ULONGLONG born()const noexcept{return born_;}
  DWORD cap()const noexcept{return cap_;}
  constexpr DWORD remaining_at(ULONGLONG now)const noexcept{
    if(now<born_)return 0;
    const auto elapsed=now-born_;
    return elapsed>=cap_?0:static_cast<DWORD>(cap_-elapsed);
  }
  DWORD left()const noexcept{return remaining_at(GetTickCount64());}
  bool live()const noexcept{return left()!=0;}
 private:
  const ULONGLONG born_;
  const DWORD cap_;
};
static_assert(std::is_constructible_v<JournalDeadline,const h10_b2::Deadline&>&&
              !std::is_constructible_v<JournalDeadline,const b::Deadline&>);
#else
// The original independent B1/C4b route retains the identical type, timer,
// signatures, saturation and all existing acquisition/retirement behavior.
using JournalDeadline=b::Deadline;
static_assert(std::is_same_v<JournalDeadline,b::Deadline>);
#endif

template<std::size_t N> std::array<c::Byte,N> octets(const std::array<std::byte,N>& in)noexcept{
  std::array<c::Byte,N> out{};
  for(std::size_t i=0;i<N;++i)out[i]=std::to_integer<c::Byte>(in[i]);
  return out;
}
inline c::Identity convert(const a::Identity& id)noexcept{return {id.volume,octets(id.id)};}
inline c::Identity convert(const TransferFileIdentity& id)noexcept{return {id.volume,octets(id.file)};}
inline std::optional<c::Seal> convert(const TransferOutputSeal& in)noexcept{
  if(in.file.created<=0||in.file.written<=0||in.file.changed<=0||
      in.file.identity==in.file.parent||!c::nonzero(octets(in.file.identity.file))||
      !c::nonzero(octets(in.file.parent.file))||!in.file.identity.volume||
      in.file.identity.volume!=in.file.parent.volume)return {};
  const auto& p=in.profile;const auto& k=in.checkpoint;const auto& v=k.accepted;
  const auto& contract=in.contract;c::Seal s{};
  s.written=static_cast<std::uint64_t>(in.file.written);s.changed=static_cast<std::uint64_t>(in.file.changed);
  s.extent=in.file.extent;s.attributes=in.file.attributes;s.event_closes=in.event_closes;
  s.parent_closed=in.parent_closed;s.backing_closed=in.backing_closed;s.flush_persists=contract.successful_flush_persists;
  s.isolated_range=contract.isolated_range_reclamation;s.isolated_tail=contract.isolated_tail_truncation;
  s.removable=p.removable_reported;s.sparse=p.isolated_sparse_ranges;s.capacity=k.capacity;
  s.maximum_extent=p.maximum_extent;s.allocation_unit=p.allocation_unit_bytes;
  s.logical_sector=p.logical_sector_bytes;s.atomicity=p.physical_atomicity_bytes;
  s.performance=p.physical_performance_bytes;s.effective_atomicity=p.effective_atomicity_bytes;
  s.alignment_flags=p.alignment_flags;s.profile_failure_unit=p.qualified_failure_unit_bytes;
  s.contract_failure_unit=contract.write_failure_unit_bytes;s.image=octets(v.image);
  s.inode=v.inode;s.sequence=v.sequence;s.generation=v.generation;s.data_bytes=v.data_bytes;
  s.footer=octets(v.trailer);s.raw=octets(in.raw);s.logical=octets(k.logical);
  s.read_calls=in.read_calls;s.read_bytes=in.read_bytes;s.raw_pieces=in.raw_pieces;s.logical_pieces=in.logical_pieces;
  return c::seal_admitted(s)?std::optional<c::Seal>{s}:std::nullopt;
}
inline bool expected_carrier(const c::Anchor& trusted,const TransferOutputSeal& seal)noexcept{
  return c::anchor_admitted(trusted)&&convert(seal).has_value()&&
      trusted.carrier==convert(seal.file.identity)&&trusted.parent==convert(seal.file.parent)&&
      seal.file.created>0&&trusted.carrier_created==static_cast<std::uint64_t>(seal.file.created);
}
struct DirectoryStamp {
  c::Identity id{};std::uint64_t creation=0;DWORD attributes=0;
  bool operator==(const DirectoryStamp&)const noexcept=default;
};
// Caller controls exact private namespace; no promise against hostile
// administrator or global device namespace changes.
class Directory final {
 public:
  bool open(const fs::path& path) {
    if(owner_.state()!=a::Ownership::empty||!a::ordinary_local(path))return fail();
    path_=path;
    if(!owner_.take(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES|SYNCHRONIZE,directory_share,
        nullptr,OPEN_EXISTING,directory_flags,nullptr))||!w::flag_exact(owner_.get(),false)||
        !observe(stamp_))return fail();
    return true;
  }
  bool repeat()noexcept {
    DirectoryStamp now{};
    if(!owner_.owned()||!observe(now)||now!=stamp_)return fail();
    return true;
  }
  bool close()noexcept {if(!repeat())return false;return owner_.close();}
  const DirectoryStamp& stamp()const noexcept{return stamp_;}
 private:
  bool observe(DirectoryStamp& result)const noexcept{
    FILE_ATTRIBUTE_TAG_INFO tag{};FILE_BASIC_INFO basic{};FILE_STANDARD_INFO standard{};a::Identity id{};
    const auto h=owner_.get();
    if(!h||GetFileType(h)!=FILE_TYPE_DISK||!a::final_path(h,path_)||
       !GetFileInformationByHandleEx(h,FileAttributeTagInfo,&tag,static_cast<DWORD>(sizeof(tag)))||
       !(tag.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(tag.FileAttributes&(journal_forbidden_attributes&~0x10U))||
       !GetFileInformationByHandleEx(h,FileBasicInfo,&basic,static_cast<DWORD>(sizeof(basic)))||
       basic.CreationTime.QuadPart<=0||basic.FileAttributes!=tag.FileAttributes||
       !GetFileInformationByHandleEx(h,FileStandardInfo,&standard,static_cast<DWORD>(sizeof(standard)))||
       !standard.Directory||standard.DeletePending||!a::identity(h,id))return false;
    result={convert(id),static_cast<std::uint64_t>(basic.CreationTime.QuadPart),tag.FileAttributes};return true;
  }
  bool fail()noexcept{owner_.unknown();return false;}
  a::ExplicitHandle owner_;fs::path path_;DirectoryStamp stamp_{};
};
class Ancestors final {
 public:
  bool open(const fs::path& path){
    if(entered_)return false;entered_=true;
    if(!a::ordinary_local(path)||path==path.root_path())return false;
    auto current=path.root_path();
    if(!one(current))return false;
    for(const auto& item:path.relative_path()){current/=item;if(!one(current))return false;}
    complete_=current==path;
    return repeat();
  }
  bool repeat()noexcept{
    if(!complete_||closing_||!count_)return false;
    for(std::size_t i=0;i<count_;++i)if(!owners_[i].repeat()){complete_=false;return false;}
    return true;
  }
  bool close()noexcept{
    if(!repeat())return false;closing_=true;
    for(auto count=count_;count;--count)if(!owners_[count-1].close())return false;
    return true;
  }
  const DirectoryStamp& stage()const noexcept{return owners_[count_-1].stamp();}
 private:
  bool one(const fs::path& path){
    if(count_==owners_.size()||!owners_[count_].open(path))return false;
    ++count_;return true;
  }
  std::array<Directory,33> owners_{};
  std::size_t count_=0;bool entered_=false,complete_=false,closing_=false;
};
struct NativeCounts {std::uint32_t reads=0,writes=0,flushes=0,event_closes=0;};
struct Cell {
  OVERLAPPED operation{};c::RecordBytes body{};a::ExplicitHandle event;
};
class Slot final {
 public:
  bool open(const fs::path& path,bool create,bool writable,const JournalDeadline& limit){
    if(owner_.state()!=a::Ownership::empty||!a::ordinary_local(path)||!limit.live()||(create&&!writable))return fail();
    path_=path;writable_=writable;created_=create;
    const DWORD access=writable?GENERIC_READ|GENERIC_WRITE:GENERIC_READ;
    if(!owner_.take(CreateFileW(path.c_str(),access,0,nullptr,create?CREATE_NEW:OPEN_EXISTING,regular_flags,nullptr))||
        !w::flag_exact(owner_.get(),false)||!observe(stamp_)||stamp_.extent!=(create?0:4096)||!limit.live())return fail();
    return true;
  }
  bool repeat(const JournalDeadline& limit)noexcept{
    a::Stamp now{};
    if(!owner_.owned()||pending_||!limit.live()||!observe(now)||now!=stamp_)return fail();
    return true;
  }
  bool read(c::RecordBytes& out,const JournalDeadline& limit)noexcept{
    if(stamp_.extent!=4096||counts_.reads>=3||!repeat(limit))return fail();
    c::RecordBytes result{};
    if(!operation(false,result,limit)||!repeat(limit))return fail();
    out=result;return true;
  }
  // Sole 4096-byte write per held owner, followed by one flush and readback.
  // Caller separately repeats all held ancestor/state authority before/after.
  template<class Authority> bool publish(const c::RecordBytes& value,const JournalDeadline& limit,Authority authority)noexcept{
    if(!writable_||counts_.writes||counts_.flushes||!c::decode(value)||
       stamp_.extent!=(created_?0:4096)||!repeat(limit)||!authority())return fail();
    c::Publication receipt(value);
    // Bootstrap is initial creation-only and is not an intent/clean publication.
    const auto record=c::decode(value);
    if(!record||(record->phase==c::Phase::bootstrap&&!created_))return fail();
    const auto old=stamp_;auto bytes=value;
    if(!operation(true,bytes,limit)||!authority())return fail();
    if(record->phase!=c::Phase::bootstrap&&!receipt.written(true,bytes.size()))return fail();
    ++counts_.flushes;
    if(!owner_.owned()||pending_||!limit.live()||!FlushFileBuffers(owner_.get())||!limit.live()||!authority())return fail();
    if(record->phase!=c::Phase::bootstrap&&!receipt.flushed(true))return fail();
    a::Stamp next{};
    if(!observe(next)||next.file!=old.file||next.creation!=old.creation||next.attrs!=old.attrs||
        next.links!=old.links||next.extent!=4096)return fail();
    stamp_=next;
    c::RecordBytes observed{};
    if(!authority()||!read(observed,limit)||observed!=value||!authority())return fail();
    if(record->phase!=c::Phase::bootstrap&&(!receipt.repeated(true,observed)||!receipt.accepted()))return fail();
    return repeat(limit);
  }
  bool sharing_refused(const JournalDeadline& limit)noexcept{
    if(conflict_probed_||!repeat(limit))return fail();conflict_probed_=true;
    SetLastError(ERROR_SUCCESS);
    const auto h=CreateFileW(path_.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_SHARING_VIOLATION&&repeat(limit)?true:fail();
    a::ExplicitHandle unexpected;
    if(unexpected.take(h))(void)unexpected.close();
    return fail();
  }
  bool close(const JournalDeadline& limit)noexcept{if(!repeat(limit))return false;return owner_.close();}
  const a::Stamp& stamp()const noexcept{return stamp_;}
  NativeCounts counts()const noexcept{return counts_;}
 private:
  bool observe(a::Stamp& now)const noexcept{
    return owner_.owned()&&a::ordinary_stamp(owner_.get(),path_,now)&&now.attrs&&
      !(now.attrs&journal_forbidden_attributes)&&now.links==1&&(now.extent==0||now.extent==4096);
  }
  bool operation(bool write,c::RecordBytes& body,const JournalDeadline& limit)noexcept{
    if(!owner_.owned()||pending_||!limit.live()||(write&&!writable_))return fail();
    auto cell=std::unique_ptr<Cell>(new(std::nothrow) Cell);
    if(!cell)return fail();
    if(!cell->event.take(CreateEventW(nullptr,TRUE,FALSE,nullptr)))return fail();
    if(!w::flag_exact(cell->event.get(),false)){(void)cell.release();return fail();}
    cell->operation.hEvent=cell->event.get();if(write)cell->body=body;
    pending_=true;if(write)++counts_.writes;else ++counts_.reads;
    constexpr DWORD wanted=4096;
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
  a::ExplicitHandle owner_;fs::path path_;a::Stamp stamp_{};NativeCounts counts_{};
  bool writable_=false,created_=false,pending_=false,conflict_probed_=false;
};
enum class JournalState { fresh,held,live_intent,clean,closed,unknown };
enum class Access { read_only,read_write };
enum class AdmissionRefusal { none,slot_identity,checkpoint_binding };
inline bool cold_closed_initial(const fs::path&,const c::Anchor&,const TransferOutputSeal&,const JournalDeadline&)noexcept;
class Journal final {
 public:
  Journal()=default;Journal(const Journal&)=delete;Journal& operator=(const Journal&)=delete;
  JournalState state()const noexcept{return state_;}
  const c::Anchor& anchor()const noexcept{return trusted_;}
  c::PairState pair_state()const noexcept{return current_.state();}
  const c::Pair& candidate()const noexcept{return current_;}
  bool intent_candidate()const noexcept{return state_==JournalState::clean&&reopened_&&writable_&&
      !entered_intent_&&current_.latest()&&current_.latest()->journal_generation<=c::max_generation-2;}
  bool live_clean_candidate()const noexcept{return state_==JournalState::live_intent&&entered_intent_&&writable_;}
  std::array<NativeCounts,2> counts()const noexcept{return {slots_[0].counts(),slots_[1].counts()};}
  // Caller provides exact independently accepted known-closed creator seal.
  bool create(const fs::path& stage,const TransferOutputSeal& closed,const c::Id& id,const JournalDeadline& limit)noexcept{
    return create_initial(stage,closed,id,limit,[&](const c::Anchor& trusted){
      return cold_closed_initial(stage_path_/fs::path(backing_leaf),trusted,closed,limit);
    });
  }
  // New process/object admission: never learn the trusted anchor from records.
  bool open_existing(const fs::path& stage,const c::Anchor& expected,Access access,
      const JournalDeadline& limit)noexcept{
    if(state_!=JournalState::fresh)return fail();state_=JournalState::unknown;
    try{
      attempted_=expected;
      if((access!=Access::read_only&&access!=Access::read_write)||!c::anchor_admitted(expected)||!paths(stage)||!ancestors_.open(stage)||
          ancestors_.stage().id!=expected.parent||!directory_.open(directory_path_)||
          directory_.stamp().id!=expected.directory||directory_.stamp().creation!=expected.directory_created||
          !repeat_directories()||!limit.live())return false;
      writable_=access==Access::read_write;
      if(!slots_[0].open(slot_paths_[0],false,writable_,limit)||!repeat_directories()||
          !slots_[1].open(slot_paths_[1],false,writable_,limit)||!repeat_directories())return false;
      // Exact independent slot identities and creation before any content read.
      if(!repeat_all(limit))return false;
      if(convert(slots_[0].stamp().file)!=expected.slot0||slots_[0].stamp().creation!=expected.slot0_created||
         convert(slots_[1].stamp().file)!=expected.slot1||slots_[1].stamp().creation!=expected.slot1_created){
        refusal_=AdmissionRefusal::slot_identity;return false;
      }
      trusted_=expected;
      for(std::size_t i=0;i<2;++i)if(!read_slot(i,records_[i],limit))return false;
      current_=c::evaluate(records_[0],records_[1],trusted_);
      if(current_.state()==c::PairState::refused||!repeat_all(limit))return false;
      // Even if opened read/write, a recovered active record never becomes live.
      state_=current_.state()==c::PairState::clean_candidate?JournalState::clean:JournalState::held;
      reopened_=true;
      return true;
    }catch(...){return false;}
  }
  // Exact directed negative: both ordinary slots held and metadata repeated,
  // sole intentionally wrong trusted slot0 FILE_ID, zero data I/O. No native
  // retry, metadata probe or accepted slot retirement on this query.
  bool wrong_slot0_observed(const c::Anchor& original)const noexcept{
    if(state_!=JournalState::unknown||refusal_!=AdmissionRefusal::slot_identity||
        !c::anchor_admitted(original)||attempted_.slot0==original.slot0)return false;
    auto restored=attempted_;restored.slot0=original.slot0;if(restored!=original)return false;
    if(ancestors_.stage().id!=original.parent||directory_.stamp().id!=original.directory||
        directory_.stamp().creation!=original.directory_created||
        convert(slots_[0].stamp().file)!=original.slot0||slots_[0].stamp().creation!=original.slot0_created||
        convert(slots_[1].stamp().file)!=original.slot1||slots_[1].stamp().creation!=original.slot1_created)return false;
    for(const auto& row:counts())if(row.reads||row.writes||row.flushes||row.event_closes)return false;
    return true;
  }
  bool clean_matches(const TransferOutputSeal& closed,const JournalDeadline& limit)noexcept{
    const auto s=convert(closed);
    if(state_!=JournalState::clean||!current_.latest()||!s||!expected_carrier(trusted_,closed)||
       !repeat_all(limit))return fail();
    if(current_.latest()->seal==*s)return true;
    attempted_seal_=*s;refusal_=AdmissionRefusal::checkpoint_binding;return fail();
  }
  // Controlled valid held CLEAN but wrong trusted checkpoint generation:
  // exact metadata repeat and two initial slot reads, no journal writes or
  // flushes, no live intent and no backing open. No retry or accepted close.
  bool wrong_checkpoint_observed(const TransferOutputSeal& original,
                                 const TransferOutputSeal& wrong)const noexcept{
    const auto good=convert(original),bad=convert(wrong);
    if(state_!=JournalState::unknown||refusal_!=AdmissionRefusal::checkpoint_binding||
       entered_intent_||!reopened_||!writable_||!current_.latest()||!good||!bad||
       !expected_carrier(trusted_,original)||!expected_carrier(trusted_,wrong)||
       current_.latest()->seal!=*good||attempted_seal_!=*bad||
       good->generation==c::max_generation||bad->generation!=good->generation+1)return false;
    auto restored=*bad;restored.generation=good->generation;if(restored!=*good)return false;
    for(const auto& row:counts())if(row.reads!=1||row.writes||row.flushes||row.event_closes!=1)return false;
    return true;
  }
  bool start_intent(c::Byte root,const c::Id& id,const TransferOutputSeal& closed,const JournalDeadline& limit)noexcept{
    if(!intent_candidate()||!clean_matches(closed,limit))return fail();
    entered_intent_=true;state_=JournalState::unknown;
    const auto r=c::proposed_intent(current_,root,id);if(!r)return false;
    const auto bytes=c::encode(*r);if(!bytes||!write_slot(0,*bytes,limit))return false;
    records_[0]=*bytes;current_=c::evaluate(records_[0],records_[1],trusted_);
    if(current_.state()!=c::PairState::recovery_only||!repeat_all(limit))return false;
    state_=JournalState::live_intent;return true;
  }
  bool matches(const c::RecordBytes& latest,const JournalDeadline& limit)noexcept{
    if((state_!=JournalState::clean&&state_!=JournalState::held&&state_!=JournalState::live_intent)||
        !current_.latest()||!repeat_all(limit))return fail();
    const auto body=c::encode(*current_.latest());
    return body&&*body==latest?true:fail();
  }
  bool pair_bytes(std::array<c::RecordBytes,2>& out,const JournalDeadline& limit)noexcept{
    if((state_!=JournalState::clean&&state_!=JournalState::held&&state_!=JournalState::live_intent)||
        !repeat_all(limit))return fail();
    out=records_;return true;
  }
  bool existing_directory_refused(const JournalDeadline& limit)noexcept{
    if(directory_probed_||state_!=JournalState::clean||reopened_||!repeat_all(limit))return fail();
    directory_probed_=true;SetLastError(ERROR_SUCCESS);
    if(CreateDirectoryW(directory_path_.c_str(),nullptr)||GetLastError()!=ERROR_ALREADY_EXISTS||
        !repeat_all(limit))return fail();
    return true;
  }
  bool sharing_refused(const JournalDeadline& limit)noexcept{
    if(state_!=JournalState::clean&&state_!=JournalState::held)return fail();
    if(!repeat_all(limit)||!slots_[0].sharing_refused(limit)||!repeat_all(limit))return fail();
    return true;
  }
  // Fixed nonprovider fixture only. Implementation below obtains actual
  // same-carrier C3 strict no-write retirement and independent full cold; a
  // reopened recovery_only pair never has a live intent.
  bool complete_no_provider(const fs::path&,const TransferOutputSeal&,TransferOutputSeal&,
                            const JournalDeadline&)noexcept;
  bool close(const JournalDeadline& limit)noexcept{
    if(state_!=JournalState::clean&&state_!=JournalState::held&&state_!=JournalState::live_intent)return fail();
    if(!repeat_all(limit))return fail();state_=JournalState::unknown;
    if(!slots_[1].close(limit)||!slots_[0].close(limit)||!directory_.close()||!ancestors_.close()||!limit.live())
      return false;
    state_=JournalState::closed;return true;
  }
  void hold()noexcept{(void)fail();}
 private:
  friend class h10_c4c::MountedJournal;
  // Shared private held-slot preparation; the original fixed B1 entry
  // still directly invokes its exact independent initial cold observer.
  // C4c must provide its own exact actual stock-seed cold observer, never
  // an exported predicate or a caller-provided trusted receipt flag.
  template<class InitialObserver>
  bool create_initial(const fs::path& stage,const TransferOutputSeal& closed,const c::Id& id,
      const JournalDeadline& limit,InitialObserver observe_initial)noexcept{
    if(state_!=JournalState::fresh)return fail();
    state_=JournalState::unknown;
    try{
      const auto seal=convert(closed);
      if(!seal||!c::nonzero(id)||!paths(stage)||!ancestors_.open(stage)||
         ancestors_.stage().id!=convert(closed.file.parent)||!limit.live())return false;
      if(!CreateDirectoryW(directory_path_.c_str(),nullptr)||!directory_.open(directory_path_)||
          !repeat_directories()||!limit.live())return false;
      if(!slots_[0].open(slot_paths_[0],true,true,limit)||!repeat_directories()||
          !slots_[1].open(slot_paths_[1],true,true,limit)||!repeat_directories())return false;
      trusted_={id,directory_.stamp().id,convert(slots_[0].stamp().file),convert(slots_[1].stamp().file),
        convert(closed.file.identity),convert(closed.file.parent),directory_.stamp().creation,
        slots_[0].stamp().creation,slots_[1].stamp().creation,static_cast<std::uint64_t>(closed.file.created)};
      if(!expected_carrier(trusted_,closed)||!repeat_all(limit)||
         !observe_initial(trusted_)||!repeat_all(limit))return false;
      c::Record bootstrap{};bootstrap.anchor=trusted_;
      const auto boot=c::encode(bootstrap);
      if(!boot||!write_slot(0,*boot,limit))return false;
      c::Record clean=bootstrap;clean.phase=c::Phase::clean;clean.slot=1;clean.journal_generation=1;
      clean.previous=c::full_link(*boot);clean.seal=*seal;const auto record=c::encode(clean);
      if(!record||!write_slot(1,*record,limit))return false;
      records_={*boot,*record};current_=c::evaluate(records_[0],records_[1],trusted_);
      if(current_.state()!=c::PairState::clean_candidate||!repeat_all(limit))return false;
      writable_=true;state_=JournalState::clean;return true;
    }catch(...){return false;}
  }
  // Only the existing fixed nonprovider completion and distinct C4c friend
  // invoke this after their actual independent closed-backing/retirement
  // verification. No public receipt or caller-supplied publication method.
  bool publish_checked_clean(const TransferOutputSeal& retired,const JournalDeadline& limit)noexcept{
    if(state_!=JournalState::unknown||!entered_intent_||!reopened_||!writable_||clean_publication_ready_||
       current_.state()!=c::PairState::recovery_only||!expected_carrier(trusted_,retired))return false;
    const auto checked=convert(retired);
    const auto clean=checked?c::proposed_clean(current_,*checked):std::nullopt;
    const auto bytes=clean?c::encode(*clean):std::nullopt;
    if(!bytes||!repeat_all(limit)||!write_slot(1,*bytes,limit))return false;
    records_[1]=*bytes;current_=c::evaluate(records_[0],records_[1],trusted_);
    if(current_.state()!=c::PairState::clean_candidate||!repeat_all(limit))return false;
    clean_publication_ready_=true;return true;
  }
  bool commit_checked_clean(const TransferOutputSeal& retired,TransferOutputSeal* receipt=nullptr)noexcept{
    // Private callers reach this only after the actual slot publication.
    // Never permit a private state transition from a mere receipt value.
    const auto checked=convert(retired);
    if(state_!=JournalState::unknown||!clean_publication_ready_||!entered_intent_||!reopened_||!writable_||
       current_.state()!=c::PairState::clean_candidate||!current_.latest()||!checked||
       current_.latest()->seal!=*checked||!expected_carrier(trusted_,retired))return false;
    static_assert(std::is_nothrow_copy_assignable_v<TransferOutputSeal>);
    if(receipt)*receipt=retired;
    clean_publication_ready_=false;state_=JournalState::clean;return true;
  }
  bool paths(const fs::path& stage){
    if(!a::ordinary_local(stage)||stage==stage.root_path())return false;
    stage_path_=stage;directory_path_=stage/fs::path(journal_leaf);
    slot_paths_={directory_path_/fs::path(slot0_leaf),directory_path_/fs::path(slot1_leaf)};
    return a::ordinary_local(directory_path_)&&a::ordinary_local(slot_paths_[0])&&a::ordinary_local(slot_paths_[1]);
  }
  bool repeat_directories()noexcept{return ancestors_.repeat()&&directory_.repeat();}
  bool repeat_all(const JournalDeadline& limit)noexcept{
    return limit.live()&&repeat_directories()&&slots_[0].repeat(limit)&&slots_[1].repeat(limit)&&repeat_directories();
  }
  bool read_slot(std::size_t i,c::RecordBytes& out,const JournalDeadline& limit)noexcept{
    return i<2&&repeat_all(limit)&&slots_[i].read(out,limit)&&repeat_all(limit);
  }
  bool write_slot(std::size_t i,const c::RecordBytes& body,const JournalDeadline& limit)noexcept{
    return i<2&&repeat_all(limit)&&slots_[i].publish(body,limit,[this]()noexcept{return repeat_directories();})&&repeat_all(limit);
  }
  bool fail()noexcept{if(state_!=JournalState::closed)state_=JournalState::unknown;return false;}
  Ancestors ancestors_;Directory directory_;std::array<Slot,2> slots_{};
  fs::path stage_path_,directory_path_;std::array<fs::path,2> slot_paths_{};
  c::Anchor trusted_{},attempted_{};std::array<c::RecordBytes,2> records_{};c::Pair current_{};
  AdmissionRefusal refusal_=AdmissionRefusal::none;c::Seal attempted_seal_{};
  JournalState state_=JournalState::fresh;bool writable_=false,entered_intent_=false,reopened_=false,directory_probed_=false;
  bool clean_publication_ready_=false;
};

namespace cold_detail {
// Exact B1 established read-only cold observer derivative: same limits and
// complete raw/decoded verification; only strict last-close time equality and
// unchanged initial authored guest model for this distinct no-write scenario.
using namespace h10_b1;
class StrictColdInput final:public StoreByteIo {
 public:
  bool open(const fs::path& path,const TransferFileStamp& prior,const JournalDeadline& limit){
    if(!a::ordinary_local(path)||owner_.state()!=a::Ownership::empty||!limit.live())return false;
    path_=path;limit_=&limit;
    if(!owner_.take(CreateFileW(path.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr))||
        !w::flag_exact(owner_.get(),false)||!a::ordinary_stamp(owner_.get(),path_,stamp_)||
        !same_preclose(stamp_,prior,true)){
      owner_.unknown();return false;
    }
    const DWORD forbidden=FILE_ATTRIBUTE_SPARSE_FILE|FILE_ATTRIBUTE_READONLY|
        FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS|FILE_ATTRIBUTE_VIRTUAL;
    if(stamp_.attrs&forbidden){owner_.unknown();return false;}
    return repeat();
  }
  std::uint64_t extent()const override {
    if(!repeat())deny();
    return stamp_.extent;
  }
  StoreIoContract contract()const noexcept override{return {};}
  void verify_backing()const override{(void)extent();}
  void read_exact(std::uint64_t at,std::span<std::byte> output)const override{
    if(!repeat()||at>stamp_.extent||output.size()>stamp_.extent-at)deny();
    if(output.empty())return;
    if(calls_>=FixedCarrierOutputTransfer::maximum_read_calls||
        output.size()>FixedCarrierOutputTransfer::maximum_read_bytes-bytes_)deny();
    ++calls_;bytes_+=output.size();
    while(!output.empty()){
      if(!limit_->live()||native_reads_>=FixedCarrierOutputTransfer::maximum_read_calls)deny();
      LARGE_INTEGER offset{};offset.QuadPart=static_cast<LONGLONG>(at);
      const auto n=static_cast<DWORD>((std::min)(output.size(),std::size_t{65536}));
      DWORD done=0;
      if(!SetFilePointerEx(owner_.get(),offset,nullptr,FILE_BEGIN))deny();
      ++native_reads_;
      if(!ReadFile(owner_.get(),output.data(),n,&done,nullptr)||done!=n||!limit_->live())deny();
      at+=n;output=output.subspan(n);
    }
    if(!repeat())deny();
  }
  void write_exact(std::uint64_t,std::span<const std::byte>)override{deny();}
  void admit_write(std::uint64_t)override{deny();}
  void flush()override{deny();}
  bool repeat()const noexcept{
    a::Stamp now{};
    return owner_.owned()&&limit_&&limit_->live()&&a::ordinary_stamp(owner_.get(),path_,now)&&now==stamp_;
  }
  bool close()noexcept {
    if(!repeat()){owner_.unknown();return false;}
    return owner_.close();
  }
  std::uint64_t calls()const noexcept{return calls_;}
  std::uint64_t bytes()const noexcept{return bytes_;}
  std::uint64_t native_reads()const noexcept{return native_reads_;}
  void hold()noexcept{owner_.unknown();}
 protected:
  bool allows_writer()const noexcept override{return false;}
 private:
  [[noreturn]]void deny()const{
    owner_.unknown();throw std::runtime_error("B1 cold exact read refused");
  }
  mutable a::ExplicitHandle owner_;
  fs::path path_;
  const JournalDeadline* limit_=nullptr;
  a::Stamp stamp_{};
  mutable std::uint64_t calls_=0,bytes_=0,native_reads_=0;
};

inline bool cold_verify_initial(const std::shared_ptr<StrictColdInput>& cold,const TransferOutputSeal& terminal){
  if(!cold||!cold->repeat())return false;
  DigestBuilder raw,logical;w::Sha256 independent_sha;
  if(!independent_sha.start())return false;
  std::vector<std::byte> buffer(65536);
  const auto length=cold->extent();
  if(length!=terminal.file.extent)return false;
  for(std::uint64_t at=0;at<length;){
    const auto n=static_cast<std::size_t>((std::min)(length-at,std::uint64_t{buffer.size()}));
    auto chunk=std::span(buffer).first(n);cold->read_exact(at,chunk);raw.add(chunk);at+=n;
  }
  if(raw.finish()!=terminal.raw)return false;
  {
    auto objects=PagedObjectStoreSnapshot::open(cold,limits);
    objects.verify_all();const auto mirror=objects.info();
    const auto& accepted=terminal.checkpoint.accepted;
    if(!mirror.mirrored_payloads||mirror.degraded_roots||mirror.degraded_metadata||
        mirror.degraded_payloads||mirror.generation!=accepted.generation)return false;
    const auto image=NativeFilesystemSnapshot::open(std::move(objects));
    image.verify_all();const auto info=image.storage_info();
    if(image.identity()!=accepted.image||image.sequence()!=accepted.sequence||
        image.image_storage().kind!=NativeImageKind::indexed_paged||image.needs_session_recovery()||
        info.generation!=accepted.generation||info.checkpoint_generation!=accepted.generation-1||
        !info.replicated_checkpoint||info.degraded_root||info.degraded_checkpoint)return false;
    const auto root=image.stat("");
    if(!root.directory||!root.inode)return false;
    const auto listed=image.list_inode_page(root.inode,{},2);
    const auto file=image.stat(FixedFileCarrier::seed_file_name);
    if(listed.next||listed.entries.size()!=1||listed.entries.front().path!=FixedFileCarrier::seed_file_name||
        listed.entries.front().inode!=accepted.inode||listed.entries.front().directory||file.directory||
        file.inode!=accepted.inode||file.path!=FixedFileCarrier::seed_file_name||file.logical_bytes!=data_bytes+512)return false;
    for(std::uint64_t at=0;at<data_bytes;){
      const auto n=static_cast<std::uint32_t>((std::min)(std::uint64_t{FixedFileCarrier::seed_piece_bytes},data_bytes-at));
      const auto chunk=image.read(FixedFileCarrier::seed_file_name,at,n);
      if(chunk.size()!=n)return false;
      for(std::size_t i=0;i<chunk.size();++i)if(chunk[i]!=model_byte(at+i,false))return false;
      logical.add(chunk);if(!sha_add(independent_sha,chunk))return false;at+=n;
    }
    const auto tail=image.read(FixedFileCarrier::seed_file_name,data_bytes,512);
    if(!std::ranges::equal(tail,accepted.trailer)||!std::ranges::equal(tail,footer()))return false;
    logical.add(tail);if(!sha_add(independent_sha,tail))return false;
  }
  Digest actual_sha{};
  return independent_sha.finish(actual_sha)&&actual_sha==neutral_initial_sha256&&
      cold->repeat()&&logical.finish()==terminal.checkpoint.logical&&
      terminal.checkpoint.logical==model_digest(false);
}
} // namespace cold_detail
struct NoProviderAttempt {
  FixedCarrierOutputTransfer reopen,adopted;
  HANDLE inherited=INVALID_HANDLE_VALUE;
  std::shared_ptr<cold_detail::StrictColdInput> cold=std::make_shared<cold_detail::StrictColdInput>();
};
inline bool Journal::complete_no_provider(const fs::path& backing,const TransferOutputSeal& initial,
      TransferOutputSeal& result,const JournalDeadline& limit)noexcept{
  if(!live_clean_candidate())return fail();
  state_=JournalState::unknown;
  std::unique_ptr<NoProviderAttempt> attempt;
  auto refuse=[&]()noexcept{
    if(attempt){if(attempt->cold)attempt->cold->hold();(void)attempt.release();}
    return false;
  };
  try{
    const auto seal=convert(initial);
    if(!a::ordinary_local(backing)||backing!=stage_path_/fs::path(backing_leaf)||!seal||
        !expected_carrier(trusted_,initial)||!current_.latest()||current_.latest()->seal!=*seal||
        initial.checkpoint.logical!=b::model_digest(false)||!b::model_sha_control(false)||
        !repeat_all(limit))return false;
    attempt=std::make_unique<NoProviderAttempt>(); // every lifetime before native acquisition
    TransferOutputSeal reopened{},retired{};
    if(!attempt->reopen.reopen_existing(backing,initial,attempt->inherited,reopened)||
        attempt->reopen.state()!=TransferOutputState::transferred||attempt->inherited==INVALID_HANDLE_VALUE||
        reopened.file!=initial.file||reopened.profile!=initial.profile||
        !b::contract_exact(reopened.contract)||!b::checkpoint_equal(reopened.checkpoint,initial.checkpoint)||
        reopened.raw!=initial.raw||!reopened.parent_closed||reopened.backing_closed||
        !repeat_all(limit))return refuse();
    if(!attempt->adopted.adopt(attempt->inherited,backing,reopened)||attempt->inherited!=INVALID_HANDLE_VALUE||
        attempt->adopted.state()!=TransferOutputState::active||!repeat_all(limit))return refuse();
    // Never call active_provider(), never resume a native provider, no guest
    // writes. Strict expected checkpoint retirement, not observed/latest.
    if(!attempt->adopted.retire(initial.checkpoint,retired)||
        attempt->adopted.state()!=TransferOutputState::retired||!retired.backing_closed||!retired.parent_closed||
        !expected_carrier(trusted_,retired)||!b::checkpoint_equal(initial.checkpoint,retired.checkpoint)||
        initial.raw!=retired.raw||!repeat_all(limit))return refuse();
    if(!attempt->cold->open(backing,retired.file,limit)||
        !cold_detail::cold_verify_initial(attempt->cold,retired)||attempt->cold.use_count()!=1||
        !attempt->cold->repeat()||!repeat_all(limit)||!attempt->cold->close()||!limit.live())return refuse();
    attempt->cold.reset(); // exact prior native backing owners all retired
    attempt.reset();
    if(!publish_checked_clean(retired,limit))return false;
    return commit_checked_clean(retired,&result);
  }catch(...){return refuse();}
}
inline bool cold_closed_initial(const fs::path& backing,const c::Anchor& authority,
       const TransferOutputSeal& sealed,const JournalDeadline& limit)noexcept{
  // Independent fresh-process caller separately retains the exact ancestor
  // chain and verifies the prior natural process retirement. No journal edit.
  if(!expected_carrier(authority,sealed)||sealed.checkpoint.logical!=b::model_digest(false))return false;
  std::unique_ptr<std::shared_ptr<cold_detail::StrictColdInput>> owner;
  auto refuse=[&]()noexcept{
    if(owner){if(*owner)(*owner)->hold();(void)owner.release();}
    return false;
  };
  try{
    owner=std::make_unique<std::shared_ptr<cold_detail::StrictColdInput>>(
        std::make_shared<cold_detail::StrictColdInput>());
    auto& cold=*owner;
    if(!cold->open(backing,sealed.file,limit)||!cold_detail::cold_verify_initial(cold,sealed)||
        cold.use_count()!=1||!cold->repeat()||!cold->close()||!limit.live())return refuse();
    return true;
  }catch(...){return refuse();}
}

} // namespace flitzfs::detail::h10_c4b
