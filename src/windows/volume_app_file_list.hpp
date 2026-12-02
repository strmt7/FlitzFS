#pragma once
#include "flitzfs/native_filesystem.hpp"
#include <utility>

namespace flitzfs::detail {
class VolumeAppFileList {
 public:
  bool current(std::uint64_t generation) const noexcept {return generation_==generation;}

  const std::string* path_at(std::size_t index) const noexcept {
    return generation_ && index<files_.size()?&files_[index].path:nullptr;
  }

  template<class Reset,class Append>
  bool replace(std::uint64_t generation,std::vector<NativeFileInfo> files,Reset reset,Append append) {
    generation_.reset();
    files_.clear();
    reset();
    try {
      for(std::size_t index=0;index<files.size();++index) {
        const auto row=append(files[index]);
        if(row<0 || static_cast<std::size_t>(row)!=index) {
          reset();
          return false;
        }
      }
    } catch(...) {
      reset();
      throw;
    }
    files_=std::move(files);
    generation_=generation;
    return true;
  }

 private:
  std::optional<std::uint64_t> generation_;
  std::vector<NativeFileInfo> files_;
};
} // namespace flitzfs::detail
