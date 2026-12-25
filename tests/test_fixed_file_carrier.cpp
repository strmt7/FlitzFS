#include "fixed_file_carrier.hpp"
#include "flitzfs/native_maintenance.hpp"
#include "native_indexed_volume.hpp"
#include "native_fs_fixture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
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
          const Bytes& expected, bool exact_checkpoint = false) {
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
  if (exact_checkpoint) {
    const auto checked = snapshot.storage_info();
    require(snapshot.sequence() == binding.sequence && checked.generation == binding.generation &&
                checked.replicated_checkpoint && !checked.degraded_root && !checked.degraded_checkpoint &&
                checked.checkpoint_generation != 0 &&
                checked.checkpoint_generation < (std::numeric_limits<std::uint64_t>::max)() &&
                checked.generation == checked.checkpoint_generation + 1,
            "copy-forward exact independent cold checkpoint");
  }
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

StoreIdentity copied_identity(const FixedCarrierBinding& binding, std::size_t ordinal) {
  require(ordinal <= 3 * 128, "copy-forward identity census");
  auto id = binding.image;
  require(id[2] == std::byte{} && id[3] == std::byte{} && id[4] == std::byte{},
          "copy-forward fixed fixture source identity");
  id[2] = std::byte{0xc0};
  id[3] = static_cast<std::byte>(ordinal & 255U);
  id[4] = static_cast<std::byte>(ordinal >> 8U);
  return id;
}
void copy_source_unchanged(const std::shared_ptr<Ram>& source, const Bytes& durable,
                           std::size_t calls, std::size_t writes, std::size_t flushes) {
  require(source->live == durable && source->durable_bytes() == durable &&
              source->calls == calls && source->writes == writes && source->flushes == flushes,
          "copy-forward changed original source");
}
std::size_t copy_refusals(const std::shared_ptr<Ram>& source, const Bytes& durable,
                         const FixedCarrierBinding& accepted) {
  const auto calls = source->calls, writes = source->writes, flushes = source->flushes;
  const auto id = copied_identity(accepted, 0);
  std::size_t refused = 0;
  auto empty_refusal = [&](FixedCarrierBinding binding, StoreIdentity target_id) {
    auto target = cold_backing({});
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(source, target, name, binding,
                                                     target_id, limits, encoding);
    }, "copy-forward invalid authority admitted");
    require(target->extent() == 0 && target->writes == 0 && target->calls == 0,
            "copy-forward invalid authority touched target");
    ++refused;
  };
  // Source and target must not alias, even by a common ownership control
  // block. No caller assertion can turn an admitted alias into a new image.
  rejects<std::invalid_argument>([&] {
    (void)FixedFileCarrier::copy_retired_degraded(source, source, name, accepted, id, limits, encoding);
  }, "copy-forward same source/target admitted");
  ++refused;
  struct Coupled { Ram old; Ram next; };
  auto coupled = std::make_shared<Coupled>();
  std::shared_ptr<Ram> alias(coupled, &coupled->old), target_alias(coupled, &coupled->next);
  alias->live = durable; alias->stable = durable;
  alias->failure_unit = target_alias->failure_unit = 4096;
  rejects<std::invalid_argument>([&] {
    (void)FixedFileCarrier::copy_retired_degraded(alias, target_alias, name, accepted, id, limits, encoding);
  }, "copy-forward common control block admitted");
  require(alias->live == durable && alias->durable_bytes() == durable && alias->calls == 0 &&
              target_alias->extent() == 0 && target_alias->calls == 0,
          "copy-forward alias touched either role");
  ++refused;
  empty_refusal(accepted, accepted.image);
  empty_refusal(accepted, StoreIdentity{});
  auto exhausted = accepted;
  exhausted.generation = (std::numeric_limits<std::uint64_t>::max)() - 1;
  empty_refusal(exhausted, id);
  {
    auto target = cold_backing(Bytes(1, std::byte{0x55}));
    const auto before = target->durable_bytes();
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(source, target, name, accepted, id, limits, encoding);
    }, "copy-forward nonempty target admitted");
    require(target->live == before && target->durable_bytes() == before && target->calls == 0,
            "copy-forward modified nonempty target");
    ++refused;
  }
  {
    auto target = cold_backing({});
    target->failure_unit = 0;
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(source, target, name, accepted, id, limits, encoding);
    }, "copy-forward invalid target contract admitted");
    require(target->extent() == 0 && target->calls == 0, "invalid target contract touched");
    ++refused;
  }
  for (unsigned defect = 0; defect < 6; ++defect) {
    auto binding = accepted;
    if (defect == 0) ++binding.generation;
    if (defect == 1) binding.image[0] ^= std::byte{1};
    if (defect == 2) ++binding.sequence;
    if (defect == 3) ++binding.inode;
    if (defect == 4) binding.trailer[0] ^= std::byte{1};
    if (defect == 5) binding.data_bytes += 512;
    empty_refusal(binding, id);
  }
  {
    auto target = cold_backing({});
    rejects<NativeFsError>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(source, target, "absent-carrier", accepted, id, limits, encoding);
    }, "copy-forward foreign name admitted");
    require(target->extent() == 0 && target->calls == 0, "foreign name touched target");
    ++refused;
  }
  {
    auto inaccessible = cold_backing(durable), target = cold_backing({});
    // This fixture was created with compact 4096-byte root isolation,
    // independently qualified by the original complete cold oracle.
    inaccessible->unreadable_offsets = {0, 4096};
    rejects<std::runtime_error>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(inaccessible, target, name, accepted, id, limits, encoding);
    }, "copy-forward both root peers unreadable");
    require(inaccessible->live == durable && inaccessible->durable_bytes() == durable &&
                inaccessible->calls == 0 && target->extent() == 0 && target->calls == 0,
            "unreadable source touched either role");
    ++refused;
  }
  {
    auto target = cold_backing({});
    target->capacity = 1;
    rejects<NativeFsError>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(source, target, name, accepted, id, limits, encoding);
    }, "copy-forward target capacity admitted");
    require(target->extent() == 0 && target->calls == 0, "copy-forward capacity rejection wrote target");
    ++refused;
  }
  {
    auto target = cold_backing({});
    target->fail_at = 0;
    target->failure = 1; // One partial lower target write, no retry.
    rejects<NativeFsError>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(source, target, name, accepted, id, limits, encoding);
    }, "copy-forward lower partial write acknowledged");
    require(target->calls == 1 && target->writes == 1 && target->flushes == 0 &&
                target->extent() != 0 && !target->durable_bytes().empty(),
            "copy-forward partial target was retried, erased, or acknowledged");
    ++refused;
  }
  copy_source_unchanged(source, durable, calls, writes, flushes);
  return refused;
}

void copy_degraded_cut(const std::shared_ptr<Ram>& source, const Bytes& durable,
                       const FixedCarrierBinding& accepted, const Bytes& expected,
                       std::size_t ordinal) {
  const auto calls = source->calls, writes = source->writes, flushes = source->flushes;
  auto target = cold_backing({});
  auto binding = accepted;
  binding.image = copied_identity(accepted, ordinal);
  binding.generation += 2;
  auto copy = FixedFileCarrier::copy_retired_degraded(
      source, target, name, accepted, binding.image, limits, encoding);
  require(copy->read(0, FixedFileCarrier::maximum_read_bytes) ==
              Bytes(expected.begin(), expected.begin() + static_cast<std::ptrdiff_t>(data_bytes)) &&
              copy->read(data_bytes, 512) == Bytes(expected.end() - 512, expected.end()),
          "copy-forward complete replacement data/trailer");
  const auto closed = copy->close();
  require(closed.sequence == binding.sequence && closed.generation == binding.generation &&
              closed.inode == binding.inode, "copy-forward exact new candidate close");
  copy.reset();
  cold(target, binding, expected, true);
  // No external selection was performed; only the distinct test target is
  // now intentionally re-admitted to prove a fresh ordinary write.
  auto fresh = FixedFileCarrier::resume_retired_healthy(target, name, binding, limits, encoding);
  auto after = expected;
  const auto update = data(4096, 2331);
  const auto offset = 3ULL * kNativeExtentBytes;
  const auto ack = fresh->write(offset, update);
  require(ack.transferred == update.size() && ack.inode == binding.inode &&
              ack.sequence > binding.sequence && ack.generation > binding.generation,
          "copy-forward new target fresh write receipt");
  copy_into(after, offset, update);
  const auto retired = fresh->close();
  require(retired.sequence == ack.sequence && retired.generation == ack.generation,
          "copy-forward exact fresh write close");
  fresh.reset();
  binding.sequence = retired.sequence;
  binding.generation = retired.generation;
  cold(target, binding, after, true);
  copy_source_unchanged(source, durable, calls, writes, flushes);
}

