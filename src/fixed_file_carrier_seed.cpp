#include "fixed_file_carrier.hpp"
#include "flitzfs/native_maintenance.hpp"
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



FixedCarrierSeedExportWriter::FixedCarrierSeedExportWriter(std::shared_ptr<StoreByteIo> target)
    :target_(std::move(target)){
  if(!target_||!target_->acquire_writer())
    throw std::invalid_argument("export target writer lease unavailable");
  try{
    if(target_->extent()!=0||!valid_store_io_contract(target_->contract())||
       target_->backing_degraded())
      throw std::invalid_argument("export target not an admitted empty writer");
  }catch(...){target_->release_writer();throw;}
}
FixedCarrierSeedExportWriter::~FixedCarrierSeedExportWriter()noexcept {
  target_->release_writer();
}

namespace {

// Even a future snapshot implementation cannot obtain a writer through this
// read-only adapter. External held-object authority is independently required.
class ImmutableExportBacking final:public StoreByteIo {
 public:
  ImmutableExportBacking(std::shared_ptr<const StoreByteIo> source,std::uint64_t extent,
                         std::uint64_t revision)
      :source_(std::move(source)),extent_(extent),revision_(revision){}
  std::uint64_t extent()const override{exact();return extent_;}
  std::uint64_t content_revision()const override{exact();return revision_;}
  StoreIoContract contract()const noexcept override{return {};}
  bool backing_degraded()const noexcept override{return source_->backing_degraded();}
  void verify_backing()const override{exact();source_->verify_backing();exact();}
  void read_exact(std::uint64_t at,std::span<std::byte> out)const override{
    exact();
    if(at>extent_||out.size()>extent_-at)throw std::out_of_range("export source range");
    source_->read_exact(at,out);exact();
  }
  void write_exact(std::uint64_t,std::span<const std::byte>)override{deny();}
  void admit_write(std::uint64_t)override{deny();}
  void flush()override{deny();}
 protected:
  bool allows_writer()const noexcept override{return false;}
 private:
  [[noreturn]] static void deny(){throw std::logic_error("export source is read-only");}
  void exact()const{
    if(source_->extent()!=extent_||source_->content_revision()!=revision_||
       source_->backing_degraded())throw std::runtime_error("export source continuity");
  }
  const std::shared_ptr<const StoreByteIo> source_;
  const std::uint64_t extent_,revision_;
};

bool export_identity(const Digest& value)noexcept {
  return std::ranges::any_of(value,[](std::byte b){return b!=std::byte{};});
}

template<class A,class B>
bool same_export_owner(const A& a,const B& b)noexcept {
  return !a.owner_before(b)&&!b.owner_before(a);
}

Digest export_raw_digest(const StoreByteIo& source,std::uint64_t extent,std::uint64_t revision) {
  const auto exact=[&]{
    if(source.extent()!=extent||source.content_revision()!=revision||source.backing_degraded())
      throw std::runtime_error("export raw source changed");
  };
  source.verify_backing();exact();
  WholeSeedDigest digest;std::vector<std::byte> buffer(FixedFileCarrier::seed_piece_bytes);
  for(std::uint64_t at=0;at<extent;){
    const auto n=static_cast<std::size_t>((std::min)(
        std::uint64_t{FixedFileCarrier::seed_piece_bytes},extent-at));
    auto bytes=std::span(buffer).first(n);
    exact();source.read_exact(at,bytes);exact();digest.add(bytes);at+=n;
  }
  source.verify_backing();exact();return digest.finish();
}

template<class Visitor>
Digest export_logical(const NativeFilesystemSnapshot& snapshot,const FixedCarrierBinding& accepted,
                      Visitor&& visit) {
  WholeSeedDigest digest;
  for(std::uint64_t at=0;at<accepted.data_bytes;){
    const auto n=static_cast<std::uint32_t>((std::min)(
        std::uint64_t{FixedFileCarrier::seed_piece_bytes},accepted.data_bytes-at));
    const auto bytes=snapshot.read(FixedFileCarrier::seed_file_name,at,n);
    if(bytes.size()!=n)throw std::runtime_error("export logical extent");
    digest.add(bytes);visit(at,std::span<const std::byte>(bytes));at+=n;
  }
  const auto tail=snapshot.read(FixedFileCarrier::seed_file_name,accepted.data_bytes,
      static_cast<std::uint32_t>(FixedFileCarrier::trailer_bytes));
  if(!std::ranges::equal(tail,accepted.trailer))throw std::runtime_error("export logical trailer");
  digest.add(tail);visit(accepted.data_bytes,std::span<const std::byte>(tail));
  return digest.finish();
}

} // namespace

