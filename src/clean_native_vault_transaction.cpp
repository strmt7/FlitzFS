// Original fixed native vault orchestration over the separately qualified
// held-body transport. The exact private role namespace is not caller input.
#include "clean_native_vault_transaction.hpp"
#include <algorithm>
#include <cwchar>
#include <type_traits>
#include <utility>

namespace flitz::clean_native_vault {
namespace {
static_assert(std::is_same_v<cg::Byte, unsigned char>);
constexpr std::array<const wchar_t*, role_count> leaves{{
    L"g0.payload", L"g0.manifest", L"g0.commit",
    L"g1.payload", L"g1.manifest", L"g1.commit"
}};
constexpr std::array<const wchar_t*, 2> vault_dirs{{L"good", L"bad_commit"}};

std::size_t index(Role role) {
    const auto value = static_cast<std::size_t>(role);
    ct::need(value < role_count, "VAULT_ROLE");
    return value;
}

// No recursion or member-provided path. One fixed exact set of names and
// attributes, bounded visits and one known enumeration retirement.
template<std::size_t N>
void exact_roster(const ct::Dir& directory,
                  const std::array<const wchar_t*, N>& names,
                  std::size_t count, bool directories) {
    ct::need(count <= N, "VAULT_ROSTER_CAP");
    WIN32_FIND_DATAW entry{};
    HANDLE search = FindFirstFileW((directory.name + L"\\*").c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE) {
        const DWORD failure = GetLastError();
        ct::need(count == 0 && failure == ERROR_FILE_NOT_FOUND, "VAULT_ROSTER_OPEN");
        return;
    }
    std::array<bool, N> seen{};
    std::size_t visited = 0;
    bool valid = true;
    for (;;) {
        if (std::wcscmp(entry.cFileName, L".") != 0 &&
            std::wcscmp(entry.cFileName, L"..") != 0) {
            ++visited;
            if (visited > count) {
                valid = false;
                break;
            }
            bool matched = false;
            for (std::size_t i = 0; i < count; ++i) {
                if (std::wcscmp(entry.cFileName, names[i]) != 0) continue;
                matched = true;
                if (seen[i] ||
                    ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != directories ||
                    (entry.dwFileAttributes & ct::bad_attrs) != 0) valid = false;
                seen[i] = true;
            }
            if (!matched) valid = false;
        }
        if (!FindNextFileW(search, &entry)) {
            if (GetLastError() != ERROR_NO_MORE_FILES) valid = false;
            break;
        }
    }
    ct::win(FindClose(search), "VAULT_ROSTER_CLOSE");
    ct::need(valid && visited == count &&
             std::all_of(seen.begin(), seen.begin() + static_cast<std::ptrdiff_t>(count),
                         [](bool value) { return value; }), "VAULT_ROSTER");
}

DWORD admitted_extent(std::size_t extent) {
    ct::need(extent <= ct::body_extent_cap, "VAULT_EXTENT_CAP");
    return static_cast<DWORD>(extent);
}

bool digest_exact(cg::View body, const cg::Digest& digest) {
    const DWORD extent = admitted_extent(body.size());
    return cg::sha256(body) == digest && ct::sha(body.data(), extent) == digest;
}

// Verify exact complete logical bytes through the existing Reader's strict
// per-call 64 KiB cap. Output, when requested, is a caller-private bounded
// fixture copy and must not escape on failure. Preflight retains no full raw.
void verify_logical_reader(const cg::Reader& reader, const Anchor& anchor, cg::Bytes* output) {
    ct::need(reader.size() == anchor.logical && reader.generation() == anchor.number &&
             anchor.logical <= cg::max_logical, "VAULT_LOGICAL_EXTENT");
    LogicalDigest stream(anchor.logical);
    if (output) output->resize(anchor.logical);
    std::size_t offset = 0;
    while (offset < anchor.logical) {
        const auto count = (std::min)(cg::chunk_bytes, anchor.logical - offset);
        const auto fragment = reader.read(offset, count);
        ct::need(fragment.size() == count, "VAULT_LOGICAL_FRAGMENT_EXTENT");
        stream.append(cg::View(fragment));
        if (output) {
            auto target = cg::Mut(*output).subspan(offset, count);
            std::copy(fragment.begin(), fragment.end(), target.begin());
        }
        offset += count;
    }
    ct::need(stream.finish() == anchor.logical_sha, "VAULT_LOGICAL_DIGEST");
    if (output) ct::need(digest_exact(cg::View(*output), anchor.logical_sha), "VAULT_LOGICAL_DIGEST");
}

void check_anchors(const Anchors& anchors) {
    const auto& a = anchors[0];
    const auto& b = anchors[1];
    ct::need(a.number == 1 && b.number == 2 &&
             a.previous_commit == cg::Digest{} && a.previous_manifest == cg::Digest{} &&
             b.previous_commit == a.commit_sha && b.previous_manifest == a.manifest_sha &&
             a.commit_sha != b.commit_sha, "VAULT_ANCHOR_CHAIN");
    for (const auto& anchor : anchors) {
        ct::need(anchor.logical <= cg::max_logical &&
                 anchor.manifest_extent == cg::manifest_header +
                     cg::entry_bytes * cg::chunk_count(anchor.logical) &&
                 anchor.manifest_extent <= cg::max_manifest &&
                 anchor.payload_extent <= anchor.logical, "VAULT_ANCHOR_GEOMETRY");
    }
}
} // namespace

LogicalDigest::LogicalDigest(std::size_t extent) : extent_(extent) {
    ct::need(extent_ <= cg::max_logical, "VAULT_LOGICAL_EXTENT");
}
void LogicalDigest::append(cg::View fragment) {
    ct::need(!blocked_ && !finished_, "VAULT_LOGICAL_STREAM_STATE");
    blocked_ = true;
    ct::need(consumed_ < extent_ &&
             fragment.size() == (std::min)(cg::chunk_bytes, extent_ - consumed_),
             "VAULT_LOGICAL_FRAGMENT_EXTENT");
    const auto full = fragment.size() / 64;
    for (std::size_t i = 0; i < full; ++i) cg::detail::absorb(state_, fragment.subspan(i * 64, 64));
    const auto remainder = fragment.subspan(full * 64);
    consumed_ += fragment.size();
    ct::need(remainder.empty() || consumed_ == extent_, "VAULT_LOGICAL_FRAGMENT_TAIL");
    tail_size_ = remainder.size();
    std::copy(remainder.begin(), remainder.end(), tail_.begin());
    blocked_ = false;
}
cg::Digest LogicalDigest::finish() {
    ct::need(!blocked_ && !finished_, "VAULT_LOGICAL_STREAM_STATE");
    blocked_ = true;
    ct::need(consumed_ == extent_ && tail_size_ == extent_ % 64, "VAULT_LOGICAL_TOTAL");
    std::array<cg::Byte, 128> final{};
    std::copy_n(tail_.begin(), tail_size_, final.begin());
    final[tail_size_] = 0x80u;
    const std::size_t used = tail_size_ < 56 ? 64 : 128;
    const auto bits = static_cast<std::uint64_t>(extent_) * 8u;
    for (std::size_t i = 0; i < 8; ++i)
        final[used - 1 - i] = static_cast<cg::Byte>((bits >> (i * 8u)) & 255u);
    for (std::size_t i = 0; i < used; i += 64) cg::detail::absorb(state_, cg::View(final).subspan(i, 64));
    cg::Digest result{};
    for (std::size_t i = 0; i < state_.size(); ++i)
        for (std::size_t j = 0; j < 4; ++j)
            result[i * 4 + j] = static_cast<cg::Byte>((state_[i] >> (24u - 8u * j)) & 255u);
    finished_ = true;
    return result;
}

IdentityLedger::IdentityLedger(std::span<const ct::Dir> ancestors) : ancestors_(ancestors) {
    ct::need(!ancestors_.empty() && ancestors_.size() <= 32, "VAULT_ANCESTOR_CAP");
}
void IdentityLedger::admit(const FILE_ID_INFO& key) {
    ct::need(count_ < keys_.size() &&
             key.VolumeSerialNumber == ancestors_.back().key.VolumeSerialNumber,
             "VAULT_VOLUME");
    for (const auto& ancestor : ancestors_) ct::need(!ct::same(ancestor.key, key), "VAULT_ANCESTRY");
    for (std::size_t i = 0; i < count_; ++i) ct::need(!ct::same(keys_[i], key), "VAULT_ALIAS");
    keys_[count_++] = key;
}
bool IdentityLedger::contains(const FILE_ID_INFO& key) const {
    for (std::size_t i = 0; i < count_; ++i) if (ct::same(keys_[i], key)) return true;
    return false;
}

void verify_outer_roster(const ct::Dir& outer, ct::Token& principal) {
    ct::repeat_owned_dir(outer, principal);
    exact_roster(outer, vault_dirs, vault_dirs.size(), true);
    ct::repeat_owned_dir(outer, principal);
}

Snapshot::Snapshot(Snapshot&& other) noexcept :
    anchors_(other.anchors_), bodies_(std::move(other.bodies_)),
    witnesses_(std::move(other.witnesses_)), count_(other.count_), receipt_(other.receipt_) {
    other.count_ = 0;
    other.receipt_ = rc::Receipt{};
}

rc::Slot Snapshot::prior() const {
    ct::need(count_ >= 3, "VAULT_SNAPSHOT_PRIOR");
    return {rc::Visibility::present, cg::View(bodies_[1]), cg::View(bodies_[0]),
            cg::View(bodies_[2]), witnesses_[1], witnesses_[0], witnesses_[2]};
}
rc::Slot Snapshot::next() const {
    ct::need(count_ == 3 || count_ == 5 || count_ == 6, "VAULT_SNAPSHOT_NEXT");
    rc::Slot slot;
    slot.visibility = count_ == 6 ? rc::Visibility::present : rc::Visibility::known_absent;
    if (count_ >= 5) {
        slot.manifest = cg::View(bodies_[4]);
        slot.payload = cg::View(bodies_[3]);
        slot.manifest_witness = witnesses_[4];
        slot.payload_witness = witnesses_[3];
    }
    if (count_ == 6) {
        slot.commit = cg::View(bodies_[5]);
        slot.commit_witness = witnesses_[5];
    }
    return slot;
}
cg::Bytes Snapshot::read(std::uint64_t generation) const {
    ct::need((generation == 1 && receipt_.prior_readable && count_ >= 3) ||
             (generation == 2 && receipt_.decision == rc::Decision::next &&
              receipt_.current == 2 && count_ == 6), "VAULT_READ_AUTHORITY");
    const auto which = static_cast<std::size_t>(generation - 1);
    const auto& anchor = anchors_[which];
    const auto offset = which * 3;
    const auto reader = cg::Reader::open(cg::View(bodies_[offset + 1]),
                                        cg::View(bodies_[offset]), generation,
                                        anchor.manifest_sha, anchor.previous_manifest);
    cg::Bytes result;
    verify_logical_reader(reader, anchor, &result);
    return result;
}

Vault::Vault(const ct::Dir& outer, const ct::Dir& directory,
             std::span<const ct::Dir> ancestors, ct::Token& principal,
             IdentityLedger& identities, const Anchors& anchors) :
    outer_(outer), directory_(directory), ancestors_(ancestors),
    principal_(principal), identities_(identities), anchors_(anchors) {
    readers_.fill(INVALID_HANDLE_VALUE);
    guards_.fill(INVALID_HANDLE_VALUE);
    check_anchors(anchors_);
    ct::need(!ancestors_.empty() && ancestors_.size() <= 32 &&
             outer_.name == ancestors_.back().name + L"\\flitz-clean-native-vault-r1" &&
             (directory_.name == outer_.name + L"\\good" ||
              directory_.name == outer_.name + L"\\bad_commit") &&
             identities_.contains(outer_.key) && identities_.contains(directory_.key) &&
             !ct::same(outer_.key, directory_.key) &&
             outer_.key.VolumeSerialNumber == directory_.key.VolumeSerialNumber,
             "VAULT_SCOPE");
    repeat_scope();
    roster(0);
}

void Vault::begin(bool commit_guard) {
    ct::need(!blocked_ && !terminal_, "VAULT_STICKY_HOLD");
    blocked_ = true;
    ct::need(writer_ == INVALID_HANDLE_VALUE && descriptor_ == nullptr &&
             std::all_of(readers_.begin(), readers_.end(),
                         [](HANDLE h) { return h == INVALID_HANDLE_VALUE; }) &&
             (commit_guard ? ((stage_ == 2 || stage_ == 5) && guard_count_ == stage_)
                           : guard_count_ == 0), "VAULT_OWNER_SLOTS");
    for (std::size_t at = 0; at < guards_.size(); ++at) {
        ct::need((guards_[at] != INVALID_HANDLE_VALUE) == (at < guard_count_), "VAULT_GUARD_OWNER");
    }
}
void Vault::repeat_scope() const {
    for (const auto& ancestor : ancestors_) ct::repeat_dir(ancestor);
    verify_outer_roster(outer_, principal_);
    ct::repeat_owned_dir(directory_, principal_);
}
void Vault::roster(std::size_t count) const {
    ct::repeat_owned_dir(directory_, principal_);
    exact_roster(directory_, leaves, count, false);
    ct::repeat_owned_dir(directory_, principal_);
}
std::wstring Vault::path(Role role) const {
    const auto value = directory_.name + L"\\" + leaves[index(role)];
    ct::need(ct::local_name(value), "VAULT_ROLE_PATH");
    return value;
}
void Vault::observe_absence(Role role) const {
    const auto value = path(role);
    HANDLE probe = CreateFileW(value.c_str(), FILE_READ_ATTRIBUTES | READ_CONTROL,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (probe != INVALID_HANDLE_VALUE) {
        ct::close(probe);
        ct::stop("VAULT_EXPECTED_ABSENT");
    }
    const DWORD failure = GetLastError();
    ct::need(failure == ERROR_FILE_NOT_FOUND, "VAULT_ABSENCE_UNKNOWN");
}
rc::Witness Vault::witness(std::size_t at) const {
    ct::need(at < stage_ && at < proofs_.size() && proofs_[at].has_value(), "VAULT_WITNESS");
    const auto& p = *proofs_[at];
    // Proof is installed only after actual same-held flush, known writer close,
    // independent exact cold bytes, known cold close and repeated private scope.
    return {p.extent, p.digest, true, true, true, true, true, true};
}

void Vault::persist_one(Role role, cg::View body, const cg::Digest& digest) {
    const bool commit_role = role == Role::g0_commit || role == Role::g1_commit;
    begin(commit_role);
    const auto at = index(role);
    ct::need(at == stage_ && !proofs_[at], "VAULT_ROLE_ORDER");
    const DWORD extent = admitted_extent(body.size());
    const cg::Bytes frozen(body.begin(), body.end());
    ct::need(digest_exact(cg::View(frozen), digest), "VAULT_BODY_ANCHOR");
    repeat_scope();
    roster(stage_);
    observe_absence(role);
    repeat_scope();

    descriptor_ = ct::descriptor(principal_, false);
    SECURITY_ATTRIBUTES security{sizeof(security), descriptor_, FALSE};
    writer_ = ct::opened(path(role), GENERIC_READ | GENERIC_WRITE | READ_CONTROL,
                         0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
                         &security);
    auto descriptor = std::exchange(descriptor_, nullptr);
    ct::need(LocalFree(descriptor) == nullptr, "VAULT_DESCRIPTOR_FREE");
    ct::own_acl(writer_, principal_, false);
    const auto birth = ct::ordinary(writer_, false, 0);
    identities_.admit(birth.key);
    const auto written = ct::persist_new_held(writer_, principal_, birth, frozen);
    ct::need(ct::same(written.key, birth.key), "VAULT_WRITER_ID");
    ct::close(writer_);

    // New independent object; final write timestamps may settle at writer
    // close. Establish a fresh post-close mark, not a coerced stamp equality.
    readers_[at] = ct::opened(path(role), GENERIC_READ | READ_CONTROL, FILE_SHARE_READ,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
    ct::own_acl(readers_[at], principal_, false);
    const auto cold_mark = ct::ordinary(readers_[at], false, extent);
    ct::need(ct::same(cold_mark.key, written.key), "VAULT_COLD_ID");
    cg::Bytes cold(frozen.size(), 0xa5);
    ct::read_verified_held(readers_[at], principal_, cold_mark, cold, digest);
    ct::need(cold == frozen && digest_exact(cg::View(cold), digest), "VAULT_COLD_BYTES");
    ct::own_acl(readers_[at], principal_, false);
    ct::need(ct::stable(cold_mark, ct::ordinary(readers_[at], false, extent)), "VAULT_COLD_MARK");
    ct::close(readers_[at]);
    roster(stage_ + 1);
    repeat_scope();
    if (commit_role) {
        // Retain every prior/next body guard continuously from before the
        // commit create until full commit cold read and exact held body repeats.
        repeat_commit_guards();
        guard_repeats_ += guard_count_;
        close_commit_guards();
        roster(stage_ + 1);
        repeat_scope();
    }
    proofs_[at] = Proof{cold_mark, frozen.size(), digest};
    ++stage_;
    ++birth_reads_;
    end();
}

const Anchor& Vault::body_anchor() const {
    ct::need(stage_ == 0 || (stage_ == 3 && last_snapshot_ == 3), "VAULT_BODY_STAGE");
    return anchors_[stage_ == 0 ? 0u : 1u];
}
const Anchor& Vault::commit_anchor() const {
    ct::need(stage_ == 2 || (stage_ == 5 && last_snapshot_ == 5), "VAULT_COMMIT_STAGE");
    return anchors_[stage_ == 2 ? 0u : 1u];
}
void Vault::persist_bodies(const cg::Generation& generation) {
    begin();
    const auto& anchor = body_anchor();
    const bool first = stage_ == 0;
    ct::need(generation.manifest.size() == anchor.manifest_extent &&
             generation.payload.size() == anchor.payload_extent &&
             generation.manifest_sha == anchor.manifest_sha &&
             digest_exact(cg::View(generation.manifest), anchor.manifest_sha) &&
             digest_exact(cg::View(generation.payload), anchor.payload_sha), "VAULT_BODY_ANCHOR");
    const auto reader = cg::Reader::open(cg::View(generation.manifest), cg::View(generation.payload),
                                        anchor.number, anchor.manifest_sha, anchor.previous_manifest);
    verify_logical_reader(reader, anchor, nullptr);
    end();
    persist_one(first ? Role::g0_payload : Role::g1_payload,
                cg::View(generation.payload), anchor.payload_sha);
    persist_one(first ? Role::g0_manifest : Role::g1_manifest,
                cg::View(generation.manifest), anchor.manifest_sha);
}
rc::Commit Vault::candidate(const cg::Generation& generation) {
    begin();
    const auto& anchor = commit_anchor();
    const auto at = stage_ - 2;
    const auto commit = rc::issue(generation, anchor.number, anchor.previous_commit,
                                  anchor.previous_manifest, witness(at + 1), witness(at));
    ct::need(commit.sha == anchor.commit_sha &&
             digest_exact(cg::View(commit.body), anchor.commit_sha), "VAULT_COMMIT_ANCHOR");
    end();
    return commit;
}
void Vault::open_commit_guards() {
    begin();
    ct::need((stage_ == 2 || (stage_ == 5 && last_snapshot_ == 5)) &&
             stage_ <= guards_.size(), "VAULT_GUARD_STAGE");
    repeat_scope();
    roster(stage_);
    guard_count_ = stage_;
    for (std::size_t at = 0; at < guard_count_; ++at) {
        ct::need(proofs_[at].has_value(), "VAULT_GUARD_PROOF");
        guards_[at] = ct::opened(path(static_cast<Role>(at)), GENERIC_READ | READ_CONTROL,
                                 FILE_SHARE_READ, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
        const auto& p = *proofs_[at];
        ct::own_acl(guards_[at], principal_, false);
        ct::need(ct::stable(p.cold_mark, ct::ordinary(guards_[at], false, admitted_extent(p.extent))),
                 "VAULT_GUARD_MARK");
    }
    repeat_commit_guards();
    guard_reads_ += guard_count_;
    // Controlled outstanding guard exclusions on the exact owned g0.payload;
    // no actual write, delete operation, metadata mutation or replacement.
    const std::array<DWORD, 2> attempts{{GENERIC_WRITE, DELETE}};
    const auto probe_path = path(Role::g0_payload);
    for (DWORD access : attempts) {
        HANDLE probe = CreateFileW(probe_path.c_str(), access,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (probe != INVALID_HANDLE_VALUE) {
            ct::close(probe);
            ct::stop("VAULT_GUARD_UNEXPECTED_OPEN");
        }
        const DWORD failure = GetLastError();
        ct::need(failure == ERROR_SHARING_VIOLATION, "VAULT_GUARD_DENIAL");
        ++guard_denials_;
    }
    roster(stage_);
    repeat_scope();
    end();
}
void Vault::repeat_commit_guards() const {
    ct::need(guard_count_ == stage_ && (stage_ == 2 || stage_ == 5), "VAULT_GUARD_STAGE");
    for (std::size_t at = 0; at < guard_count_; ++at) {
        const auto& p = *proofs_[at];
        ct::own_acl(guards_[at], principal_, false);
        ct::need(ct::stable(p.cold_mark, ct::ordinary(guards_[at], false, admitted_extent(p.extent))),
                 "VAULT_GUARD_MARK");
        cg::Bytes private_body(p.extent);
        ct::read_verified_held(guards_[at], principal_, p.cold_mark, private_body, p.digest);
        ct::need(digest_exact(cg::View(private_body), p.digest), "VAULT_GUARD_BODY");
    }
    for (std::size_t at = 0; at < guard_count_; ++at) {
        const auto& p = *proofs_[at];
        ct::own_acl(guards_[at], principal_, false);
        ct::need(ct::stable(p.cold_mark, ct::ordinary(guards_[at], false, admitted_extent(p.extent))),
                 "VAULT_GUARD_REPEAT");
    }
}
void Vault::close_commit_guards() {
    ct::need(guard_count_ == stage_, "VAULT_GUARD_STAGE");
    for (std::size_t at = guard_count_; at != 0; --at) ct::close(guards_[at - 1]);
    guard_count_ = 0;
}
void Vault::persist_commit(const cg::Generation& generation) {
    const auto commit = candidate(generation);
    const auto role = stage_ == 2 ? Role::g0_commit : Role::g1_commit;
    open_commit_guards();
    persist_one(role, cg::View(commit.body), commit.sha);
}

Snapshot Vault::observe() {
    begin();
    ct::need((stage_ == 3 || stage_ == 5 || stage_ == 6) && last_snapshot_ != stage_,
             "VAULT_SNAPSHOT_STAGE");
    repeat_scope();
    roster(stage_);
    if (stage_ != 6) observe_absence(Role::g1_commit);
    Snapshot snapshot(anchors_);
    snapshot.count_ = stage_;
    for (std::size_t at = 0; at < stage_; ++at) {
        ct::need(proofs_[at].has_value(), "VAULT_SNAPSHOT_PROOF");
        const auto& p = *proofs_[at];
        const DWORD extent = admitted_extent(p.extent);
        readers_[at] = ct::opened(path(static_cast<Role>(at)), GENERIC_READ | READ_CONTROL,
                                  FILE_SHARE_READ, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
        ct::own_acl(readers_[at], principal_, false);
        ct::need(ct::stable(p.cold_mark, ct::ordinary(readers_[at], false, extent)),
                 "VAULT_SNAPSHOT_ID");
        snapshot.bodies_[at].resize(p.extent);
    }
    // All current body handles remain held while reading and rechecking the
    // entire exact set. No shared file pointer or write/delete share.
    for (std::size_t at = 0; at < stage_; ++at) {
        const auto& p = *proofs_[at];
        ct::read_verified_held(readers_[at], principal_, p.cold_mark,
                               snapshot.bodies_[at], p.digest);
        ct::need(digest_exact(cg::View(snapshot.bodies_[at]), p.digest),
                 "VAULT_SNAPSHOT_DIGEST");
    }
    for (std::size_t at = 0; at < stage_; ++at) {
        const auto& p = *proofs_[at];
        ct::own_acl(readers_[at], principal_, false);
        ct::need(ct::stable(p.cold_mark, ct::ordinary(readers_[at], false, admitted_extent(p.extent))),
                 "VAULT_SNAPSHOT_REPEAT");
    }
    roster(stage_);
    repeat_scope();
    if (stage_ != 6) observe_absence(Role::g1_commit);
    for (std::size_t at = stage_; at != 0; --at) ct::close(readers_[at - 1]);
    roster(stage_);
    repeat_scope();
    if (stage_ != 6) observe_absence(Role::g1_commit);
    for (std::size_t at = 0; at < stage_; ++at) snapshot.witnesses_[at] = witness(at);
    snapshot.receipt_ = rc::recover_pair(snapshot.prior(), snapshot.next(),
                                        anchors_[0].commit_sha, anchors_[1].commit_sha);
    ct::need(snapshot.receipt_.prior_readable && snapshot.receipt_.no_delete,
             "VAULT_RECOVERY_PRIOR");
    if (stage_ != 6) {
        ct::need(snapshot.receipt_.decision == rc::Decision::prior &&
                 snapshot.receipt_.current == 1 &&
                 snapshot.receipt_.current_commit == anchors_[0].commit_sha,
                 "VAULT_RECOVERY_ABSENCE");
    } else {
        const bool next = snapshot.receipt_.decision == rc::Decision::next &&
            snapshot.receipt_.current == 2 &&
            snapshot.receipt_.current_commit == anchors_[1].commit_sha;
        const bool hold = snapshot.receipt_.decision == rc::Decision::hold &&
            snapshot.receipt_.current == 0 && snapshot.receipt_.current_commit == cg::Digest{};
        ct::need(next || hold, "VAULT_RECOVERY_PRESENT");
        terminal_ = true;
    }
    last_snapshot_ = stage_;
    snapshot_reads_ += stage_;
    if (snapshot.receipt_.decision != rc::Decision::hold) end();
    // A final HOLD is terminal and remains blocked; it yields only a private
    // diagnostic snapshot with prior readability, never a selected next.
    return snapshot;
}
void Vault::verify_retained() {
    ct::need(terminal_ && stage_ == role_count && writer_ == INVALID_HANDLE_VALUE &&
             descriptor_ == nullptr && guard_count_ == 0 &&
             std::all_of(readers_.begin(), readers_.end(),
                 [](HANDLE h) { return h == INVALID_HANDLE_VALUE; }) &&
             std::all_of(guards_.begin(), guards_.end(),
                 [](HANDLE h) { return h == INVALID_HANDLE_VALUE; }), "VAULT_RETAINED_STATE");
    const bool was_blocked = blocked_;
    blocked_ = true;
    repeat_scope();
    roster(stage_);
    blocked_ = was_blocked;
}
} // namespace flitz::clean_native_vault
