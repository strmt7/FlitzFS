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

namespace flitz::standalone_cfapi {
inline constexpr DWORD logical = 65536;
inline constexpr DWORD body_extent_cap = 16u * 1024u * 1024u;
inline constexpr DWORD bad_attrs = FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE |
    FILE_ATTRIBUTE_DEVICE | FILE_ATTRIBUTE_ENCRYPTED | 0x00040000u | 0x00400000u;
using Body = std::array<unsigned char, logical>;
using Digest = std::array<unsigned char, 32>;
struct Failure { const char* phase; DWORD code; };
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
