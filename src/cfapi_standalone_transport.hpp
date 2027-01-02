#pragma once
// Original bounded native transport primitives factored from the disposable
// R7 read/reclaim and B1b exclusive-lease writeback proofs. Internal Windows
// transport only: the caller owns the exact private scope, handles, lifecycle,
// callback fencing, durable generation transaction and sticky HOLD state.
// Not an arbitrary-path filesystem API, independent volume, or Store grant.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define WIN32_NO_STATUS
#include <windows.h>
#include <winioctl.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <bcrypt.h>
#include <cfapi.h>
#include <sddl.h>
#include <aclapi.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>
#include "clean_cfapi_directory_path_plan.hpp"

namespace flitz::standalone_cfapi {
inline constexpr DWORD logical = 65536;
inline constexpr DWORD body_extent_cap = 16u * 1024u * 1024u;
inline constexpr DWORD bad_attrs = FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE |
    FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_ENCRYPTED | 0x00040000u | 0x00400000u;

// Join the portable metadata geometry to the actual Windows SDK at compile
// time. A passing portable test never asserts the observed kernel state.
namespace directory_path=::flitz::clean_cfapi::directory_path;
static_assert(sizeof(DWORD)==sizeof(std::uint32_t));
static_assert(directory_path::file_type_disk==FILE_TYPE_DISK);
static_assert(directory_path::pin_unspecified==static_cast<std::uint32_t>(CF_PIN_STATE_UNSPECIFIED));
static_assert(directory_path::pin_pinned==static_cast<std::uint32_t>(CF_PIN_STATE_PINNED));
static_assert(directory_path::pin_unpinned==static_cast<std::uint32_t>(CF_PIN_STATE_UNPINNED));
static_assert(directory_path::pin_excluded==static_cast<std::uint32_t>(CF_PIN_STATE_EXCLUDED));
static_assert(directory_path::pin_inherit==static_cast<std::uint32_t>(CF_PIN_STATE_INHERIT));
[[nodiscard]] constexpr bool known_nonpinned_fixture_state(CF_PIN_STATE state) noexcept {
    return directory_path::known_nonpinned_fixture_state(static_cast<std::uint32_t>(state));
}
static_assert(directory_path::attr_directory==FILE_ATTRIBUTE_DIRECTORY);
static_assert(directory_path::attr_device==FILE_ATTRIBUTE_DEVICE);
static_assert(directory_path::attr_normal==FILE_ATTRIBUTE_NORMAL);
static_assert(directory_path::attr_reparse==FILE_ATTRIBUTE_REPARSE_POINT);
static_assert(directory_path::attr_offline==FILE_ATTRIBUTE_OFFLINE);
static_assert(directory_path::attr_encrypted==FILE_ATTRIBUTE_ENCRYPTED);
static_assert(directory_path::attr_recall_open_or_ea==FILE_ATTRIBUTE_RECALL_ON_OPEN);
#ifdef FILE_ATTRIBUTE_EA
static_assert(directory_path::attr_recall_open_or_ea==FILE_ATTRIBUTE_EA);
#endif
static_assert(directory_path::attr_recall_data==FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS);
static_assert(directory_path::bad_ordinary_attributes==bad_attrs);
static_assert((directory_path::bad_directory_attributes&~directory_path::attr_normal)==bad_attrs);

static_assert(directory_path::state_placeholder==static_cast<DWORD>(CF_PLACEHOLDER_STATE_PLACEHOLDER));
static_assert(directory_path::state_sync_root==static_cast<DWORD>(CF_PLACEHOLDER_STATE_SYNC_ROOT));
static_assert(directory_path::state_essential_property==static_cast<DWORD>(CF_PLACEHOLDER_STATE_ESSENTIAL_PROP_PRESENT));
static_assert(directory_path::state_in_sync==static_cast<DWORD>(CF_PLACEHOLDER_STATE_IN_SYNC));
static_assert(directory_path::state_partial==static_cast<DWORD>(CF_PLACEHOLDER_STATE_PARTIAL));
static_assert(directory_path::state_partially_on_disk==static_cast<DWORD>(CF_PLACEHOLDER_STATE_PARTIALLY_ON_DISK));
static_assert(directory_path::state_invalid==static_cast<DWORD>(CF_PLACEHOLDER_STATE_INVALID));
static_assert(std::array<std::uint32_t,16>{
    IO_REPARSE_TAG_CLOUD,IO_REPARSE_TAG_CLOUD_1,IO_REPARSE_TAG_CLOUD_2,IO_REPARSE_TAG_CLOUD_3,
    IO_REPARSE_TAG_CLOUD_4,IO_REPARSE_TAG_CLOUD_5,IO_REPARSE_TAG_CLOUD_6,IO_REPARSE_TAG_CLOUD_7,
    IO_REPARSE_TAG_CLOUD_8,IO_REPARSE_TAG_CLOUD_9,IO_REPARSE_TAG_CLOUD_A,IO_REPARSE_TAG_CLOUD_B,
    IO_REPARSE_TAG_CLOUD_C,IO_REPARSE_TAG_CLOUD_D,IO_REPARSE_TAG_CLOUD_E,IO_REPARSE_TAG_CLOUD_F
}==directory_path::cloud_tags);
using DirectoryKind=directory_path::DirectoryKind;
inline constexpr DWORD required_cloud_root_state=static_cast<DWORD>(directory_path::required_cloud_root_state);
inline constexpr DWORD permitted_cloud_root_state=static_cast<DWORD>(directory_path::permitted_cloud_root_state);
[[nodiscard]] constexpr bool cloud_directory_tag(DWORD tag) noexcept {
    return directory_path::cloud_directory_tag(static_cast<std::uint32_t>(tag));
}
[[nodiscard]] constexpr DirectoryKind classify_directory_metadata(
        DWORD attrs,DWORD tag,DWORD state,bool allow_cloud) noexcept {
    return directory_path::classify_directory_metadata(static_cast<std::uint32_t>(attrs),
        static_cast<std::uint32_t>(tag),static_cast<std::uint32_t>(state),allow_cloud);
}
using Body = std::array<unsigned char, logical>;
using Digest = std::array<unsigned char, 32>;
// Exact original phase/code retained. Retirement evidence is local-owner
// scope only: unknown close attempts and distinct known-owned residual slots.
// It does not claim that Windows has retired an ambiguous handle.
struct Failure {
    const char* phase;
    DWORD code;
    directory_path::RetirementEvidence retirement{};
};
[[noreturn]] void stop(const char* phase, DWORD code = ERROR_INVALID_DATA);
void need(bool good, const char* phase);
void win(BOOL good, const char* phase);
void cf(HRESULT hr, const char* phase);
LARGE_INTEGER li(LONGLONG n);

// At most body_extent_cap; positive extent requires a nonnull buffer.
Digest sha(const unsigned char* data, DWORD extent);
std::string hex(const Digest& d);
// Invalidates the caller's slot before calling CloseHandle. A thrown failure
// means unknown retirement; do not retry close or proceed to a successor.
// Independent, already-owned prefix retirement is cleanup only.
void close(HANDLE& h);
HANDLE opened(const std::wstring& p,DWORD rights,DWORD share,DWORD mode,DWORD flags,
              SECURITY_ATTRIBUTES* sa=nullptr);
FILE_ID_INFO id(HANDLE h);
bool same(const FILE_ID_INFO& a,const FILE_ID_INFO& b);
FILE_STANDARD_INFO standard(HANDLE h);
FILE_BASIC_INFO basic(HANDLE h);
struct Mark { FILE_ID_INFO key; FILE_BASIC_INFO b; };
Mark ordinary(HANDLE h,bool directory,DWORD extent);
bool stable(const Mark& a,const Mark& b);
std::wstring env(const wchar_t* name);
bool local_name(const std::wstring& p);
// Keep the native Failure shape while calling the exact shared pure prefix
// sequencing helper. Invalid lexical input never invokes either callback.
template<class Repeat,class Append>
void walk_local_directory_prefixes(const std::wstring& path,Repeat& rejoin,Append& append) {
    need(directory_path::walk_local_directory_prefixes(path,rejoin,append),"ROOT_LEXICAL");
}
struct Dir { HANDLE h; FILE_ID_INFO key; std::wstring name; };
Dir hold_dir(const std::wstring& p,bool cloud=false);
void repeat_dir(const Dir& d,bool cloud=false);
std::vector<Dir> hold_chain(const std::wstring& p);
void members(const std::wstring& p,const wchar_t* expected_leaf);
struct Token {
    std::array<unsigned char,SECURITY_MAX_SID_SIZE> user{};
    std::array<unsigned char,SECURITY_MAX_SID_SIZE> default_owner{};
    DWORD user_size=0,elevation=0,integrity=0;TOKEN_ELEVATION_TYPE type{};
};
Token token();
PSECURITY_DESCRIPTOR descriptor(Token& t,bool directory);
void own_acl(HANDLE h,Token& t,bool directory,bool inherited=false);
// Only the freshly created disposable placeholder may reach this owner-only scope.
struct AclProof {
    bool exact=false,user_owner=false,default_owner=false;
    SECURITY_DESCRIPTOR_CONTROL control{};
    std::vector<unsigned char> dacl;
};
AclProof placeholder_acl(HANDLE h,Token& t);
void repeat_owned_dir(const Dir& d,Token& t,bool cloud=false);
Dir create_dir(const std::wstring& p,Token& t);

bool exact_read(HANDLE h,unsigned char* p,DWORD n);
struct Range { LONGLONG off=0,len=0; };
bool requested(const CF_CALLBACK_PARAMETERS* p,Range& r);
// Rechecks fixed 4 KiB aligned 64 KiB range before any pointer arithmetic or
// CfExecute. The caller still owns callback identity/access authorization.
HRESULT transfer(const CF_CALLBACK_INFO& i,const Body* b,const Range& r);

// Immutable generation body primitives. The writer must be the caller's
// freshly CREATE_NEW, share-zero, synchronous owner-scoped ordinary handle,
// never an alternate stream. The body must remain immutable and the file pointer
// exclusively owned by this call. The caller must retain directory custody and treat any exception as HOLD.
// Never opens by path, renames, deletes, closes the supplied handle, publishes a
// manifest or updates a placeholder. Success is same-held readback after flush,
// not physical-power-loss or separate-handle durability.
Mark persist_new_held(HANDLE writer,Token& t,const Mark& birth,
                      std::span<const unsigned char> body);
// Exact current mark, bounded entire extent, owner ACL and SHA-256 checked;
// same synchronous ordinary-handle, no alternate stream and sole file pointer.
// Scratch is caller-private, unpublished and unspecified if any check fails.
void read_verified_held(HANDLE held,Token& t,const Mark& mark,
                        std::span<unsigned char> private_scratch,const Digest& digest);
}
