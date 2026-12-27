#pragma once
// Original fixed two-generation native vault orchestration. The caller owns a
// new private ordinary NTFS scope and independent trusted commit anchors.
// This engineering control is not a provider, mount, restart or power-loss
// guarantee. On an uncertain native outcome it never overwrites or retries.
#include "cfapi_standalone_transport.hpp"
#include "clean_generation_recovery.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace flitz::clean_native_vault {
namespace cg = flitzfs::clean_generation;
namespace rc = flitzfs::clean_generation::recovery;
namespace ct = flitz::standalone_cfapi;

inline constexpr std::size_t role_count = 6;
inline constexpr std::size_t own_id_count = 15;
enum class Role : std::size_t {
    g0_payload, g0_manifest, g0_commit, g1_payload, g1_manifest, g1_commit
};

struct Anchor {
    std::uint64_t number{};
    std::size_t logical{}, manifest_extent{}, payload_extent{};
    cg::Digest logical_sha{}, manifest_sha{}, payload_sha{}, commit_sha{};
    cg::Digest previous_manifest{}, previous_commit{};
};
using Anchors = std::array<Anchor, 2>;

// Exact logical partition: successive 64 KiB chunks and one final exact
// short chunk. Uses the existing original SHA-256 compression function;
// no retained plaintext except at most the final 63-byte hash remainder.
class LogicalDigest final {
public:
    explicit LogicalDigest(std::size_t extent);
    LogicalDigest(const LogicalDigest&) = delete;
    LogicalDigest& operator=(const LogicalDigest&) = delete;
    void append(cg::View fragment);
    [[nodiscard]] cg::Digest finish();
private:
    std::array<std::uint32_t, 8> state_{{0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                         0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u}};
    std::array<cg::Byte, 64> tail_{};
    std::size_t extent_{}, consumed_{}, tail_size_{};
    bool blocked_{}, finished_{};
};

// Caller admits the fresh outer directory and two fresh child directories;
// persisted roles are admitted by Vault only. Exact identity, not a path.
class IdentityLedger final {
public:
    explicit IdentityLedger(std::span<const ct::Dir> ancestors);
    void admit(const FILE_ID_INFO& key);
    [[nodiscard]] bool contains(const FILE_ID_INFO& key) const;
    [[nodiscard]] std::size_t count() const noexcept { return count_; }
private:
    std::span<const ct::Dir> ancestors_;
    std::array<FILE_ID_INFO, own_id_count> keys_{};
    std::size_t count_{};
};

void verify_outer_roster(const ct::Dir& outer, ct::Token& principal);

// Move-only private full bytes and observed witnesses. Their lifetime is
// independent of subsequently closed handles. The only logical read allowed
// is the verified prior, or a separately selected next; not an orphan body.
class Snapshot final {
public:
    Snapshot(const Snapshot&) = delete;
    Snapshot& operator=(const Snapshot&) = delete;
    Snapshot(Snapshot&& other) noexcept;
    Snapshot& operator=(Snapshot&&) = delete;
    [[nodiscard]] const rc::Receipt& receipt() const noexcept { return receipt_; }
    [[nodiscard]] cg::Bytes read(std::uint64_t generation) const;
private:
    friend class Vault;
    explicit Snapshot(const Anchors& anchors) : anchors_(anchors) {}
    rc::Slot prior() const;
    rc::Slot next() const;
    Anchors anchors_{};
    std::array<cg::Bytes, role_count> bodies_{};
    std::array<std::optional<rc::Witness>, role_count> witnesses_{};
    std::size_t count_{};
    rc::Receipt receipt_{};
};

// The separate synthetic malformed-commit fixture is the only definition
// of this friend. There is no runtime corruption/fallback branch in Vault.
struct SyntheticMalformedCommitAccess;

class Vault final {
public:
    Vault(const ct::Dir& outer, const ct::Dir& directory,
          std::span<const ct::Dir> ancestors, ct::Token& principal,
          IdentityLedger& identities, const Anchors& anchors);
    Vault(const Vault&) = delete;
    Vault& operator=(const Vault&) = delete;
    Vault(Vault&&) = delete;
    Vault& operator=(Vault&&) = delete;

    // Exact generation 1 then 2, immutable private copies, bounded ordinary
    // CREATE_NEW body files and original/BCrypt SHA identity. The next
    // generation requires a prior known-observed snapshot of generation 1.
    void persist_bodies(const cg::Generation& generation);
    // Exact fresh commit only after payload+manifest witnesses; generation 2
    // additionally requires the five-role fresh snapshot and absent commit.
    void persist_commit(const cg::Generation& generation);
    // Observe precisely the expected 3/5/6 roles, independently read all
    // simultaneously held ordinary files and known-close every read handle.
    // Unknown or contradictory results cannot advance the vault.
    [[nodiscard]] Snapshot observe();
    // Read-only final exact owned roster after a known terminal observation.
    void verify_retained();
    [[nodiscard]] bool terminal() const noexcept { return terminal_; }
    [[nodiscard]] bool held() const noexcept { return blocked_; }
    [[nodiscard]] std::size_t persisted() const noexcept { return stage_; }
    [[nodiscard]] std::size_t initial_cold_reads() const noexcept { return birth_reads_; }
    [[nodiscard]] std::size_t snapshot_reads() const noexcept { return snapshot_reads_; }
    [[nodiscard]] std::size_t guard_reads() const noexcept { return guard_reads_; }
    [[nodiscard]] std::size_t guard_repeats() const noexcept { return guard_repeats_; }
    [[nodiscard]] std::size_t guard_denials() const noexcept { return guard_denials_; }

private:
    friend struct SyntheticMalformedCommitAccess;
    struct Proof {
        ct::Mark cold_mark{};
        std::size_t extent{};
        cg::Digest digest{};
    };
    void begin(bool commit_guard = false);
    void end() noexcept { blocked_ = false; }
    void repeat_scope() const;
    void roster(std::size_t count) const;
    void observe_absence(Role role) const;
    std::wstring path(Role role) const;
    rc::Witness witness(std::size_t index) const;
    void persist_one(Role role, cg::View body, const cg::Digest& digest);
    rc::Commit candidate(const cg::Generation& generation);
    void open_commit_guards();
    void repeat_commit_guards() const;
    void close_commit_guards();
    const Anchor& body_anchor() const;
    const Anchor& commit_anchor() const;

    const ct::Dir& outer_;
    const ct::Dir& directory_;
    std::span<const ct::Dir> ancestors_;
    ct::Token& principal_;
    IdentityLedger& identities_;
    Anchors anchors_{};
    std::array<std::optional<Proof>, role_count> proofs_{};
    // Explicit owner slots. An exception leaves any still-open owned slot
    // retained; no implicit close retry or successor. The disposable fixture
    // must not claim known retirement after a native failure.
    HANDLE writer_{INVALID_HANDLE_VALUE};
    std::array<HANDLE, role_count> readers_{};
    std::array<HANDLE, role_count - 1> guards_{};
    PSECURITY_DESCRIPTOR descriptor_{};
    std::size_t stage_{}, last_snapshot_{}, birth_reads_{}, snapshot_reads_{};
    std::size_t guard_count_{}, guard_reads_{}, guard_repeats_{}, guard_denials_{};
    bool blocked_{}, terminal_{};
};
} // namespace flitz::clean_native_vault