void interrupted_recovery(bool copy_degraded = false) {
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
  std::size_t copied_count = 0, copy_refused = 0;
  if (copy_degraded) {
    // Healthy source is not degraded recovery authority.
    auto healthy_source = cold_backing(baseline), empty = cold_backing({});
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(
          healthy_source, empty, name, prior, copied_identity(prior, 0), limits, encoding);
    }, "copy-forward healthy source admitted");
    copy_source_unchanged(healthy_source, baseline, 0, 0, 0);
    require(empty->extent() == 0 && empty->calls == 0, "healthy refusal touched target");
    ++copy_refused;
    // Degraded root authority is still not authority to reconcile an
    // unrelated persisted pending native lifetime. Observe the surviving
    // exact root/sequence first, then require a pre-write refusal.
    auto degraded_pending = cold_backing(pending_bytes);
    degraded_pending->unreadable_offsets[0] = 0;
    auto exact_pending = pending;
    {
      auto objects = PagedObjectStoreSnapshot::open(degraded_pending, limits);
      objects.verify_all();
      require(objects.info().mirrored_payloads && objects.info().degraded_roots,
              "copy-forward pending degraded setup");
      auto snapshot = NativeFilesystemSnapshot::open(std::move(objects));
      snapshot.verify_all();
      require(snapshot.identity() == pending.image && snapshot.sequence() == pending.sequence &&
                  snapshot.needs_session_recovery(), "copy-forward exact pending setup");
      exact_pending.generation = snapshot.storage_info().generation;
    }
    auto target = cold_backing({});
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(
          degraded_pending, target, name, exact_pending, copied_identity(exact_pending, 0), limits, encoding);
    }, "copy-forward unresolved degraded lifetime admitted");
    copy_source_unchanged(degraded_pending, pending_bytes, 0, 0, 0);
    require(target->extent() == 0 && target->calls == 0, "pending degraded refusal touched target");
    ++copy_refused;
  }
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
        if (copy_degraded) {
          if (copied_count == 0) copy_refused += copy_refusals(reopened, durable, observed.binding);
          copy_degraded_cut(reopened, durable, observed.binding,
                            observed.next ? new_bytes : old_bytes, ++copied_count);
        }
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
  if (copy_degraded) {
    require(copied_count == held_count && copy_refused == 19, "copy-forward complete degraded census");
    std::cout << "FLITZ_FS_FIXED_CARRIER_COPY_R1 copied=" << copied_count
              << " independent_cold=" << 2 * copied_count << " fresh_writes=" << copied_count
              << " authority_refusals=" << copy_refused
              << " source_unchanged=YES explicit_target=YES auto_switch=NO physical=NO\n";
  }
}

// Repeated acknowledged writes grow the append-only healthy source. Compact
// only after the actual carrier context and writer are retired. Compare
// complete bytes and independent exact checkpoint before a fresh target write.
void healthy_compaction() {
  auto original = prepare();
  auto expected = initial_bytes();
  auto accepted = original.binding;
  const auto ram = original.ram;
  std::uint64_t first_extent = 0;
  constexpr std::size_t repetitions = 12;
  {
    FixedFileCarrier carrier(std::move(original.session), name, accepted);
    for (std::size_t i = 0; i < repetitions; ++i) {
      const auto offset = static_cast<std::uint64_t>(kNativeExtentBytes) + 4096;
      const auto patch = data(4096, static_cast<std::uint32_t>(2410 + i));
      const auto ack = carrier.write(offset, patch);
      require(ack.inode == accepted.inode && ack.transferred == patch.size() &&
                  ack.sequence > accepted.sequence && ack.generation > accepted.generation,
              "healthy compaction acknowledged source write");
      copy_into(expected, offset, patch);
      accepted.sequence = ack.sequence;
      accepted.generation = ack.generation;
      if (i == 0) first_extent = ram->extent();
    }
    const auto retired = carrier.close();
    require(retired.sequence == accepted.sequence && retired.generation == accepted.generation &&
                !carrier.fenced(), "healthy compaction exact source retirement");
  }
  const auto durable = ram->durable_bytes();
  require(ram->extent() == durable.size() && durable.size() > first_extent,
          "healthy compaction source historical growth");
  cold(ram, accepted, expected, true);
  auto source = cold_backing(durable);
  const auto calls = source->calls, writes = source->writes, flushes = source->flushes;
  const auto target_id = copied_identity(accepted, 384);
  std::size_t refused = 0;
  auto refuse = [&](FixedCarrierBinding binding, StoreIdentity identity) {
    auto target = cold_backing({});
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::compact_retired_healthy(source, target, name, binding,
                                                     identity, limits, encoding);
    }, "healthy compaction invalid authority admitted");
    require(target->extent() == 0 && target->calls == 0, "healthy compaction refusal touched target");
    ++refused;
  };
  refuse(accepted, accepted.image);
  refuse(accepted, StoreIdentity{});
  auto exhausted = accepted;
  exhausted.generation = (std::numeric_limits<std::uint64_t>::max)() - 1;
  refuse(exhausted, target_id);
  for (unsigned defect = 0; defect < 6; ++defect) {
    auto binding = accepted;
    if (defect == 0) ++binding.generation;
    if (defect == 1) binding.image[0] ^= std::byte{1};
    if (defect == 2) ++binding.sequence;
    if (defect == 3) ++binding.inode;
    if (defect == 4) binding.trailer[0] ^= std::byte{1};
    if (defect == 5) binding.data_bytes += 512;
    refuse(binding, target_id);
  }
  rejects<std::invalid_argument>([&] {
    (void)FixedFileCarrier::compact_retired_healthy(source, source, name, accepted,
                                                   target_id, limits, encoding);
  }, "healthy compaction source/target alias admitted");
  ++refused;
  {
    auto target = cold_backing(Bytes(1, std::byte{0x55}));
    const auto retained = target->durable_bytes();
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::compact_retired_healthy(source, target, name, accepted,
                                                     target_id, limits, encoding);
    }, "healthy compaction nonempty target");
    require(target->calls == 0 && target->live == retained && target->durable_bytes() == retained,
            "healthy compaction nonempty target modified");
    ++refused;
  }
  {
    auto target = cold_backing({});
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::copy_retired_degraded(source, target, name, accepted,
                                                   target_id, limits, encoding);
    }, "degraded copy accepted healthy source");
    require(target->calls == 0 && target->extent() == 0, "degraded copy touched wrong target");
    ++refused;
  }
  {
    auto degraded = cold_backing(durable), target = cold_backing({});
    // Keep the accepted newest root accessible; only its exact peer is
    // unreadable. This is a genuine modeled same-generation degraded source.
    degraded->unreadable_offsets[0] = accepted.generation % 2 == 0 ? 4096 : 0;
    {
      auto snapshot = PagedObjectStoreSnapshot::open(degraded, limits);
      snapshot.verify_all();
      const auto info = snapshot.info();
      require(info.mirrored_payloads && info.generation == accepted.generation && info.degraded_roots,
              "healthy compaction degraded refusal fixture");
    }
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::compact_retired_healthy(degraded, target, name, accepted,
                                                     target_id, limits, encoding);
    }, "healthy compaction accepted degraded source");
    require(degraded->calls == 0 && degraded->durable_bytes() == durable &&
                target->calls == 0 && target->extent() == 0,
            "healthy compaction mutated wrong-health source or target");
    ++refused;
  }
  {
    auto target = cold_backing({});
    target->capacity = 1;
    rejects<NativeFsError>([&] {
      (void)FixedFileCarrier::compact_retired_healthy(source, target, name, accepted,
                                                     target_id, limits, encoding);
    }, "healthy compaction target capacity");
    require(target->calls == 0 && target->extent() == 0, "healthy compaction exhausted target modified");
    ++refused;
  }
  {
    auto target = cold_backing({});
    target->fail_at = 0;
    target->failure = 1;
    rejects<NativeFsError>([&] {
      (void)FixedFileCarrier::compact_retired_healthy(source, target, name, accepted,
                                                     target_id, limits, encoding);
    }, "healthy compaction partial target acknowledged");
    require(target->calls == 1 && target->writes == 1 && target->flushes == 0 &&
                target->extent() != 0 && !target->durable_bytes().empty(),
            "healthy compaction partial target erased or retried");
    ++refused;
  }
  copy_source_unchanged(source, durable, calls, writes, flushes);

  auto target = cold_backing({});
  auto binding = accepted;
  binding.image = target_id;
  binding.generation += 2;
  auto compacted = FixedFileCarrier::compact_retired_healthy(
      source, target, name, accepted, binding.image, limits, encoding);
  require(compacted->read(0, FixedFileCarrier::maximum_read_bytes) ==
              Bytes(expected.begin(), expected.begin() + static_cast<std::ptrdiff_t>(data_bytes)) &&
              compacted->read(data_bytes, 512) == Bytes(expected.end() - 512, expected.end()),
          "healthy compaction complete target data and trailer");
  const auto closed = compacted->close();
  require(closed.sequence == binding.sequence && closed.generation == binding.generation &&
              closed.inode == binding.inode, "healthy compaction exact target retirement");
  compacted.reset();
  const auto compacted_extent = target->extent();
  require(compacted_extent == target->durable_bytes().size() && compacted_extent < durable.size(),
          "healthy compaction failed to reduce modeled historical backing");
  cold(target, binding, expected, true);
  copy_source_unchanged(source, durable, calls, writes, flushes);
  cold(source, accepted, expected, true);

  auto updated = expected;
  auto fresh = FixedFileCarrier::resume_retired_healthy(target, name, binding, limits, encoding);
  const auto update = data(8193, 2440);
  const auto offset = 3ULL * kNativeExtentBytes - 4096;
  const auto ack = fresh->write(offset, update);
  require(ack.transferred == update.size() && ack.inode == binding.inode &&
              ack.sequence > binding.sequence && ack.generation > binding.generation,
          "healthy compaction fresh target write");
  copy_into(updated, offset, update);
  const auto retired = fresh->close();
  require(retired.sequence == ack.sequence && retired.generation == ack.generation,
          "healthy compaction exact fresh target close");
  fresh.reset();
  binding.sequence = retired.sequence;
  binding.generation = retired.generation;
  cold(target, binding, updated, true);
  copy_source_unchanged(source, durable, calls, writes, flushes);
  require(refused == 15, "healthy compaction refusal census");
  std::cout << "FLITZ_FS_FIXED_CARRIER_HEALTHY_COMPACTION_R1 writes=" << repetitions
            << " source_extent=" << durable.size() << " compacted_extent=" << compacted_extent
            << " authority_refusals=" << refused
            << " cold=4 fresh_writes=1 source_unchanged=YES explicit_target=YES auto_switch=NO physical=NO\n";
}

