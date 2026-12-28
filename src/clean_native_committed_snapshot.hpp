#pragma once
// Original fixed synthetic native committed-snapshot observation only.
// No new path authority, journal writer, bare Reader handoff or mount.
#include "clean_native_persistent_vault.hpp"
#include "clean_committed_readonly_snapshot.hpp"
#include "clean_snapshot_journal_token.hpp"

namespace flitz::clean_native_persistent {
namespace cs=flitzfs::clean_product::committed_snapshot;
namespace sj=flitzfs::clean_product::snapshot_journal_token;
namespace dj=cg::dirty_journal;
enum class SnapshotMode : unsigned char {
    retained_current, reviewed_prior, reviewed_tail
};
struct SnapshotCounts {
    Counts vault{};
    std::size_t journal_opens{},journal_reads{},journal_closes{},journal_named{},joined_identities{};
    friend bool operator==(const SnapshotCounts&,const SnapshotCounts&)=default;
};
// The private external journal token and persistent authority are supplied
// independently of this observer. All failures are terminal to the caller;
// no retry, delete, cleanup guess, fallback, mark or new file is admitted.
[[nodiscard]] cs::Snapshot observe_snapshot(const External&,std::string_view journal_token,
    const std::array<cc::Anchor,2>&,SnapshotMode,SnapshotCounts&);
} // namespace flitz::clean_native_persistent
