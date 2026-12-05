#pragma once

#include "native_fs_fixture.hpp"
#include "../src/store_file.hpp"
#include <functional>

namespace native_fixture {

class DenseTailRam final : public StoreByteIo, public detail::DenseFileTailIo {
 public:
  struct FlushDamage {std::size_t after; std::size_t offset;};
  Ram bytes;
  bool truncate_qualified=true;
  // Zero deliberately models providers without byte-continuity observations.
  // The fixture can opt in to a process-local revision for controlled tests.
  std::uint64_t reported_revision=0;
  std::optional<FlushDamage> flush_damage;
  std::function<void()> before_flush;
  std::function<void()> before_growth_sample;
  std::function<void()> before_read;
  std::uint64_t extent() const override {
    const std::lock_guard lock(mutex_);
    return bytes.extent();
  }
  StoreIoContract contract() const noexcept override {return {bytes.failure_unit,true,false,truncate_qualified};}
  bool concurrent_reads_supported() const noexcept override {return true;}
  std::uint64_t content_revision() const override {
    const std::lock_guard lock(mutex_);
    return reported_revision;
  }
  void admit_write(std::uint64_t end) override {
    const std::lock_guard lock(mutex_);
    ++admission_calls_;
    bytes.admit_write(end);
    if(end<bytes.extent())throw std::runtime_error("modeled admission precedes current extent");
    admitted_end_=end;
    peak_admitted_end_=(std::max)(peak_admitted_end_,end);
  }
  std::uint64_t peak_admitted_end() const {
    const std::lock_guard lock(mutex_);
    return peak_admitted_end_;
  }
  std::uint64_t admission_calls() const {
    const std::lock_guard lock(mutex_);
    return admission_calls_;
  }
  std::uint64_t growth_samples() const {
    const std::lock_guard lock(mutex_);
    return growth_samples_;
  }
  void read_exact(std::uint64_t offset,std::span<std::byte> out) const override {
    const std::lock_guard lock(mutex_);
    if(before_read)before_read();
    bytes.read_exact(offset,out);
  }
  void write_exact(std::uint64_t offset,std::span<const std::byte> in) override {
    const std::lock_guard lock(mutex_);
    advance_revision();
    if(!in.empty() && (offset>admitted_end_ || in.size()>admitted_end_-offset))
      throw std::runtime_error("modeled backing write exceeds latest admission");
    bytes.write_exact(offset,in);
  }
  void flush() override {
    const std::lock_guard lock(mutex_);
    advance_revision();
    if(before_flush)before_flush();
    bytes.flush();
    if(flush_damage && bytes.flushes==flush_damage->after) {
      bytes.live.at(flush_damage->offset)^=std::byte{1};
      bytes.stable.at(flush_damage->offset)^=std::byte{1};
    }
  }
  std::optional<std::uint64_t> allocated_file_bytes(std::uint64_t expected) const override {
    return expected==extent()?std::optional{expected}:std::nullopt;
  }
  std::optional<std::uint64_t> observe_growth_end(std::uint64_t expected) const override {
    const std::lock_guard lock(mutex_);
    if(before_growth_sample)before_growth_sample();
    ++growth_samples_;
    if(expected!=bytes.extent() || bytes.capacity<expected)return {};
    return bytes.capacity;
  }
  void shorten_file(std::uint64_t expected,std::uint64_t retained) override {
    const std::lock_guard lock(mutex_);
    advance_revision();
    if(!truncate_qualified || bytes.extent()!=expected || retained>=expected)
      throw std::runtime_error("unqualified or stale modeled extent");
    const auto fail=bytes.calls++==bytes.fail_at;
    if(fail && !bytes.failure)throw std::runtime_error("injected pre-truncation failure");
    const auto end=fail && bytes.failure==2?retained+(expected-retained)/2:retained;
    bytes.live.resize(static_cast<std::size_t>(end));
    if(fail) {
      bytes.stable.resize(static_cast<std::size_t>((std::min)(end,std::uint64_t(bytes.stable.size()))));
      throw std::runtime_error("injected interrupted truncation");
    }
    admitted_end_=retained;
  }
  static std::shared_ptr<DenseTailRam> replay(const DenseTailRam& from) {
    const std::lock_guard lock(from.mutex_);
    auto io=std::make_shared<DenseTailRam>();
    io->bytes.live=io->bytes.stable=from.bytes.stable;
    io->bytes.failure_unit=from.bytes.failure_unit;
    io->bytes.capacity=from.bytes.capacity;
    io->admitted_end_=io->bytes.extent();
    io->peak_admitted_end_=io->admitted_end_;
    io->truncate_qualified=from.truncate_qualified;
    return io;
  }
 private:
  void advance_revision() noexcept {if(reported_revision)++reported_revision;}
  std::uint64_t admitted_end_=0;
  std::uint64_t peak_admitted_end_=0;
  std::uint64_t admission_calls_=0;
  mutable std::uint64_t growth_samples_=0;
  mutable std::mutex mutex_;
};

} // namespace native_fixture