// Read-only synthetic source model. A failed read or an externally changed
// continuity revision is observed without ever granting a writer to this seed.
class ProvisionSeed final : public StoreByteIo {
 public:
  explicit ProvisionSeed(Bytes body) : body_(std::move(body)) {}
  const Bytes& bytes() const noexcept { return body_; }
  std::uint64_t extent() const override { return body_.size(); }
  std::uint64_t content_revision() const override { return revision; }
  StoreIoContract contract() const noexcept override { return {}; }
  void read_exact(std::uint64_t at, std::span<std::byte> out) const override {
    ++reads;
    if (reads == refuse_read || out.size() > FixedFileCarrier::seed_piece_bytes ||
        at > body_.size() || out.size() > body_.size() - at) {
      throw std::runtime_error("controlled seed read refusal");
    }
    std::ranges::copy(std::span<const std::byte>(body_).subspan(
        static_cast<std::size_t>(at), out.size()), out.begin());
    if (reads == drift_read) ++revision;
  }
  void write_exact(std::uint64_t, std::span<const std::byte>) override {
    ++mutation_attempts;
    throw std::logic_error("seed is read only");
  }
  void flush() override {
    ++mutation_attempts;
    throw std::logic_error("seed is read only");
  }
  void admit_write(std::uint64_t) override {
    ++mutation_attempts;
    throw std::logic_error("seed is read only");
  }
  mutable std::uint64_t revision = 17, reads = 0;
  std::uint64_t drift_read = 0, refuse_read = 0;
  std::uint64_t mutation_attempts = 0;
 protected:
  bool allows_writer() const noexcept override { return false; }
 private:
  Bytes body_;
};

