#pragma once
// Original private native ordinary-file ingestion fixture, not a provider,
// production API, mounted volume or installed package.
#include "cfapi_standalone_transport.hpp"
#include "clean_generation_recovery.hpp"
#include "clean_logical_digest.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace flitz::clean_ordinary_ingest {
namespace nt = flitz::standalone_cfapi;
namespace cg = flitzfs::clean_generation;
namespace rc = flitzfs::clean_generation::recovery;

inline constexpr std::size_t logical_extent = 135173;
inline constexpr std::size_t payload_extent = 65829;
inline constexpr std::size_t manifest_extent = 416;
inline constexpr std::size_t authority_extent = 362;
inline constexpr wchar_t outer_leaf[] = L"flitz-clean-ordinary-ingest-r1";
inline constexpr wchar_t view_leaf[] = L"view";
inline constexpr wchar_t vault_leaf[] = L"vault";
inline constexpr wchar_t file_leaf[] = L"ingested.bin";

using Key = std::array<cg::Byte, 16>;
struct Authority {
    unsigned stage{};
    std::uint64_t volume{};
    std::array<Key, 7> keys{};
    // root legacy ID, file legacy ID, creation time, last write time,
    // positive writer USN, capture USN, independently observed postconvert
    // same-held file USN (optional API output deliberately not requested).
    std::array<std::uint64_t, 7> values{};
    friend bool operator==(const Authority&, const Authority&) = default;
};

[[nodiscard]] std::string encode(const Authority&);
[[nodiscard]] Authority decode(std::string_view);
void authority_controls();

struct Receipt {
    Authority next{};
    std::uint64_t projected_allocation{}, vault_allocation{};
    std::size_t view_reads{}, vault_cold_reads{}, vault_guard_reads{};
    std::size_t writer_closes{}, cold_closes{}, guard_closes{};
    std::size_t contention_denials{};
};

[[nodiscard]] Receipt prepare();
[[nodiscard]] Receipt ordinary_write(const Authority&);
[[nodiscard]] Receipt convert(const Authority&);
[[nodiscard]] Receipt ordinary_read(const Authority&);
[[nodiscard]] Receipt finish(const Authority&);

// Original deterministic ordinary app body, independently pinned by fixed
// full-body SHA. The converter separately captures actual native bytes.
[[nodiscard]] cg::Bytes expected_body();
} // namespace flitz::clean_ordinary_ingest
