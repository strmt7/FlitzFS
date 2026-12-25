#include "fixed_file_carrier.hpp"
#include "native_fs_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {
using namespace flitzfs;
using namespace flitzfs::detail;
using namespace native_fixture;

constexpr std::uint64_t data_bytes = FixedFileCarrier::minimum_data_bytes;
constexpr PagedStoreLimits limits{128ULL * 1024 * 1024};
constexpr StoreCompressionOptions encoding{StoreCompressionMode::automatic, 6, false};
constexpr auto name = "carrier.vhd";
constexpr auto neighbor = "neighbor.bin";

void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

template <class Error, class F>
void rejects(F&& operation, const char* message) {
  try {
    operation();
  } catch (const Error&) {
    return;
  }
  throw std::runtime_error(message);
}

std::array<std::byte, 512> synthetic_trailer() {
  // Opaque authored fixture trailer, NOT a valid VHD format or NTFS image.
  const auto content = data(512, 2317);
  std::array<std::byte, 512> result{};
  std::ranges::copy(content, result.begin());
  return result;
}

struct Source {
  std::shared_ptr<Ram> ram;
  NativeFileSession session;
  FixedCarrierBinding binding;
};

Source prepare() {
  auto ram = std::make_shared<Ram>(Ram::FlushMode::written_ranges);
  ram->failure_unit = 4096;
  ram->capacity = limits.maximum_physical_bytes;
  auto writer = NativeFilesystemWriter::initialize_indexed(
      PagedObjectStoreWriter::create_mirrored(ram, identity(), limits,
                                              encoding, PagedStoreBankLayout::compact));
  const auto footer = synthetic_trailer();
  const std::array<NativeFileMutation, 5> setup{
      file_create(name), file_truncate(name, data_bytes + footer.size()),
      file_write(name, data_bytes, Bytes(footer.begin(), footer.end())),
      file_create(neighbor), file_write(neighbor, 0, data(91, 2318))};
  writer.apply(setup);
  const auto snapshot = writer.snapshot();
  const auto file = snapshot.stat(name);
  const auto storage = snapshot.storage_info();
  require(file.logical_bytes == data_bytes + footer.size(), "fixed carrier fixture length");
  FixedCarrierBinding binding{snapshot.identity(), file.inode, snapshot.sequence(),
                              storage.generation, data_bytes, footer};
  return {ram, NativeFileSession::create(std::move(writer)), binding};
}

Bytes initial_bytes() {
  Bytes bytes(static_cast<std::size_t>(data_bytes + FixedFileCarrier::trailer_bytes));
  const auto footer = synthetic_trailer();
  std::ranges::copy(footer, bytes.begin() + static_cast<std::ptrdiff_t>(data_bytes));
  return bytes;
}

void cold(const std::shared_ptr<Ram>& ram, const FixedCarrierBinding& binding,
          const Bytes& expected) {
  const auto durable = ram->durable_bytes();
  const auto independent = image(durable, 4096);
  auto paged = PagedObjectStoreSnapshot::open(independent, limits);
  const auto storage = paged.info();
  require(storage.mirrored_payloads && !storage.degraded_roots &&
              !storage.degraded_metadata && !storage.degraded_payloads,
          "fixed carrier cold mirrored checkpoint");
  paged.verify_all();
  auto snapshot = NativeFilesystemSnapshot::open(std::move(paged));
  snapshot.verify_all();
  const auto file = snapshot.stat(name);
  require(snapshot.identity() == binding.image && file.inode == binding.inode &&
              file.logical_bytes == expected.size() && !snapshot.needs_session_recovery(),
          "fixed carrier cold identity/length");
  require(snapshot.read(name, 0, FixedFileCarrier::maximum_read_bytes) ==
              Bytes(expected.begin(), expected.begin() + static_cast<std::ptrdiff_t>(data_bytes)),
          "fixed carrier cold complete data");
  require(snapshot.read(name, data_bytes, 512) ==
              Bytes(expected.begin() + static_cast<std::ptrdiff_t>(data_bytes), expected.end()),
          "fixed carrier cold trailer");
  require(snapshot.read(neighbor, 0, 91) == data(91, 2318), "fixed carrier cold neighbor");
}