FixedFileCarrier::SeedExport::SeedExport(std::shared_ptr<const StoreByteIo> source,
    FixedCarrierBinding accepted,FixedCarrierSeedExportAuthority authority,PagedStoreLimits limits)
    :source_(std::move(source)),accepted_(std::move(accepted)),authority_(std::move(authority)),
     limits_(limits) {
  if(!source_||!valid_binding(seed_file_name,accepted_)||
     accepted_.data_bytes>maximum_seed_export_data_bytes||
     !limits_.maximum_physical_bytes||limits_.maximum_physical_bytes>maximum_seed_export_backing_bytes||
     !authority_.source_extent||authority_.source_extent>limits_.maximum_physical_bytes||
     !authority_.source_revision||!nonzero(authority_.source_owner)||!nonzero(authority_.target_owner)||
     authority_.source_owner==authority_.target_owner||!export_identity(authority_.source_backing)||
     !export_identity(authority_.target_backing)||authority_.source_backing==authority_.target_backing||
     !export_identity(authority_.logical_digest))
    throw std::invalid_argument("export exact detached authority");
}

void FixedFileCarrier::SeedExport::source_exact()const {
  source_->verify_backing();
  if(source_->extent()!=authority_.source_extent||source_->content_revision()!=authority_.source_revision||
     source_->backing_degraded())throw std::runtime_error("export held source continuity");
}

NativeFilesystemSnapshot FixedFileCarrier::SeedExport::open_source()const {
  source_exact();
  auto read_only=std::make_shared<ImmutableExportBacking>(
      source_,authority_.source_extent,authority_.source_revision);
  auto objects=PagedObjectStoreSnapshot::open(std::move(read_only),limits_);
  objects.verify_all();
  const auto mirror=objects.info();
  if(!mirror.mirrored_payloads||mirror.degraded_roots||mirror.degraded_metadata||
     mirror.degraded_payloads||mirror.generation!=accepted_.generation)
    throw std::invalid_argument("export exact healthy mirror");
  auto snapshot=NativeFilesystemSnapshot::open(std::move(objects));
  snapshot.verify_all();verify_retired_binding(snapshot,seed_file_name,accepted_,true);
  const auto root=snapshot.stat("");
  if(!root.directory||!root.inode)throw std::invalid_argument("export singleton root");
  const auto children=snapshot.list_inode_page(root.inode,{},2);
  if(children.next||children.entries.size()!=1||children.entries.front().path!=seed_file_name||
     children.entries.front().directory||children.entries.front().inode!=accepted_.inode)
    throw std::invalid_argument("export exact singleton");
  source_exact();return snapshot;
}

