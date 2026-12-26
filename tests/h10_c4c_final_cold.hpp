#pragma once
// Private synthetic independent post-mounted CLEAN read-only restart.
// No trace-union relaxation, provider, volume attachment, or backing write.
// Original owned expression only under the existing Flitz-NC notice.
#include "h10_c4c_initial_cold.hpp"

namespace flitzfs::detail::h10_c4c {
// Caller independently admits the held exact prior mounted terminal, its
// canonical durable pair, and expected full decoded/export SHA. This fresh
// verifier does not infer a new writable attempt or arbitrary guest intent.
class FinalCold final {
 public:
  FinalCold()=default;
  FinalCold(const FinalCold&)=delete;
  FinalCold& operator=(const FinalCold&)=delete;
  bool accepted()const noexcept{return state_==State::accepted;}
  std::uint64_t pieces()const noexcept{return accepted()?pieces_:0;}
  bool observe(const fs::path& backing,a::Directory& stage,const TransferOutputSeal& closed,
      const Digest& expected_decoded,const c::Deadline& limit)noexcept{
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
         !stage.repeat()||!limit.live()||!b::identity_match(stage.id(),closed.file.parent)||
         accepted.data_bytes!=c::image_data||closed.checkpoint.capacity!=c::capacity||
         !w::nonzero(expected_decoded))return false;
      owner=std::make_unique<std::shared_ptr<c::HeldRead>>(std::make_shared<c::HeldRead>());
      auto& cold=*owner;
      if(!cold->open(backing,stage,limit,&closed.file)||
         !b::same_preclose(cold->admitted(),closed.file,true)||
         !cold->exact_parent(closed.file.parent)||!stage.repeat()||!limit.live())return refuse();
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
        for(std::uint64_t at=0;at<c::logical_extent;){
          const auto n=static_cast<std::uint32_t>((std::min)(c::logical_extent-at,
              std::uint64_t{FixedFileCarrier::seed_piece_bytes}));
          const auto after=image.read(FixedFileCarrier::seed_file_name,at,n);
          if(after.size()!=n||(at==c::image_data&&!std::ranges::equal(after,accepted.trailer)))return refuse();
          logical.add(after);if(!b::sha_add(sha,after))return refuse();
          ++pieces;at+=n;
        }
      }
      Digest independent{};
      if(!sha.finish(independent)||independent!=expected_decoded||
         logical.finish()!=closed.checkpoint.logical||pieces!=65||
         cold.use_count()!=1||!stage.repeat()||!cold->repeat()||
         !b::same_preclose(cold->admitted(),closed.file,true)||!limit.live())return refuse();
      if(!cold->close())return refuse();
      owner.reset();
      if(!stage.repeat()||!limit.live())return false;
      pieces_=pieces;state_=State::accepted;return true;
    }catch(...){return refuse();}
  }
 private:
  enum class State {fresh,unknown,accepted};
  State state_=State::fresh;std::uint64_t pieces_=0;
};

} // namespace flitzfs::detail::h10_c4c