void copy_into(Bytes& expected, std::uint64_t offset, std::span<const std::byte> bytes) {
  std::ranges::copy(bytes, expected.begin() + static_cast<std::ptrdiff_t>(offset));
}

void normal() {
  auto original = prepare();
  auto expected = initial_bytes();
  auto binding = original.binding;
  const auto ram = original.ram;
  {
    FixedFileCarrier carrier(std::move(original.session), name, binding);
    require(!carrier.fenced() && carrier.data_bytes() == data_bytes &&
                carrier.size() == expected.size(),
            "fixed carrier initial admission");
    require(carrier.read(0, 4096) == Bytes(4096) &&
                carrier.read(data_bytes - 13, 525) ==
                    Bytes(expected.end() - 525, expected.end()) &&
                carrier.read(carrier.size(), 0).empty(),
            "fixed carrier sparse and footer read");
    const auto reads = ram->read_calls;
    const auto calls = ram->calls;
    const auto writes = ram->writes;
    const auto flushes = ram->flushes;
    const Bytes one(1, std::byte{1});
    const Bytes large(FixedFileCarrier::maximum_write_bytes, std::byte{2});
    rejects<std::out_of_range>([&] { (void)carrier.read(carrier.size(), 1); }, "read EOF refusal");
    rejects<std::out_of_range>([&] { (void)carrier.read(carrier.size() + 1, 0); }, "read beyond EOF");
    rejects<std::out_of_range>([&] { (void)carrier.read(0, FixedFileCarrier::maximum_read_bytes + 1); },
                               "read budget refusal");
    rejects<std::out_of_range>([&] { (void)carrier.write(data_bytes, one); }, "footer write refusal");
    rejects<std::out_of_range>([&] { (void)carrier.write(data_bytes - 1, Bytes(2)); },
                               "cross-footer write refusal");
    rejects<std::out_of_range>([&] { (void)carrier.write(std::numeric_limits<std::uint64_t>::max(), one); },
                               "overflow write refusal");
    rejects<std::out_of_range>([&] { (void)carrier.write(data_bytes + 1, {}); }, "empty foreign range");
    rejects<std::out_of_range>([&] { (void)carrier.write(0, large); }, "native extent budget refusal");
    require(carrier.write(data_bytes, {}).transferred == 0 &&
                ram->read_calls == reads && ram->calls == calls && ram->writes == writes &&
                ram->flushes == flushes && !carrier.fenced(),
            "fixed carrier invalid/empty request touched lower storage");

    const Bytes first(65536, std::byte{0x3e});
    const auto offset = static_cast<std::uint64_t>(kNativeExtentBytes) - 7;
    const auto a = carrier.write(offset, first);
    copy_into(expected, offset, first);
    require(a.inode == binding.inode && a.transferred == first.size() &&
                a.sequence > binding.sequence && a.generation > binding.generation,
            "fixed carrier cross-extent durable write receipt");
    const auto last_payload = data(512, 2319);
    const auto b = carrier.write(data_bytes - last_payload.size(), last_payload);
    copy_into(expected, data_bytes - last_payload.size(), last_payload);
    require(b.transferred == last_payload.size() && b.generation > a.generation &&
                b.sequence > a.sequence && carrier.read(offset, 65536) == first &&
                carrier.read(data_bytes - 512, 1024) == Bytes(expected.end() - 1024, expected.end()),
            "fixed carrier final data and immutable trailer");

    const auto before_flush = ram->flushes;
    const auto f1 = carrier.flush();
    const auto f2 = carrier.flush();
    require(f1 == f2 && f1.generation == b.generation && f1.sequence == b.sequence &&
                f1.transferred == 0 && ram->flushes == before_flush + 2,
            "fixed carrier two actual named no-dirty barriers");
    const auto closed = carrier.close();
    require(closed == f2 && ram->flushes == before_flush + 3, "fixed carrier close barrier");
    const auto closed_reads = ram->read_calls;
    const auto closed_calls = ram->calls;
    rejects<std::logic_error>([&] { (void)carrier.read(0, 0); }, "closed read");
    rejects<std::logic_error>([&] { (void)carrier.write(0, {}); }, "closed write");
    rejects<std::logic_error>([&] { (void)carrier.flush(); }, "closed flush");
    rejects<std::logic_error>([&] { (void)carrier.close(); }, "closed close");
    require(ram->read_calls == closed_reads && ram->calls == closed_calls, "closed carrier touched storage");
    binding.generation = closed.generation;
    binding.sequence = closed.sequence;
  }
  cold(ram, binding, expected);
  {
    auto writer = NativeFilesystemWriter::resume_closed_session(
        PagedObjectStoreWriter::resume_healthy(ram, binding.image, binding.generation, limits, encoding));
    FixedFileCarrier carrier(NativeFileSession::create(std::move(writer)), name, binding);
    require(carrier.read(0, FixedFileCarrier::maximum_read_bytes) ==
                Bytes(expected.begin(), expected.begin() + static_cast<std::ptrdiff_t>(data_bytes)) &&
                carrier.read(data_bytes, 512) == Bytes(expected.end() - 512, expected.end()),
            "fixed carrier actual same backing reopen");
    const Bytes update(4096, std::byte{0x66});
    const auto receipt = carrier.write(4096, update);
    copy_into(expected, 4096, update);
    require(receipt.transferred == update.size() && receipt.generation > binding.generation,
            "fixed carrier reopened mutation receipt");
    const auto closed = carrier.close();
    binding.generation = closed.generation;
    binding.sequence = closed.sequence;
  }
  cold(ram, binding, expected);
}

