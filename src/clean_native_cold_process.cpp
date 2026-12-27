#include "clean_native_cold_process.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <optional>
#include <iterator>
#include <stdexcept>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace flitz::clean_native_cold_process {
namespace {
constexpr std::array<const wchar_t*, 6> outer_names{{
    L"ticket", L"v0", L"v1", L"v2", L"v3", L"v4"
}};
constexpr std::array<const wchar_t*, 6> role_names{{
    L"g0.payload", L"g0.manifest", L"g0.commit",
    L"g1.payload", L"g1.manifest", L"g1.commit"
}};
constexpr std::array<const wchar_t*, 1> ticket_names{{L"authority.bin"}};
constexpr std::string_view authority_tag{"FLITZ_COLD_AUTH1"};
constexpr std::array<cc::Decision, tk::fixtures> expected_decisions{{
    cc::Decision::prior, cc::Decision::prior, cc::Decision::prior,
    cc::Decision::next, cc::Decision::hold
}};
constexpr auto io_chunk = static_cast<DWORD>(cg::chunk_bytes);

void checked(bool value, const char* phase) { nt::need(value, phase); }

[[nodiscard]] unsigned nibble(char ch) {
    if (ch >= '0' && ch <= '9') return static_cast<unsigned>(ch - '0');
    if (ch >= 'a' && ch <= 'f') return 10U + static_cast<unsigned>(ch - 'a');
    nt::stop("COLD_AUTH_HEX");
}
constexpr char hexchar(unsigned value) {
    return "0123456789abcdef"[value & 15U];
}
void append_hex(std::string& out, cg::View body) {
    for (const auto byte : body) {
        const auto value = static_cast<unsigned>(byte);
        out.push_back(hexchar(value >> 4U));
        out.push_back(hexchar(value));
    }
}
template<std::size_t N>
[[nodiscard]] std::array<cg::Byte, N> hex_array(std::string_view text) {
    checked(text.size() == 2 * N, "COLD_AUTH_WIDTH");
    std::array<cg::Byte, N> result{};
    for (std::size_t at = 0; at < N; ++at)
        result[at] = static_cast<cg::Byte>(16U * nibble(text[2 * at]) + nibble(text[2 * at + 1]));
    return result;
}
void validate_external(const ExternalRecord& external) {
    const auto& a = external.outer;
    const auto& b = external.ticket_parent;
    const auto& c = external.ticket_file;
    checked(cc::detail::valid_identity(a) && cc::detail::valid_identity(b) &&
            cc::detail::valid_identity(c) && a.volume == b.volume && a.volume == c.volume &&
            a != b && a != c && b != c && cc::detail::nonzero(external.ticket_sha),
            "COLD_AUTH_ID");
}
[[nodiscard]] cc::Identity cold_id(const FILE_ID_INFO& native) {
    cc::Identity result{static_cast<std::uint64_t>(native.VolumeSerialNumber), {}};
    static_assert(sizeof(native.FileId.Identifier) == 16);
    std::copy(std::begin(native.FileId.Identifier), std::end(native.FileId.Identifier), result.key.begin());
    checked(cc::detail::valid_identity(result), "COLD_NATIVE_ID");
    return result;
}
[[nodiscard]] DWORD body_extent(std::size_t size) {
    // All native actual fixtures use exactly the two known generation
    // anchors, short orphans or the 1024-byte ticket: no arbitrary large IO.
    checked(size > 0 && size <= 66073 && size <= nt::body_extent_cap, "COLD_EXTENT");
    return static_cast<DWORD>(size);
}
[[nodiscard]] bool exact_digest(cg::View body, const cg::Digest& digest) {
    const auto extent = body_extent(body.size());
    return cg::sha256(body) == digest && nt::sha(body.data(), extent) == digest;
}
[[nodiscard]] bool exact_bytes(cg::View left, cg::View right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin());
}
[[nodiscard]] std::wstring fixed_child(const nt::Dir& directory, const wchar_t* leaf) {
    const auto name = directory.name + L"\\" + leaf;
    checked(nt::local_name(name), "COLD_FIXED_PATH");
    return name;
}

// Exact independent ordinary directory enumeration; the set and type are
// supplied only by the fixed synthetic roles above. No recursive traversal.
template<std::size_t N>
void roster(const nt::Dir& dir, const std::array<const wchar_t*, N>& names,
            std::size_t count, bool directories) {
    checked(count <= N, "COLD_ROSTER_CAP");
    WIN32_FIND_DATAW entry{};
    HANDLE search = FindFirstFileW((dir.name + L"\\*").c_str(), &entry);
    if (search == INVALID_HANDLE_VALUE) {
        const DWORD failure = GetLastError();
        checked(count == 0 && failure == ERROR_FILE_NOT_FOUND, "COLD_ROSTER_OPEN");
        return;
    }
    std::array<bool, N> seen{};
    std::size_t visited = 0;
    bool valid = true;
    for (;;) {
        if (std::wcscmp(entry.cFileName, L".") != 0 && std::wcscmp(entry.cFileName, L"..") != 0) {
            ++visited;
            if (visited > count) { valid = false; break; }
            std::size_t at = 0;
            while (at < count && std::wcscmp(entry.cFileName, names[at]) != 0) ++at;
            if (at == count || seen[at] ||
                ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != directories ||
                (entry.dwFileAttributes & nt::bad_attrs) != 0) {
                valid = false;
                break;
            }
            seen[at] = true;
        }
        if (!FindNextFileW(search, &entry)) {
            const DWORD failure = GetLastError();
            if (failure != ERROR_NO_MORE_FILES) valid = false;
            break;
        }
    }
    const auto owned = std::exchange(search, INVALID_HANDLE_VALUE);
    nt::win(FindClose(owned), "COLD_ROSTER_CLOSE");
    checked(valid && visited == count &&
            std::all_of(seen.begin(), seen.begin() + static_cast<std::ptrdiff_t>(count),
                        [](bool item) { return item; }), "COLD_ROSTER");
}

