#pragma once

// Explicit H2 hosted qualification adapter, not a shipping filesystem.
// The inner stock NTFS volume owns the guest namespace/security. The outer
// namespace is one immutable-length file, with no arbitrary paths or FUSE/UNC.
#ifndef _WIN32
#error This adapter is Windows only
#endif
#define WIN32_NO_STATUS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <sddl.h>
#include <dokan/dokan.h>

#include "../fixed_file_carrier.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <limits>
#include <mutex>
#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace flitzfs::detail {

// Test observation only: the before hook can arm a controlled lower barrier
// refusal, never substitute a successful storage acknowledgement.
class FixedCarrierFlushObservation {
 public:
  virtual ~FixedCarrierFlushObservation() = default;
  virtual void before_named_flush() noexcept {}
  virtual void after_named_flush(bool) noexcept {}
};

class DokanFixedCarrier final {
 public:
  struct Trace {
    char operation='?';
    std::int64_t offset=0;
    DWORD requested=0, transferred=0, flags=0;
    NTSTATUS status=STATUS_INTERNAL_ERROR;
    std::uint64_t sequence=0, generation=0;
  };
  // One bounded, immutable create decision per admitted audit index. The
  // observer copies only release-published complete rows even if retirement
  // is unknown; no caller SIDs, names, process IDs or arbitrary strings.
  enum class Requestor : std::uint32_t { unchecked, no_token, token_info, foreign, owner, system };
  enum class OpenReason : std::uint32_t {
    unknown_name, disposition, options, share, prior_context, delete_pending,
    requestor, directory_mismatch, unsupported_access, write_protect,
    append_without_write, unavailable, sharing, context_limit, granted, exception, retiring
  };
  struct OpenTrace {
    std::uint32_t kind=0, access=0, mapped=0, options=0, share=0, disposition=0, flags=0;
    bool mapped_valid=false;
    Requestor requestor=Requestor::unchecked;
    OpenReason reason=OpenReason::exception;
    NTSTATUS status=STATUS_INTERNAL_ERROR;
  };
  struct OpenAuditSummary { std::size_t reserved=0, complete=0; bool limit=false; };
  static constexpr std::size_t open_audit_capacity=256;

  enum class LifecycleSite : std::uint32_t { none, trace_limit, cleanup, close, mounted, unmounted };
  enum class LifecycleReason : std::uint32_t {
    none, trace_limit, missing_context, delete_pending, unknown_kind, context_kind,
    duplicate_cleanup, close_before_cleanup, mount_order, mount_path, unmount_order, other
  };
  struct LifecycleFault {
    LifecycleSite site=LifecycleSite::none;
    LifecycleReason reason=LifecycleReason::none;
    std::uint64_t admitted_context=0;
    std::uint32_t path_kind=0, stored_kind=0, flags=0;
    bool context_present=false, known_context=false, cleaned=false;
  };
  struct Counters {
    std::uint64_t reads = 0, writes = 0, written = 0;
    std::uint64_t named_flush = 0, committed_flush = 0, failed_flush = 0;
    std::uint64_t cleanup = 0, close = 0;
    bool mounted = false, unmounted = false, lifecycle_fault = false;
    std::uint64_t lifecycle_fault_count=0;
    LifecycleFault first_lifecycle_fault{};
  };

  // A retired virtual-disk caller may stop new grants while remaining kernel
  // references naturally finish their admitted callback lifetimes. No wait
  // holds the callback mutex, and the snapshot does not manufacture a close.
  enum class DrainState : std::uint32_t { busy, pending, complete, refused };
  struct DrainSnapshot {
    DrainState state=DrainState::busy;
    std::size_t active=0, cleaned=0;
    std::uint64_t cleanup=0, close=0;
    bool mounted=false, unmounted=false, fault=false;
  };

