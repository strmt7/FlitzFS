#pragma once
#include "flitzfs/match_worker_wire.hpp"
#include <optional>
#include <stdexcept>

namespace flitzfs::detail {
// Internal strict parity gate. It does not negotiate a new backend or change
// the existing wire, default CPU route, or persisted filesystem format.
inline std::vector<StoreMatchProposal> canonical_match_proposals(
    const PreparedGpuMatchSearch& owned, std::span<const match_detail::Match> actual) {
  if(actual.size()!=owned.lanes())throw std::invalid_argument("strict match lane extent mismatch");

  // A request-only supervisor retains the same immutable input but no
  // predecessor index. Build it only in strict parity mode, and only if needed.
  std::optional<PreparedGpuMatchSearch> rebuilt;
  if(!owned.has_cpu_index())rebuilt.emplace(PreparedGpuMatchSearch::prepare(owned.input()));
  const auto& reference=rebuilt?*rebuilt:owned;
  const auto input=reference.input();
  const auto previous=reference.predecessors();
  using namespace match_detail;
  for(u32 lane=0;lane<reference.lanes();++lane) {
    const auto exact=search(reinterpret_cast<const u8*>(input.data()),static_cast<u32>(input.size()),
        previous.data(),static_cast<u32>(previous.size()),lane);
    // Compare every lane including greedy-skipped spans, omissions, ties and
    // both work counters. Byte-valid equivalent matches are not canonical.
    if(!(actual[lane]==exact))throw std::invalid_argument("strict match differs from CPU oracle");
  }
  return owned.verified_proposals(actual);
}

// Same version, generation, backend, and exact input digest binding as the
// existing match-only reply. Only an explicit strict consumer calls this.
std::vector<StoreMatchProposal> accept_canonical_match_worker_reply(
    std::span<const std::byte>, const PreparedGpuMatchSearch&, std::uint64_t, WorkerExecution);
}