void detached_group_optimization() {
  // Eight related, distinct ordinary 64 KiB extents within the single
  // native carrier inode. Guest file names/NTFS, GPU execution and mount
  // operations are deliberately absent. Keep a disjoint random extent and
  // all sparse zeros and the opaque trailer in the independent byte oracle.
  constexpr unsigned related = 8;
  constexpr std::size_t outlier_index = 31;
  constexpr std::size_t extent = kNativeExtentBytes;
  auto source = cold_backing({});
  auto expected = initial_bytes();
  FixedCarrierBinding accepted;
  {
    auto writer = NativeFilesystemWriter::initialize_indexed(
        PagedObjectStoreWriter::create_mirrored(source, identity(), limits,
                                                encoding, PagedStoreBankLayout::compact));
    const auto trailer = synthetic_trailer();
    const std::array<NativeFileMutation, 3> setup{
        file_create(name), file_truncate(name, expected.size()),
        file_write(name, data_bytes, Bytes(trailer.begin(), trailer.end()))};
    writer.apply(setup);
    const auto snapshot = writer.snapshot();
    accepted = {snapshot.identity(), snapshot.stat(name).inode, snapshot.sequence(),
                snapshot.storage_info().generation, data_bytes, trailer};
    FixedFileCarrier carrier(NativeFileSession::create(std::move(writer)), name, accepted);
    const auto base = data(extent, 714);
    for (unsigned index = 0; index < related; ++index) {
      auto bytes = base;
      if (index) {
        bytes[index * 719U % extent] ^= std::byte{41};
        bytes[(index * 1409U + 170U) % extent] ^= std::byte{77};
      }
      const auto offset = std::uint64_t{index} * extent;
      const auto written = carrier.write(offset, bytes);
      require(written.transferred == bytes.size(), "detached group related write");
      copy_into(expected, offset, bytes);
    }
    const auto unrelated = data(extent, 90317);
    const auto written = carrier.write(outlier_index * extent, unrelated);
    require(written.transferred == unrelated.size(), "detached group outlier write");
    copy_into(expected, outlier_index * extent, unrelated);
    const auto retired = carrier.close();
    require(!carrier.fenced(), "detached group source retirement");
    accepted.sequence = retired.sequence;
    accepted.generation = retired.generation;
  }
  const auto original = source->durable_bytes();
  const auto source_calls = source->calls, source_writes = source->writes,
             source_flushes = source->flushes;
  const auto source_digest = record_digest(original);

  // Exact independent object-id census from the real selected indexed
  // namespace; an all-byte content comparison alone would not prove
  // distinct live records or that the grouped extents share one inode.
  struct Census {
    std::array<std::uint64_t, related> objects{};
    std::size_t grouped = 0;
    std::uint64_t outlier = 0, trailer = 0;
  };
  const auto observe = [&](const std::shared_ptr<Ram>& backing, const FixedCarrierBinding& binding,
                           const Bytes& bytes) {
    auto independent = cold_backing(backing->durable_bytes());
    auto objects = PagedObjectStoreSnapshot::open(independent, limits);
    objects.verify_all();
    const auto replicas = objects.info();
    require(replicas.mirrored_payloads && !replicas.degraded_roots &&
                !replicas.degraded_metadata && !replicas.degraded_payloads &&
                replicas.generation == binding.generation,
            "detached group independent mirror");
    Census result;
    {
      const IndexedVolumeView view(objects, objects.read(1));
      require(view.resolve(name).inode == binding.inode, "detached group one inode");
      // content_at is the exact metadata-only coordinate lookup. Grouped
      // state is set by the maintained materializer, not by that lookup.
      // Independently join both observations before using the grouped bit;
      // a nonrepresentative sample may omit payload (the full file is
      // independently decoded and compared below).
      const auto materialized = [&](std::uint64_t index) {
        const auto token = view.content_at({binding.inode, index});
        const auto sample = view.sample_content({binding.inode, index}, IndexedContentLookup::exact, {});
        require(token && sample && token->extent.inode == binding.inode &&
                    token->extent.extent_index == index && token->object &&
                    sample->token.extent.inode == binding.inode &&
                    sample->token.extent.extent_index == index &&
                    sample->token.object == token->object &&
                    sample->token.revision == token->revision,
                "detached group exact materialized indexed extent");
        return sample->token;
      };
      for (std::size_t index = 0; index < related; ++index) {
        const auto token = materialized(index);
        result.objects[index] = token.object;
        result.grouped += token.grouped;
      }
      const auto outlier = materialized(outlier_index);
      const auto trailer = materialized(data_bytes / extent);
      require(outlier.object && trailer.object && !outlier.grouped && !trailer.grouped,
              "detached group unrelated extents not selected");
      result.outlier = outlier.object;
      result.trailer = trailer.object;
      auto unique = result.objects;
      std::ranges::sort(unique);
      require(std::ranges::adjacent_find(unique) == unique.end() &&
                  std::ranges::find(unique, result.outlier) == unique.end() &&
                  std::ranges::find(unique, result.trailer) == unique.end() &&
                  result.outlier != result.trailer,
              "detached group distinct same-inode object ids");
    }
    auto snapshot = NativeFilesystemSnapshot::open(std::move(objects));
    snapshot.verify_all();
    const auto file = snapshot.stat(name);
    const auto rows = snapshot.list();
    auto restored = snapshot.read(name, 0, FixedFileCarrier::maximum_read_bytes);
    const auto footer = snapshot.read(name, data_bytes, 512);
    restored.insert(restored.end(), footer.begin(), footer.end());
    require(snapshot.identity() == binding.image && snapshot.sequence() == binding.sequence &&
                file.inode == binding.inode && file.logical_bytes == bytes.size() &&
                rows.size() == 1 && rows.front().inode == binding.inode &&
                !snapshot.needs_session_recovery() && restored == bytes &&
                std::ranges::equal(footer, binding.trailer),
            "detached group independent complete byte/namespace parity");
    return result;
  };
  const auto prior = observe(source, accepted, expected);
  require(prior.grouped == 0, "detached group prior encoding");
  const auto workspace_id = copied_identity(accepted, 380);
  const auto candidate_id = copied_identity(accepted, 381);

  struct Clock {
    std::uint64_t sequence = 0, now = 1000;
    bool stop = false;
    static bool next(void* context, NativeMaintenanceObservation& observation, std::uint64_t& now_ms) {
      auto& self = *static_cast<Clock*>(context);
      if (self.stop) return false;
      observation.sequence = ++self.sequence;
      observation.captured_ms = self.now += 1000;
      observation.physical_total = 16ULL << 30;
      observation.physical_available = 12ULL << 30;
      observation.commit_limit = 32ULL << 30;
      observation.commit_available = 24ULL << 30;
      observation.cpu_total_ticks = 1000;
      observation.cpu_window_ms = 1000;
      observation.valid = true;
      now_ms = self.now;
      return true;
    }
  };
  Clock clock;
  FixedCarrierGroupOpportunity opportunities{&clock, &Clock::next};
  const auto unchanged = [&] {
    copy_source_unchanged(source, original, source_calls, source_writes, source_flushes);
  };
  std::size_t refused = 0;
  const auto refuse_authority = [&](FixedCarrierBinding binding, StoreIdentity work_id,
                                    StoreIdentity final_id, FixedCarrierGroupOpportunity offer,
                                    std::string_view reason) {
    auto workspace = cold_backing({}), candidate = cold_backing({});
    bool rejected = false;
    try {
      (void)FixedFileCarrier::group_retired_healthy(source, workspace, candidate, binding,
                                                    work_id, final_id, limits, encoding, offer);
    } catch (const std::exception& error) {
      rejected = error.what() == reason;
    }
    require(rejected, "detached group invalid authority admitted or wrong reason");
    require(!workspace->extent() && !candidate->extent() &&
                !workspace->calls && !candidate->calls,
            "detached group early refusal touched targets");
    unchanged();
    ++refused;
  };
  constexpr auto admission = "fixed carrier detached group admission";
  refuse_authority(accepted, accepted.image, candidate_id, opportunities, admission);
  refuse_authority(accepted, workspace_id, workspace_id, opportunities, admission);
  refuse_authority(accepted, workspace_id, StoreIdentity{}, opportunities, admission);
  refuse_authority(accepted, workspace_id, candidate_id, {}, admission);
  for (unsigned defect = 0; defect < 5; ++defect) {
    auto invalid = accepted;
    if (defect == 0) ++invalid.generation;
    if (defect == 1) ++invalid.sequence;
    if (defect == 2) ++invalid.inode;
    if (defect == 3) invalid.image[0] ^= std::byte{1};
    if (defect == 4) invalid.trailer[0] ^= std::byte{1};
    const std::array reasons{"fixed carrier detached group cold checkpoint",
        "fixed carrier recovery checkpoint", "fixed carrier recovery file",
        "fixed carrier recovery checkpoint", "fixed carrier recovery trailer"};
    refuse_authority(invalid, workspace_id, candidate_id, opportunities, reasons[defect]);
  }
  {
    auto empty = cold_backing({});
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::group_retired_healthy(source, empty, empty, accepted, workspace_id,
                                                    candidate_id, limits, encoding, opportunities);
    }, "detached group target alias");
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::group_retired_healthy(source, source, empty, accepted, workspace_id,
                                                    candidate_id, limits, encoding, opportunities);
    }, "detached group original alias");
    auto owner = cold_backing({});
    const auto alias = std::shared_ptr<StoreByteIo>(source, owner.get());
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::group_retired_healthy(source, alias, empty, accepted, workspace_id,
                                                    candidate_id, limits, encoding, opportunities);
    }, "detached group shared owner alias");
    require(!empty->calls && !owner->calls, "detached group alias wrote storage");
    refused += 3;
  }
  {
    auto workspace = cold_backing({}), candidate = cold_backing(Bytes(1, std::byte{0x55}));
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::group_retired_healthy(source, workspace, candidate, accepted,
                                                    workspace_id, candidate_id, limits, encoding, opportunities);
    }, "detached group existing candidate");
    require(!workspace->calls && !candidate->calls && candidate->durable_bytes() ==
                Bytes(1, std::byte{0x55}), "detached group nonempty target changed");
    ++refused;
  }
  {
    auto workspace = cold_backing({}), candidate = cold_backing({});
    candidate->capacity = 1;
    rejects<std::runtime_error>([&] {
      (void)FixedFileCarrier::group_retired_healthy(source, workspace, candidate, accepted,
                                                    workspace_id, candidate_id, limits, encoding, opportunities);
    }, "detached group candidate capacity");
    require(!workspace->calls && !candidate->calls && !workspace->extent() && !candidate->extent(),
            "detached group capacity refusal changed targets");
    ++refused;
  }
  {
    auto workspace = cold_backing({}), candidate = cold_backing({});
    candidate->failure_unit = 65536;
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::group_retired_healthy(source, workspace, candidate, accepted,
                                                    workspace_id, candidate_id, limits, encoding, opportunities);
    }, "detached group mixed geometry");
    require(!workspace->calls && !candidate->calls, "detached group mixed geometry wrote storage");
    ++refused;
  }
  {
    // Existing ordinary standalone session admission remains unchanged.
    auto other = prepare();
    bool rejected = false;
    try {
      NativeGroupMaintenance invalid(other.session);
    } catch (const NativeSessionError& error) {
      rejected = error.code() == NativeSessionErrorCode::invalid_options;
    }
    require(rejected, "detached group ordinary standalone session admission");
    ++refused;
  }
  {
    // A native neighbor file is not part of this singleton route. Reject
    // it before any foreign-file grouping or candidate mutation.
    auto other = prepare();
    const auto other_ram = other.ram;
    auto other_binding = other.binding;
    {
      FixedFileCarrier carrier(std::move(other.session), name, other_binding);
      const auto retired = carrier.close();
      other_binding.sequence = retired.sequence;
      other_binding.generation = retired.generation;
    }
    const auto bytes = other_ram->durable_bytes();
    const auto calls = other_ram->calls, writes = other_ram->writes, flushes = other_ram->flushes;
    auto workspace = cold_backing({}), candidate = cold_backing({});
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::group_retired_healthy(other_ram, workspace, candidate,
                                                    other_binding, workspace_id, candidate_id,
                                                    limits, encoding, opportunities);
    }, "detached group non-singleton admission");
    copy_source_unchanged(other_ram, bytes, calls, writes, flushes);
    require(!workspace->calls && !candidate->calls, "detached group non-singleton wrote targets");
    ++refused;
  }

  std::size_t holds = 0;
  {
    // Refusal after the first actual compact copy retains the workspace,
    // never starts a second target or mutates the original.
    auto workspace = cold_backing({}), candidate = cold_backing({});
    Clock stopped;
    stopped.stop = true;
    rejects<std::runtime_error>([&] {
      (void)FixedFileCarrier::group_retired_healthy(source, workspace, candidate, accepted,
                                                    workspace_id, candidate_id, limits, encoding,
                                                    {&stopped, &Clock::next});
    }, "detached group withheld opportunity succeeded");
    require(workspace->extent() && workspace->durable_matches_live() &&
                !candidate->extent() && !candidate->calls,
            "detached group held workspace/candidate");
    auto baseline = accepted;
    baseline.image = workspace_id;
    baseline.generation += 2;
    require(observe(workspace, baseline, expected).grouped == 0,
            "detached group refused workspace exact ordinary copy");
    ++holds;
  }
  {
    auto workspace = cold_backing({}), candidate = cold_backing({});
    workspace->fail_at = 0;
    workspace->failure = 1;
    rejects<NativeFsError>([&] {
      (void)FixedFileCarrier::group_retired_healthy(source, workspace, candidate, accepted,
                                                    workspace_id, candidate_id, limits, encoding, opportunities);
    }, "detached group lower first target fault acknowledged");
    require(workspace->calls == 1 && workspace->writes == 1 && !workspace->flushes &&
                workspace->extent() && !workspace->durable_bytes().empty() &&
                !candidate->calls && !candidate->extent(),
            "detached group partial target was retried or advanced");
    ++holds;
  }
  unchanged();

  auto workspace = cold_backing({}), candidate = cold_backing({});
  const auto result = FixedFileCarrier::group_retired_healthy(
      source, workspace, candidate, accepted, workspace_id, candidate_id,
      limits, encoding, opportunities);
  require(result.accepted.image == candidate_id && result.accepted.inode == accepted.inode &&
              result.source_extent == original.size() && result.source_backing_digest == source_digest &&
              result.logical_digest == record_digest(expected) && result.baseline_extent &&
              result.staged_extent == workspace->extent() &&
              result.compacted_extent == candidate->extent() &&
              result.compacted_extent < result.baseline_extent &&
              result.published_groups && result.minimum_compacted_bytes_saved &&
              result.grouped_members >= 2 && result.grouped_bases &&
              workspace->durable_matches_live() && candidate->durable_matches_live(),
          "detached group exact complete copy win");
  const auto after = observe(candidate, result.accepted, expected);
  require(after.objects == prior.objects && after.outlier == prior.outlier &&
              after.trailer == prior.trailer && after.grouped == result.grouped_members,
          "detached group exact same-inode ownership");
  unchanged();

  {
    auto empty_workspace = cold_backing({}), empty_candidate = cold_backing({});
    const auto before = candidate->durable_bytes();
    const auto calls = candidate->calls, writes = candidate->writes, flushes = candidate->flushes;
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::group_retired_healthy(candidate, empty_workspace, empty_candidate,
          result.accepted, copied_identity(accepted, 382), copied_identity(accepted, 383),
          limits, encoding, opportunities);
    }, "detached group already-grouped source");
    copy_source_unchanged(candidate, before, calls, writes, flushes);
    require(!empty_workspace->calls && !empty_candidate->calls,
            "detached group prior-grouped target mutation");
    ++refused;
  }
  {
    auto resumed = FixedFileCarrier::resume_retired_healthy(
        candidate, name, result.accepted, limits, encoding);
    const auto replacement = data(4096, 90318);
    const auto offset = outlier_index * extent + 512;
    const auto written = resumed->write(offset, replacement);
    require(written.transferred == replacement.size(), "detached group fresh target write");
    copy_into(expected, offset, replacement);
    const auto retired = resumed->close();
    auto binding = result.accepted;
    binding.sequence = retired.sequence;
    binding.generation = retired.generation;
    (void)observe(candidate, binding, expected);
  }
  unchanged();
  std::cout << "FLITZ_FS_FIXED_CARRIER_DETACHED_GROUP_R1 inode_count=1 related=" << related
            << " grouped=" << result.grouped_members << " bases=" << result.grouped_bases
            << " source_extent=" << result.source_extent << " baseline=" << result.baseline_extent
            << " workspace=" << result.staged_extent << " compacted=" << result.compacted_extent
            << " groups=" << result.published_groups
            << " minimum_saved=" << result.minimum_compacted_bytes_saved
            << " authority_refusals=" << refused << " held=" << holds
            << " positive_cold=3 held_cold=1 fresh_writes=1 source_unchanged=YES full_metadata=YES"
               " same_inode=YES auto_switch=NO source_deleted=NO native=NO physical=NO\n";
}