  explicit DokanFixedCarrier(FixedFileCarrier& carrier, std::wstring owned_mount,
                            FixedCarrierFlushObservation& observation,bool read_only)
      : carrier_(carrier), owned_mount_(std::move(owned_mount)), observation_(observation), read_only_(read_only) {
    if (owned_mount_.empty() || carrier_.fenced()) throw std::invalid_argument("carrier admission");
    // Reserve the entire finite trace before any mount; no growth in callbacks.
    try { trace_.resize(8192); }
    catch (const std::bad_alloc&) { throw std::runtime_error("carrier trace reservation refused"); }
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
      throw std::runtime_error("carrier identity");
    try {
      if (!token_sid(token, owner_sid_)) throw std::runtime_error("carrier owner");
    } catch (...) {
      CloseHandle(token);
      throw;
    }
    CloseHandle(token);
    DWORD length = static_cast<DWORD>(system_sid_.size());
    if (!CreateWellKnownSid(WinLocalSystemSid, nullptr, system_sid_.data(), &length))
      throw std::runtime_error("carrier system identity");
    LPWSTR text = nullptr;
    if (!ConvertSidToStringSidW(owner_sid_.data(), &text)) throw std::runtime_error("carrier SID");
    std::wstring sddl;
    try {
      sddl = std::wstring(L"O:") + text + L"G:SYD:P(A;;GA;;;SY)(A;;GA;;;" + text + L")";
    } catch (...) {
      LocalFree(text);
      throw;
    }
    LocalFree(text);
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    ULONG extent = 0;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            sddl.c_str(), SDDL_REVISION_1, &descriptor, &extent))
      throw std::runtime_error("carrier descriptor");
    try {
      if (!extent || extent > sizeof(DOKAN_OPTIONS{}.VolumeSecurityDescriptor) ||
          !IsValidSecurityDescriptor(descriptor))
        throw std::runtime_error("carrier descriptor bound");
      const auto* bytes = static_cast<const std::byte*>(descriptor);
      descriptor_.assign(bytes, bytes + extent);
    } catch (...) {
      LocalFree(descriptor);
      throw;
    }
    LocalFree(descriptor);
    GetSystemTimeAsFileTime(&creation_);
    access_time_=creation_;
    write_time_=creation_;
  }

  DokanFixedCarrier(const DokanFixedCarrier&) = delete;
  DokanFixedCarrier& operator=(const DokanFixedCarrier&) = delete;

  // This object and both options/operations must outlive the actual Dokan
  // instance and all callbacks. The caller separately admits the owned mount.
  DOKAN_OPTIONS options() {
    DOKAN_OPTIONS result{};
    result.Version = DOKAN_VERSION;
    result.SingleThread = FALSE;
    // Local fixed directory mount; never network/alternate streams/global
    // mutable namespace. Stock driver owns byte-range locks.
    result.Options = DOKAN_OPTION_MOUNT_MANAGER | (read_only_?DOKAN_OPTION_WRITE_PROTECT:0U);
    result.GlobalContext = static_cast<ULONG64>(reinterpret_cast<std::uintptr_t>(this));
    result.MountPoint = owned_mount_.c_str();
    result.Timeout = 60000;
    result.AllocationUnitSize = 4096;
    result.SectorSize = 512;
    result.VolumeSecurityDescriptorLength = static_cast<ULONG>(descriptor_.size());
    std::memcpy(result.VolumeSecurityDescriptor, descriptor_.data(), descriptor_.size());
    return result;
  }

  static DOKAN_OPERATIONS operations() noexcept {
    DOKAN_OPERATIONS result{};
    result.ZwCreateFile = open;
    result.Cleanup = cleanup;
    result.CloseFile = close;
    result.ReadFile = read;
    result.WriteFile = write;
    result.FlushFileBuffers = flush;
    result.GetFileInformation = information;
    result.FindFiles = find;
    result.SetFileAttributes = refuse_attributes;
    result.SetFileTime = refuse_time;
    result.DeleteFile = refuse_delete;
    result.DeleteDirectory = refuse_delete;
    result.MoveFile = refuse_move;
    result.SetEndOfFile = set_size;
    result.SetAllocationSize = set_allocation;
    result.GetDiskFreeSpace = space;
    result.GetVolumeInformation = volume;
    result.Mounted = mounted;
    result.Unmounted = unmounted;
    result.GetFileSecurity = get_security;
    result.SetFileSecurity = refuse_security;
    result.FindStreams = refuse_streams;
    return result;
  }

  Counters counters() const {
    const std::lock_guard lock(mutex_);
    return counters_;
  }
  std::vector<Trace> trace() const {
    const std::lock_guard lock(mutex_);
    return {trace_.begin(),trace_.begin()+static_cast<std::ptrdiff_t>(trace_count_)};
  }
  // Each index is published exactly once. Acquire reads establish the entire
  // immutable row, including when some callbacks have not yet retired.
  // Incomplete or saturated census can never be treated as normal retirement.
  template<class Report>
  OpenAuditSummary observe_open_audit(Report&& report) const {
    OpenAuditSummary result;
    result.reserved=open_reserved_.load(std::memory_order_acquire);
    for (std::size_t i=0;i<result.reserved;++i) {
      const auto& slot=open_audit_[i];
      if (!slot.complete.load(std::memory_order_acquire)) continue;
      report(i,slot.row);
      ++result.complete;
    }
    result.limit=open_limit_.load(std::memory_order_acquire);
    return result;
  }
  // Only after the fixture's exact guest detach. The latch serializes with
  // open admission, never with the caller's sleep or a forced context release.
  DrainSnapshot begin_or_poll_retirement() {
    std::unique_lock lock(mutex_,std::try_to_lock);
    if (!lock.owns_lock()) return {};
    DrainSnapshot result;
    result.mounted=counters_.mounted;
    result.unmounted=counters_.unmounted;
    result.fault=counters_.lifecycle_fault;
    result.cleanup=counters_.cleanup;
    result.close=counters_.close;
    for (const auto& c:contexts_) if (c.id) {
      ++result.active;
      if (c.cleaned) ++result.cleaned;
    }
    if (!result.mounted || result.unmounted || result.fault) {
      result.state=DrainState::refused;
      return result;
    }
    draining_=true;
    result.state=(!result.active && result.cleanup==result.close)?
        DrainState::complete:DrainState::pending;
    return result;
  }

  std::size_t active_contexts() const {
    const std::lock_guard lock(mutex_);
    return static_cast<std::size_t>(std::ranges::count_if(contexts_, [](const Context& c) {
      return c.id != 0;
    }));
  }

 private:
  enum class Kind { unknown, root, file };
  struct Context {
    ULONG64 id = 0;
    Kind kind = Kind::unknown;
    ACCESS_MASK access = 0;
    ULONG share = 0;
    bool cleaned = false;
  };
  using Sid = std::array<std::byte, SECURITY_MAX_SID_SIZE>;
  static constexpr std::wstring_view filename = L"carrier.vhd";
  static constexpr ACCESS_MASK permitted =
      READ_CONTROL | SYNCHRONIZE | FILE_READ_DATA | FILE_WRITE_DATA |
      FILE_APPEND_DATA | FILE_READ_EA | FILE_WRITE_EA |
      FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES;
  static constexpr ACCESS_MASK writing = FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_EA |
                                          FILE_WRITE_ATTRIBUTES;
  static constexpr ACCESS_MASK reading = FILE_READ_DATA | FILE_READ_EA | FILE_READ_ATTRIBUTES;
  static constexpr ULONG share_mask = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

  static bool token_sid(HANDLE token, Sid& target) noexcept {
    alignas(TOKEN_USER) std::array<std::byte, 512> bytes{};
    DWORD count = 0;
    if (!token || token == INVALID_HANDLE_VALUE ||
        !GetTokenInformation(token, TokenUser, bytes.data(), static_cast<DWORD>(bytes.size()), &count) ||
        count < sizeof(TOKEN_USER) || count > bytes.size())
      return false;
    const auto* user = reinterpret_cast<const TOKEN_USER*>(bytes.data());
    if (!IsValidSid(user->User.Sid)) return false;
    const auto n = GetLengthSid(user->User.Sid);
    return n <= target.size() && CopySid(static_cast<DWORD>(target.size()),target.data(),user->User.Sid);
  }

  Requestor requestor(PDOKAN_FILE_INFO info) const noexcept {
    const auto token = DokanOpenRequestorToken(info);
    if (!token || token == INVALID_HANDLE_VALUE) return Requestor::no_token;
    alignas(SID) Sid actual{};
    const auto ok = token_sid(token, actual);
    CloseHandle(token);
    if (!ok) return Requestor::token_info;
    if (EqualSid(actual.data(), const_cast<std::byte*>(owner_sid_.data()))) return Requestor::owner;
    if (EqualSid(actual.data(), const_cast<std::byte*>(system_sid_.data()))) return Requestor::system;
    return Requestor::foreign;
  }

  std::size_t reserve_open_audit() noexcept {
    auto index=open_reserved_.load(std::memory_order_relaxed);
    for (;;) {
      if (index==open_audit_capacity) {
        open_limit_.store(true,std::memory_order_release);
        return open_audit_capacity;
      }
      if (open_reserved_.compare_exchange_weak(index,index+1,std::memory_order_acq_rel,
                                              std::memory_order_relaxed)) return index;
    }
  }
  NTSTATUS finish_open_audit(std::size_t i,OpenTrace row,NTSTATUS status,OpenReason reason) noexcept {
    row.status=status;row.reason=reason;
    auto& slot=open_audit_[i];
    slot.row=row;
    slot.complete.store(true,std::memory_order_release);
    return status;
  }

  static DokanFixedCarrier* owner(PDOKAN_FILE_INFO f) noexcept {
    if (!f || !f->DokanOptions || !f->DokanOptions->GlobalContext) return nullptr;
    return reinterpret_cast<DokanFixedCarrier*>(static_cast<std::uintptr_t>(f->DokanOptions->GlobalContext));
  }
  static Kind kind(LPCWSTR path) noexcept {
    if (!path) return Kind::unknown;
    // Fixed names only; no normalization of hardlink, ADS, traversal or root aliases.
    if (path[0] == L'\\' && path[1] == L'\0') return Kind::root;
    if (CompareStringOrdinal(path,-1,L"\\carrier.vhd",-1,TRUE)==CSTR_EQUAL) return Kind::file;
    return Kind::unknown;
  }
  Context* entry(PDOKAN_FILE_INFO f, Kind k, bool paging = false) noexcept {
    if (!f || !f->Context || k == Kind::unknown || f->DeletePending) return nullptr;
    auto i = std::ranges::find_if(contexts_, [&](const Context& c) {
      return c.id == f->Context && c.kind == k;
    });
    if (i == contexts_.end() || (i->cleaned && !paging)) return nullptr;
    return &*i;
  }
  // Caller already owns the callback mutex. Keep only the first fixed
  // typed fault and a saturating count; no allocation, path, token, or
  // unknown Context value is published. The existing refusal stays sticky.
  void lifecycle_fault(LifecycleSite site,LifecycleReason reason,Kind k,
                       PDOKAN_FILE_INFO f) noexcept {
    counters_.lifecycle_fault=true;
    if(counters_.lifecycle_fault_count!=(std::numeric_limits<std::uint64_t>::max)())
      ++counters_.lifecycle_fault_count;
    if(counters_.first_lifecycle_fault.site!=LifecycleSite::none)return;
    auto& out=counters_.first_lifecycle_fault;
    out.site=site;out.path_kind=static_cast<std::uint32_t>(k);
    if(f){
      out.context_present=f->Context!=0;
      out.flags=(f->PagingIo?1U:0U)|(f->SynchronousIo?2U:0U)|(f->Nocache?4U:0U)|
          (f->WriteToEndOfFile?8U:0U)|(f->IsDirectory?16U:0U)|(f->DeletePending?32U:0U);
      if(f->Context){
        const auto i=std::ranges::find_if(contexts_,[&](const Context& c){return c.id==f->Context;});
        if(i!=contexts_.end()){
          out.known_context=true;out.admitted_context=i->id;
          out.stored_kind=static_cast<std::uint32_t>(i->kind);out.cleaned=i->cleaned;
        }
      }
    }
    if(reason==LifecycleReason::other && (site==LifecycleSite::cleanup||site==LifecycleSite::close)){
      if(!out.context_present)reason=LifecycleReason::missing_context;
      else if(f->DeletePending)reason=LifecycleReason::delete_pending;
      else if(k==Kind::unknown)reason=LifecycleReason::unknown_kind;
      else if(!out.known_context)reason=LifecycleReason::missing_context;
      else if(out.stored_kind!=out.path_kind)reason=LifecycleReason::context_kind;
      else if(site==LifecycleSite::cleanup&&out.cleaned)reason=LifecycleReason::duplicate_cleanup;
      else if(site==LifecycleSite::close&&!out.cleaned)reason=LifecycleReason::close_before_cleanup;
    }
    out.reason=reason;
  }
  bool ready() const {
    return !counters_.lifecycle_fault && !counters_.unmounted && !carrier_.fenced();
  }
  Trace* trace_begin(char operation,LONGLONG offset,DWORD length,PDOKAN_FILE_INFO f) noexcept {
    if (trace_count_==trace_.size()) {
      lifecycle_fault(LifecycleSite::trace_limit,LifecycleReason::trace_limit,Kind::file,f);
      return nullptr;
    }
    auto& t=trace_[trace_count_++];
    t.operation=operation;
    t.offset=offset;
    t.requested=length;
    t.flags=(f->PagingIo?1U:0U)|(f->SynchronousIo?2U:0U)|(f->Nocache?4U:0U)|
        (f->WriteToEndOfFile?8U:0U)|(f->IsDirectory?16U:0U)|(f->DeletePending?32U:0U);
    return &t;
  }
  static NTSTATUS finish(Trace& t,NTSTATUS status,DWORD transferred=0,
      std::uint64_t sequence=0,std::uint64_t generation=0) noexcept {
    t.status=status;t.transferred=transferred;t.sequence=sequence;t.generation=generation;
    return status;
  }
  static bool shared(const Context& old, ACCESS_MASK access, ULONG share) noexcept {
    return (!(access & reading) || (old.share & FILE_SHARE_READ)) &&
           (!(access & writing) || (old.share & FILE_SHARE_WRITE)) &&
           (!(old.access & reading) || (share & FILE_SHARE_READ)) &&
           (!(old.access & writing) || (share & FILE_SHARE_WRITE));
  }

  static NTSTATUS DOKAN_CALLBACK open(LPCWSTR path, PDOKAN_IO_SECURITY_CONTEXT,
      ACCESS_MASK access, ULONG, ULONG share, ULONG disposition, ULONG create_options,
      PDOKAN_FILE_INFO f) noexcept {
    auto* a = owner(f);
    if (!a) return STATUS_INVALID_HANDLE;
    const auto audit=a->reserve_open_audit();
    if (audit==open_audit_capacity) return STATUS_INSUFFICIENT_RESOURCES;
    OpenTrace row;
    row.access=access;row.options=create_options;row.share=share;row.disposition=disposition;
    row.flags=(f->PagingIo?1U:0U)|(f->SynchronousIo?2U:0U)|(f->Nocache?4U:0U)|
        (f->WriteToEndOfFile?8U:0U)|(f->IsDirectory?16U:0U)|(f->DeletePending?32U:0U)|
        (f->Context?64U:0U);
    const auto done=[&](NTSTATUS status,OpenReason reason) noexcept {
      return a->finish_open_audit(audit,row,status,reason);
    };
    try {
      const auto k = kind(path);
      row.kind=static_cast<std::uint32_t>(k);
      if (k == Kind::unknown) return done(STATUS_OBJECT_NAME_NOT_FOUND,OpenReason::unknown_name);
      // NT FILE_OPEN (1); all create/overwrite/supersede dispositions refuse.
      // No FILE_DELETE_ON_CLOSE (0x1000), FILE_OPEN_BY_FILE_ID (0x2000),
      // FILE_OPEN_REPARSE_POINT (0x200000), or unrecognized create option.
      const auto allowed_options=[](Kind role,ULONG value,ULONG shares) constexpr noexcept {
        constexpr ULONG options = 0x00000001U | 0x00000002U | 0x00000004U |
            0x00000008U | 0x00000010U | 0x00000020U | 0x00000040U |
            0x00000080U | 0x00000100U | 0x00000200U | 0x00000400U |
            0x00000800U | 0x00004000U | 0x00008000U;
        // Exact stock OpenVirtualDisk metadata-open observation: FILE_OPEN_NO_RECALL
        // prevents offline recall during an open; this fixed, locally resident
        // carrier has no remote storage or hydration. Admit this one named-file
        // option only; caller identity/access/share and every other gate follow.
        constexpr ULONG no_recall=0x00400000U;
        // Exact native ARM64 OpenVirtualDisk metadata-open observation:
        // FILE_DISALLOW_EXCLUSIVE rejects a non-share-read open when write
        // access would not be granted. Our fixed carrier admits this bit
        // only with explicit FILE_SHARE_READ; it never broadens access or
        // relies on an implicit write grant. All normal gates still follow.
        constexpr ULONG disallow_exclusive=0x00020000U;
        const auto mask=options | (role==Kind::file ? no_recall|disallow_exclusive : 0U);
        return (value & ~mask)==0U &&
               (!(value & disallow_exclusive) || (shares & FILE_SHARE_READ));
      };
      static_assert(allowed_options(Kind::file,0x00400060U,0U));
      static_assert(allowed_options(Kind::file,0x00000060U,0U));
      static_assert(!allowed_options(Kind::root,0x00400060U,FILE_SHARE_READ));
      static_assert(!allowed_options(Kind::unknown,0x00400060U,FILE_SHARE_READ));
      static_assert(!allowed_options(Kind::file,0x00401060U,FILE_SHARE_READ)); // delete-on-close
      static_assert(!allowed_options(Kind::file,0x00600060U,FILE_SHARE_READ)); // open reparse point
      static_assert(!allowed_options(Kind::file,0x00410060U,FILE_SHARE_READ)); // unrelated oplock
      // Exact observed native request and conservative no-exclusive boundary.
      static_assert(allowed_options(Kind::file,0x00420060U,7U));
      static_assert(allowed_options(Kind::file,0x00420060U,FILE_SHARE_READ));
      static_assert(!allowed_options(Kind::file,0x00420060U,0U));
      static_assert(!allowed_options(Kind::file,0x00420060U,FILE_SHARE_WRITE|FILE_SHARE_DELETE));
      static_assert(!allowed_options(Kind::root,0x00420060U,FILE_SHARE_READ));
      static_assert(!allowed_options(Kind::unknown,0x00420060U,FILE_SHARE_READ));
      static_assert(!allowed_options(Kind::file,0x00430060U,FILE_SHARE_READ)); // unrelated oplock
      static_assert(!allowed_options(Kind::file,0x00620060U,FILE_SHARE_READ)); // open reparse point
      static_assert(!allowed_options(Kind::file,0x00421060U,FILE_SHARE_READ)); // delete-on-close
      if (disposition != 1) return done(STATUS_ACCESS_DENIED,OpenReason::disposition);
      if (!allowed_options(k,create_options,share)) return done(STATUS_ACCESS_DENIED,OpenReason::options);
      if (share & ~share_mask) return done(STATUS_ACCESS_DENIED,OpenReason::share);
      if (f->Context) return done(STATUS_ACCESS_DENIED,OpenReason::prior_context);
      if (f->DeletePending) return done(STATUS_ACCESS_DENIED,OpenReason::delete_pending);
      row.requestor=a->requestor(f);
      if (row.requestor!=Requestor::owner && row.requestor!=Requestor::system)
        return done(STATUS_ACCESS_DENIED,OpenReason::requestor);
      if ((k==Kind::root && (create_options & 0x40)) ||
          (k==Kind::file && ((create_options & 1) || f->IsDirectory)))
        return done(k==Kind::root ? STATUS_FILE_IS_A_DIRECTORY : STATUS_NOT_A_DIRECTORY,
                    OpenReason::directory_mismatch);
      GENERIC_MAPPING map{FILE_GENERIC_READ, FILE_GENERIC_WRITE, FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS};
      MapGenericMask(&access,&map);
      row.mapped=access;row.mapped_valid=true;
      // Traversal of the one root directory is admitted; file execution
      // and destructive/security changes are never granted.
      const ACCESS_MASK allowed = permitted | (k==Kind::root ? FILE_TRAVERSE : 0U);
      if (access & ~allowed) return done(STATUS_ACCESS_DENIED,OpenReason::unsupported_access);
      if ((k==Kind::root || a->read_only_) && (access & writing))
        return done(STATUS_ACCESS_DENIED,OpenReason::write_protect);
      if ((access & FILE_APPEND_DATA) && !(access & FILE_WRITE_DATA))
        return done(STATUS_ACCESS_DENIED,OpenReason::append_without_write);
      const std::lock_guard lock(a->mutex_);
      if (!a->ready()) return done(STATUS_IO_DEVICE_ERROR,OpenReason::unavailable);
      if (a->draining_) return done(STATUS_IO_DEVICE_ERROR,OpenReason::retiring);
      for (const auto& c:a->contexts_)
        if (c.id && c.kind==k && !shared(c,access,share))
          return done(STATUS_SHARING_VIOLATION,OpenReason::sharing);
      auto slot=std::ranges::find_if(a->contexts_,[](const Context& c){return !c.id;});
      if (slot==a->contexts_.end() || !a->next_id_)
        return done(STATUS_INSUFFICIENT_RESOURCES,OpenReason::context_limit);
      slot->id=a->next_id_++;
      slot->kind=k;
      slot->access=access;
      slot->share=share;
      slot->cleaned=false;
      f->Context=slot->id;
      f->IsDirectory=static_cast<UCHAR>(k==Kind::root);
      return done(STATUS_SUCCESS,OpenReason::granted);
    } catch (...) {
      return done(STATUS_IO_DEVICE_ERROR,OpenReason::exception);
    }
  }

  static void DOKAN_CALLBACK cleanup(LPCWSTR path, PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || !f->Context) return; // No admitted context was created.
    try {
      const std::lock_guard lock(a->mutex_);
      auto* c=a->entry(f,kind(path));
      if (!c) {
        a->lifecycle_fault(LifecycleSite::cleanup,LifecycleReason::other,kind(path),f);
        return;
      }
      // A late legitimate paging operation may follow Cleanup. Preserve the
      // original grant/share/identity until the distinct final Close.
      c->cleaned=true;
      ++a->counters_.cleanup;
    } catch (...) { /* no void callback can manufacture an acknowledgement */ }
  }
  static void DOKAN_CALLBACK close(LPCWSTR path, PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || !f->Context) return; // No admitted context was created.
    try {
      const std::lock_guard lock(a->mutex_);
      auto* c=a->entry(f,kind(path),true);
      if (!c || !c->cleaned) {
        a->lifecycle_fault(LifecycleSite::close,LifecycleReason::other,kind(path),f);
        return;
      }
      *c={};
      f->Context=0;
      ++a->counters_.close;
    } catch (...) { /* no successful barrier is inferred */ }
  }
  static NTSTATUS DOKAN_CALLBACK read(LPCWSTR path, LPVOID buffer,DWORD length,LPDWORD actual,
      LONGLONG offset,PDOKAN_FILE_INFO f) noexcept {
    if (!actual) return STATUS_INVALID_PARAMETER;
    *actual=0;
    auto* a=owner(f);
    if (!a || kind(path)!=Kind::file || offset<0 || (length && !buffer))
      return STATUS_INVALID_PARAMETER;
    try {
      const std::lock_guard lock(a->mutex_);
      const auto* c=a->entry(f,Kind::file,f->PagingIo!=0);
      if (!c || !(c->access & FILE_READ_DATA)) return STATUS_ACCESS_DENIED;
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      auto* trace=a->trace_begin('R',offset,length,f);
      if (!trace) return STATUS_INSUFFICIENT_RESOURCES;
      try {
        const auto start=static_cast<std::uint64_t>(offset);
        if (start>=a->carrier_.size()) return finish(*trace,length ? STATUS_END_OF_FILE : STATUS_SUCCESS);
        const auto amount=static_cast<DWORD>((std::min)(static_cast<std::uint64_t>(length),a->carrier_.size()-start));
        if (amount>FixedFileCarrier::maximum_read_bytes) return finish(*trace,STATUS_INVALID_BUFFER_SIZE);
        auto bytes=a->carrier_.read(start,amount);
        if (bytes.size()!=amount) return finish(*trace,STATUS_IO_DEVICE_ERROR);
        if (amount) std::memcpy(buffer,bytes.data(),amount);
        *actual=amount;
        if (amount) GetSystemTimeAsFileTime(&a->access_time_);
        ++a->counters_.reads;
        return finish(*trace,STATUS_SUCCESS,amount);
      } catch (...) { return finish(*trace,STATUS_IO_DEVICE_ERROR); }
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }

  static NTSTATUS DOKAN_CALLBACK write(LPCWSTR path,LPCVOID buffer,DWORD length,LPDWORD actual,
      LONGLONG offset,PDOKAN_FILE_INFO f) noexcept {
    if (!actual) return STATUS_INVALID_PARAMETER;
    *actual=0;
    auto* a=owner(f);
    if (!a || kind(path)!=Kind::file || offset<0 || (length && !buffer) || f->WriteToEndOfFile)
      return STATUS_INVALID_PARAMETER;
    try {
      const std::lock_guard lock(a->mutex_);
      const auto* c=a->entry(f,Kind::file,f->PagingIo!=0);
      if (!c || !(c->access & FILE_WRITE_DATA)) return STATUS_ACCESS_DENIED;
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      auto* trace=a->trace_begin('W',offset,length,f);
      if (!trace) return STATUS_INSUFFICIENT_RESOURCES;
      try {
        const auto start=static_cast<std::uint64_t>(offset);
        if (start>a->carrier_.data_bytes() || length>a->carrier_.data_bytes()-start ||
            length>FixedFileCarrier::maximum_write_bytes) return finish(*trace,STATUS_INVALID_PARAMETER);
        if (length && (start+length-1)/kNativeExtentBytes-start/kNativeExtentBytes+1>kNativeMaxDirtyExtents)
          return finish(*trace,STATUS_INVALID_PARAMETER);
        const auto receipt=a->carrier_.write(start, std::span(static_cast<const std::byte*>(buffer),length));
        if (receipt.transferred!=length) return finish(*trace,STATUS_IO_DEVICE_ERROR);
        *actual=length;
        if (length) GetSystemTimeAsFileTime(&a->write_time_);
        ++a->counters_.writes;
        a->counters_.written+=length;
        return finish(*trace,STATUS_SUCCESS,length,receipt.sequence,receipt.generation);
      } catch (const std::out_of_range&) { return finish(*trace,STATUS_INVALID_PARAMETER); }
        catch (...) { return finish(*trace,STATUS_IO_DEVICE_ERROR); }
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }

  static NTSTATUS DOKAN_CALLBACK flush(LPCWSTR path,PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || kind(path)!=Kind::file) return STATUS_INVALID_DEVICE_REQUEST;
    try {
      const std::lock_guard lock(a->mutex_);
      const auto* c=a->entry(f,Kind::file,true);
      if (!c || !(c->access & FILE_WRITE_DATA)) return STATUS_ACCESS_DENIED;
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      auto* trace=a->trace_begin('F',0,0,f);
      if (!trace) return STATUS_INSUFFICIENT_RESOURCES;
      ++a->counters_.named_flush;
      a->observation_.before_named_flush();
      try {
        const auto ack=a->carrier_.flush();
        if (ack.transferred) throw std::runtime_error("carrier flush receipt");
        ++a->counters_.committed_flush;
        a->observation_.after_named_flush(true);
        return finish(*trace,STATUS_SUCCESS,0,ack.sequence,ack.generation);
      } catch (...) {
        ++a->counters_.failed_flush;
        a->observation_.after_named_flush(false);
        return finish(*trace,STATUS_IO_DEVICE_ERROR);
      }
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }

  static NTSTATUS DOKAN_CALLBACK information(LPCWSTR path,LPBY_HANDLE_FILE_INFORMATION b,
      PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || !b) return STATUS_INVALID_PARAMETER;
    try {
      const std::lock_guard lock(a->mutex_);
      const auto k=kind(path);
      if (!a->entry(f,k,true)) return STATUS_ACCESS_DENIED;
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      *b={};
      b->dwFileAttributes=k==Kind::root?FILE_ATTRIBUTE_DIRECTORY:
          (a->read_only_?FILE_ATTRIBUTE_READONLY:FILE_ATTRIBUTE_NORMAL);
      b->ftCreationTime=a->creation_;
      b->ftLastAccessTime=a->access_time_;
      b->ftLastWriteTime=a->write_time_;
      const auto n=k==Kind::file?a->carrier_.size():0;
      b->nFileSizeHigh=static_cast<DWORD>(n>>32U);
      b->nFileSizeLow=static_cast<DWORD>(n&0xffffffffU);
      b->dwVolumeSerialNumber=0x46534c54U;
      b->nNumberOfLinks=1;
      b->nFileIndexLow=k==Kind::root?1:2;
      return STATUS_SUCCESS;
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }

  static NTSTATUS DOKAN_CALLBACK find(LPCWSTR path,PFillFindData fill,PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || !fill || kind(path)!=Kind::root) return STATUS_INVALID_PARAMETER;
    try {
      const std::lock_guard lock(a->mutex_);
      const auto* c=a->entry(f,Kind::root);
      if (!c || !(c->access&FILE_LIST_DIRECTORY)) return STATUS_ACCESS_DENIED;
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      WIN32_FIND_DATAW b{};
      b.dwFileAttributes=a->read_only_?FILE_ATTRIBUTE_READONLY:FILE_ATTRIBUTE_NORMAL;
      b.ftCreationTime=a->creation_;
      b.ftLastAccessTime=a->access_time_;
      b.ftLastWriteTime=a->write_time_;
      const auto n=a->carrier_.size();
      b.nFileSizeHigh=static_cast<DWORD>(n>>32U);
      b.nFileSizeLow=static_cast<DWORD>(n&0xffffffffU);
      std::ranges::copy(filename,b.cFileName);
      b.cFileName[filename.size()]=L'\0';
      return fill(&b,f)==0?STATUS_SUCCESS:STATUS_BUFFER_OVERFLOW;
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }
  static NTSTATUS DOKAN_CALLBACK set_size(LPCWSTR path,LONGLONG n,PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || kind(path)!=Kind::file || n<0) return STATUS_INVALID_PARAMETER;
    try {
      const std::lock_guard lock(a->mutex_);
      const auto* c=a->entry(f,Kind::file);
      if (!c || !(c->access&FILE_WRITE_DATA)) return STATUS_ACCESS_DENIED;
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      return static_cast<std::uint64_t>(n)==a->carrier_.size()?STATUS_SUCCESS:STATUS_INVALID_DEVICE_REQUEST;
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }
  static NTSTATUS DOKAN_CALLBACK set_allocation(LPCWSTR path,LONGLONG n,PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || kind(path)!=Kind::file || n<0) return STATUS_INVALID_PARAMETER;
    try {
      const std::lock_guard lock(a->mutex_);
      const auto* c=a->entry(f,Kind::file);
      if (!c || !(c->access&FILE_WRITE_DATA)) return STATUS_ACCESS_DENIED;
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      const auto size=a->carrier_.size();
      const auto aligned=(size+4095U)/4096U*4096U;
      return static_cast<std::uint64_t>(n)==aligned?STATUS_SUCCESS:STATUS_INVALID_DEVICE_REQUEST;
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }
  static NTSTATUS DOKAN_CALLBACK space(PULONGLONG free,PULONGLONG total,PULONGLONG available,
      PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || !free || !total || !available) return STATUS_INVALID_PARAMETER;
    try {
      const std::lock_guard lock(a->mutex_);
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      // One existing logical file, no new allocation/growth or physical claim.
      *free=0; *available=0; *total=(a->carrier_.size()+4095U)/4096U*4096U;
      return STATUS_SUCCESS;
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }
  static NTSTATUS DOKAN_CALLBACK volume(LPWSTR name,DWORD name_cap,LPDWORD serial,
      LPDWORD max_component,LPDWORD flags,LPWSTR fs,DWORD fs_cap,PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    constexpr std::wstring_view label=L"FlitzCarrier";
    constexpr std::wstring_view type=L"FlitzCarrier";
    if (!a || !name || !serial || !max_component || !flags || !fs ||
        name_cap<=label.size() || fs_cap<=type.size()) return STATUS_BUFFER_TOO_SMALL;
    try {
      const std::lock_guard lock(a->mutex_);
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      std::ranges::copy(label,name); name[label.size()]=L'\0';
      std::ranges::copy(type,fs); fs[type.size()]=L'\0';
      *serial=0x46534c54U; *max_component=255;
      *flags=FILE_CASE_PRESERVED_NAMES|FILE_UNICODE_ON_DISK;
      return STATUS_SUCCESS;
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }
  static NTSTATUS DOKAN_CALLBACK get_security(LPCWSTR path,PSECURITY_INFORMATION requested,
      PSECURITY_DESCRIPTOR out,ULONG length,PULONG needed,PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || !requested || !needed || (!out && length)) return STATUS_INVALID_PARAMETER;
    *needed=0;
    if (*requested&~(OWNER_SECURITY_INFORMATION|GROUP_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION))
      return STATUS_ACCESS_DENIED;
    try {
      const std::lock_guard lock(a->mutex_);
      const auto* c=a->entry(f,kind(path),true);
      if (!c || !(c->access&READ_CONTROL)) return STATUS_ACCESS_DENIED;
      DWORD n=0;
      const BOOL ok=GetPrivateObjectSecurity(a->descriptor_.data(),*requested,out,length,&n);
      *needed=n;
      if (ok) return STATUS_SUCCESS;
      return GetLastError()==ERROR_INSUFFICIENT_BUFFER?STATUS_BUFFER_OVERFLOW:STATUS_ACCESS_DENIED;
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }

  static NTSTATUS DOKAN_CALLBACK mounted(LPCWSTR path,PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || !path) return STATUS_INVALID_PARAMETER;
    try {
      const std::lock_guard lock(a->mutex_);
      if (a->counters_.mounted || a->counters_.unmounted ||
          (CompareStringOrdinal(path,-1,a->owned_mount_.c_str(),-1,TRUE)!=CSTR_EQUAL &&
           CompareStringOrdinal(path,-1,(a->owned_mount_+L"\\").c_str(),-1,TRUE)!=CSTR_EQUAL)) {
        a->lifecycle_fault(LifecycleSite::mounted,
            (a->counters_.mounted||a->counters_.unmounted)?LifecycleReason::mount_order:LifecycleReason::mount_path,
            Kind::unknown,f);
        return STATUS_IO_DEVICE_ERROR;
      }
      a->counters_.mounted=true;
      return STATUS_SUCCESS;
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }
  static NTSTATUS DOKAN_CALLBACK unmounted(PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a) return STATUS_INVALID_PARAMETER;
    try {
      const std::lock_guard lock(a->mutex_);
      if (!a->counters_.mounted || a->counters_.unmounted)
        a->lifecycle_fault(LifecycleSite::unmounted,LifecycleReason::unmount_order,Kind::unknown,f);
      a->counters_.unmounted=true;
      return a->counters_.lifecycle_fault?STATUS_IO_DEVICE_ERROR:STATUS_SUCCESS;
    } catch (...) { return STATUS_IO_DEVICE_ERROR; }
  }
  static NTSTATUS DOKAN_CALLBACK refuse_attributes(LPCWSTR,DWORD,PDOKAN_FILE_INFO) noexcept {
    return STATUS_ACCESS_DENIED;
  }
  static NTSTATUS DOKAN_CALLBACK refuse_time(LPCWSTR,const FILETIME*,const FILETIME*,const FILETIME*,
      PDOKAN_FILE_INFO) noexcept { return STATUS_ACCESS_DENIED; }
  static NTSTATUS DOKAN_CALLBACK refuse_delete(LPCWSTR,PDOKAN_FILE_INFO) noexcept { return STATUS_ACCESS_DENIED; }
  static NTSTATUS DOKAN_CALLBACK refuse_move(LPCWSTR,LPCWSTR,BOOL,PDOKAN_FILE_INFO) noexcept {
    return STATUS_ACCESS_DENIED;
  }
  static NTSTATUS DOKAN_CALLBACK refuse_security(LPCWSTR,PSECURITY_INFORMATION,PSECURITY_DESCRIPTOR,
      ULONG,PDOKAN_FILE_INFO) noexcept { return STATUS_ACCESS_DENIED; }
  static NTSTATUS DOKAN_CALLBACK refuse_streams(LPCWSTR,PFillFindStreamData,PVOID,PDOKAN_FILE_INFO) noexcept {
    return STATUS_NOT_SUPPORTED;
  }

  FixedFileCarrier& carrier_;
  const std::wstring owned_mount_;
  FixedCarrierFlushObservation& observation_;
  const bool read_only_;
  alignas(SID) Sid owner_sid_{};
  alignas(SID) Sid system_sid_{};
  std::vector<std::byte> descriptor_;
  std::array<Context,128> contexts_{};
  ULONG64 next_id_=1;
  Counters counters_{};
  bool draining_=false; // Guarded by mutex_; affects new CreateFile grants only.
  // Finite hosted observation; reaching the cap refuses rather than drops evidence.
  std::vector<Trace> trace_;
  std::size_t trace_count_=0;
  struct OpenAuditSlot { OpenTrace row{}; std::atomic<bool> complete{false}; };
  std::array<OpenAuditSlot,open_audit_capacity> open_audit_{};
  std::atomic<std::size_t> open_reserved_{0};
  std::atomic<bool> open_limit_{false};
  // Synthetic outer mount-local timestamps, not the inner NTFS metadata.
  FILETIME creation_{}, access_time_{}, write_time_{};
  mutable std::mutex mutex_;
};

}  // namespace flitzfs::detail