void binding_refusals() {
  for (unsigned defect = 0; defect < 5; ++defect) {
    auto source = prepare();
    auto binding = source.binding;
    if (defect == 0) ++binding.inode;
    if (defect == 1) binding.image[0] ^= std::byte{1};
    if (defect == 2) ++binding.generation;
    if (defect == 3) binding.data_bytes += 512;
    if (defect == 4) binding.trailer[0] ^= std::byte{1};
    const auto calls = source.ram->calls;
    const auto durable = source.ram->durable_bytes();
    rejects<std::invalid_argument>([&] {
      FixedFileCarrier invalid(std::move(source.session), name, binding);
    }, "fixed carrier foreign/stale binding accepted");
    require(source.ram->calls == calls && source.ram->durable_bytes() == durable,
            "fixed carrier refused binding mutated backing");
    cold(source.ram, source.binding, initial_bytes());
  }
}

void barrier_failure(unsigned phase) {
  auto source = prepare();
  auto expected = initial_bytes();
  const auto ram = source.ram;
  const auto binding = source.binding;
  {
    FixedFileCarrier carrier(std::move(source.session), name, binding);
    const Bytes payload(4096, std::byte{0x6a});
    (void)carrier.write(0, payload);
    copy_into(expected, 0, payload);
    const auto ack = carrier.flush();
    require(ack.transferred == 0, "fixed carrier fixture pre-fault barrier");
    ram->failure = phase;
    ram->fail_at = ram->calls;
    const auto flush_before = ram->flushes;
    rejects<std::runtime_error>([&] { (void)carrier.flush(); }, "lower barrier failure acknowledged");
    require(carrier.fenced() && ram->flushes == flush_before + 1,
            "fixed carrier barrier failure did not fence");
    const auto calls = ram->calls;
    const auto reads = ram->read_calls;
    rejects<std::logic_error>([&] { (void)carrier.read(0, 1); }, "fenced read");
    rejects<std::logic_error>([&] { (void)carrier.write(0, payload); }, "fenced write");
    rejects<std::logic_error>([&] { (void)carrier.flush(); }, "fenced flush");
    rejects<std::logic_error>([&] { (void)carrier.close(); }, "fenced close");
    require(ram->calls == calls && ram->read_calls == reads, "fenced carrier touched storage");
  }
  cold(ram, binding, expected);
}

// The prior controller is destroyed before copying only the modeled durable
// bytes into a distinct cold backing. No volatile pre-cut bytes are resumed.
std::shared_ptr<Ram> cold_backing(const Bytes& durable) {
  auto ram = std::make_shared<Ram>(Ram::FlushMode::written_ranges);
  ram->failure_unit = 4096;
  ram->capacity = limits.maximum_physical_bytes;
  ram->live = durable;
  ram->stable = durable;
  return ram;
}