void require_absent(const std::wstring& name, bool directory = false) {
    checked(nt::local_name(name), "COLD_FIXED_PATH");
    const DWORD flags = FILE_FLAG_OPEN_REPARSE_POINT |
        (directory ? FILE_FLAG_BACKUP_SEMANTICS : 0U);
    HANDLE probe = CreateFileW(name.c_str(), FILE_READ_ATTRIBUTES | READ_CONTROL,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, flags, nullptr);
    if (probe != INVALID_HANDLE_VALUE) {
        nt::close(probe);
        nt::stop("COLD_EXPECTED_ABSENT");
    }
    const DWORD failure = GetLastError();
    checked(failure == ERROR_FILE_NOT_FOUND, "COLD_ABSENCE_UNKNOWN");
}

class IdentityLedger final {
public:
    explicit IdentityLedger(std::span<const nt::Dir> ancestors) : ancestors_(ancestors) {
        checked(!ancestors_.empty(), "COLD_ANCESTORS");
    }
    void admit(const FILE_ID_INFO& info) {
        const auto id = cold_id(info);
        checked(id.volume == cold_id(ancestors_[0].key).volume && count_ < identities_.size(),
                "COLD_ID_SCOPE");
        for (const auto& parent : ancestors_)
            checked(!nt::same(parent.key, info), "COLD_ANCESTOR_ALIAS");
        for (std::size_t at = 0; at < count_; ++at)
            checked(identities_[at] != id, "COLD_ID_ALIAS");
        identities_[count_++] = id;
    }
    [[nodiscard]] std::size_t count() const noexcept { return count_; }
private:
    std::span<const nt::Dir> ancestors_;
    std::array<cc::Identity, identity_count> identities_{};
    std::size_t count_{};
};

