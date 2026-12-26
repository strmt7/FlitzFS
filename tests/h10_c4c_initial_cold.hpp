#pragma once
// Private synthetic H10 C4c initial closed-carrier observer, distinct from
// the B2 mounted changed/trace-union observer and B1 no-provider model.
// Only original expression owned by Efstratios Mitridis is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt; existing/derived helpers, interfaces,
// dependencies, data and historical grants retain their applicable terms.
#include "h10_c4b_native_journal.hpp"
#include "h10_transfer_stage_b2_backing.hpp"

namespace flitzfs::detail::h10_c4c {
namespace a=h10_a;
namespace b=h10_b1;
namespace c=h10_b2;
namespace d=h10_c4b;
namespace w=worker_transport;
namespace fs=std::filesystem;
static_assert(c::image_data==c4::logical_cap&&c::capacity==c4::capacity_cap);
static_assert(FixedFileCarrier::seed_piece_bytes==c4::logical_piece);

// This exact cold observation is not permission to mount or publish a
// journal. Caller must independently establish the known creator retirement,
// held ancestry and trusted source identity; no same-file-object continuity
// across that last close or receipt authentication is inferred.
class InitialCold final {
 public:
  InitialCold()=default;
  InitialCold(const InitialCold&)=delete;
  InitialCold& operator=(const InitialCold&)=delete;
  bool accepted()const noexcept{return state_==State::accepted;}
  std::uint64_t pieces()const noexcept{return accepted()?pieces_:0;}
  std::uint64_t reads()const noexcept{return accepted()?reads_:0;}
  std::uint64_t native_reads()const noexcept{return accepted()?native_reads_:0;}
  Digest logical()const noexcept{return accepted()?logical_:Digest{};}
  Digest sha256()const noexcept{return accepted()?sha_:Digest{};}
  Digest raw()const noexcept{return accepted()?raw_:Digest{};}
  bool observe(const fs::path& backing,a::Directory& stage,
      const std::shared_ptr<c::HeldRead>& seed,const c::WholeObservation& trusted_seed,
      const TransferOutputSeal& closed,const c::Deadline& limit)noexcept{
    if(state_!=State::fresh){state_=State::unknown;return false;}
    state_=State::unknown;
    std::unique_ptr<std::shared_ptr<c::HeldRead>> owner;
    auto refuse=[&]()noexcept{
      if(owner){if(*owner)(*owner)->hold();(void)owner.release();}
      return false;
    };
    try{
      const auto sealed=d::convert(closed);
      const auto& accepted=closed.checkpoint.accepted;
      if(!sealed||!a::ordinary_local(backing)||backing!=stage.path()/fs::path(d::backing_leaf)||
         !stage.repeat()||!limit.live()||!seed||!seed->repeat()||
         !b::identity_match(stage.id(),closed.file.parent)||
         !seed->exact_parent(closed.file.parent)||seed->extent()!=c::logical_extent||trusted_seed.pieces!=65||
         !w::nonzero(trusted_seed.sha256)||!w::nonzero(trusted_seed.raw_blake3)||
         accepted.data_bytes!=c::image_data||accepted.trailer!=trusted_seed.footer||
         closed.checkpoint.capacity!=c::capacity||
         closed.checkpoint.logical!=trusted_seed.raw_blake3||
         b::identity_match(seed->admitted().file,closed.file.identity))return false;
      owner=std::make_unique<std::shared_ptr<c::HeldRead>>(std::make_shared<c::HeldRead>());
      auto& cold=*owner;
      // Exact trusted full last-close stamp including write/change times
      // before the first raw or decoded backing content read.
      if(!cold->open(backing,stage,limit,&closed.file)||
         !b::same_preclose(cold->admitted(),closed.file,true)||
         !cold->exact_parent(closed.file.parent)||!stage.repeat()||
         cold->admitted().file==seed->admitted().file||!seed->repeat())return refuse();
      const auto raw=c::observe_whole(cold,false);
      if(!raw||raw->raw_blake3!=closed.raw||raw->pieces!=closed.raw_pieces||
         !cold->repeat()||!stage.repeat()||!limit.live())return refuse();
      b::DigestBuilder logical;w::Sha256 sha;
      if(!sha.start())return refuse();
      std::uint64_t pieces=0;
      {
        auto objects=PagedObjectStoreSnapshot::open(cold,c::limits);
        objects.verify_all();const auto mirror=objects.info();
        if(!mirror.mirrored_payloads||mirror.degraded_roots||mirror.degraded_metadata||
           mirror.degraded_payloads||mirror.generation!=accepted.generation)return refuse();
        auto image=NativeFilesystemSnapshot::open(std::move(objects));
        image.verify_all();const auto info=image.storage_info();
        if(image.identity()!=accepted.image||image.sequence()!=accepted.sequence||
           image.image_storage().kind!=NativeImageKind::indexed_paged||image.needs_session_recovery()||
           info.generation!=accepted.generation||info.checkpoint_generation!=accepted.generation-1||
           !info.replicated_checkpoint||info.degraded_root||info.degraded_checkpoint)return refuse();
        const auto root=image.stat("");
        if(!root.directory||!root.inode)return refuse();
        const auto listed=image.list_inode_page(root.inode,{},2);
        const auto file=image.stat(FixedFileCarrier::seed_file_name);
        if(listed.next||listed.entries.size()!=1||listed.entries.front().path!=FixedFileCarrier::seed_file_name||
           listed.entries.front().inode!=accepted.inode||listed.entries.front().directory||file.directory||
           file.inode!=accepted.inode||file.path!=FixedFileCarrier::seed_file_name||
           file.logical_bytes!=c::logical_extent)return refuse();
        std::vector<std::byte> buffer(FixedFileCarrier::seed_piece_bytes);
        for(std::uint64_t at=0;at<c::logical_extent;){
          const auto n=static_cast<std::uint32_t>((std::min)(c::logical_extent-at,
              std::uint64_t{FixedFileCarrier::seed_piece_bytes}));
          auto before=std::span(buffer).first(n);seed->read_exact(at,before);
          const auto after=image.read(FixedFileCarrier::seed_file_name,at,n);
          if(after.size()!=n||!std::ranges::equal(before,after)||
             (at==c::image_data&&!std::ranges::equal(after,accepted.trailer)))return refuse();
          logical.add(after);if(!b::sha_add(sha,after))return refuse();
          ++pieces;at+=n;
        }
      }
      const auto digest=logical.finish();Digest independent{};
      if(!sha.finish(independent)||digest!=closed.checkpoint.logical||
         digest!=trusted_seed.raw_blake3||independent!=trusted_seed.sha256||pieces!=65||
         cold.use_count()!=1||!seed->repeat()||!stage.repeat()||!cold->repeat()||
         !b::same_preclose(cold->admitted(),closed.file,true)||!limit.live())return refuse();
      const auto reads=cold->calls(),native=cold->native_reads();
      if(!cold->close())return refuse();
      owner.reset(); // known close, no retained cold owner or successor
      if(!seed->repeat()||!stage.repeat()||!limit.live())return false;
      logical_=digest;sha_=independent;raw_=raw->raw_blake3;
      pieces_=pieces;reads_=reads;native_reads_=native;state_=State::accepted;return true;
    }catch(...){return refuse();}
  }
 private:
  enum class State {fresh,unknown,accepted};
  State state_=State::fresh;Digest logical_{},sha_{},raw_{};
  std::uint64_t pieces_=0,reads_=0,native_reads_=0;
};

} // namespace flitzfs::detail::h10_c4c