void no_fenced_io(FixedFileCarrier& carrier, const std::shared_ptr<Ram>& ram,
                  const Bytes& payload) {
  require(carrier.fenced(), "interrupted carrier not fenced");
  const auto calls = ram->calls;
  const auto reads = ram->read_calls;
  rejects<std::logic_error>([&] { (void)carrier.read(0, 0); }, "interrupted fenced read");
  rejects<std::logic_error>([&] { (void)carrier.write(0, payload); }, "interrupted fenced write");
  rejects<std::logic_error>([&] { (void)carrier.flush(); }, "interrupted fenced flush");
  rejects<std::logic_error>([&] { (void)carrier.close(); }, "interrupted fenced close");
  require(ram->calls == calls && ram->read_calls == reads, "interrupted carrier touched storage");
}

struct ColdObservation {
  FixedCarrierBinding binding;
  bool next = false;
  bool healthy = false;
};

ColdObservation inspect_interrupted(const Bytes& durable, const FixedCarrierBinding& prior,
                                    const FixedCarrierBinding& next, const Bytes& old_bytes,
                                    const Bytes& new_bytes) {
  const auto separate = cold_backing(durable);
  auto paged = PagedObjectStoreSnapshot::open(separate, limits);
  paged.verify_all();
  const auto replicas = paged.info();
  require(replicas.mirrored_payloads, "interrupted carrier lost mirrored capability");
  auto snapshot = NativeFilesystemSnapshot::open(std::move(paged));
  snapshot.verify_all();
  const auto info = snapshot.storage_info();
  const auto file = snapshot.stat(name);
  require(snapshot.identity() == prior.image && file.inode == prior.inode &&
              !file.directory && file.logical_bytes == old_bytes.size() &&
              !snapshot.needs_session_recovery(),
          "interrupted cold identity");
  auto bytes = snapshot.read(name, 0, FixedFileCarrier::maximum_read_bytes);
  const auto footer = snapshot.read(name, data_bytes, 512);
  bytes.insert(bytes.end(), footer.begin(), footer.end());
  require(bytes == old_bytes || bytes == new_bytes, "interrupted carrier mixed publication");
  require(snapshot.read(neighbor, 0, 91) == data(91, 2318), "interrupted carrier neighbor");
  require(std::ranges::equal(footer, prior.trailer), "interrupted carrier trailer");
  const bool observed_next = bytes == new_bytes;
  const auto accepted = observed_next ? next : prior;
  require(snapshot.sequence() == accepted.sequence, "interrupted carrier namespace sequence");
  const bool healthy = info.replicated_checkpoint && !info.degraded_root &&
      !info.degraded_checkpoint && !replicas.degraded_roots &&
      !replicas.degraded_metadata && !replicas.degraded_payloads &&
      info.checkpoint_generation != 0 &&
      info.checkpoint_generation < std::numeric_limits<std::uint64_t>::max() &&
      info.generation == info.checkpoint_generation + 1;
  if (healthy) {
    require(info.generation == accepted.generation, "interrupted healthy checkpoint generation");
  }
  auto observed = accepted;
  observed.generation = info.generation;
  return {observed, observed_next, healthy};
}