// The disposable parent chain and own directories are explicitly retired
// on successful completion only. An unknown exception does not trigger a
// second CloseHandle or a later fixture. No destructor retries/discards.
class Scope final {
public:
    Scope() : principal(nt::token()), ancestors(nt::hold_chain(nt::env(L"RUNNER_TEMP"))),
              ledger(std::span<const nt::Dir>(ancestors)), outer{INVALID_HANDLE_VALUE, {}, {}},
              ticket{INVALID_HANDLE_VALUE, {}, {}} {
        checked(!ancestors.empty(), "COLD_ANCESTORS");
        outer.name = fixed_child(ancestors.back(), outer_leaf);
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    void repeat_parents() const {
        for (const auto& parent : ancestors) nt::repeat_dir(parent);
    }
    void repeat_outer() {
        repeat_parents();
        nt::repeat_owned_dir(outer, principal);
    }
    void repeat_ticket() {
        repeat_outer();
        nt::repeat_owned_dir(ticket, principal);
    }
    void repeat_complete() {
        repeat_ticket();
        roster(outer, outer_names, outer_names.size(), true);
        repeat_ticket();
    }
    void repeat_row(const nt::Dir& row, std::size_t count) {
        repeat_complete();
        nt::repeat_owned_dir(row, principal);
        roster(row, role_names, count, false);
        nt::repeat_owned_dir(row, principal);
        repeat_complete();
    }
    void close_all() {
        repeat_complete();
        roster(ticket, ticket_names, ticket_names.size(), false);
        repeat_ticket();
        nt::close(ticket.h);
        nt::close(outer.h);
        for (std::size_t at = ancestors.size(); at > 0; --at) nt::close(ancestors[at - 1].h);
    }
    nt::Token principal;
    std::vector<nt::Dir> ancestors;
    IdentityLedger ledger;
    nt::Dir outer, ticket;
};

struct Persisted {
    nt::Mark mark{};
    rc::Witness witness{};
};

void read_first(HANDLE h, nt::Token& principal, const nt::Mark& mark, cg::Mut buffer) {
    const DWORD extent = body_extent(buffer.size());
    checked(h != INVALID_HANDLE_VALUE && h != nullptr && GetFileType(h) == FILE_TYPE_DISK,
            "COLD_READ_HANDLE");
    nt::own_acl(h, principal, false);
    checked(nt::stable(mark, nt::ordinary(h, false, extent)), "COLD_READ_INITIAL_MARK");
    nt::win(SetFilePointerEx(h, nt::li(0), nullptr, FILE_BEGIN), "COLD_FIRST_SEEK");
    DWORD offset = 0;
    while (offset < extent) {
        const DWORD take = (std::min)(io_chunk, extent - offset);
        DWORD got = 0;
        nt::win(ReadFile(h, buffer.data() + offset, take, &got, nullptr), "COLD_FIRST_READ");
        checked(got == take, "COLD_FIRST_EXTENT");
        offset += take;
    }
    unsigned char extra = 0;
    DWORD got = 1;
    nt::win(ReadFile(h, &extra, 1, &got, nullptr), "COLD_FIRST_EOF");
    checked(got == 0, "COLD_FIRST_EOF");
    nt::own_acl(h, principal, false);
    checked(nt::stable(mark, nt::ordinary(h, false, extent)), "COLD_READ_FINAL_MARK");
}

[[nodiscard]] cg::Digest read_observed_twice(HANDLE h, nt::Token& principal,
                                            const nt::Mark& mark, cg::Bytes& body) {
    read_first(h, principal, mark, cg::Mut(body));
    const auto digest = cg::sha256(cg::View(body));
    checked(exact_digest(cg::View(body), digest), "COLD_OBSERVED_DIGEST");
    cg::Bytes separate(body.size());
    nt::read_verified_held(h, principal, mark, separate, digest);
    checked(exact_bytes(cg::View(body), cg::View(separate)) &&
            exact_digest(cg::View(separate), digest), "COLD_OBSERVED_REPEAT");
    return digest;
}

template<class Repeat>
[[nodiscard]] Persisted persist(Scope& scope, const std::wstring& path, cg::View body,
                                const cg::Digest& expected, Repeat&& repeat, Produced& counts) {
    const DWORD extent = body_extent(body.size());
    checked(exact_digest(body, expected), "COLD_PERSIST_INPUT");
    repeat();
    require_absent(path);
    repeat();
    auto descriptor = nt::descriptor(scope.principal, false);
    SECURITY_ATTRIBUTES security{sizeof(security), descriptor, FALSE};
    HANDLE writer = nt::opened(path, GENERIC_READ | GENERIC_WRITE | READ_CONTROL, 0,
                               CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
                               &security);
    auto owned_descriptor = std::exchange(descriptor, nullptr);
    checked(LocalFree(owned_descriptor) == nullptr, "COLD_DESCRIPTOR_FREE");
    nt::own_acl(writer, scope.principal, false);
    const auto birth = nt::ordinary(writer, false, 0);
    scope.ledger.admit(birth.key);
    const auto written = nt::persist_new_held(writer, scope.principal, birth, body);
    checked(nt::same(written.key, birth.key), "COLD_WRITER_ID");
    nt::close(writer);
    ++counts.writer_closes;
    // The creation changes the exact roster. The caller repeats the new
    // count immediately after this sole CREATE_NEW and before the cold open.
    repeat(true);
    HANDLE cold = nt::opened(path, GENERIC_READ | READ_CONTROL, FILE_SHARE_READ, OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT);
    nt::own_acl(cold, scope.principal, false);
    const auto mark = nt::ordinary(cold, false, extent);
    checked(nt::same(mark.key, birth.key), "COLD_BIRTH_ID");
    cg::Bytes buffer(body.size());
    const auto digest = read_observed_twice(cold, scope.principal, mark, buffer);
    checked(digest == expected && exact_bytes(body, cg::View(buffer)), "COLD_BIRTH_BYTES");
    counts.cold_reads += 2;
    repeat(true);
    nt::own_acl(cold, scope.principal, false);
    checked(nt::stable(mark, nt::ordinary(cold, false, extent)), "COLD_BIRTH_MARK");
    nt::close(cold);
    ++counts.cold_closes;
    repeat(true);
    return {mark, rc::Witness{body.size(), expected, true, true, true, true, true, true}};
}

[[nodiscard]] const cc::Anchor& generation_anchor(const cc::Anchor& prior,
                                                  const cc::Anchor& next, std::size_t role) {
    checked(role < role_names.size(), "COLD_ROLE");
    return role < 3 ? prior : next;
}
[[nodiscard]] std::size_t role_extent(const cc::Anchor& a, std::size_t role) {
    switch (role % 3) {
    case 0: return a.payload_extent;
    case 1: return a.manifest_extent;
    default: return rc::commit_bytes;
    }
}
[[nodiscard]] const cg::Digest& role_digest(const cc::Anchor& a, std::size_t role) {
    switch (role % 3) {
    case 0: return a.payload_sha;
    case 1: return a.manifest_sha;
    default: return a.commit_sha;
    }
}
void verify_input(const Input& input, const cc::Anchor& prior, const cc::Anchor& next) {
    tk::detail::anchors(prior, next);
    const std::array<const cc::Anchor*, 2> anchors{{&prior, &next}};
    const std::array<const cg::Generation*, 2> generations{{&input.prior, &input.next}};
    for (std::size_t at = 0; at < anchors.size(); ++at) {
        const auto& a = *anchors[at];
        const auto& g = *generations[at];
        checked(a.logical == 135173 && a.manifest_extent == 416 &&
                a.payload_extent == (at == 0 ? 65829U : 66073U) &&
                g.payload.size() == a.payload_extent && g.manifest.size() == a.manifest_extent &&
                g.manifest_sha == a.manifest_sha &&
                exact_digest(cg::View(g.payload), a.payload_sha) &&
                exact_digest(cg::View(g.manifest), a.manifest_sha) &&
                input.expected_commits[at].size() == rc::commit_bytes &&
                exact_digest(cg::View(input.expected_commits[at]), a.commit_sha),
                "COLD_INPUT_ANCHOR");
        const auto record = rc::decode(cg::View(input.expected_commits[at]), a.commit_sha);
        checked(record.generation == a.generation && record.logical == a.logical &&
                record.manifest_extent == a.manifest_extent && record.payload_extent == a.payload_extent &&
                record.manifest_sha == a.manifest_sha && record.payload_sha == a.payload_sha &&
                record.previous_commit == a.previous_commit && record.previous_manifest == a.previous_manifest,
                "COLD_INPUT_COMMIT");
        const auto reader = cg::Reader::open(cg::View(g.manifest), cg::View(g.payload), a.generation,
                                             a.manifest_sha, a.previous_manifest);
        cg::verify_logical_digest(reader, a.logical, a.logical_sha);
    }
}
struct GuardSet {
    GuardSet() { handles.fill(INVALID_HANDLE_VALUE); }
    GuardSet(const GuardSet&) = delete;
    GuardSet& operator=(const GuardSet&) = delete;
    GuardSet(GuardSet&& other) noexcept :
        handles(other.handles), marks(other.marks), count(std::exchange(other.count, 0)) {
        other.handles.fill(INVALID_HANDLE_VALUE);
    }
    GuardSet& operator=(GuardSet&&) = delete;
    std::array<HANDLE, role_names.size() - 1> handles{};
    std::array<nt::Mark, role_names.size() - 1> marks{};
    std::size_t count{};
};

[[nodiscard]] cg::View full_role(const Input& input, std::size_t role) {
    switch (role) {
    case 0: return cg::View(input.prior.payload);
    case 1: return cg::View(input.prior.manifest);
    case 2: return cg::View(input.expected_commits[0]);
    case 3: return cg::View(input.next.payload);
    case 4: return cg::View(input.next.manifest);
    case 5: return cg::View(input.expected_commits[1]);
    default: nt::stop("COLD_ROLE");
    }
}
void read_guards(Scope& scope, const nt::Dir& row, const Input& input,
                 const std::array<std::optional<Persisted>, role_names.size()>& proofs,
                 const GuardSet& guards, std::size_t roster_count, Produced& totals) {
    scope.repeat_row(row, roster_count);
    for (std::size_t at = 0; at < guards.count; ++at) {
        const auto& proof = proofs[at];
        const auto expected = full_role(input, at);
        checked(proof && proof->witness.extent == expected.size() &&
                proof->witness.sha == cg::sha256(expected), "COLD_GUARD_PROOF");
        scope.repeat_row(row, roster_count);
        nt::own_acl(guards.handles[at], scope.principal, false);
        checked(nt::stable(proof->mark, guards.marks[at]) &&
                nt::stable(guards.marks[at], nt::ordinary(guards.handles[at], false,
                                                        body_extent(expected.size()))),
                "COLD_GUARD_MARK");
        cg::Bytes repeat(expected.size());
        nt::read_verified_held(guards.handles[at], scope.principal, guards.marks[at],
                               repeat, proof->witness.sha);
        checked(exact_bytes(expected, cg::View(repeat)) &&
                exact_digest(cg::View(repeat), proof->witness.sha), "COLD_GUARD_BODY");
        ++totals.guard_reads;
    }
    scope.repeat_row(row, roster_count);
}
[[nodiscard]] GuardSet open_guards(
    Scope& scope, const nt::Dir& row, const Input& input,
    const std::array<std::optional<Persisted>, role_names.size()>& proofs,
    std::size_t commit_at, Produced& totals) {
    checked(commit_at == 2 || commit_at == 5, "COLD_GUARD_SCOPE");
    GuardSet guards;
    for (std::size_t at = 0; at < commit_at; ++at) {
        const auto& proof = proofs[at];
        const auto expected = full_role(input, at);
        checked(proof && proof->witness.extent == expected.size(), "COLD_GUARD_PROOF");
        scope.repeat_row(row, commit_at);
        guards.handles[at] = nt::opened(fixed_child(row, role_names[at]), GENERIC_READ | READ_CONTROL,
                                        FILE_SHARE_READ, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
        nt::own_acl(guards.handles[at], scope.principal, false);
        guards.marks[at] = nt::ordinary(guards.handles[at], false, body_extent(expected.size()));
        checked(nt::stable(guards.marks[at], proof->mark), "COLD_GUARD_ID");
        ++guards.count;
    }
    read_guards(scope, row, input, proofs, guards, commit_at, totals);
    return guards;
}
void close_guards(GuardSet& guards, Produced& totals) {
    for (std::size_t at = guards.count; at > 0; --at) {
        nt::close(guards.handles[at - 1]);
        ++totals.guard_closes;
    }
    guards.count = 0;
}
void create_row(Scope& scope, const nt::Dir& directory, const Input& input,
                const cc::Anchor& prior, const cc::Anchor& next, std::size_t fixture,
                tk::FixtureFacts& facts, Produced& totals) {
    checked(fixture < prefixes.size(), "COLD_FIXTURE");
    facts.vault = cold_id(directory.key);
    std::array<std::optional<Persisted>, role_names.size()> proofs{};
    for (std::size_t role = 0; role < prefixes[fixture]; ++role) {
        auto repeat = [&](bool added = false) { scope.repeat_row(directory, role + (added ? 1U : 0U)); };
        const auto& anchor = generation_anchor(prior, next, role);
        const auto path = fixed_child(directory, role_names[role]);
        if (role % 3 == 2) {
            // Complete commit creation is fenced by actual immutable predecessor
            // and body witnesses, independently held read-share through the
            // sole CREATE_NEW commit and its close/cold verification.
            auto guards = open_guards(scope, directory, input, proofs, role, totals);
            checked(proofs[role - 2] && proofs[role - 1], "COLD_COMMIT_PROOF");
            const auto& g = role < 3 ? input.prior : input.next;
            const auto commit = rc::issue(g, anchor.generation, anchor.previous_commit,
                                          anchor.previous_manifest, proofs[role - 1]->witness,
                                          proofs[role - 2]->witness);
            checked(commit.sha == anchor.commit_sha &&
                    exact_bytes(cg::View(commit.body), full_role(input, role)), "COLD_COMMIT_KAT");
            if (fixture == 4 && role == 5) {
                // The exact last row is a disposable deliberate negative.
                // This is not a production corruption or retry route.
                auto malformed = commit.body;
                checked(malformed[168] == 0, "COLD_MALFORMED_KAT");
                malformed[168] = 1;
                const auto changed = cg::sha256(cg::View(malformed));
                checked(changed != anchor.commit_sha, "COLD_MALFORMED_KAT");
                proofs[role] = persist(scope, path, cg::View(malformed), changed, repeat, totals);
            } else {
                proofs[role] = persist(scope, path, cg::View(commit.body), anchor.commit_sha,
                                       repeat, totals);
            }
            read_guards(scope, directory, input, proofs, guards, role + 1, totals);
            close_guards(guards, totals);
            scope.repeat_row(directory, role + 1);
        } else {
            auto body = full_role(input, role);
            auto digest = role_digest(anchor, role);
            if (fixture < 3 && role >= 3) {
                checked(body.size() > orphan_extent, "COLD_ORPHAN_EXTENT");
                body = body.first(orphan_extent);
                digest = cg::sha256(body);
            }
            proofs[role] = persist(scope, path, body, digest, repeat, totals);
        }
        checked(proofs[role].has_value(), "COLD_ROLE_PROOF");
        facts.existing_identities[role] = cold_id(proofs[role]->mark.key);
        ++totals.roles;
    }
    scope.repeat_row(directory, prefixes[fixture]);
}

[[nodiscard]] cc::Selection observe_row(Scope& scope, nt::Dir& directory,
                                       const cc::Authority& authority, std::size_t fixture,
                                       const cc::Anchor& prior, const cc::Anchor& next,
                                       Reopened& counts) {
    checked(fixture < prefixes.size() && cold_id(directory.key) == authority.vault,
            "COLD_FIXTURE_ID");
    const auto count = prefixes[fixture];
    std::array<HANDLE, role_names.size()> handles{};
    handles.fill(INVALID_HANDLE_VALUE);
    std::array<nt::Mark, role_names.size()> marks{};
    std::array<cg::Bytes, role_names.size()> bodies{};
    std::array<std::optional<cg::Digest>, role_names.size()> digests{};
    std::array<std::size_t, role_names.size()> extents{};
    cc::Files files{};
    scope.repeat_row(directory, count);
    for (std::size_t at = 0; at < role_names.size(); ++at) {
        const auto& expected = authority.existing_identities[at];
        checked(expected.has_value() == (at < count), "COLD_ROLE_MASK");
        const auto path = fixed_child(directory, role_names[at]);
        scope.repeat_row(directory, count);
        if (!expected) {
            require_absent(path);
            scope.repeat_row(directory, count);
            // The prescribed no-handle result is a known absence, not an
            // opened file or a guessed missing result after another error.
            files[at] = {cc::Visibility::known_absent, {}, {},
                         cc::AbsenceFacts{true, true, true, true}};
            ++counts.absent;
            continue;
        }
        handles[at] = nt::opened(path, GENERIC_READ | READ_CONTROL, FILE_SHARE_READ,
                                 OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
        nt::own_acl(handles[at], scope.principal, false);
        const auto& anchor = generation_anchor(prior, next, at);
        const bool orphan = fixture < 3 && at >= 3;
        extents[at] = orphan ? orphan_extent : role_extent(anchor, at);
        marks[at] = nt::ordinary(handles[at], false, body_extent(extents[at]));
        checked(cold_id(marks[at].key) == *expected, "COLD_FILE_ID");
        scope.ledger.admit(marks[at].key);
        ++counts.present;
    }
    // Every present member is held concurrently, write/delete denied. The
    // exact current observed digests are NOT new authority. The pure cold
    // verifier still compares with the independently supplied commit anchors.
    scope.repeat_row(directory, count);
    for (std::size_t at = 0; at < count; ++at) {
        scope.repeat_row(directory, count);
        nt::own_acl(handles[at], scope.principal, false);
        checked(nt::stable(marks[at], nt::ordinary(handles[at], false, body_extent(extents[at]))),
                "COLD_FILE_REPEAT");
        if (fixture < 3 && at >= 3) {
            // No ReadFile, no body hash, no decoded Reader for retained orphans.
            ++counts.orphan_metadata;
        } else {
            bodies[at].resize(extents[at]);
            digests[at] = read_observed_twice(handles[at], scope.principal, marks[at], bodies[at]);
            counts.full_reads += 2;
        }
        scope.repeat_row(directory, count);
    }
    for (std::size_t at = 0; at < count; ++at) {
        nt::own_acl(handles[at], scope.principal, false);
        checked(nt::stable(marks[at], nt::ordinary(handles[at], false, body_extent(extents[at]))),
                "COLD_FILE_FINAL_MARK");
    }
    scope.repeat_row(directory, count);
    for (std::size_t at = count; at > 0; --at) {
        nt::close(handles[at - 1]);
        ++counts.file_closes;
    }
    scope.repeat_row(directory, count);
    const auto directory_id = cold_id(directory.key);
    nt::close(directory.h);
    scope.repeat_complete();
    for (std::size_t at = 0; at < count; ++at) {
        const bool observed = digests[at].has_value();
        const auto witness = cc::ColdWitness{cold_id(marks[at].key), extents[at], digests[at],
                                              true, true, true, true, true, observed};
        if (observed) files[at] = {cc::Visibility::present, cg::View(bodies[at]), witness, {}};
        else {
            checked(bodies[at].empty(), "COLD_ORPHAN_BODY");
            files[at] = {cc::Visibility::present, {}, witness, {}};
        }
    }
    // All directory/file handle closes needed for these native facts are known.
    // The returned Reader owns its private encoded bytes, never these views.
    const auto native_scope = cc::ScopeFacts{directory_id, true, true, true, true, true, true};
    return cc::reopen(authority, native_scope, files);
}

void consume_selected(cc::Selection&& selection, std::size_t fixture, const cc::Anchor& prior,
                      const cc::Anchor& next, Reopened& counts) {
    checked(fixture < expected_decisions.size(), "COLD_SELECTION_FIXTURE");
    const auto& receipt = selection.receipt();
    checked(receipt.decision == expected_decisions[fixture] && receipt.no_delete,
            "COLD_SELECTION_DECISION");
    if (receipt.decision == cc::Decision::hold) {
        checked(fixture == 4 && receipt.reason == cc::Reason::next_invalid &&
                receipt.prior_readable && !receipt.orphan_retained && receipt.current == 0 &&
                receipt.current_commit == cg::Digest{} && !selection.has_reader(),
                "COLD_HOLD_NO_READER");
        bool refused = false;
        try { static_cast<void>(std::move(selection).take_reader()); }
        catch (const std::invalid_argument&) { refused = true; }
        checked(refused, "COLD_HOLD_READER");
        ++counts.holds;
        return;
    }
    const auto& anchor = fixture == 3 ? next : prior;
    checked(receipt.prior_readable && receipt.reason == cc::Reason::none &&
            receipt.current == anchor.generation && receipt.current_commit == anchor.commit_sha &&
            receipt.orphan_retained == (fixture == 1 || fixture == 2) && selection.has_reader(),
            "COLD_SELECTED_AUTHORITY");
    auto reader = std::move(selection).take_reader();
    checked(!selection.has_reader() && reader.generation() == anchor.generation &&
            reader.manifest_sha() == anchor.manifest_sha && reader.size() == anchor.logical,
            "COLD_READER_MOVE");
    bool refused = false;
    try { static_cast<void>(std::move(selection).take_reader()); }
    catch (const std::invalid_argument&) { refused = true; }
    checked(refused, "COLD_READER_SECOND_MOVE");
    cg::LogicalDigest stream(anchor.logical);
    std::size_t offset = 0;
    while (offset < anchor.logical) {
        const auto take = (std::min)(cg::chunk_bytes, anchor.logical - offset);
        const auto fragment = reader.read(offset, take);
        checked(fragment.size() == take, "COLD_LOGICAL_FRAGMENT");
        stream.append(cg::View(fragment));
        offset += take;
        ++counts.fragments;
        counts.compared += take;
    }
    checked(stream.finish() == anchor.logical_sha, "COLD_LOGICAL_DIGEST");
    ++counts.selections;
}
} // namespace
std::string encode_external(const ExternalRecord& external) {
    validate_external(external);
    std::string body(authority_tag);
    body.reserve(authority_bytes);
    body.push_back(' ');
    for (std::size_t at = 16; at > 0; --at)
        body.push_back(hexchar(static_cast<unsigned>((external.outer.volume >> ((at - 1) * 4U)) & 15U)));
    body.push_back(' ');
    append_hex(body, cg::View(external.outer.key));
    body.push_back(' ');
    append_hex(body, cg::View(external.ticket_parent.key));
    body.push_back(' ');
    append_hex(body, cg::View(external.ticket_file.key));
    body.push_back(' ');
    append_hex(body, cg::View(external.ticket_sha));
    body.push_back('\n');
    checked(body.size() == authority_bytes, "COLD_AUTH_EXTENT");
    return body;
}

ExternalRecord decode_external(std::string_view body) {
    constexpr std::array<std::size_t, 5> separators{{16, 33, 66, 99, 132}};
    checked(body.size() == authority_bytes && body.substr(0, authority_tag.size()) == authority_tag &&
            body.back() == '\n', "COLD_AUTH_TEXT");
    for (const auto offset : separators) checked(body[offset] == ' ', "COLD_AUTH_TEXT");
    std::uint64_t volume = 0;
    for (const auto ch : body.substr(17, 16))
        volume = (volume << 4U) | static_cast<std::uint64_t>(nibble(ch));
    const ExternalRecord external{{volume, hex_array<16>(body.substr(34, 32))},
                                  {volume, hex_array<16>(body.substr(67, 32))},
                                  {volume, hex_array<16>(body.substr(100, 32))},
                                  hex_array<32>(body.substr(133, 64))};
    validate_external(external);
    checked(encode_external(external) == body, "COLD_AUTH_CANONICAL");
    return external;
}

void authority_controls() {
    ExternalRecord sample;
    sample.outer.volume = sample.ticket_parent.volume = sample.ticket_file.volume = 0x0123456789abcdefULL;
    sample.outer.key.fill(1);
    sample.ticket_parent.key.fill(2);
    sample.ticket_file.key.fill(3);
    sample.ticket_sha.fill(4);
    const auto exact = encode_external(sample);
    const std::string literal =
        "FLITZ_COLD_AUTH1 0123456789abcdef 01010101010101010101010101010101 "
        "02020202020202020202020202020202 03030303030303030303030303030303 "
        "0404040404040404040404040404040404040404040404040404040404040404\n";
    checked(exact == literal && decode_external(exact) == sample, "COLD_AUTH_KAT");
    std::size_t refused = 0;
    for (std::size_t control = 0; control < 11; ++control) {
        auto body = exact;
        switch (control) {
        case 0: body.pop_back(); break;
        case 1: body.push_back('\n'); break;
        case 2: body[16] = '\t'; break;
        case 3: body[0] = 'f'; break;
        case 4: body[32] = 'F'; break;
        case 5: body[34] = 'z'; break;
        case 6: body.replace(17, 16, 16, '0'); break;
        case 7: body.replace(34, 32, 32, '0'); break;
        case 8: body.replace(67, 32, body.substr(34, 32)); break;
        case 9: body.replace(100, 32, body.substr(67, 32)); break;
        case 10: body.replace(133, 64, 64, '0'); break;
        default: nt::stop("COLD_AUTH_CONTROL");
        }
        try { static_cast<void>(decode_external(body)); }
        catch (const nt::Failure&) { ++refused; continue; }
        nt::stop("COLD_AUTH_REFUSAL");
    }
    checked(refused == 11, "COLD_AUTH_REFUSALS");
}

Produced produce(const Input& input, const cc::Anchor& prior, const cc::Anchor& next) {
    authority_controls();
    verify_input(input, prior, next);
    Scope scope;
    Produced result;
    scope.repeat_parents();
    require_absent(scope.outer.name, true);
    scope.repeat_parents();
    scope.outer = nt::create_dir(scope.outer.name, scope.principal);
    scope.ledger.admit(scope.outer.key);
    scope.repeat_outer();
    roster(scope.outer, outer_names, 0, true);
    scope.ticket.name = fixed_child(scope.outer, outer_names[0]);
    require_absent(scope.ticket.name, true);
    scope.repeat_outer();
    scope.ticket = nt::create_dir(scope.ticket.name, scope.principal);
    scope.ledger.admit(scope.ticket.key);
    scope.repeat_ticket();
    roster(scope.outer, outer_names, 1, true);
    roster(scope.ticket, ticket_names, 0, false);
    std::array<nt::Dir, tk::fixtures> rows{};
    for (std::size_t at = 0; at < rows.size(); ++at) {
        scope.repeat_ticket();
        roster(scope.outer, outer_names, at + 1, true);
        const auto path = fixed_child(scope.outer, outer_names[at + 1]);
        require_absent(path, true);
        scope.repeat_ticket();
        rows[at] = nt::create_dir(path, scope.principal);
        scope.ledger.admit(rows[at].key);
        nt::repeat_owned_dir(rows[at], scope.principal);
        roster(rows[at], role_names, 0, false);
        roster(scope.outer, outer_names, at + 2, true);
    }
    scope.repeat_complete();
    tk::Facts facts;
    facts.outer = cold_id(scope.outer.key);
    facts.ticket_parent = cold_id(scope.ticket.key);
    for (std::size_t fixture = 0; fixture < rows.size(); ++fixture)
        create_row(scope, rows[fixture], input, prior, next, fixture, facts.rows[fixture], result);
    checked(result.roles == body_roles && scope.ledger.count() == tk::identity_count,
            "COLD_PRODUCER_ROLES");
    for (std::size_t fixture = 0; fixture < rows.size(); ++fixture)
        scope.repeat_row(rows[fixture], prefixes[fixture]);
    // The independently known ticket bytes/digest exist before writing or
    // accepting any on-disk ticket content. The native ticket file itself
    // is a separate committed identity not embedded in its own body.
    const auto encoded = tk::encode(facts, prior, next);
    checked(exact_digest(cg::View(encoded.body), encoded.sha), "COLD_TICKET_KAT");
    const auto ticket = persist(scope, fixed_child(scope.ticket, ticket_names[0]),
                                cg::View(encoded.body), encoded.sha,
                                [&](bool added = false) {
                                    scope.repeat_complete();
                                    roster(scope.ticket, ticket_names, added ? 1U : 0U, false);
                                    scope.repeat_ticket();
                                }, result);
    result.external = {facts.outer, facts.ticket_parent, cold_id(ticket.mark.key), encoded.sha};
    validate_external(result.external);
    result.identities = scope.ledger.count();
    checked(result.identities == identity_count && result.writer_closes == 25 &&
            result.cold_reads == 50 && result.cold_closes == 25 &&
            result.guard_reads == 40 && result.guard_closes == 20,
            "COLD_PRODUCER_COUNTS");
    // All row directories are consumed in reverse after a final exact roster.
    for (std::size_t at = rows.size(); at > 0; --at) {
        scope.repeat_row(rows[at - 1], prefixes[at - 1]);
        nt::close(rows[at - 1].h);
    }
    scope.close_all();
    // Only the caller's known natural direct receipt may publish this
    // private authority to a subsequent independent reader process.
    return result;
}

Reopened reopen_all(const ExternalRecord& external, const cc::Anchor& prior, const cc::Anchor& next) {
    authority_controls();
    validate_external(external);
    tk::detail::anchors(prior, next);
    checked(prior.logical == 135173 && next.logical == 135173 &&
            prior.manifest_extent == 416 && next.manifest_extent == 416 &&
            prior.payload_extent == 65829 && next.payload_extent == 66073,
            "COLD_INPUT_ANCHOR");
    Scope scope;
    Reopened result;
    scope.repeat_parents();
    scope.outer = nt::hold_dir(scope.outer.name);
    checked(cold_id(scope.outer.key) == external.outer, "COLD_OUTER_ID");
    scope.ledger.admit(scope.outer.key);
    scope.repeat_outer();
    roster(scope.outer, outer_names, outer_names.size(), true);
    scope.repeat_outer();
    scope.ticket = nt::hold_dir(fixed_child(scope.outer, outer_names[0]));
    checked(cold_id(scope.ticket.key) == external.ticket_parent, "COLD_TICKET_PARENT_ID");
    scope.ledger.admit(scope.ticket.key);
    scope.repeat_complete();
    roster(scope.ticket, ticket_names, ticket_names.size(), false);
    scope.repeat_ticket();
    HANDLE handle = nt::opened(fixed_child(scope.ticket, ticket_names[0]),
                               GENERIC_READ | READ_CONTROL, FILE_SHARE_READ,
                               OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT);
    nt::own_acl(handle, scope.principal, false);
    const auto mark = nt::ordinary(handle, false, body_extent(tk::bytes));
    checked(cold_id(mark.key) == external.ticket_file, "COLD_TICKET_FILE_ID");
    scope.ledger.admit(mark.key);
    cg::Bytes ticket_body(tk::bytes);
    const auto observed = read_observed_twice(handle, scope.principal, mark, ticket_body);
    checked(observed == external.ticket_sha, "COLD_TICKET_EXPECTED");
    result.full_reads += 2;
    scope.repeat_complete();
    roster(scope.ticket, ticket_names, ticket_names.size(), false);
    scope.repeat_ticket();
    nt::own_acl(handle, scope.principal, false);
    checked(nt::stable(mark, nt::ordinary(handle, false, body_extent(tk::bytes))),
            "COLD_TICKET_MARK");
    nt::close(handle);
    ++result.file_closes;
    scope.repeat_complete();
    const auto parsed = tk::decode(cg::View(ticket_body),
                                   tk::External{external.outer, external.ticket_parent,
                                                external.ticket_sha, prior, next});
    for (std::size_t fixture = 0; fixture < tk::fixtures; ++fixture) {
        const auto authority = parsed.fixture(fixture);
        checked(authority.expected_fixture_decision == expected_decisions[fixture],
                "COLD_EXPECTED_FIXTURE_LABEL");
        scope.repeat_complete();
        auto directory = nt::hold_dir(fixed_child(scope.outer, outer_names[fixture + 1]));
        checked(cold_id(directory.key) == authority.authority.vault, "COLD_FIXTURE_ID");
        scope.ledger.admit(directory.key);
        scope.repeat_row(directory, prefixes[fixture]);
        auto selection = observe_row(scope, directory, authority.authority, fixture, prior, next, result);
        consume_selected(std::move(selection), fixture, prior, next, result);
        ++result.fixtures;
    }
    result.identities = scope.ledger.count();
    checked(result.fixtures == tk::fixtures && result.present == body_roles && result.absent == 6 &&
            result.full_reads == 44 && result.orphan_metadata == 3 &&
            result.selections == 4 && result.holds == 1 && result.fragments == 12 &&
            result.compared == 540692 && result.identities == identity_count &&
            result.file_closes == 25, "COLD_REOPEN_COUNTS");
    scope.close_all();
    return result;
}
} // namespace flitz::clean_native_cold_process