void provision_seed() {
  // 4 MiB plus one sector tests a partial final data piece; the opaque
  // trailer is separate. Authored sparse zeros and mixed incompressible
  // data cross two exact piece boundaries. No VHD grammar or real disk.
  constexpr auto seed_data = data_bytes + 512;
  constexpr auto total = seed_data + FixedFileCarrier::trailer_bytes;
  constexpr auto piece = FixedFileCarrier::seed_piece_bytes;
  constexpr std::uint64_t reads_per_pass = 6;
  Bytes original(static_cast<std::size_t>(total));
  const auto pattern = data(65539, 2481);
  copy_into(original, piece - 11, pattern);
  copy_into(original, 3ULL * piece + 4093, data(32773, 2482));
  copy_into(original, seed_data - 512, data(512, 2483));
  const auto trailer = synthetic_trailer();
  copy_into(original, seed_data, trailer);
  const auto source_id = identity();
  auto target_id = source_id;
  target_id[1] = std::byte{148};
  const auto expected = FixedCarrierSeedBinding{
      source_id, 17, seed_data, trailer, record_digest(original)};
  const auto blank = [&] {
    auto backing = std::make_shared<Ram>(Ram::FlushMode::written_ranges);
    backing->failure_unit = 4096;
    backing->capacity = limits.maximum_physical_bytes;
    return backing;
  };
  const auto seed = [&] { return std::make_shared<ProvisionSeed>(original); };
  std::size_t admitted_refusals = 0, partial_holds = 0;
  const auto reject_early = [&](FixedCarrierSeedBinding pin, StoreIdentity id,
                                PagedStoreLimits cap = limits) {
    auto input = seed();
    auto target = blank();
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::provision_verified_seed(input, target, pin, id, cap, encoding);
    }, "wrong seed authority admitted");
    require(target->extent() == 0 && target->calls == 0 && input->bytes() == original &&
                input->mutation_attempts == 0 && input->revision == expected.revision,
            "early seed refusal modified storage");
    ++admitted_refusals;
  };
  {
    auto input = seed();
    auto target = blank();
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::provision_verified_seed({}, target, expected, target_id, limits, encoding);
    }, "missing seed admitted");
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::provision_verified_seed(input, {}, expected, target_id, limits, encoding);
    }, "missing target admitted");
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::provision_verified_seed(input, input, expected, target_id, limits, encoding);
    }, "same seed/target admitted");
    auto alias = std::shared_ptr<StoreByteIo>(input, target.get());
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::provision_verified_seed(input, alias, expected, target_id, limits, encoding);
    }, "shared seed/target owner admitted");
    require(target->extent() == 0 && target->calls == 0 && input->reads == 0 &&
                input->mutation_attempts == 0 && input->bytes() == original,
            "missing/alias seed refusal touched storage");
    admitted_refusals += 4;
  }
  reject_early(expected, {});
  reject_early(expected, source_id);
  auto wrong = expected;
  wrong.source = {};
  reject_early(wrong, target_id);
  wrong = expected;
  wrong.revision = 0;
  reject_early(wrong, target_id);
  wrong = expected;
  ++wrong.revision;
  reject_early(wrong, target_id);
  wrong = expected;
  wrong.data_bytes = data_bytes - 512;
  reject_early(wrong, target_id);
  wrong = expected;
  ++wrong.data_bytes;
  reject_early(wrong, target_id);
  wrong = expected;
  wrong.data_bytes += 512;
  reject_early(wrong, target_id);
  wrong = expected;
  wrong.trailer.fill(std::byte{});
  reject_early(wrong, target_id);
  wrong = expected;
  wrong.trailer[0] ^= std::byte{1};
  reject_early(wrong, target_id);
  wrong = expected;
  wrong.digest[0] ^= std::byte{1};
  reject_early(wrong, target_id);
  reject_early(expected, target_id, PagedStoreLimits{2 * total - 1});
  {
    auto input = seed();
    auto target = blank();
    target->live.resize(1);
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::provision_verified_seed(input, target, expected, target_id, limits, encoding);
    }, "nonempty seed target admitted");
    require(target->extent() == 1 && target->calls == 0 && input->reads == 0,
            "nonempty target refusal touched storage");
    ++admitted_refusals;
    target = blank();
    target->failure_unit = 0;
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::provision_verified_seed(input, target, expected, target_id, limits, encoding);
    }, "unknown target contract admitted");
    require(target->extent() == 0 && target->calls == 0 && input->reads == 0,
            "unqualified target refusal touched storage");
    ++admitted_refusals;
    target = blank();
    target->capacity = 1;
    rejects<std::runtime_error>([&] {
      (void)FixedFileCarrier::provision_verified_seed(input, target, expected, target_id, limits, encoding);
    }, "target full reservation refusal");
    require(target->extent() == 0 && target->calls == 0 && input->reads == reads_per_pass &&
                input->mutation_attempts == 0 && input->bytes() == original,
            "reservation refusal changed source or target");
    ++admitted_refusals;
  }
  {
    auto input = seed();
    auto target = blank();
    input->refuse_read = 1;
    rejects<std::runtime_error>([&] {
      (void)FixedFileCarrier::provision_verified_seed(input, target, expected, target_id, limits, encoding);
    }, "early source read refusal");
    require(target->extent() == 0 && target->calls == 0 && input->reads == 1 &&
                input->mutation_attempts == 0 && input->bytes() == original,
            "source read refusal mutated target");
    ++admitted_refusals;
    input = seed();
    input->drift_read = reads_per_pass;
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::provision_verified_seed(input, target, expected, target_id, limits, encoding);
    }, "early source continuity refusal");
    require(target->extent() == 0 && target->calls == 0 && input->reads == reads_per_pass &&
                input->revision == expected.revision + 1 && input->mutation_attempts == 0 &&
                input->bytes() == original, "source revision refusal mutated target");
    ++admitted_refusals;
  }

  auto input = seed();
  auto target = blank();
  auto provisioned = FixedFileCarrier::provision_verified_seed(
      input, target, expected, target_id, limits, encoding);
  const auto successful_calls = target->calls;
  const auto successful_flushes = target->flushes;
  auto accepted = provisioned.accepted;
  require(provisioned.source == source_id && provisioned.source_revision == expected.revision &&
              provisioned.seed_digest == expected.digest && accepted.image == target_id &&
              accepted.data_bytes == seed_data && accepted.trailer == trailer &&
              input->reads == 3 * reads_per_pass && input->mutation_attempts == 0 &&
              input->bytes() == original && input->revision == expected.revision &&
              target->durable_matches_live() && successful_flushes > 0,
          "complete independently pinned seed provision");
  const auto verify_cold = [&](const FixedCarrierBinding& binding, const Bytes& bytes) {
    auto objects = PagedObjectStoreSnapshot::open(image(target->durable_bytes(), 4096), limits);
    objects.verify_all();
    const auto mirror = objects.info();
    require(mirror.mirrored_payloads && !mirror.degraded_roots && !mirror.degraded_metadata &&
                !mirror.degraded_payloads && mirror.generation == binding.generation,
            "seed independent durable target mirror");
    auto cold = NativeFilesystemSnapshot::open(std::move(objects));
    cold.verify_all();
    const auto children = cold.list();
    require(cold.identity() == binding.image && cold.sequence() == binding.sequence &&
                !cold.needs_session_recovery() && children.size() == 1 &&
                children.front().inode == binding.inode && children.front().path == name &&
                children.front().logical_bytes == bytes.size() && !children.front().directory,
            "seed independent durable target identity");
    for (std::uint64_t at = 0; at < bytes.size();) {
      const auto n = static_cast<std::uint32_t>((std::min)(
          std::uint64_t{piece}, bytes.size() - at));
      require(std::ranges::equal(cold.read(name, at, n),
                  std::span<const std::byte>(bytes).subspan(static_cast<std::size_t>(at), n)),
              "seed independent durable complete bytes");
      at += n;
    }
  };
  verify_cold(accepted, original);

  // The target may be held after any uncertain operation. No acknowledgement,
  // automatic removal, retry, or selection is allowed. All source mutation
  // attempts remain zero; only the injected external revision can advance.
  for (const auto drift : {reads_per_pass + 1, 2 * reads_per_pass + 1}) {
    auto changed = seed();
    auto held = blank();
    changed->drift_read = drift;
    rejects<std::invalid_argument>([&] {
      (void)FixedFileCarrier::provision_verified_seed(changed, held, expected, target_id, limits, encoding);
    }, "source drift after target publication acknowledged");
    require(changed->reads == drift && changed->revision == expected.revision + 1 &&
                changed->bytes() == original && changed->mutation_attempts == 0 &&
                held->extent() != 0 && held->calls > 0,
            "source drift erased candidate or retried");
    ++partial_holds;
  }
  {
    auto held = blank();
    held->fail_at = 0;
    held->failure = 1;
    auto stable = seed();
    rejects<std::exception>([&] {
      (void)FixedFileCarrier::provision_verified_seed(stable, held, expected, target_id, limits, encoding);
    }, "partial target write acknowledged");
    require(held->calls == 1 && held->writes == 1 && held->flushes == 0 &&
                held->extent() != 0 && !held->durable_bytes().empty() &&
                stable->reads == reads_per_pass && stable->mutation_attempts == 0 &&
                stable->bytes() == original, "partial target write retried or erased");
    ++partial_holds;
    held = blank();
    stable = seed();
    held->fail_at = successful_calls - 1;
    rejects<std::exception>([&] {
      (void)FixedFileCarrier::provision_verified_seed(stable, held, expected, target_id, limits, encoding);
    }, "final lower barrier failure acknowledged");
    require(held->calls == successful_calls && held->flushes == successful_flushes &&
                held->extent() != 0 && stable->reads == 2 * reads_per_pass &&
                stable->mutation_attempts == 0 && stable->bytes() == original,
            "final lower barrier failure retried or erased");
    ++partial_holds;
  }

  // This is a separate explicit selection of the accepted new backing by
  // the test owner, not an automatic selection by the provisioning API.
  auto carrier = FixedFileCarrier::resume_retired_healthy(target, name, accepted, limits, encoding);
  const auto update = data(8193, 2484);
  const auto at = 2ULL * piece - 4096;
  const auto written = carrier->write(at, update);
  const auto closed = carrier->close();
  require(written.transferred == update.size() && closed.inode == accepted.inode &&
              closed.sequence == written.sequence && closed.generation == written.generation &&
              closed.sequence > accepted.sequence && closed.generation > accepted.generation,
          "explicit provision target fresh write/close");
  carrier.reset();
  accepted.sequence = closed.sequence;
  accepted.generation = closed.generation;
  auto updated = original;
  copy_into(updated, at, update);
  verify_cold(accepted, updated);
  require(input->bytes() == original && input->mutation_attempts == 0 &&
              input->revision == expected.revision && admitted_refusals == 21 && partial_holds == 4,
          "provision refusal census or seed changed");
  std::cout << "FLITZ_FS_FIXED_CARRIER_SEED_PROVISION_R1 seed_bytes=" << total
            << " source_passes=3 reads_per_pass=" << reads_per_pass
            << " authority_refusals=" << admitted_refusals
            << " partial_holds=" << partial_holds
            << " cold=2 fresh_writes=1 source_unchanged=YES standard_blake3=YES"
               " auto_switch=NO source_deleted=NO native=NO physical=NO\n";
}

