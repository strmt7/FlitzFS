#pragma once

#include "native_fs_fixture.hpp"

namespace native_fixture {

// After the selected successful flush, every backing operation is forbidden
// except contract(). Tests can still examine the independently retained RAM image.
class SealedRam final : public flitzfs::StoreByteIo {
 public:
  std::shared_ptr<Ram> ram = std::make_shared<Ram>();
  bool sealed = false;
  mutable unsigned blocked = 0;

  void arm(std::size_t flushes = 3) { seal_at_ = ram->flushes + flushes; }
  std::uint64_t extent() const override { require_available(); return ram->extent(); }
  flitzfs::StoreIoContract contract() const noexcept override { return ram->contract(); }
  void admit_write(std::uint64_t end) override { require_available(); ram->admit_write(end); }
  void read_exact(std::uint64_t at, std::span<std::byte> out) const override {
    require_available(); ram->read_exact(at, out);
  }
  void write_exact(std::uint64_t at, std::span<const std::byte> in) override {
    require_available(); ram->write_exact(at, in);
  }
  void flush() override {
    require_available();
    ram->flush();
    if (ram->flushes == seal_at_) sealed = true;
  }

 private:
  void require_available() const {
    if (!sealed) return;
    ++blocked;
    throw std::runtime_error("post-publication backing I/O");
  }
  std::size_t seal_at_ = (std::numeric_limits<std::size_t>::max)();
};

} // namespace native_fixture