void interrupted_recovery() {
  auto source = prepare();
  auto old_bytes = initial_bytes();
  auto prior = source.binding;
  const Bytes acknowledged(4096, std::byte{0x39});
  {
    FixedFileCarrier carrier(std::move(source.session), name, prior);
    (void)carrier.write(0, acknowledged);
    copy_into(old_bytes, 0, acknowledged);
    const auto closed = carrier.close();
    prior.generation = closed.generation;
    prior.sequence = closed.sequence;
  }
  const auto baseline = source.ram->durable_bytes();
  cold(source.ram, prior, old_bytes);
  const auto offset = static_cast<std::uint64_t>(kNativeExtentBytes) - 4096;
  const auto payload = data(8193, 2320);
  auto new_bytes = old_bytes;
  copy_into(new_bytes, offset, payload);
  auto next = prior;
  std::size_t steps = 0, writes = 0, flushes = 0;
  {
    auto probe = cold_backing(baseline);
    auto carrier = FixedFileCarrier::resume_retired_healthy(probe, name, prior, limits, encoding);
    const auto before_calls = probe->calls;
    const auto before_writes = probe->writes;
    const auto before_flushes = probe->flushes;
    const auto ack = carrier->write(offset, payload);
    steps = probe->calls - before_calls;
    writes = probe->writes - before_writes;
    flushes = probe->flushes - before_flushes;
    require(steps > 0 && steps <= 128 && steps == writes + flushes &&
                writes != 0 && flushes != 0 && ack.transferred == payload.size(),
            "interrupted carrier complete bounded lower schedule");
    require(ack.inode == prior.inode && ack.sequence > prior.sequence &&
                ack.generation > prior.generation, "interrupted carrier successor receipt");
    next.sequence = ack.sequence;
    next.generation = ack.generation;
    require(carrier->close().generation == next.generation, "interrupted carrier probe close");
    carrier.reset();
    cold(probe, next, new_bytes);
  }

  // Explicit authority negative controls on a distinct, already-cold image.
  // Wrong payload/length/trailer/sequence cannot return a carrier or rewrite
  // the backing. Healthy store fencing itself is allowed for later predicates.
  for (unsigned defect = 0; defect < 6; ++defect) {
    auto target = cold_backing(baseline);
    auto binding = prior;
    if (defect == 0) ++binding.generation;
    if (defect == 1) binding.image[0] ^= std::byte{1};
    if (defect == 2) ++binding.sequence;
    if (defect == 3) ++binding.inode;
    if (defect == 4) binding.trailer[0] ^= std::byte{1};
    if (defect == 5) binding.data_bytes += 512;
    const auto old_calls = target->writes;
    if (defect <= 1) {
      rejects<std::runtime_error>([&] {
        (void)FixedFileCarrier::resume_retired_healthy(target, name, binding, limits, encoding);
      }, "interrupted stale recovery authority");
    } else {
      rejects<std::invalid_argument>([&] {
        (void)FixedFileCarrier::resume_retired_healthy(target, name, binding, limits, encoding);
      }, "interrupted foreign recovery binding");
    }
    require(target->writes == old_calls && target->durable_bytes() == baseline,
            "refused recovery rewrote backing");
  }

  // A genuinely persisted foreign unlink/disposition lifetime is not this
  // carrier's recovery authority. Even exact current generation/identity
  // must refuse it without native lifetime reconciliation or mutation.
  FixedCarrierBinding pending{};
  Bytes pending_bytes;
  std::shared_ptr<Ram> pending_source;
  std::size_t pending_calls = 0;
  {
    auto other = prepare();
    pending = other.binding;
    pending_source = other.ram;
    const auto handle = other.session.open(neighbor, {true, true, true}, NativeOpenKind::file);
    other.session.set_delete(handle, true);
    const auto snapshot = other.session.snapshot();
    require(snapshot.needs_session_recovery(), "interrupted recovery pending lifetime setup");
    pending.sequence = snapshot.sequence();
    pending.generation = snapshot.storage_info().generation;
    pending_bytes = other.ram->durable_bytes();
    pending_calls = other.ram->calls;
  }
  require(pending_source->calls == pending_calls && pending_source->durable_bytes() == pending_bytes,
          "pending old context retirement rewrote backing");
  {
    auto target = cold_backing(pending_source->durable_bytes());
    const auto before = target->durable_bytes();
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::resume_retired_healthy(target, name, pending, limits, encoding);
    }, "interrupted pending lifetime recovery admitted");
    require(target->writes == 0 && target->durable_bytes() == before,
            "pending lifetime recovery mutated backing");
    const auto snapshot = NativeFilesystemSnapshot::open(PagedObjectStoreSnapshot::open(target, limits));
    require(snapshot.needs_session_recovery(), "pending lifetime recovery silently retired");
  }

  std::size_t old_count = 0, new_count = 0, healthy_count = 0, held_count = 0;
  std::array<bool, 2> fresh_written{};
  for (unsigned fault = 0; fault < 3; ++fault) {
    for (std::size_t step = 0; step < steps; ++step) {
      auto target = cold_backing(baseline);
      auto carrier = FixedFileCarrier::resume_retired_healthy(target, name, prior, limits, encoding);
      target->fail_at = target->calls + step;
      target->failure = fault;
      rejects<std::runtime_error>([&] { (void)carrier->write(offset, payload); },
                                  "interrupted write acknowledged");
      no_fenced_io(*carrier, target, payload);
      const auto lower_calls = target->calls;
      const auto durable = target->durable_bytes();
      carrier.reset();
      require(target->calls == lower_calls && target->durable_bytes() == durable,
              "uncertain carrier destruction acknowledged I/O");

      const auto observed = inspect_interrupted(durable, prior, next, old_bytes, new_bytes);
      if (observed.next) ++new_count;
      else ++old_count;
      auto reopened = cold_backing(durable);
      if (!observed.healthy) {
        ++held_count;
        rejects<std::runtime_error>([&] {
          (void)FixedFileCarrier::resume_retired_healthy(
              reopened, name, observed.binding, limits, encoding);
        }, "degraded recovery admitted");
        require(reopened->writes == 0 && reopened->durable_bytes() == durable,
                "degraded recovery rewrote backing");
        continue;
      }

      ++healthy_count;
      // Exact old/new binding accepted by this test's independent complete
      // cold oracle, not selected automatically by the recovery method.
      auto fresh = FixedFileCarrier::resume_retired_healthy(
          reopened, name, observed.binding, limits, encoding);
      const auto& expected = observed.next ? new_bytes : old_bytes;
      require(fresh->read(offset, static_cast<std::uint32_t>(payload.size())) ==
                  Bytes(expected.begin() + static_cast<std::ptrdiff_t>(offset),
                        expected.begin() + static_cast<std::ptrdiff_t>(offset + payload.size())) &&
                  fresh->read(data_bytes, 512) == Bytes(expected.end() - 512, expected.end()) &&
                  reopened->writes == 0 && reopened->durable_bytes() == durable,
              "healthy recovery read or backing changed");
      const auto which = observed.next ? 1U : 0U;
      if (!fresh_written[which]) {
        auto after = expected;
        const Bytes update(4096, std::byte{0x17});
        const auto ack = fresh->write(2 * kNativeExtentBytes, update);
        copy_into(after, 2 * kNativeExtentBytes, update);
        require(ack.transferred == update.size() && ack.sequence > observed.binding.sequence &&
                    ack.generation > observed.binding.generation, "fresh recovery write receipt");
        const auto closed = fresh->close();
        fresh.reset();
        auto accepted = observed.binding;
        accepted.sequence = closed.sequence;
        accepted.generation = closed.generation;
        cold(reopened, accepted, after);
        fresh_written[which] = true;
      } else {
        require(fresh->close().generation == observed.binding.generation, "recovery close receipt");
        fresh.reset();
        require(reopened->writes == 0 && reopened->durable_bytes() == durable,
                "recovery no-dirty close rewrote backing");
      }
    }
  }
  require(old_count != 0 && new_count != 0 && healthy_count != 0 && held_count != 0 &&
              old_count + new_count == 3 * steps && healthy_count + held_count == 3 * steps &&
              fresh_written[0] && fresh_written[1],
          "interrupted recovery coverage");
  std::cout << "FLITZ_FS_FIXED_CARRIER_RECOVERY_R1 steps=" << steps
            << " writes=" << writes << " flushes=" << flushes << " cuts=" << 3 * steps
            << " old=" << old_count << " next=" << new_count
            << " healthy=" << healthy_count << " held=" << held_count
            << " authority_refusals=7 fresh_writes=2 no_ambiguous_ack=YES physical=NO\n";
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--interrupted-recovery") {
    interrupted_recovery();
    return std::cout.flush() ? 0 : 1;
  }
  if (argc != 1) return 2;
  normal();
  binding_refusals();
  barrier_failure(0);
  barrier_failure(1);
  std::cout << "FLITZ_FS_FIXED_CARRIER_R1 data_bytes=4194304 trailer=512 writes=3 "
               "range_refusals=8 binding_refusals=5 barrier_failures=2 cold=9 "
               "no_native_mount=YES\n";
}
