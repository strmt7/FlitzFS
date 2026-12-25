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
  struct Counters {
    std::uint64_t reads = 0, writes = 0, written = 0;
    std::uint64_t named_flush = 0, committed_flush = 0, failed_flush = 0;
    std::uint64_t cleanup = 0, close = 0;
    bool mounted = false, unmounted = false, lifecycle_fault = false;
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

  bool requestor(PDOKAN_FILE_INFO info) const noexcept {
    const auto token = DokanOpenRequestorToken(info);
    if (!token || token == INVALID_HANDLE_VALUE) return false;
    alignas(SID) Sid actual{};
    const auto ok = token_sid(token, actual);
    CloseHandle(token);
    return ok && (EqualSid(actual.data(), const_cast<std::byte*>(owner_sid_.data())) ||
                  EqualSid(actual.data(), const_cast<std::byte*>(system_sid_.data())));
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
  bool ready() const {
    return !counters_.lifecycle_fault && !counters_.unmounted && !carrier_.fenced();
  }
  Trace* trace_begin(char operation,LONGLONG offset,DWORD length,PDOKAN_FILE_INFO f) noexcept {
    if (trace_count_==trace_.size()) { counters_.lifecycle_fault=true; return nullptr; }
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
    try {
      const auto k = kind(path);
      if (k == Kind::unknown) return STATUS_OBJECT_NAME_NOT_FOUND;
      // NT FILE_OPEN (1); all create/overwrite/supersede dispositions refuse.
      // No FILE_DELETE_ON_CLOSE (0x1000), FILE_OPEN_BY_FILE_ID (0x2000),
      // FILE_OPEN_REPARSE_POINT (0x200000), or unrecognized create option.
      constexpr ULONG options = 0x00000001U | 0x00000002U | 0x00000004U |
          0x00000008U | 0x00000010U | 0x00000020U | 0x00000040U |
          0x00000080U | 0x00000100U | 0x00000200U | 0x00000400U |
          0x00000800U | 0x00004000U | 0x00008000U;
      if (disposition != 1 || (create_options & ~options) || (share & ~share_mask) ||
          f->Context || f->DeletePending || !a->requestor(f)) return STATUS_ACCESS_DENIED;
      if ((k==Kind::root && (create_options & 0x40)) ||
          (k==Kind::file && ((create_options & 1) || f->IsDirectory)))
        return k==Kind::root ? STATUS_FILE_IS_A_DIRECTORY : STATUS_NOT_A_DIRECTORY;
      GENERIC_MAPPING map{FILE_GENERIC_READ, FILE_GENERIC_WRITE, FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS};
      MapGenericMask(&access,&map);
      // Traversal of the one root directory is admitted; file execution
      // and destructive/security changes are never granted.
      const ACCESS_MASK allowed = permitted | (k==Kind::root ? FILE_TRAVERSE : 0U);
      if ((access & ~allowed) || ((k==Kind::root || a->read_only_) && (access & writing)) ||
          ((access & FILE_APPEND_DATA) && !(access & FILE_WRITE_DATA))) return STATUS_ACCESS_DENIED;
      const std::lock_guard lock(a->mutex_);
      if (!a->ready()) return STATUS_IO_DEVICE_ERROR;
      for (const auto& c:a->contexts_)
        if (c.id && c.kind==k && !shared(c,access,share)) return STATUS_SHARING_VIOLATION;
      auto slot=std::ranges::find_if(a->contexts_,[](const Context& c){return !c.id;});
      if (slot==a->contexts_.end() || !a->next_id_) return STATUS_INSUFFICIENT_RESOURCES;
      slot->id=a->next_id_++;
      slot->kind=k;
      slot->access=access;
      slot->share=share;
      slot->cleaned=false;
      f->Context=slot->id;
      f->IsDirectory=static_cast<UCHAR>(k==Kind::root);
      return STATUS_SUCCESS;
    } catch (...) {
      return STATUS_IO_DEVICE_ERROR;
    }
  }

  static void DOKAN_CALLBACK cleanup(LPCWSTR path, PDOKAN_FILE_INFO f) noexcept {
    auto* a=owner(f);
    if (!a || !f->Context) return; // No admitted context was created.
    try {
      const std::lock_guard lock(a->mutex_);
      auto* c=a->entry(f,kind(path));
      if (!c) { a->counters_.lifecycle_fault=true; return; }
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
      if (!c || !c->cleaned) { a->counters_.lifecycle_fault=true; return; }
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
        a->counters_.lifecycle_fault=true;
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
      if (!a->counters_.mounted || a->counters_.unmounted) a->counters_.lifecycle_fault=true;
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
  // Finite hosted observation; reaching the cap refuses rather than drops evidence.
  std::vector<Trace> trace_;
  std::size_t trace_count_=0;
  // Synthetic outer mount-local timestamps, not the inner NTFS metadata.
  FILETIME creation_{}, access_time_{}, write_time_{};
  mutable std::mutex mutex_;
};

}  // namespace flitzfs::detail
