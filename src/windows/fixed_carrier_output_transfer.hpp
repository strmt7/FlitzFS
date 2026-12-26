#pragma once
// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.

// Private Windows-only fixed carrier worker handoff. No public raw-handle
// factory, user path/drive choice, mount, or entitlement boundary. The one
// serialized controller admits a private ordinary root and never exports a
// weak/raw provider alias. Same-access inheritance is proven by the caller;
// neither this API nor the stamp proves a granted-access mask or no other
// writer by introspection.
#ifndef _WIN32
#error Fixed carrier Output transfer is Windows-only
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../fixed_file_carrier.hpp"
#include "../store_file.hpp"
#include <windows.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <type_traits>

namespace flitzfs::detail {

struct TransferFileIdentity {
  std::uint64_t volume=0;
  std::array<std::byte,16> file{};
  bool operator==(const TransferFileIdentity&) const noexcept=default;
};
struct TransferFileStamp {
  TransferFileIdentity identity{},parent{};
  std::int64_t created=0,written=0,changed=0;
  std::uint64_t extent=0;
  std::uint32_t attributes=0;
  bool operator==(const TransferFileStamp&) const noexcept=default;
};
struct TransferCheckpoint {
  FixedCarrierBinding accepted{};
  Digest logical{}; // complete decoded carrier data then its exact footer
  std::uint64_t capacity=0;
};
struct TransferOutputSeal {
  TransferFileStamp file{};
  VolumeFileProfile profile{};
  StoreIoContract contract{};
  TransferCheckpoint checkpoint{};
  Digest raw{}; // complete ordinary backing bytes; not authentication
  std::uint64_t read_calls=0,read_bytes=0,raw_pieces=0,logical_pieces=0;
  std::uint32_t event_closes=0;
  bool parent_closed=false,backing_closed=false;
};
static_assert(std::is_nothrow_copy_assignable_v<TransferOutputSeal>);

// Distinct B2 observation path after an independently validated actual
// bridge trace, explicit healthy carrier close, and every native/provider
// owner retired. The trace digest is an unkeyed integrity join, not proof
// of the caller's authority. The caller must independently verify its
// canonical finite trace and closure before admission. This is deliberately
// NOT a TransferCheckpoint with an independently expected logical digest.
struct TransferObservedRetirement {
  FixedCarrierBinding accepted{};
  FixedCarrierReceipt closed{};
  Digest trace_digest{};
  std::uint64_t capacity=0;
  std::uint32_t trace_nonempty_writes=0;
};
struct TransferObservedOutputSeal {
  TransferOutputSeal observed{};
  Digest trace_digest{};
};
static_assert(std::is_nothrow_copy_assignable_v<TransferObservedOutputSeal>);

enum class TransferOutputState : std::uint8_t { fresh, active, transferred, retired, unknown };

// One attempt, exclusive control thread. The caller must separately prove
// all previous provider/callback/session/writer/capture owners and native I/O
// are retired, no outstanding/unconfirmed request or writable mapping/IOCP
// association, and immutable named private stage authority. A strong-count
// test cannot prove absence of hidden weak/raw aliases. No retry or successor
// after any uncertainty; process exit is not an accepted retirement receipt.
class FixedCarrierOutputTransfer final {
 public:
  static constexpr std::uint64_t maximum_raw_bytes=128ULL*1024*1024;
  static constexpr std::uint64_t maximum_logical_bytes=64ULL*1024*1024;
  static constexpr std::uint64_t maximum_read_bytes=768ULL*1024*1024;
  static constexpr std::uint64_t maximum_read_calls=65536;
  FixedCarrierOutputTransfer();
  ~FixedCarrierOutputTransfer();
  FixedCarrierOutputTransfer(const FixedCarrierOutputTransfer&)=delete;
  FixedCarrierOutputTransfer& operator=(const FixedCarrierOutputTransfer&)=delete;
  TransferOutputState state() const noexcept;

  // Consume the sole known existing ordinary volume Output after prior
  // owners retired. On success exactly that already opened object is
  // extracted; no new pathname open. The output must start INVALID.
  bool extract(std::shared_ptr<StoreByteIo>& sole_output,
               const std::filesystem::path&,const TransferCheckpoint&,
               HANDLE& output,TransferOutputSeal&) noexcept;

  // Separately retire a sole already-created healthy carrier. This returns
  // a closed backing receipt, not a transferable handle. No pathname open.
  // All prior provider/writer/capture owners must already be retired.
  bool retire_prepared(std::shared_ptr<StoreByteIo>& sole_output,
                       const std::filesystem::path&,const TransferCheckpoint&,
                       TransferOutputSeal&) noexcept;

  // Explicit admission of an EXISTING private healthy carrier after a
  // previously accepted known close. Open exactly once with exclusive
  // read/write access, no creation/truncation, bind the original parent,
  // full file stamp, profile and checkpoint before payload verification.
  // On success the new file object is transferred without further reopen.
  // This is NOT uninterrupted same-file-object continuity across the
  // last-close gap; the trusted caller supplies the prior closed seal.
  bool reopen_existing(const std::filesystem::path&,const TransferOutputSeal& closed,
                       HANDLE& output,TransferOutputSeal&) noexcept;

  // Prepare against the borrowed inherited exact file, complete read-only
  // validation, then take the actual handle by noexcept final assignment.
  // On refusal the caller still owns its original handle and must HOLD.
  // The exact previous accepted checkpoint and whole ordinary raw digest
  // come from the supervisor's trusted pre-transfer observation, not child.
  bool adopt(HANDLE& inherited,const std::filesystem::path&,
             const TransferOutputSeal& expected) noexcept;

  // This is a strong owner for the exact existing trusted carrier only. Do
  // not export raw/weak aliases; no provider may acquire another writer.
  std::shared_ptr<StoreByteIo> active_provider() noexcept;

  // After known native/bridge retirement, verify the independently expected
  // post-write checkpoint and all bytes before explicitly closing events,
  // backing, and parent. A failed close is uncertain, never retried.
  bool retire(const TransferCheckpoint& expected,TransferOutputSeal&) noexcept;

  // Separate B2 observed final raw/logical seal: the final binding and
  // nonempty write count come from the already closed actual bridge, not
  // a generic latest-checkpoint choice. Caller independently proves all
  // lifecycle facts in TransferObservedRetirement's contract. This child
  // observation is not acceptance of intended user writes; a supervisor
  // must independently cold-verify the complete file AND expected guest
  // semantics after exact natural worker exit. Existing strict retire()
  // remains independently expected and cannot select this route.
  bool retire_observed_after_bridge(const TransferObservedRetirement&,
                                    TransferObservedOutputSeal&) noexcept;
 private:
  struct Attempt;
  std::unique_ptr<Attempt> attempt_;
};

} // namespace flitzfs::detail