void FixedFileCarrier::SeedExport::stage(std::shared_ptr<StoreByteIo> empty_target) {
  using State=FixedCarrierSeedExportState;
  using Failure=FixedCarrierSeedExportFailure;
  if(state_!=State::fresh)throw std::logic_error("export attempt already used");
  state_=State::held;failure_=Failure::target_authority;
  if(!empty_target||source_==empty_target||same_export_owner(source_,empty_target))
    throw std::invalid_argument("export distinct empty target");
  // No target metadata or I/O before the exact existing writer lease. The
  // lease constructor checks empty extent, contract and backing health only
  // after exclusive admission; another writer cannot be observed speculatively.
  FixedCarrierSeedExportWriter writer_lease(empty_target);
  const auto total=accepted_.data_bytes+trailer_bytes;
  failure_=Failure::capacity;
  if(authority_.target_capacity<total)throw std::invalid_argument("export raw target capacity");
  failure_=Failure::source_preflight;
  source_raw_=export_raw_digest(*source_,authority_.source_extent,authority_.source_revision);
  {
    const auto source=open_source();
    if(export_logical(source,accepted_,[](auto,std::span<const std::byte>){})!=authority_.logical_digest)
      throw std::invalid_argument("export previously accepted logical digest");
  }
  failure_=Failure::capacity;
  empty_target->admit_write(total);
  if(empty_target->extent()!=0||empty_target->backing_degraded())
    throw std::runtime_error("export target changed during admission");
  // The weak owner must expire before independent cold admission. This is
  // not native handle closure or physical identity evidence by itself.
  writer_=empty_target;
  failure_=Failure::transfer;
  {
    const auto source=open_source();
    const auto digest=export_logical(source,accepted_,[&](std::uint64_t at,std::span<const std::byte> bytes){
      source_exact();
      if(empty_target->extent()!=at||bytes.size()>total-at)
        throw std::runtime_error("export target write frontier");
      empty_target->write_exact(at,bytes);
      if(empty_target->extent()!=at+bytes.size()||empty_target->backing_degraded())
        throw std::runtime_error("export target write extent");
      source_exact();
    });
    if(digest!=authority_.logical_digest||empty_target->extent()!=total)
      throw std::runtime_error("export written logical digest");
  }
  failure_=Failure::barrier;
  empty_target->flush();empty_target->verify_backing();
  if(empty_target->extent()!=total||empty_target->backing_degraded())
    throw std::runtime_error("export target barrier extent");
  failure_=Failure::source_repeat;
  {
    const auto source=open_source();
    if(export_logical(source,accepted_,[](auto,std::span<const std::byte>){})!=authority_.logical_digest||
       export_raw_digest(*source_,authority_.source_extent,authority_.source_revision)!=source_raw_)
      throw std::runtime_error("export source changed after write");
  }
  source_exact();failure_=Failure::none;state_=State::pending_cold;
}

void FixedFileCarrier::SeedExport::verify_cold(std::shared_ptr<const StoreByteIo> cold_target,
    StoreIdentity target_owner,Digest target_backing,std::uint64_t cold_revision,
    bool known_writer_retired) {
  using State=FixedCarrierSeedExportState;
  using Failure=FixedCarrierSeedExportFailure;
  if(state_!=State::pending_cold)throw std::logic_error("export no pending cold candidate");
  state_=State::held;failure_=Failure::cold_authority;
  if(!known_writer_retired||!writer_.expired()||!cold_target||
     same_export_owner(writer_,cold_target)||source_==cold_target||same_export_owner(source_,cold_target)||
     target_owner!=authority_.target_owner||target_backing!=authority_.target_backing||!cold_revision)
    throw std::invalid_argument("export cold target authority");
  const auto total=accepted_.data_bytes+trailer_bytes;
  const auto cold_exact=[&]{
    cold_target->verify_backing();
    if(cold_target->extent()!=total||cold_target->content_revision()!=cold_revision||
       cold_target->backing_degraded())throw std::runtime_error("export cold target changed");
  };
  failure_=Failure::cold_verify;cold_exact();
  {
    const auto source=open_source();WholeSeedDigest cold_digest;
    std::vector<std::byte> buffer(seed_piece_bytes);
    const auto logical=export_logical(source,accepted_,[&](std::uint64_t at,std::span<const std::byte> bytes){
      cold_exact();source_exact();
      auto restored=std::span(buffer).first(bytes.size());
      cold_target->read_exact(at,restored);cold_exact();source_exact();
      if(!std::ranges::equal(restored,bytes))throw std::runtime_error("export independent cold bytes");
      cold_digest.add(restored);
    });
    if(logical!=authority_.logical_digest||cold_digest.finish()!=authority_.logical_digest)
      throw std::runtime_error("export independent cold digest");
  }
  if(export_raw_digest(*source_,authority_.source_extent,authority_.source_revision)!=source_raw_)
    throw std::runtime_error("export final source changed");
  source_exact();cold_exact();cold_revision_=cold_revision;
  failure_=Failure::none;state_=State::verified;
}

std::optional<FixedCarrierSeedExportReceipt> FixedFileCarrier::SeedExport::take_verified()noexcept {
  if(state_!=FixedCarrierSeedExportState::verified||consumed_)return {};
  consumed_=true;
  return FixedCarrierSeedExportReceipt{accepted_,authority_,source_raw_,
      accepted_.data_bytes+trailer_bytes,cold_revision_};
}

