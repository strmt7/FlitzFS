#include "fixed_file_carrier.hpp"
#include "blake3.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzfs::detail {
namespace {

bool nonzero(StoreIdentity value) noexcept {
  return std::ranges::any_of(value, [](std::byte b) { return b != std::byte{}; });
}

void seed_exact(const StoreByteIo& source, const FixedCarrierSeedBinding& seed) {
  // A zero continuity revision is intentionally not accepted. The controller
  // must qualify the held backing; this is not a filesystem-handle check.
  if (source.extent() != seed.data_bytes + FixedFileCarrier::trailer_bytes ||
      source.content_revision() != seed.revision) {
    throw std::invalid_argument("fixed carrier seed changed");
  }
}

class WholeSeedDigest final {
 public:
  WholeSeedDigest() noexcept { blake3_hasher_init(&state_); }
  void add(std::span<const std::byte> bytes) noexcept {
    blake3_hasher_update(&state_, bytes.data(), bytes.size());
  }
  Digest finish() const noexcept {
    Digest out{};
    static_assert(BLAKE3_OUT_LEN == 32);
    blake3_hasher_finalize(&state_, reinterpret_cast<std::uint8_t*>(out.data()), out.size());
    return out;
  }
 private:
  blake3_hasher state_{};
};

// Fixed bounded buffers and exact positional reads only. The visitor never
// receives a source handle. Each pass independently checks the same full
// seed authority and ordinary BLAKE3 digest, including all sparse zeros and
// the trailer. The caller's immutable-source contract is still essential.
template <class Visitor>
void scan_seed(const StoreByteIo& source, const FixedCarrierSeedBinding& seed, Visitor&& visit) {
  seed_exact(source, seed);
  WholeSeedDigest digest;
  std::vector<std::byte> buffer(FixedFileCarrier::seed_piece_bytes);
  for (std::uint64_t at = 0; at < seed.data_bytes;) {
    const auto amount = static_cast<std::size_t>((std::min)(
        std::uint64_t{FixedFileCarrier::seed_piece_bytes}, seed.data_bytes - at));
    auto bytes = std::span(buffer).first(amount);
    seed_exact(source, seed);
    source.read_exact(at, bytes);
    seed_exact(source, seed);
    digest.add(bytes);
    visit(at, std::span<const std::byte>(bytes));
    at += amount;
  }
  std::array<std::byte, FixedFileCarrier::trailer_bytes> trailer{};
  seed_exact(source, seed);
  source.read_exact(seed.data_bytes, trailer);
  seed_exact(source, seed);
  if (trailer != seed.trailer) {
    throw std::invalid_argument("fixed carrier seed trailer");
  }
  digest.add(trailer);
  visit(seed.data_bytes, std::span<const std::byte>(trailer));
  seed_exact(source, seed);
  if (digest.finish() != seed.digest) {
    throw std::invalid_argument("fixed carrier seed digest");
  }
}

}  // namespace

