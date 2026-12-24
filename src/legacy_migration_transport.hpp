#pragma once
#include "legacy_migration_packet.hpp"
#include "flitzfs/paged_store.hpp"
#include <array>
#include <optional>

// Private bounded export transport; no native mount, restore, authority or
// device semantics. Existing FLTZMIG1 source packet remains byte-identical.
namespace flitzfs::migration_transport {
namespace mig=migration_packet;
using mig::Bytes;
using mig::Digest;
using mig::require;
inline constexpr std::size_t packet_cap=1024U*1024U,chunk_cap=65536,chunk_header=120,manifest_bytes=376;
inline constexpr std::uint32_t chunk_limit=16;
inline constexpr std::uint64_t manifest_id=1,target_physical_cap=16ULL*1024*1024;
enum class Phase:std::uint32_t {pending=0,ready=1};
struct State {
  Phase phase=Phase::pending;
  std::uint32_t staged=0;
};
struct Observed {
  State state;
  PagedStoreInfo storage;
  bool complete=false;
  bool healthy() const noexcept {
    return storage.mirrored_payloads && !storage.degraded_payloads &&
        !storage.degraded_metadata && !storage.degraded_roots;
  }
  // Cold shape/health only. Outward success also requires independently observed issue/barrier completion.
  bool healthy_ready() const noexcept{return complete && state.phase==Phase::ready && healthy();}
};

class Plan final {
 public:
  static Plan admit(mig::FrozenSource&& frozen,const mig::Origin& origin,StoreIdentity target,
      std::span<const std::byte> packet,std::shared_ptr<StoreByteIo> source_head,
      std::shared_ptr<StoreByteIo> source_image) {
    require(disjoint(source_head,source_image) && source_head->extent()==origin.head_extent &&
        source_image->extent()==origin.image_extent,"export transport original backing scope");
    const auto& s=origin.selection;
    require(target!=StoreIdentity{} && target!=s.volume_identity && target!=s.image_identity &&
        target!=s.parent_identity && s.storage.kind==NativeImageKind::indexed_paged &&
        s.placement==NativeVolumePlacement::external && !s.sealed_range,
        "export transport independent origin");
    require(packet.size()>=mig::header_bytes+32 && packet.size()<=packet_cap,"export transport packet budget");
    // Own the exact bounded bytes before verification; no later caller buffer
    // substitution between the source check and transport encoding.
    Bytes owned(packet.begin(),packet.end());
    require(frozen.verify(owned),"export transport unverified source packet");
    // This verifies the actual packet header against a separately supplied
    // old origin, not values extracted from a packet into the expected origin.
    mig::impl::Reader source(std::span<const std::byte>(owned).first(owned.size()-32));
    (void)mig::impl::check_header(source,origin);
    return Plan(std::move(frozen),std::move(source_head),std::move(source_image),origin,target,std::move(owned));
  }
  std::uint32_t chunks() const noexcept{return count_;}
  std::size_t packet_bytes() const noexcept{return packet_.size();}
  StoreIdentity identity() const noexcept{return target_;}
  const Digest& packet_digest() const noexcept{return digest_;}
  // Actual privately owned fixture backings, checked before target acquisition.
  // This is not a generic external backing-identity or authorization oracle.
  void admit_new_backing(const std::shared_ptr<StoreByteIo>& target) const {
    require(disjoint(target,source_head_) && disjoint(target,source_image_),"export transport shared backing");
    require(target->extent()==0,"export transport nonempty backing");
  }
  bool source_unchanged() const {
    return source_.verify(packet_) && mig::same_bytes(source_.produce(),packet_);
  }
  Digest initial_chain() const {
    mig::impl::Writer w;w.raw(mig::bytes_of("FLTZEXP1CHAIN"));w.raw(target_);w.raw(digest_);
    w.number(packet_.size(),8);w.number(chunk_cap,4);w.number(count_,4);
    return detail::record_digest(w.bytes());
  }
  Bytes chunk(std::uint32_t ordinal) const {
    const auto payload=expected_slice(ordinal);
    mig::impl::Writer w;w.raw(mig::bytes_of("FLTZCHN1"));w.number(1,4);w.number(0,4);
    w.raw(target_);w.raw(digest_);w.number(ordinal,4);w.number(count_,4);
    w.number(std::uint64_t{ordinal}*chunk_cap,8);w.number(payload.size(),4);w.number(0,4);
    w.raw(detail::record_digest(payload));require(w.bytes().size()==chunk_header,"export chunk geometry");
    w.raw(payload);const auto seal=detail::record_digest(w.bytes());w.raw(seal);
    return w.take();
  }
  Bytes manifest(State state) const {
    check_state(state);
    auto chain=initial_chain();
    for(std::uint32_t i=0;i<state.staged;++i) {
      const auto bytes=chunk(i);chain=detail::record_digest(chain,bytes);
    }
    const auto& o=origin_;const auto& s=o.selection;
    mig::impl::Writer w;w.raw(mig::bytes_of("FLTZEXP1"));w.number(1,4);
    w.number(static_cast<std::uint32_t>(state.phase),4);w.raw(target_);
    w.raw(s.volume_identity);w.raw(s.image_identity);w.raw(s.parent_identity);
    w.number(s.epoch,8);w.number(s.minimum_checkpoint,8);w.number(s.namespace_sequence,8);
    w.number(s.parent_checkpoint,8);w.number(static_cast<std::uint32_t>(s.storage.kind),4);
    w.number(static_cast<std::uint32_t>(s.placement),4);w.number(s.storage.maximum_physical_bytes,8);
    w.number(o.sequence,8);w.number(o.generation,8);w.number(o.checkpoint,8);w.number(o.physical_end,8);
    w.number(o.head_extent,8);w.number(o.image_extent,8);w.number(o.charged_extents,8);w.number(o.live_extents,8);
    w.raw(o.head_digest);w.raw(o.image_digest);w.number(packet_.size(),8);w.raw(digest_);
    w.number(chunk_cap,4);w.number(count_,4);w.number(state.staged,4);w.number(0,4);w.raw(chain);
    require(w.bytes().size()==manifest_bytes-32,"export manifest geometry");
    const auto seal=detail::record_digest(w.bytes());w.raw(seal);return w.take();
  }
  std::array<StoreMutation,2> stage(std::uint32_t ordinal) const {
    require(ordinal<count_,"export staged ordinal");
    return {StoreMutation{manifest_id,false,manifest({Phase::pending,ordinal+1})},
        StoreMutation{std::uint64_t{ordinal}+2,false,chunk(ordinal)}};
  }
  StoreMutation finish() const {
    return {manifest_id,false,manifest({Phase::ready,count_})};
  }

