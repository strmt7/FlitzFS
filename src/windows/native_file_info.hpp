#pragma once
#include "flitzfs/native_session.hpp"
#include <winfsp/winfsp.h>
namespace flitzfs {
// Explicit cache/reservation presentation, NEVER measured compressed or host
// allocation. A declaration is not backing/cache/client qualification.
enum class NativeFileInfoAllocation {unavailable,native_reserved_cache,indexed_reserved_cache};
std::uint64_t native_windows_allocation_limit(NativeFileInfoAllocation) noexcept;
std::uint64_t native_windows_eof_limit(NativeFileInfoAllocation) noexcept;
std::uint32_t native_windows_write_limit(NativeFileInfoAllocation) noexcept;
struct NativeWindowsIoOutcome {
  NTSTATUS status=STATUS_INVALID_DEVICE_STATE;
  bool offline_required=false;
};
// Pure bounded translation of captured facts; initialize ALL 72 ABI bytes.
// No fallback timestamps/attributes/reservations, backing I/O or allocation.
bool encode_native_file_info(const NativeInodeAllocationInfo&,NativeFileInfoAllocation,
    FSP_FSCTL_FILE_INFO&) noexcept;
// Synchronous engine bridges. Caller owns and serializes the session;
// exceptions never cross the ABI. Output/count stay zero on failure.
NativeWindowsIoOutcome dispatch_native_file_info(NativeFileSession&,const NativeFileHandle&,
    NativeFileInfoAllocation,FSP_FSCTL_FILE_INFO*) noexcept;
/// Dispatch a write on the serialized session and translate its outcome for WinFsp.
/// @param[in,out] session Session owned by the caller for the duration of this call.
/// @param[in] handle Adopted write context.
/// @param[in] buffer Input bytes borrowed until the call returns.
/// @param[in] offset File byte offset, or UINT64_MAX when appending.
/// @param[in] length Number of input bytes.
/// @param[in] append Whether to write at the selected file end.
/// @param[in] constrained Whether to limit the operation to the existing file size.
/// @param[in] effect Automatic file metadata update.
/// @param[in] mode Published allocation policy.
/// @param[out] transferred Acknowledged bytes, or zero on failure.
/// @param[out] output Resulting file metadata, or zero on failure.
/// @param[out] write_receipt Optional committed inode metadata.
/// @param[out] provider_refusal Optional encoded append plan when prepublication provider admission refused it.
/// @return WinFsp status and whether the session must go offline.
NativeWindowsIoOutcome dispatch_native_write(NativeFileSession& session,const NativeFileHandle& handle,
    const void* buffer,UINT64 offset,ULONG length,bool append,bool constrained,
    const NativeAutomaticMetadata& effect,NativeFileInfoAllocation mode,PULONG transferred,
    FSP_FSCTL_FILE_INFO* output,NativeInodeCommitInfo* write_receipt=nullptr,
    std::optional<PagedStoreAppendDemand>* provider_refusal=nullptr) noexcept;
// Explicit optional advice, with pure budget rejection before metadata reads.
// The write outputs follow dispatch_native_write.
NativeWindowsIoOutcome dispatch_native_write_with_lz4(NativeFileSession&,const NativeFileHandle&,
    const void* buffer,UINT64 offset,ULONG length,bool append,bool constrained,
    std::span<const NativeLz4ExtentCandidate>,const NativeAutomaticMetadata&,
    NativeFileInfoAllocation,PULONG transferred,FSP_FSCTL_FILE_INFO*,
    std::uint32_t* stored_lz4_candidates=nullptr,NativeInodeCommitInfo* write_receipt=nullptr,
    std::optional<PagedStoreAppendDemand>* provider_refusal=nullptr) noexcept;
NativeWindowsIoOutcome dispatch_native_set_size(NativeFileSession&,const NativeFileHandle&,
    UINT64 bytes,bool allocation,const NativeAutomaticMetadata&,NativeFileInfoAllocation,
    FSP_FSCTL_FILE_INFO*) noexcept;
NativeWindowsIoOutcome dispatch_native_flush(NativeFileSession&,const NativeFileHandle*,
    NativeFileInfoAllocation,FSP_FSCTL_FILE_INFO*) noexcept;
}