FixedCarrierProvisionReceipt FixedFileCarrier::provision_verified_seed(
    std::shared_ptr<const StoreByteIo> immutable_seed,
    std::shared_ptr<StoreByteIo> empty_target,
    FixedCarrierSeedBinding seed, StoreIdentity new_identity,
    PagedStoreLimits limits, StoreCompressionOptions encoding) {
  if (!immutable_seed || !empty_target || immutable_seed == empty_target ||
      (!immutable_seed.owner_before(empty_target) && !empty_target.owner_before(immutable_seed)) ||
      !nonzero(seed.source) || !nonzero(new_identity) || seed.source == new_identity ||
      !seed.revision || seed.data_bytes < minimum_data_bytes ||
      seed.data_bytes % trailer_bytes || seed.data_bytes > kNativeMaxFileBytes - trailer_bytes ||
      std::ranges::all_of(seed.trailer, [](std::byte b) { return b == std::byte{}; }) ||
      !valid_store_io_contract(empty_target->contract()) || empty_target->extent() != 0) {
    throw std::invalid_argument("fixed carrier seed admission");
  }
  const auto total = seed.data_bytes + trailer_bytes;
  // A lower bound for two raw copies. Metadata, obsolete generations,
  // transaction/fault reserves, and physical media remain separately admitted.
  if (limits.maximum_physical_bytes / 2 < total) {
    throw std::invalid_argument("fixed carrier seed capacity");
  }
  // Wrong expected size, revision, trailer, digest, or read failure must
  // refuse before any mutation of the distinct candidate backing.
  scan_seed(*immutable_seed, seed, [](std::uint64_t, std::span<const std::byte>) {});
  empty_target->admit_write(limits.maximum_physical_bytes);
  seed_exact(*immutable_seed, seed);
  if (empty_target->extent() != 0) {
    throw std::invalid_argument("fixed carrier target changed");
  }

  FixedCarrierBinding accepted;
  {
    auto writer = NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(empty_target, new_identity, limits,
                                                encoding, PagedStoreBankLayout::compact));
    NativeFileMutation create, truncate;
    create.operation = NativeFileOperation::create_file;
    create.path = seed_file_name;
    truncate.operation = NativeFileOperation::truncate;
    truncate.path = seed_file_name;
    truncate.size = total;
    const std::array initial{std::move(create), std::move(truncate)};
    writer.apply(initial);
    scan_seed(*immutable_seed, seed, [&](std::uint64_t at, std::span<const std::byte> bytes) {
      // An all-zero data piece need not be materialized; the native fixed
      // logical size already covers it. The exact nonzero trailer is written.
      if (at < seed.data_bytes &&
          std::ranges::all_of(bytes, [](std::byte b) { return b == std::byte{}; })) {
        return;
      }
      NativeFileMutation write;
      write.operation = NativeFileOperation::write;
      write.path = seed_file_name;
      write.offset = at;
      write.data.assign(bytes.begin(), bytes.end());
      writer.apply(std::span<const NativeFileMutation>(&write, 1));
    });
    const auto flushed = writer.flush();
    const auto snapshot = writer.snapshot();
    snapshot.verify_all();
    const auto file = snapshot.stat(seed_file_name);
    const auto storage = snapshot.storage_info();
    accepted = {new_identity, file.inode, snapshot.sequence(), storage.generation,
                seed.data_bytes, seed.trailer};
    if (writer.poisoned() || !valid_binding(seed_file_name, accepted) ||
        flushed.sequence != accepted.sequence || flushed.storage.generation != accepted.generation) {
      throw std::runtime_error("fixed carrier seed flush receipt");
    }
    verify_retired_binding(snapshot, seed_file_name, accepted, true);
    // This scope releases the sole new writer; no native file session or
    // provider context has ever been opened at this candidate.
  }

  const auto target_extent = empty_target->extent();
  const auto target_revision = empty_target->content_revision();
  auto objects = PagedObjectStoreSnapshot::open(empty_target, limits);
  objects.verify_all();
  const auto info = objects.info();
  if (!info.mirrored_payloads || info.degraded_roots || info.degraded_metadata ||
      info.degraded_payloads || info.generation != accepted.generation) {
    throw std::runtime_error("fixed carrier seed cold mirror");
  }
  const auto cold = NativeFilesystemSnapshot::open(std::move(objects));
  cold.verify_all();
  verify_retired_binding(cold, seed_file_name, accepted, true);
  const auto children = cold.list();
  if (children.size() != 1 || children.front().inode != accepted.inode ||
      children.front().path != seed_file_name || children.front().directory ||
      children.front().logical_bytes != total) {
    throw std::runtime_error("fixed carrier seed cold namespace");
  }
  // Independently open the retired target and read every byte, including
  // omitted zero pieces and the trailer. Compare to the same fully checked
  // source, then separately verify the target's standard whole-file digest.
  WholeSeedDigest target_digest;
  scan_seed(*immutable_seed, seed, [&](std::uint64_t at, std::span<const std::byte> bytes) {
    const auto restored = cold.read(seed_file_name, at, static_cast<std::uint32_t>(bytes.size()));
    if (!std::ranges::equal(restored, bytes)) {
      throw std::runtime_error("fixed carrier seed cold bytes");
    }
    target_digest.add(restored);
  });
  const auto checked = target_digest.finish();
  if (checked != seed.digest) {
    throw std::runtime_error("fixed carrier seed cold digest");
  }
  seed_exact(*immutable_seed, seed);
  if (!target_extent || empty_target->extent() != target_extent ||
      empty_target->content_revision() != target_revision) {
    throw std::runtime_error("fixed carrier cold target changed");
  }
  return {accepted, seed.source, seed.revision, checked};
}

}  // namespace flitzfs::detail