  // The expected prefix/phase comes from the independently held operation
  // ledger, never inferred from bytes in the target manifest. Logical cold
  // content may be exact while a mirror is degraded; do not report ready.
  std::optional<Observed> observe(const PagedObjectStoreSnapshot& snapshot,State expected) const noexcept {
    try {
      check_state(expected);require(snapshot.identity()==target_,"export cold identity");
      const auto selected=snapshot.info();
      require(snapshot.limits().maximum_physical_bytes==target_physical_cap &&
          selected.physical_end<=target_physical_cap && selected.generation && selected.checkpoint_generation &&
          selected.mirrored_payloads && selected.objects==std::uint64_t{expected.staged}+1,
          "export cold store budget");
      snapshot.verify_all();
      const auto first=snapshot.info();
      require(first.generation==selected.generation && first.checkpoint_generation==selected.checkpoint_generation &&
          first.physical_end==selected.physical_end && first.mirrored_payloads &&
          first.objects==selected.objects,"export cold audit drift");
      const auto entries=snapshot.list_page(0,static_cast<std::size_t>(expected.staged)+2);
      require(entries.size()==static_cast<std::size_t>(expected.staged)+1,"export cold object inventory");
      for(std::size_t i=0;i<entries.size();++i)
        require(entries[i].id==std::uint64_t{i}+1,"export unexpected object");
      auto chain=initial_chain();
      Bytes recovered;
      if(expected.staged==count_)recovered.reserve(packet_.size());
      for(std::uint32_t i=0;i<expected.staged;++i) {
        const auto frame=snapshot.read(std::uint64_t{i}+2,chunk_header+chunk_cap+32);
        const auto payload=check_chunk(frame,i);
        chain=detail::record_digest(chain,frame);
        if(expected.staged==count_)recovered.insert(recovered.end(),payload.begin(),payload.end());
      }
      const auto header=snapshot.read(manifest_id,manifest_bytes);
      check_manifest(header,expected,chain);
      const bool complete=expected.staged==count_;
      if(complete)
        require(mig::same_bytes(recovered,packet_) && detail::record_digest(recovered)==digest_ &&
            source_.verify(recovered),"export complete source mismatch");
      const auto info=snapshot.info();
      require(info.generation==first.generation && info.checkpoint_generation==first.checkpoint_generation &&
          info.physical_end==first.physical_end && info.objects==first.objects && info.mirrored_payloads,
          "export cold observation drift");
      return Observed{expected,info,complete};
    }catch(...){return {};}
  }
 private:
  static bool disjoint(const std::shared_ptr<StoreByteIo>& a,const std::shared_ptr<StoreByteIo>& b) noexcept {
    return a && b && a.use_count() && b.use_count() && a.get()!=b.get() &&
        (a.owner_before(b)||b.owner_before(a));
  }
  Plan(mig::FrozenSource source,std::shared_ptr<StoreByteIo> source_head,std::shared_ptr<StoreByteIo> source_image,
      mig::Origin origin,StoreIdentity target,Bytes packet):
      source_(std::move(source)),source_head_(std::move(source_head)),source_image_(std::move(source_image)),
      origin_(std::move(origin)),target_(target),packet_(std::move(packet)),
      digest_(detail::record_digest(packet_)),
      count_(static_cast<std::uint32_t>(1+(packet_.size()-1)/chunk_cap)){
    require(count_ && count_<=chunk_limit,"export chunk count");
  }
  void check_state(State state) const {
    require(state.staged<=count_ && (state.phase==Phase::pending ||
        (state.phase==Phase::ready && state.staged==count_)),"export invalid phase");
  }
  std::span<const std::byte> expected_slice(std::uint32_t ordinal) const {
    require(ordinal<count_,"export chunk ordinal");
    const auto offset=static_cast<std::size_t>(ordinal)*chunk_cap;
    require(offset<packet_.size(),"export chunk offset");
    return std::span<const std::byte>(packet_).subspan(offset,(std::min)(chunk_cap,packet_.size()-offset));
  }
  std::span<const std::byte> check_chunk(std::span<const std::byte> frame,std::uint32_t ordinal) const {
    const auto expected=expected_slice(ordinal);
    require(frame.size()==chunk_header+expected.size()+32 &&
        mig::same_bytes(frame.last(32),detail::record_digest(frame.first(frame.size()-32))),
        "export chunk extent or seal");
    mig::impl::Reader r(frame.first(frame.size()-32));
    r.expect(mig::bytes_of("FLTZCHN1"));r.expect(1,4);r.expect(0,4);r.expect(target_);r.expect(digest_);
    r.expect(ordinal,4);r.expect(count_,4);r.expect(std::uint64_t{ordinal}*chunk_cap,8);
    r.expect(expected.size(),4);r.expect(0,4);
    const auto hash=r.take(32);const auto data=r.take(expected.size());
    require(!r.left() && mig::same_bytes(data,expected) &&
        mig::same_bytes(hash,detail::record_digest(data)),"export original chunk mismatch");
    return data;
  }
  void check_manifest(std::span<const std::byte> bytes,State state,const Digest& chain) const {
    require(bytes.size()==manifest_bytes &&
        mig::same_bytes(bytes.last(32),detail::record_digest(bytes.first(bytes.size()-32))),
        "export manifest extent or seal");
    mig::impl::Reader r(bytes.first(bytes.size()-32));
    const auto& o=origin_;const auto& s=o.selection;
    r.expect(mig::bytes_of("FLTZEXP1"));r.expect(1,4);r.expect(static_cast<std::uint32_t>(state.phase),4);
    r.expect(target_);r.expect(s.volume_identity);r.expect(s.image_identity);r.expect(s.parent_identity);
    r.expect(s.epoch,8);r.expect(s.minimum_checkpoint,8);r.expect(s.namespace_sequence,8);r.expect(s.parent_checkpoint,8);
    r.expect(static_cast<std::uint32_t>(s.storage.kind),4);
    r.expect(static_cast<std::uint32_t>(s.placement),4);r.expect(s.storage.maximum_physical_bytes,8);
    r.expect(o.sequence,8);r.expect(o.generation,8);r.expect(o.checkpoint,8);r.expect(o.physical_end,8);
    r.expect(o.head_extent,8);r.expect(o.image_extent,8);r.expect(o.charged_extents,8);r.expect(o.live_extents,8);
    r.expect(o.head_digest);r.expect(o.image_digest);r.expect(packet_.size(),8);r.expect(digest_);
    r.expect(chunk_cap,4);r.expect(count_,4);r.expect(state.staged,4);r.expect(0,4);r.expect(chain);
    require(!r.left(),"export manifest trailing bytes");
  }
  // Owned actual frozen source value, not externally typed alias. Retain the
  // original fixture backings separately for reciprocal target admission.
  mig::FrozenSource source_;
  std::shared_ptr<StoreByteIo> source_head_,source_image_;
  mig::Origin origin_;
  StoreIdentity target_;
  Bytes packet_;
  Digest digest_;
  std::uint32_t count_;
};
} // namespace flitzfs::migration_transport