void export_seed() {
  // Authored, bounded diagnostics only. A complete flush precedes the
  // next admitted operation. Do not catch or downgrade native fast-fail.
  const auto phase=[](std::string_view name){
    std::cout<<"FLITZ_FS_SEED_EXPORT_PHASE "<<name<<'\n'<<std::flush;
    require(static_cast<bool>(std::cout),"seed export phase stream");
  };
  using Export=FixedFileCarrier::SeedExport;
  using State=FixedCarrierSeedExportState;
  using Failure=FixedCarrierSeedExportFailure;
  constexpr auto seed_data=data_bytes+512;
  constexpr auto total=seed_data+FixedFileCarrier::trailer_bytes;
  constexpr auto piece=FixedFileCarrier::seed_piece_bytes;
  phase("prepare-bytes");
  Bytes original(static_cast<std::size_t>(total));
  copy_into(original,piece-19,data(65541,7112));
  copy_into(original,3ULL*piece+4099,data(32777,7113));
  copy_into(original,seed_data-512,data(512,7114));
  const auto trailer=synthetic_trailer();
  copy_into(original,seed_data,trailer);
  auto seed=std::make_shared<ProvisionSeed>(original);
  auto native=std::make_shared<Ram>(Ram::FlushMode::written_ranges);
  native->failure_unit=4096;native->capacity=limits.maximum_physical_bytes;
  const auto seed_owner=identity();auto image_owner=seed_owner;image_owner[2]=std::byte{91};
  phase("provision-source");
  const auto provision=FixedFileCarrier::provision_verified_seed(seed,native,
      FixedCarrierSeedBinding{seed_owner,17,seed_data,trailer,record_digest(original)},
      image_owner,limits,encoding);
  phase("provision-observe");
  const auto accepted=provision.accepted;
  const auto native_bytes=native->durable_bytes();
  require(!native_bytes.empty()&&native->durable_matches_live()&&seed->bytes()==original&&
      seed->mutation_attempts==0,"seed export prepared accepted source");
  native.reset();
  auto original_owner=seed_owner;original_owner[4]=std::byte{17};
  auto target_owner=seed_owner;target_owner[4]=std::byte{83};
  const auto source_backing=record_digest(data(32,7115));
  const auto target_backing=record_digest(data(32,7116));
  const FixedCarrierSeedExportAuthority authority{original_owner,target_owner,
      source_backing,target_backing,native_bytes.size(),17,total,record_digest(original)};
  const auto source=[&]{return std::make_shared<ProvisionSeed>(native_bytes);};
  const auto blank=[&]{
    auto r=std::make_shared<Ram>(Ram::FlushMode::written_ranges);
    r->failure_unit=4096;r->capacity=total;return r;
  };
  std::size_t admission=0,partial=0,cold_holds=0;
  const auto unmodified=[&](const std::shared_ptr<ProvisionSeed>& input){
    require(input->bytes()==native_bytes&&input->mutation_attempts==0,"export altered source");
  };
  const auto no_retry=[&](Export& attempt,const std::shared_ptr<Ram>& target){
    require(attempt.state()==State::held&&attempt.failure()!=Failure::none&&!attempt.take_verified(),
        "export hold was not sticky");
    const auto calls=target->calls;
    const auto bytes=target->live;
    rejects<std::logic_error>([&]{attempt.stage(target);},"export attempted held successor");
    rejects<std::logic_error>([&]{attempt.verify_cold({},target_owner,target_backing,17,true);},
        "export attempted held cold successor");
    require(target->calls==calls&&target->live==bytes,"export erased or retried held target");
  };
  const auto denied_constructor=[&](FixedCarrierBinding binding,FixedCarrierSeedExportAuthority pin){
    auto input=source();
    rejects<std::invalid_argument>([&]{Export attempt(input,binding,pin,limits);},
        "export invalid authority constructed");
    require(input->reads==0,"export invalid constructor read source");
    unmodified(input);++admission;
  };
  phase("constructor-zero-owner");
  auto bad=authority;bad.source_owner={};
  phase("constructor-zero-owner-value");
  require(std::ranges::all_of(bad.source_owner,[](std::byte value){return value==std::byte{0};}),
      "export authored zero owner");
  phase("constructor-zero-owner-copy");
  {
    auto input=source();
    phase("constructor-zero-owner-source-ready");
    rejects<std::invalid_argument>([&]{
      phase("constructor-zero-owner-enter");
      Export attempt(input,accepted,bad,limits);
      phase("constructor-zero-owner-unexpected-return");
    },"export invalid authority constructed");
    phase("constructor-zero-owner-rejected");
    require(input->reads==0,"export invalid constructor read source");
    phase("constructor-zero-owner-zero-reads");
    unmodified(input);
    phase("constructor-zero-owner-source-exact");
    ++admission;
  }
  phase("constructor-same-owner");
  bad=authority;bad.target_owner=bad.source_owner;denied_constructor(accepted,bad);
  phase("constructor-same-backing");
  bad=authority;bad.target_backing=bad.source_backing;denied_constructor(accepted,bad);
  phase("constructor-zero-revision");
  bad=authority;bad.source_revision=0;denied_constructor(accepted,bad);
  phase("constructor-zero-digest");
  bad=authority;bad.logical_digest={};denied_constructor(accepted,bad);
  phase("constructor-source-capacity");
  bad=authority;bad.source_extent=limits.maximum_physical_bytes+1;denied_constructor(accepted,bad);
  phase("constructor-data-geometry");
  auto wrong=accepted;wrong.data_bytes=data_bytes-512;denied_constructor(wrong,authority);
  {
    auto input=source();auto target=blank();
    phase("missing-source");
    rejects<std::invalid_argument>([&]{Export attempt({},accepted,authority,limits);},
        "export missing source constructed");++admission;
    phase("missing-target");
    Export no_target(input,accepted,authority,limits);
    rejects<std::invalid_argument>([&]{no_target.stage({});},"export missing target");
    no_retry(no_target,target);++admission;
    phase("same-target");
    Export same(input,accepted,authority,limits);
    rejects<std::invalid_argument>([&]{same.stage(input);},"export same target");
    no_retry(same,target);++admission;
    phase("shared-owner");
    Export shared(input,accepted,authority,limits);
    auto alias=std::shared_ptr<StoreByteIo>(input,target.get());
    rejects<std::invalid_argument>([&]{shared.stage(alias);},"export same owner alias");
    no_retry(shared,target);++admission;
    {
      // The active lease is real, but this directed provider exposes no
      // concurrent-read authority. Count every metadata/data observation
      // separately from the required virtual writer-admission predicate.
      class LeaseProbe final:public StoreByteIo {
       public:
        mutable unsigned lease_gates=0,metadata=0,io=0;
        std::uint64_t extent()const override{++metadata;return 0;}
        StoreIoContract contract()const noexcept override{++metadata;return {4096,true};}
        bool backing_degraded()const noexcept override{++metadata;return false;}
        bool concurrent_reads_supported()const noexcept override{++metadata;return false;}
        std::uint64_t content_revision()const override{++metadata;return 0;}
        void verify_backing()const override{++io;throw std::logic_error("lease probe I/O");}
        void read_exact(std::uint64_t,std::span<std::byte>)const override{++io;throw std::logic_error("lease probe I/O");}
        void write_exact(std::uint64_t,std::span<const std::byte>)override{++io;throw std::logic_error("lease probe I/O");}
        void admit_write(std::uint64_t)override{++io;throw std::logic_error("lease probe I/O");}
        void flush()override{++io;throw std::logic_error("lease probe I/O");}
       protected:
        bool allows_writer()const noexcept override{++lease_gates;return true;}
      };
      phase("active-lease-acquire");
      auto active=std::make_shared<LeaseProbe>();
      FixedCarrierSeedExportWriter owned(active);
      require(active->lease_gates==1&&active->metadata==3&&active->io==0,
          "export active writer exact admitted observations");
      phase("active-lease-conflict");
      Export conflict(input,accepted,authority,limits);
      rejects<std::invalid_argument>([&]{conflict.stage(active);},"export active target writer lease");
      require(conflict.failure()==Failure::target_authority&&active->lease_gates==2&&
          active->metadata==3&&active->io==0&&input->reads==0,
          "export active writer observed target without lease");
      phase("active-lease-sticky");
      rejects<std::logic_error>([&]{conflict.stage(active);},"export active writer held successor");
      no_retry(conflict,target);
      require(active->lease_gates==2&&active->metadata==3&&active->io==0,
          "export active writer held successor observed target");
      ++admission;
    }
    phase("alias-census");
    require(input->reads==0&&target->calls==0&&target->extent()==0,"export early alias/source reads");
    unmodified(input);
  }
  const auto denied_stage=[&](FixedCarrierBinding binding,FixedCarrierSeedExportAuthority pin,
                              const std::shared_ptr<ProvisionSeed>& input,
                              const std::shared_ptr<Ram>& target){
    const auto bytes=target->live;
    const auto calls=target->calls;
    Export attempt(input,binding,pin,limits);
    rejects<std::exception>([&]{attempt.stage(target);},"export wrong preflight admitted");
    require(target->calls==calls&&target->live==bytes,"export preflight touched target");
    no_retry(attempt,target);unmodified(input);++admission;
  };
  {
    phase("nonempty-target");
    auto target=blank();target->live.resize(1);
    denied_stage(accepted,authority,source(),target);
    phase("invalid-target-contract");
    target=blank();target->failure_unit=0;
    denied_stage(accepted,authority,source(),target);
    phase("authority-capacity");
    bad=authority;bad.target_capacity=total-1;
    denied_stage(accepted,bad,source(),blank());
    phase("provider-capacity");
    target=blank();target->capacity=total-1;
    denied_stage(accepted,authority,source(),target);
    phase("wrong-sequence");
    wrong=accepted;++wrong.sequence;
    denied_stage(wrong,authority,source(),blank());
    phase("wrong-trailer");
    wrong=accepted;wrong.trailer[0]^=std::byte{1};
    denied_stage(wrong,authority,source(),blank());
    phase("wrong-logical-digest");
    bad=authority;bad.logical_digest[0]^=std::byte{1};
    denied_stage(accepted,bad,source(),blank());
    phase("source-read-refused");
    auto input=source();input->refuse_read=1;
    denied_stage(accepted,authority,input,blank());
    phase("source-read-drift");
    input=source();input->drift_read=1;
    denied_stage(accepted,authority,input,blank());
  }
  // Real modeled healthy-mirror boundary, not a synthetic boolean waiver.
  {
    phase("degraded-prepare");
    auto damaged=native_bytes;
    const auto at=accepted.generation%2==0?4096U:0U;
    require(at+4096U<=damaged.size(),"export degraded root geometry");
    std::ranges::fill(std::span(damaged).subspan(at,4096U),std::byte{});
    auto independent=cold_backing(damaged);
    phase("degraded-observe");
    auto objects=PagedObjectStoreSnapshot::open(independent,limits);
    objects.verify_all();
    require(objects.info().mirrored_payloads&&objects.info().degraded_roots&&
        objects.info().generation==accepted.generation,"export degraded exact source fixture");
    auto input=std::make_shared<ProvisionSeed>(damaged);
    phase("degraded-refuse");
    auto pin=authority;pin.source_extent=damaged.size();
    auto target=blank();Export attempt(input,accepted,pin,limits);
    rejects<std::exception>([&]{attempt.stage(target);},"export degraded source admitted");
    require(target->calls==0&&target->extent()==0&&input->bytes()==damaged&&input->mutation_attempts==0,
        "export degraded refusal touched source/target");
    no_retry(attempt,target);++admission;
  }
  for(const auto cut:{std::size_t{0},std::size_t{6}}){
    phase(cut==0?"partial-write":"partial-barrier");
    auto input=source();auto target=blank();
    target->fail_at=cut;target->failure=cut==0?1:0;
    Export attempt(input,accepted,authority,limits);
    rejects<std::exception>([&]{attempt.stage(target);},"export partial write/barrier acknowledged");
    require(target->calls==cut+1&&target->extent()!=0&&
        attempt.failure()==(cut==0?Failure::transfer:Failure::barrier),
        "export partial failure not retained");
    no_retry(attempt,target);unmodified(input);++partial;
  }

  // A distinct model cold view of the same simulated durable bytes. The
  // owner and backing tokens model external evidence; no physical identity,
  // real file retirement, native mount, or power-loss claim is made.
  enum class ColdCase { writer_live, unknown_close, wrong_owner, wrong_backing,
                        wrong_revision, corrupt, source_drift };
  constexpr std::array<std::pair<std::string_view,std::string_view>,7> cold_phases{{
    {"cold-writer-live-stage","cold-writer-live-verify"},
    {"cold-unknown-close-stage","cold-unknown-close-verify"},
    {"cold-wrong-owner-stage","cold-wrong-owner-verify"},
    {"cold-wrong-backing-stage","cold-wrong-backing-verify"},
    {"cold-wrong-revision-stage","cold-wrong-revision-verify"},
    {"cold-corrupt-stage","cold-corrupt-verify"},
    {"cold-source-drift-stage","cold-source-drift-verify"}}};
  for(const auto defect:{ColdCase::writer_live,ColdCase::unknown_close,ColdCase::wrong_owner,
      ColdCase::wrong_backing,ColdCase::wrong_revision,ColdCase::corrupt,ColdCase::source_drift}){
    const auto phase_index=static_cast<std::size_t>(defect);
    require(phase_index<cold_phases.size(),"seed export phase index");
    phase(cold_phases[phase_index].first);
    auto input=source();auto target=blank();
    Export attempt(input,accepted,authority,limits);
    attempt.stage(target);
    require(attempt.state()==State::pending_cold&&!attempt.take_verified()&&
        target->calls==7&&target->writes==6&&target->flushes==1&&target->durable_matches_live()&&
        target->live==original,"export candidate is not yet a cold receipt");
    auto durable=target->durable_bytes();
    if(defect==ColdCase::corrupt)durable[piece-19]^=std::byte{1};
    auto reader=std::make_shared<ProvisionSeed>(durable);
    if(defect!=ColdCase::writer_live)target.reset();
    if(defect==ColdCase::source_drift)++input->revision;
    const auto owner=defect==ColdCase::wrong_owner?original_owner:target_owner;
    const auto backing=defect==ColdCase::wrong_backing?source_backing:target_backing;
    const auto revision=defect==ColdCase::wrong_revision?18U:17U;
    phase(cold_phases[phase_index].second);
    rejects<std::exception>([&]{attempt.verify_cold(reader,owner,backing,revision,
        defect!=ColdCase::unknown_close);},"export wrong independent cold accepted");
    auto unused=blank();no_retry(attempt,unused);
    if(target)require(target->calls==7&&target->live==original,"export live writer hold mutated target");
    require(unused->calls==0&&reader->bytes()==durable&&reader->mutation_attempts==0,
        "export cold hold touched media");
    unmodified(input);++cold_holds;
  }

  phase("positive-stage");
  auto input=source();auto target=blank();Export attempt(input,accepted,authority,limits);
  attempt.stage(target);
  require(attempt.state()==State::pending_cold&&attempt.failure()==Failure::none&&!attempt.take_verified()&&
      target->writes==6&&target->flushes==1&&target->calls==7&&target->live==original&&
      target->durable_matches_live(),"export exact staged raw target");
  const auto durable=target->durable_bytes();target.reset();
  auto reader=std::make_shared<ProvisionSeed>(durable);
  phase("positive-cold");
  attempt.verify_cold(reader,target_owner,target_backing,17,true);
  const auto receipt=attempt.take_verified();
  require(attempt.state()==State::verified&&attempt.failure()==Failure::none&&receipt&&
      receipt->accepted.image==accepted.image&&receipt->accepted.sequence==accepted.sequence&&
      receipt->accepted.generation==accepted.generation&&receipt->accepted.inode==accepted.inode&&
      receipt->accepted.data_bytes==accepted.data_bytes&&
      receipt->accepted.trailer==accepted.trailer&&receipt->authority.source_owner==original_owner&&
      receipt->authority.target_owner==target_owner&&receipt->authority.source_backing==source_backing&&
      receipt->authority.target_backing==target_backing&&receipt->authority.logical_digest==record_digest(original)&&
      receipt->source_backing_digest==record_digest(native_bytes)&&receipt->target_extent==total&&
      receipt->cold_revision==17&&!attempt.take_verified()&&reader->bytes()==original&&
      reader->mutation_attempts==0&&reader->reads==6,"export exact one-shot verified cold receipt");
  phase("positive-one-shot");
  auto extra=blank();
  rejects<std::logic_error>([&]{attempt.stage(extra);},"verified export allowed successor");
  rejects<std::logic_error>([&]{attempt.verify_cold(reader,target_owner,target_backing,17,true);},
      "verified export allowed repeated cold");
  require(extra->calls==0&&attempt.state()==State::verified&&!attempt.take_verified(),
      "verified export historical receipt changed");
  unmodified(input);
  phase("complete-census");
  require(admission==22&&partial==2&&cold_holds==7,"export complete refusal census");
  std::cout<<"FLITZ_FS_FIXED_CARRIER_SEED_EXPORT_R1 raw_bytes="<<total
           <<" raw_writes=6 barriers=1 cold_reads=6 verified=1 authority_refusals="<<admission
           <<" partial_holds="<<partial<<" cold_holds="<<cold_holds
           <<" source_unchanged=YES recovery_entitlement_required=NO one_shot=YES explicit_target=YES"
             " auto_switch=NO source_deleted=NO native=NO physical=NO\n";
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--interrupted-recovery") {
    interrupted_recovery();
    return std::cout.flush() ? 0 : 1;
  }
  if (argc == 2 && std::string_view(argv[1]) == "--copy-degraded") {
    interrupted_recovery(true);
    return std::cout.flush() ? 0 : 1;
  }
  if (argc == 2 && std::string_view(argv[1]) == "--compact-healthy") {
    healthy_compaction();
    return std::cout.flush() ? 0 : 1;
  }
  if (argc == 2 && std::string_view(argv[1]) == "--provision-seed") {
    provision_seed();
    return std::cout.flush() ? 0 : 1;
  }
  if (argc == 2 && std::string_view(argv[1]) == "--group-detached") {
    detached_group_optimization();
    return std::cout.flush() ? 0 : 1;
  }
  if (argc == 2 && std::string_view(argv[1]) == "--export-seed") {
    export_seed();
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