// Use the already maintained NativeGroupMaintenance CPU path on a detached
// candidate only. No replacement compression or provider-specific rules.
FixedCarrierGroupedCopyReceipt FixedFileCarrier::group_retired_healthy(
    std::shared_ptr<StoreByteIo> cold_source,
    std::shared_ptr<StoreByteIo> empty_workspace,
    std::shared_ptr<StoreByteIo> empty_candidate,
    FixedCarrierBinding accepted, StoreIdentity workspace_identity,
    StoreIdentity candidate_identity, PagedStoreLimits limits,
    StoreCompressionOptions encoding, FixedCarrierGroupOpportunity opportunities) {
  const auto same = [](const auto& a, const auto& b) {
    return a == b || (!a.owner_before(b) && !b.owner_before(a));
  };
  if (!cold_source || !empty_workspace || !empty_candidate ||
      same(cold_source, empty_workspace) || same(cold_source, empty_candidate) ||
      same(empty_workspace, empty_candidate) || !opportunities.next ||
      !valid_binding(seed_file_name, accepted) ||
      accepted.data_bytes > maximum_group_data_bytes ||
      !nonzero(workspace_identity) || !nonzero(candidate_identity) ||
      workspace_identity == accepted.image || candidate_identity == accepted.image ||
      candidate_identity == workspace_identity ||
      accepted.generation > (std::numeric_limits<std::uint64_t>::max)() - 4 ||
      !limits.maximum_physical_bytes ||
      limits.maximum_physical_bytes > maximum_group_backing_bytes ||
      limits.maximum_physical_bytes / 2 < accepted.data_bytes + trailer_bytes ||
      encoding.mode != StoreCompressionMode::automatic) {
    throw std::invalid_argument("fixed carrier detached group admission");
  }
  const auto source_contract = cold_source->contract();
  const auto compatible = [&](const StoreByteIo& backing) {
    const auto contract = backing.contract();
    return valid_store_io_contract(contract) &&
        contract.write_failure_unit_bytes == source_contract.write_failure_unit_bytes;
  };
  if (!valid_store_io_contract(source_contract) || !compatible(*empty_workspace) ||
      !compatible(*empty_candidate) || empty_workspace->extent() != 0 ||
      empty_candidate->extent() != 0) {
    throw std::invalid_argument("fixed carrier detached group backing");
  }
  const auto source_extent = cold_source->extent();
  const auto source_revision = cold_source->content_revision();
  if (!source_extent || source_extent > limits.maximum_physical_bytes) {
    throw std::invalid_argument("fixed carrier detached group source extent");
  }

  // Full held raw-source digest before and after the operation. A provider
  // with unknown revision still needs the caller's independent immutable
  // custody; repeated digests alone cannot establish that external authority.
  const auto source_stamp = [&] {
    if (cold_source->extent() != source_extent ||
        cold_source->content_revision() != source_revision) {
      throw std::runtime_error("fixed carrier detached group source changed");
    }
  };
  const auto raw_source_digest = [&] {
    WholeSeedDigest digest;
    std::vector<std::byte> buffer(seed_piece_bytes);
    for (std::uint64_t at = 0; at < source_extent;) {
      const auto count = static_cast<std::size_t>((std::min)(
          std::uint64_t{seed_piece_bytes}, source_extent - at));
      source_stamp();
      auto bytes = std::span(buffer).first(count);
      cold_source->read_exact(at, bytes);
      source_stamp();
      digest.add(bytes);
      at += count;
    }
    source_stamp();
    return digest.finish();
  };
  const auto verify_singleton = [&](const NativeFilesystemSnapshot& snapshot,
                                     const FixedCarrierBinding& binding) {
    snapshot.verify_all();
    verify_retired_binding(snapshot, seed_file_name, binding, true);
    const auto root = snapshot.stat("");
    if (!root.directory || !root.inode) {
      throw std::runtime_error("fixed carrier detached group root");
    }
    const auto children = snapshot.list_inode_page(root.inode, {}, 2);
    if (children.next || children.entries.size() != 1 ||
        children.entries.front().path != seed_file_name ||
        children.entries.front().inode != binding.inode ||
        children.entries.front().directory) {
      throw std::invalid_argument("fixed carrier detached group singleton");
    }
  };
  const auto independent_open = [&](const std::shared_ptr<StoreByteIo>& backing,
                                   const FixedCarrierBinding& binding, bool compacted) {
    auto objects = PagedObjectStoreSnapshot::open(backing, limits);
    objects.verify_all();
    const auto replicas = objects.info();
    if (!replicas.mirrored_payloads || replicas.degraded_roots || replicas.degraded_metadata ||
        replicas.degraded_payloads || replicas.generation != binding.generation ||
        (compacted && replicas.physical_end != backing->extent())) {
      throw std::runtime_error("fixed carrier detached group cold checkpoint");
    }
    auto snapshot = NativeFilesystemSnapshot::open(std::move(objects));
    verify_singleton(snapshot, binding);
    return snapshot;
  };
  const auto source_digest = raw_source_digest();
  const auto original = independent_open(cold_source, accepted, false);
  const auto original_groups = original.shared_base_info();
  if (original_groups.members || original_groups.bases) {
    throw std::invalid_argument("fixed carrier detached group requires ungrouped source");
  }
  const auto original_storage = original.image_storage();
  const auto total = accepted.data_bytes + trailer_bytes;

  // Full logical equality, including sparse zeros, the immutable footer and
  // the unrelated extents within the same native inode. Grouping may change
  // the namespace checkpoint but not the ordinary file or directory metadata.
  const auto compare = [&](const NativeFilesystemSnapshot& snapshot) {
    if (snapshot.image_storage() != original_storage) {
      throw std::runtime_error("fixed carrier detached group storage geometry");
    }
    for (const auto path : {std::string_view{}, seed_file_name}) {
      const auto a = original.stat(path), b = snapshot.stat(path);
      if (a.inode != b.inode || a.parent != b.parent || a.logical_bytes != b.logical_bytes ||
          a.created_sequence != b.created_sequence || a.modified_sequence != b.modified_sequence ||
          a.directory != b.directory || a.path != b.path ||
          original.basic_metadata(a.inode) != snapshot.basic_metadata(b.inode) ||
          original.security_descriptor(a.inode) != snapshot.security_descriptor(b.inode) ||
          original.allocation_info(a.inode).reserved_bytes !=
              snapshot.allocation_info(b.inode).reserved_bytes) {
        throw std::runtime_error("fixed carrier detached group metadata changed");
      }
    }
    const auto a = original.allocation_usage(), b = snapshot.allocation_usage();
    if (a.charged_extents != b.charged_extents || a.live_extents != b.live_extents ||
        original.workload_info() != snapshot.workload_info()) {
      throw std::runtime_error("fixed carrier detached group allocation changed");
    }
    WholeSeedDigest digest;
    for (std::uint64_t at = 0; at < total;) {
      const auto count = static_cast<std::uint32_t>((std::min)(
          std::uint64_t{seed_piece_bytes}, total - at));
      source_stamp();
      const auto before = original.read(seed_file_name, at, count);
      const auto after = snapshot.read(seed_file_name, at, count);
      source_stamp();
      if (before.size() != count || before != after) {
        throw std::runtime_error("fixed carrier detached group logical bytes changed");
      }
      digest.add(after);
      at += count;
    }
    return digest.finish();
  };

  // Admit both complete declared backing budgets before touching either.
  // This is a conservative external capacity admission, not physical proof.
  empty_workspace->admit_write(limits.maximum_physical_bytes);
  empty_candidate->admit_write(limits.maximum_physical_bytes);
  source_stamp();
  if (empty_workspace->extent() || empty_candidate->extent()) {
    throw std::invalid_argument("fixed carrier detached group targets changed");
  }

  auto working = accepted;
  working.image = workspace_identity;
  {
    auto copy = compact_retired_healthy(cold_source, empty_workspace, seed_file_name,
                                        accepted, workspace_identity, limits, encoding);
    const auto retired = copy->close();
    working.sequence = retired.sequence;
    working.generation = retired.generation;
  }
  const auto baseline_extent = empty_workspace->extent();
  Digest logical_digest{};
  {
    const auto baseline = independent_open(empty_workspace, working, true);
    logical_digest = compare(baseline);
  }
  if (!baseline_extent) {
    throw std::runtime_error("fixed carrier detached group baseline extent");
  }

  NativeMaintenanceProgress progress;
  {
    auto objects = PagedObjectStoreWriter::resume_healthy(
        empty_workspace, working.image, working.generation, limits, encoding);
    auto writer = NativeFilesystemWriter::resume(std::move(objects));
    {
      const auto admitted = writer.snapshot();
      verify_singleton(admitted, working);
    }
    {
      // Private detached-owner constructor: one exclusive writer, never
      // published into a NativeFileSession or a volume selector.
      NativeGroupMaintenance maintenance(writer, encoding, NativeGroupMaintenance::DetachedCarrier{});
      bool complete = false;
      for (std::uint32_t step = 0; step < maximum_group_opportunities; ++step) {
        NativeMaintenanceObservation observed;
        std::uint64_t now = 0;
        if (!opportunities.next(opportunities.context, observed, now) || !observed.valid ||
            observed.dense_reclaim_query || observed.dense_interior_opportunity ||
            observed.dense_refused_append_runs || observed.dense_reaper_backlog_inodes ||
            observed.catalog_query_observer) {
          throw std::runtime_error("fixed carrier detached group opportunity declined");
        }
        progress = maintenance.advance(observed, now);
        if (progress.phase == NativeMaintenancePhase::failed || writer.poisoned() ||
            progress.deferral == NativeMaintenanceDeferral::capacity) {
          throw std::runtime_error("fixed carrier detached group held");
        }
        if (progress.phase == NativeMaintenancePhase::idle && !maintenance.pending() &&
            !maintenance.active_group() && !maintenance.has_retained_search()) {
          complete = true;
          break;
        }
      }
      if (!complete) {
        throw std::runtime_error("fixed carrier detached group opportunity ceiling");
      }
    }
    if (!progress.published_groups || !progress.minimum_compacted_bytes_saved) {
      throw std::runtime_error("fixed carrier detached group no proven saving");
    }
    const auto flushed = writer.flush();
    const auto snapshot = writer.snapshot();
    working.sequence = snapshot.sequence();
    working.generation = snapshot.storage_info().generation;
    if (writer.poisoned() ||
        flushed.sequence != working.sequence || flushed.storage.generation != working.generation) {
      throw std::runtime_error("fixed carrier detached group retirement");
    }
    verify_singleton(snapshot, working);
    if (compare(snapshot) != logical_digest) {
      throw std::runtime_error("fixed carrier detached group workspace digest");
    }
  }
  const auto staged_extent = empty_workspace->extent();
  const auto staged_revision = empty_workspace->content_revision();
  NativeSharedBaseInfo groups;
  {
    const auto staged = independent_open(empty_workspace, working, false);
    groups = staged.shared_base_info();
    if (groups.members < 2 || !groups.bases || compare(staged) != logical_digest) {
      throw std::runtime_error("fixed carrier detached group independent membership");
    }
  }

  auto candidate = working;
  candidate.image = candidate_identity;
  {
    auto copy = compact_retired_healthy(empty_workspace, empty_candidate, seed_file_name,
                                        working, candidate_identity, limits, encoding);
    const auto retired = copy->close();
    candidate.sequence = retired.sequence;
    candidate.generation = retired.generation;
  }
  const auto compacted_extent = empty_candidate->extent();
  const auto candidate_revision = empty_candidate->content_revision();
  {
    const auto cold = independent_open(empty_candidate, candidate, true);
    const auto verified_groups = cold.shared_base_info();
    if (verified_groups.members != groups.members || verified_groups.bases != groups.bases ||
        compare(cold) != logical_digest || !compacted_extent ||
        compacted_extent >= baseline_extent) {
      throw std::runtime_error("fixed carrier detached group no complete compacted win");
    }
  }
  verify_singleton(original, accepted);
  if (raw_source_digest() != source_digest ||
      empty_candidate->extent() != compacted_extent ||
      empty_candidate->content_revision() != candidate_revision ||
      empty_workspace->extent() != staged_extent ||
      empty_workspace->content_revision() != staged_revision) {
    throw std::runtime_error("fixed carrier detached group final custody");
  }
  return {candidate, source_digest, logical_digest, source_extent, baseline_extent,
          staged_extent, compacted_extent, progress.published_groups,
          progress.minimum_compacted_bytes_saved, groups.members, groups.bases};
}

}  // namespace flitzfs::detail
