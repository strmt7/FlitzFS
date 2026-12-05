#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <zstd.h>

namespace flitzfs::detail {
// Every library allocation (including headers) is counted before malloc.
// Context reuse avoids allocator churn; default single-threaded operation only.
struct ZstdAllocationBudget {
  std::size_t limit=0,used=0,peak=0;
  struct alignas(std::max_align_t) Header {std::size_t bytes;};
  static void* allocate(void* opaque,std::size_t size) noexcept {
    auto& b=*static_cast<ZstdAllocationBudget*>(opaque);
    if(b.used>b.limit || size>b.limit-b.used ||
        sizeof(Header)>b.limit-b.used-size) return nullptr;
    const auto total=size+sizeof(Header);
    auto* header=static_cast<Header*>(std::malloc(total));
    if(!header) return nullptr;
    header->bytes=total;b.used+=total;b.peak=(std::max)(b.peak,b.used);
    return header+1;
  }
  static void release(void* opaque,void* pointer) noexcept {
    if(!pointer) return;
    auto& b=*static_cast<ZstdAllocationBudget*>(opaque);
    auto* header=static_cast<Header*>(pointer)-1;
    b.used-=header->bytes;std::free(header);
  }
  ZSTD_customMem callbacks() noexcept {return {allocate,release,this};}
};
} // namespace flitzfs::detail
