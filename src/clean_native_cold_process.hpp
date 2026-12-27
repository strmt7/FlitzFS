#pragma once
// Original bounded private native cold-process fixture. This adapter does not
// connect a provider, mount, inspect an owner file, or authenticate a caller.
// The exact fresh producer, external authority transport and fresh reader
// process all remain separate obligations of the fixture's parent.
#include "cfapi_standalone_transport.hpp"
#include "clean_cold_ticket.hpp"
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace flitz::clean_native_cold_process {
namespace nt = flitz::standalone_cfapi;
namespace cg = flitzfs::clean_generation;
namespace cc = flitzfs::clean_generation::cold;
namespace tk = flitzfs::clean_generation::cold::ticket;
namespace rc = flitzfs::clean_generation::recovery;

inline constexpr std::size_t authority_bytes = 198;
inline constexpr std::size_t identity_count = 32;
inline constexpr std::size_t body_roles = 24;
inline constexpr std::array<std::size_t, tk::fixtures> prefixes{{3, 4, 5, 6, 6}};
inline constexpr std::size_t orphan_extent = 17;
inline constexpr wchar_t outer_leaf[] = L"flitz-clean-cold-process-r1";

struct ExternalRecord {
    cc::Identity outer{}, ticket_parent{}, ticket_file{};
    cg::Digest ticket_sha{};
    friend bool operator==(const ExternalRecord&, const ExternalRecord&) = default;
};
// A closed ASCII private process handoff; not a cryptographic authority
// by itself, and never an arbitrary path or a production recovery record.
[[nodiscard]] std::string encode_external(const ExternalRecord&);
[[nodiscard]] ExternalRecord decode_external(std::string_view);
void authority_controls();

struct Input {
    cg::Generation prior, next;
    std::array<cg::Bytes, 2> expected_commits;
};
struct Produced {
    ExternalRecord external{};
    std::size_t roles{}, writer_closes{}, cold_reads{}, cold_closes{};
    std::size_t guard_reads{}, guard_closes{}, identities{};
};
struct Reopened {
    std::size_t fixtures{}, present{}, absent{}, full_reads{}, orphan_metadata{};
    std::size_t selections{}, holds{}, fragments{}, compared{}, identities{};
    std::size_t file_closes{};
};

// Only the five exact private fixture roots and a ticket parent are created.
// No overwrite, delete, rename, path from caller, or retry. All native owners
// are consumed explicitly on a known path; an exception is terminal HOLD.
[[nodiscard]] Produced produce(const Input&, const cc::Anchor& prior, const cc::Anchor& next);
// Only read access to the exact fixed own fixture. The external record was
// captured independently before this process read ticket bytes. Every valid
// cold selection moves its private compressed Reader exactly once, after
// known source/directory closes. Malformed committed next never falls back.
[[nodiscard]] Reopened reopen_all(const ExternalRecord&, const cc::Anchor& prior,
                                 const cc::Anchor& next);
} // namespace flitz::clean_native_cold_process
