#include "dense_volume_backing.hpp"
#include "dense_allocation_placement.hpp"
#include "record_digest.hpp"
#include "ordinary_inspection_internal.hpp"
#include "store_file.hpp"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <shared_mutex>
#include <utility>

namespace flitzfs::detail {
namespace {
using Code = NativeFsErrorCode;
using Bytes = std::vector<std::byte>;
using namespace dense_placement;
constexpr std::size_t digest_at = 48;
constexpr std::size_t intent_digest_at = 216, anchor_extension_bytes = intent_digest_at + Digest{}.size();
constexpr auto anchor_v2_bytes = header_bytes + anchor_extension_bytes;
constexpr auto maximum_move_units = kStoreMaxTransactionBytes / unit;
constexpr auto maximum_file_bytes = static_cast<std::uint64_t>((std::numeric_limits<std::int64_t>::max)());
constexpr auto maximum_sequence = (std::numeric_limits<std::uint64_t>::max)();
constexpr char anchor_magic[] = "FLTDENS1", directory_magic[] = "FLTDIR01";

[[noreturn]] void fail(Code code, const char* message) { throw NativeFsError(code, message); }
bool valid_interior_range(DenseLogicalRange range,std::uint64_t previous_end,std::uint64_t limit) noexcept {
  return range.bytes && range.offset>=previous_end && range.offset<=limit && range.bytes<=limit-range.offset &&
      range.offset%unit==0 && range.bytes%unit==0;
}

struct Run {
  std::uint64_t target, units;
  bool operator==(const Run&) const = default;
};
// Source and target use commit-unit ordinals. Inverse indexes use the same
// run operations. Absolute physical ordinals keep directory gaps discontinuous.
using Runs = std::map<std::uint64_t, Run>;

std::uint64_t end_of(Runs::const_iterator run) noexcept { return run->first + run->second.units; }

bool adjacent(Runs::const_iterator left, Runs::const_iterator right) noexcept {
  return end_of(left) == right->first && left->second.target + left->second.units == right->second.target;
}

void merge_next(Runs& runs, Runs::iterator current) noexcept {
  const auto next = std::next(current);
  if (next != runs.end() && adjacent(current, next)) {
    current->second.units += next->second.units;
    runs.erase(next);
  }
}

void insert(Runs& runs, std::uint64_t first, Run incoming) {
  const auto next = runs.lower_bound(first);
  const auto previous = next == runs.begin() ? runs.end() : std::prev(next);
  if ((previous != runs.end() && end_of(previous) > first) ||
      (next != runs.end() && first + incoming.units > next->first))
    fail(Code::corrupt, "overlapping dense extent ownership");
  auto current = previous;
  if (previous != runs.end() && end_of(previous) == first &&
      previous->second.target + previous->second.units == incoming.target) {
    current->second.units += incoming.units;
  } else {
    current = runs.emplace_hint(next, first, incoming);
  }
  merge_next(runs, current);
}

// Remove a slice of one existing run. Prepare a split before shortening the
// old mapping so allocation failure preserves every unrelated live mapping.
void erase(Runs& runs, std::uint64_t first, std::uint64_t end) {
  const auto run = std::prev(runs.upper_bound(first));
  const auto old_end = end_of(run);
  if (first == run->first) {
    if (end == old_end) {
      runs.erase(run);
    } else {
      auto suffix = runs.extract(run);
      suffix.mapped().target += end - first;
      suffix.mapped().units = old_end - end;
      suffix.key() = end;
      runs.insert(std::move(suffix));
    }
    return;
  }
  if (end < old_end)
    runs.emplace(end, Run{run->second.target + end - run->first, old_end - end});
  run->second.units = first - run->first;
}

std::uint64_t first_free(const Runs& physical, std::uint64_t first) {
  auto next = physical.upper_bound(first);
  if (next != physical.begin()) --next;
  for (; next != physical.end() && next->first <= first; ++next)
    first = (std::max)(first, end_of(next));
  return first;
}

std::uint64_t get(std::span<const std::byte> bytes, std::size_t at, unsigned count = 8) {
  std::uint64_t result = 0;
  for (unsigned i = 0; i < count; ++i)
    result |= std::uint64_t(std::to_integer<unsigned>(bytes[at + i])) << (i * 8);
  return result;
}

void put(std::span<std::byte> bytes, std::size_t at, std::uint64_t value, unsigned count = 8) {
  for (unsigned i = 0; i < count; ++i)
    bytes[at + i] = static_cast<std::byte>(value >> (i * 8));
}

StoreIdentity identity_at(std::span<const std::byte> bytes) {
  StoreIdentity result;
  std::copy_n(bytes.begin() + 32, result.size(), result.begin());
  return result;
}

auto checksum(std::span<const std::byte> bytes) noexcept {
  return record_digest(bytes.first(digest_at), bytes.subspan(header_bytes));
}

bool verified(std::span<const std::byte> bytes) noexcept {
  const auto digest = checksum(bytes);
  return std::equal(digest.begin(), digest.end(), bytes.begin() + digest_at);
}

void finish_record(std::span<std::byte> bytes) noexcept {
  const auto digest = checksum(bytes);
  std::copy(digest.begin(), digest.end(), bytes.begin() + digest_at);
}

struct Geometry {
  StoreIdentity volume;
  std::uint64_t logical_limit, physical_limit;
  bool operator==(const Geometry&) const = default;

  void check(Code code) const {
    if (volume == StoreIdentity{} || !logical_limit || logical_limit % unit ||
        logical_limit > maximum_file_bytes || physical_limit > maximum_file_bytes ||
        !count_slots(physical_limit))
      fail(code, "invalid dense backing geometry");
  }
};

struct TailMove {
  std::uint64_t source, destination, logical, units;
  bool operator==(const TailMove&) const = default;
};

struct DirectoryChange {
  std::uint64_t sequence;
  Digest before, after;
  bool operator==(const DirectoryChange&) const = default;
};

struct MoveIntent {
  TailMove range;
  DirectoryChange source, destination;
  Digest payload;
  bool operator==(const MoveIntent&) const = default;
};

struct Anchor {
  std::uint64_t sequence = 0; // Zero is the original, unextended format.
  std::optional<MoveIntent> move;
  bool operator==(const Anchor&) const = default;
};

struct OpenAnchor {
  Geometry geometry;
  Anchor anchor;
  bool operator==(const OpenAnchor&) const = default;
};

Digest digest_at_offset(std::span<const std::byte> bytes, std::size_t at) noexcept {
  Digest digest;
  std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(at), digest.size(), digest.begin());
  return digest;
}

void put_digest(std::span<std::byte> bytes, std::size_t at, const Digest& digest) noexcept {
  std::copy(digest.begin(), digest.end(), bytes.begin() + static_cast<std::ptrdiff_t>(at));
}

Bytes anchor_record(const Geometry& geometry, const Anchor& anchor = {}) {
  Bytes bytes(anchor.sequence ? anchor_v2_bytes : header_bytes);
  std::memcpy(bytes.data(), anchor_magic, 8);
  put(bytes, 8, anchor.sequence ? 2 : 1, 4);
  if (anchor.sequence) put(bytes, 12, anchor_extension_bytes, 4);
  put(bytes, 16, geometry.logical_limit);
  put(bytes, 24, geometry.physical_limit);
  std::copy(geometry.volume.begin(), geometry.volume.end(), bytes.begin() + 32);
  const auto base = std::span(bytes).first(header_bytes);
  // The original reader recognizes the intact base and refuses version 2.
  // It must not silently choose the older peer during the format transition.
  finish_record(base);
  if (!anchor.sequence) return bytes;
  auto extension = std::span(bytes).subspan(header_bytes);
  put(extension, 0, anchor.sequence);
  if (anchor.move) {
    const auto& [range, source, destination, payload] = *anchor.move;
    put(extension, 8, range.source);
    put(extension, 16, range.destination);
    put(extension, 24, range.logical);
    put(extension, 32, range.units);
    put(extension, 40, source.sequence);
    put(extension, 48, destination.sequence);
    put_digest(extension, 56, payload);
    put_digest(extension, 88, source.before);
    put_digest(extension, 120, source.after);
    put_digest(extension, 152, destination.before);
    put_digest(extension, 184, destination.after);
  }
  put_digest(extension, intent_digest_at, record_digest(base, extension.first(intent_digest_at)));
  return bytes;
}

// Read each peer separately so a localized I/O failure can use its mirror.
bool try_read(const StoreByteIo& io, std::uint64_t end, std::uint64_t at, std::span<std::byte> out) {
  if (at > end || out.size() > end - at) return false;
  try {
    io.read_exact(at, out);
    return true;
  } catch (const std::runtime_error&) {
    return false;
  }
}

template<class Read>
std::optional<OpenAnchor> checked_anchor(Read&& read, std::uint64_t end, unsigned slot, bool known_extended) {
  std::array<std::byte, anchor_v2_bytes> storage;
  const auto buffer = std::span(storage);
  const auto bytes = buffer.first(header_bytes);
  // Initial opens can see either version. Revalidation of a known extended
  // peer can read its header and extension together, keeping peers independent.
  if (!read(anchor_offset(slot), known_extended ? buffer : bytes) || !verified(bytes)) return {};
  const auto version = get(bytes, 8, 4), extension_bytes = get(bytes, 12, 4);
  if (std::memcmp(bytes.data(), anchor_magic, 8) ||
      !((version == 1 && !extension_bytes) || (version == 2 && extension_bytes == anchor_extension_bytes)))
    fail(Code::corrupt, "intact dense backing version or header is unsupported");
  const Geometry geometry{identity_at(bytes), get(bytes, 16), get(bytes, 24)};
  geometry.check(Code::corrupt);
  if (end > geometry.physical_limit)
    fail(Code::corrupt, "dense backing exceeds its physical extent limit");
  if (version == 1) return OpenAnchor{geometry, {}};
  const auto extension = buffer.subspan(header_bytes);
  if ((!known_extended && !read(anchor_offset(slot) + header_bytes, extension)) ||
      record_digest(bytes, extension.first(intent_digest_at)) != digest_at_offset(extension, intent_digest_at))
    return {};
  const auto sequence = get(extension, 0);
  if (!sequence || sequence == maximum_sequence) fail(Code::corrupt, "invalid dense anchor generation");
  if (sequence % 2 == 0) {
    if (std::any_of(extension.begin() + 8, extension.begin() + intent_digest_at, [](auto b) { return b != std::byte{}; }))
      fail(Code::corrupt, "settled dense anchor contains a relocation");
    return OpenAnchor{geometry, {sequence, {}}};
  }
  const TailMove range{get(extension, 8), get(extension, 16), get(extension, 24), get(extension, 32)};
  const auto source = get(extension, 40), destination = get(extension, 48);
  const auto logical_end = geometry.logical_limit / unit;
  if (!range.units || range.units > maximum_move_units || range.logical >= logical_end ||
      range.units > logical_end - range.logical || !in_payload(range.source, range.units, end / unit) ||
      !in_payload(range.destination, range.units, end / unit) || group_at(range.destination) >= group_at(range.source) ||
      !source || source == maximum_sequence || !destination || destination == maximum_sequence)
    fail(Code::corrupt, "dense relocation intent is out of bounds");
  return OpenAnchor{geometry, {sequence, MoveIntent{range,
      {source, digest_at_offset(extension, 88), digest_at_offset(extension, 120)},
      {destination, digest_at_offset(extension, 152), digest_at_offset(extension, 184)},
      digest_at_offset(extension, 56)}}};
}

std::optional<OpenAnchor> read_anchor(const StoreByteIo& io, std::uint64_t end, unsigned slot, bool known_extended = false) {
  return checked_anchor([&](std::uint64_t at, std::span<std::byte> bytes) {
    return try_read(io, end, at, bytes);
  }, end, slot, known_extended);
}

struct Directory {
  std::uint64_t sequence = 0;
  Runs physical;
};

Bytes directory_record(const Geometry& geometry, std::uint64_t group, std::uint64_t sequence,
    const Runs& physical) {
  if (!sequence || physical.size() > slots_per_group)
    fail(Code::limit, "dense directory generation or record limit");
  Bytes bytes(header_bytes + physical.size() * run_bytes);
  std::memcpy(bytes.data(), directory_magic, 8);
  put(bytes, 8, 1, 4);
  put(bytes, 12, physical.size(), 4);
  put(bytes, 16, group);
  put(bytes, 24, sequence);
  std::copy(geometry.volume.begin(), geometry.volume.end(), bytes.begin() + 32);
  auto at = header_bytes;
  for (const auto& [first, run] : physical) {
    put(bytes, at, run.target);
    put(bytes, at + 8, first - payload_start(group), 4);
    put(bytes, at + 12, run.units, 4);
    at += run_bytes;
  }
  finish_record(bytes);
  return bytes;
}

std::optional<Bytes> read_directory_record(const StoreByteIo& io,
    std::uint64_t end, std::uint64_t group, unsigned slot) {
  const auto offset = directory_offset(group, slot);
  std::array<std::byte, header_bytes> header;
  if (!try_read(io, end, offset, header)) return {};
  const auto records = get(header, 12, 4);
  if (records > slots_per_group) return {};
  Bytes bytes(header_bytes + static_cast<std::size_t>(records) * run_bytes);
  std::copy(header.begin(), header.end(), bytes.begin());
  if (records && !try_read(io, end, offset + header_bytes, std::span(bytes).subspan(header_bytes))) return {};
  return bytes;
}

struct DirectoryPeers {
  std::array<std::optional<Bytes>, 2> records;
  bool identical;
};

DirectoryPeers read_directory_peers(const StoreByteIo& io, std::uint64_t end, std::uint64_t group) {
  auto first = read_directory_record(io, end, group, 0);
  auto second = read_directory_record(io, end, group, 1);
  if (first && !verified(*first)) first.reset();
  // Each peer is read from its own location. An exact match shares the
  // checked checksum and directory decode of the first intact copy.
  const auto identical = first && second && *first == *second;
  if (second && !identical && !verified(*second)) second.reset();
  return {{std::move(first), std::move(second)}, identical};
}

Digest fold_directory_peers(const Digest& previous, const DirectoryPeers& peers) noexcept {
  constexpr auto stride = 1 + Digest{}.size();
  std::array<std::byte, 2 * stride> checked{};
  for (std::size_t slot = 0; slot < peers.records.size(); ++slot) {
    const auto& record = peers.records[slot];
    if (!record) continue;
    checked[slot * stride] = std::byte{1};
    put_digest(checked, slot * stride + 1, digest_at_offset(*record, digest_at));
  }
  return record_digest(previous, checked);
}

Directory decode_directory(const Geometry& geometry, std::uint64_t end,
    std::uint64_t group, std::span<const std::byte> bytes) {
  Directory result{get(bytes, 24), {}};
  if (std::memcmp(bytes.data(), directory_magic, 8) || get(bytes, 8, 4) != 1 ||
      get(bytes, 16) != group || identity_at(bytes) != geometry.volume || !result.sequence)
    fail(Code::corrupt, "intact dense directory has invalid framing or identity");
  const auto payload = payload_start(group);
  const auto physical_end = (std::min)(end / unit, payload_end(group));
  const auto logical_end = geometry.logical_limit / unit;
  auto previous_end = payload;
  for (std::size_t at = header_bytes; at < bytes.size(); at += run_bytes) {
    const auto logical = get(bytes, at);
    const auto first = payload + get(bytes, at + 8, 4);
    const auto units = get(bytes, at + 12, 4);
    if (!units || first < previous_end || first >= physical_end || units > physical_end - first ||
        logical >= logical_end || units > logical_end - logical)
      fail(Code::corrupt, "dense directory references an unowned extent");
    const auto previous = result.physical.empty() ? result.physical.end() : std::prev(result.physical.end());
    if (previous != result.physical.end() && first == previous_end &&
        logical == previous->second.target + previous->second.units)
      fail(Code::corrupt, "dense directory runs are not canonical");
    result.physical.emplace_hint(result.physical.end(), first, Run{logical, units});
    previous_end = first + units;
  }
  return result;
}

struct Group {
  Directory directory;
  std::uint64_t available = 0;
  std::optional<unsigned> repair_slot;
};

Digest directory_digest(const Geometry& geometry, std::uint64_t index, const Directory& directory) {
  return digest_at_offset(directory_record(geometry, index, directory.sequence, directory.physical), digest_at);
}

bool owns(const Runs& runs, std::uint64_t physical, const TailMove& move) noexcept {
  const auto next = runs.upper_bound(physical);
  if (next == runs.begin()) return false;
  const auto run = std::prev(next);
  return physical < end_of(run) && move.units <= end_of(run) - physical &&
      run->second.target + physical - run->first == move.logical;
}

struct DirectoryRepair {
  std::uint64_t index;
  unsigned first_slot;
  bool both;
};

struct AllocationObservation {
  std::optional<OpenAnchor> first, second;
  Digest directories{};
};
}

struct DenseVolumeBacking::Impl {
  const std::shared_ptr<StoreByteIo> physical;
  DenseFileTailIo* const file;
  const Geometry geometry;
  const bool writable;
  std::uint64_t physical_end, admitted_end = 0, used_slots = 0;
  std::uint64_t membership_revision = 0;
  bool fenced = false, pending_release = false;
  bool physical_writes_pending = false;
  bool verify_reopen_fences = false;
  std::optional<AllocationObservation> open_allocation;
  std::optional<unsigned> anchor_repair;
  std::optional<NativePackedAllocationHealth> inspection_health;
  Anchor anchor;
  std::array<std::optional<DirectoryRepair>, 2> move_repairs;
  std::optional<TailMove> read_fallback; // Guarded by the inverse-index lock.
  Runs logical;
  std::vector<Group> groups;
  std::size_t occupied_groups = 0; // One past the last group owning payload units.
  std::set<std::uint64_t> available_groups, dirty_groups;
  mutable std::shared_mutex mutex;

  Impl(std::shared_ptr<StoreByteIo> io, Geometry layout, bool write, std::uint64_t end)
      : physical(std::move(io)), file(dynamic_cast<DenseFileTailIo*>(physical.get())), geometry(layout),
        writable(write), physical_end(end) {}

  std::uint64_t logical_end() const noexcept {
    return logical.empty() ? 0 : end_of(std::prev(logical.end())) * unit;
  }

  std::uint64_t retained_end() const noexcept {
    if (!occupied_groups) return anchor_offset(1) + (anchor.sequence ? anchor_v2_bytes : header_bytes);
    return end_of(std::prev(groups[occupied_groups - 1].directory.physical.end())) * unit;
  }

  bool tail_settled() const noexcept {
    return writable && !fenced && file && physical->contract().isolated_tail_truncation && dirty_groups.empty();
  }
  bool append_accounting_ready() const noexcept {
    return writable && !fenced && !anchor.move && !physical_writes_pending && !pending_release && dirty_groups.empty();
  }
  DenseInteriorReclaimQuote price_interior_slots(std::uint64_t retired) const noexcept {
    const auto remaining=used_slots-retired;
    const auto packed=remaining?slot_end(remaining):anchor_offset(1)+(anchor.sequence?anchor_v2_bytes:header_bytes);
    return {physical_end,retired*unit,packed};
  }
  void update_membership_revision() noexcept {
    if(membership_revision!=maximum_sequence)++membership_revision;
  }
  std::optional<std::uint64_t> file_end_bound(std::uint64_t occupied,std::uint64_t additional) const {
    const auto capacity=count_slots(geometry.physical_limit);
    if(additional>capacity-occupied)return {};
    return (std::max)(physical_end,slot_end(occupied+additional));
  }
  struct AppendPrice {
    NativeDenseAppendEstimate estimate;
    std::uint64_t additional_slots=0;
  };
  std::optional<AppendPrice> price_append(DenseLogicalRange source,std::uint64_t current_end,
      std::uint64_t required_end,std::uint64_t* run_visits) const {
    AppendPrice result{{physical_end,geometry.physical_limit,required_end<=source.bytes}};
    if(!result.estimate.image_fits)return result;
    const auto begin=source.offset+current_end,end=source.offset+required_end;
    const auto covered=begin!=end?(end-1)/unit+1-begin/unit:0;
    const auto mapped=mapped_slots(begin,end,run_visits);
    if(!mapped)return {};
    result.additional_slots=covered-*mapped;
    result.estimate.file_end_bound=file_end_bound(used_slots,result.additional_slots);
    return result;
  }
  std::optional<AppendPrice> checked_append_price(DenseLogicalRange source,std::uint64_t current_end,
      std::uint64_t required_end,std::uint64_t maximum_run_visits) const {
    const auto limit=geometry.logical_limit;
    if(!append_accounting_ready() || source.offset>limit || source.bytes>limit-source.offset ||
        !source.bytes || source.offset%unit || source.bytes%unit || current_end>source.bytes || required_end<current_end)
      return {};
    return price_append(source,current_end,required_end,&maximum_run_visits);
  }
  NativeDenseAppendEstimate apply_provider_space(AppendPrice price,const NativeDenseProviderSpace& provider) const {
    auto& estimate=price.estimate;
    if(estimate.image_fits && provider.file_end==physical_end && provider.provider_file_end>=physical_end) {
      const auto slots=count_slots((std::min)(geometry.physical_limit,provider.provider_file_end));
      if(price.additional_slots<=slots) {
        const auto room_for_existing=slots-price.additional_slots;
        estimate.minimum_retirement_bytes=(used_slots-(std::min)(used_slots,room_for_existing))*unit;
      }
    }
    return estimate;
  }
  std::optional<NativeDenseProviderSpace> sample_provider_space() const {
    if(!append_accounting_ready() || !file)return {};
    const auto provider_end=file->observe_growth_end(physical_end);
    if(!provider_end || *provider_end<physical_end)return {};
    return NativeDenseProviderSpace{physical_end,*provider_end};
  }

  std::optional<std::uint64_t> shorten_to(std::uint64_t budget) const noexcept {
    const auto retained = retained_end();
    if (!budget || physical_end <= retained) return {};
    const auto minimum = physical_end - (std::min)(budget, physical_end - retained);
    auto end = minimum == retained ? retained : (minimum + unit - 1) / unit * unit;
    end = preserve_directory_tail(end);
    return end < physical_end ? std::optional{end} : std::nullopt;
  }

  std::optional<TailMove> tail_move(std::uint64_t budget) const noexcept {
    if (budget < unit || !occupied_groups || available_groups.empty() || physical_end != retained_end()) return {};
    const auto source_index = occupied_groups - 1;
    const auto destination_index = *available_groups.begin();
    if (destination_index > source_index) return {};
    const auto& source = groups[source_index].directory;
    const auto& destination = groups[static_cast<std::size_t>(destination_index)];
    const auto last = std::prev(source.physical.end());
    if (destination.available >= last->first || source.sequence == maximum_sequence ||
        destination.directory.sequence == maximum_sequence ||
        (destination_index != source_index && (!destination.directory.sequence || anchor.sequence > maximum_sequence - 2)))
      return {};
    const auto next = destination.directory.physical.lower_bound(destination.available);
    const auto gap_end = next == destination.directory.physical.end() ? group_end(destination_index) : next->first;
    const auto count = (std::min)({budget / unit, maximum_move_units,
        gap_end - destination.available, last->second.units});
    const auto start = last->second.units - count;
    return TailMove{last->first + start, destination.available, last->second.target + start, count};
  }

  void check_writer() const {
    if (!writable || fenced)
      fail(Code::invalid_operation, "dense backing requires an unfenced writer");
  }

  void admit(std::uint64_t end) {
    if (end > geometry.physical_limit) fail(Code::limit, "dense backing physical capacity");
    const auto requested = (std::max)(end, physical_end);
    physical->admit_write(requested);
    // The provider's latest grant replaces its previous extent.
    admitted_end = requested;
  }

  void write(std::uint64_t at, std::span<const std::byte> bytes) {
    const auto end = at + bytes.size();
    if (end > admitted_end) admit(end);
    physical->write_exact(at, bytes);
    physical_writes_pending = true;
    physical_end = (std::max)(physical_end, end);
  }

  void flush_physical() {
    physical->flush();
    physical_writes_pending = false;
  }

  std::uint64_t group_end(std::uint64_t group) const noexcept {
    return (std::min)(payload_end(group), geometry.physical_limit / unit);
  }

  const DirectoryChange* intended_change(std::uint64_t index) const noexcept {
    if (!anchor.move) return nullptr;
    if (index == group_at(anchor.move->range.source)) return &anchor.move->source;
    if (index == group_at(anchor.move->range.destination)) return &anchor.move->destination;
    return nullptr;
  }

  void check_move_peer(std::uint64_t index, const std::optional<Directory>& peer,
      const DirectoryChange& change) const {
    if (!peer) return;
    const auto sequence = peer->sequence;
    if ((sequence != change.sequence && sequence != change.sequence + 1) ||
        directory_digest(geometry, index, *peer) != (sequence == change.sequence ? change.before : change.after))
      fail(Code::corrupt, "dense directory does not match its relocation intent");
  }

  void recover_directory(std::uint64_t index, Group& group, const DirectoryChange& change) {
    const auto& range = anchor.move->range;
    const bool source = index == group_at(range.source);
    auto& directory = group.directory;
    if (!directory.sequence) fail(Code::corrupt, "dense relocation lost both directory peers");
    const bool before = directory.sequence == change.sequence;
    if (before) {
      if (source) {
        if (!owns(directory.physical, range.source, range)) fail(Code::corrupt, "dense move source no longer owned");
        erase(directory.physical, range.source, range.source + range.units);
      } else {
        insert(directory.physical, range.destination, {range.logical, range.units});
      }
      ++directory.sequence;
      if (directory_digest(geometry, index, directory) != change.after)
        fail(Code::corrupt, "dense move did not reconstruct its recorded directory");
    }
    if (source) {
      const auto next = directory.physical.lower_bound(range.source);
      if ((next != directory.physical.begin() && end_of(std::prev(next)) > range.source) ||
          (next != directory.physical.end() && next->first < range.source + range.units))
        fail(Code::corrupt, "dense move left its source allocated");
    } else if (!owns(directory.physical, range.destination, range)) {
      fail(Code::corrupt, "dense move destination is absent from the intended directory");
    }
    if (before || group.repair_slot) {
      const auto first = group.repair_slot.value_or(static_cast<unsigned>(directory.sequence % 2));
      move_repairs[source ? 1 : 0] = DirectoryRepair{index, first, before};
      group.repair_slot.reset();
    }
  }

  bool verified_move_bytes(std::uint64_t physical_at, std::span<std::byte> bytes, const Digest& digest) const {
    return try_read(*physical, physical_end, physical_at * unit, bytes) && record_digest(bytes) == digest;
  }

  void load_groups() {
    for (std::uint64_t index = 0; group_start(index) * unit < physical_end; ++index) {
      const auto peers = read_directory_peers(*physical, physical_end, index);
      if (open_allocation)
        open_allocation->directories = fold_directory_peers(open_allocation->directories, peers);
      const auto& [first_record, second_record] = peers.records;
      auto a = first_record ? std::optional{decode_directory(geometry, physical_end, index, *first_record)} : std::nullopt;
      const auto* change = intended_change(index);
      if (change) check_move_peer(index, a, *change);
      Group group;
      group.available = payload_start(index);
      if (peers.identical) {
        group.directory = std::move(*a);
      } else {
        auto b = second_record ? std::optional{decode_directory(geometry, physical_end, index, *second_record)} : std::nullopt;
        if (change) check_move_peer(index, b, *change);
        if (!a && !b) {
          // No payload byte can be written before the initial directory is
          // durable. An interrupted empty tail needs no ownership reconstruction.
          if (physical_end > group.available * unit)
            fail(Code::corrupt, "no intact dense directory for an existing data group");
        } else if (a && b && a->sequence == b->sequence) {
          if (a->physical != b->physical) fail(Code::corrupt, "same-generation dense directories disagree");
          group.directory = std::move(*a);
        } else {
          const bool first = a && (!b || a->sequence > b->sequence);
          if (a && b && (first ? a->sequence - b->sequence : b->sequence - a->sequence) != 1)
            fail(Code::corrupt, "dense directory peers have unrelated generations");
          group.repair_slot = first ? 1 : 0;
          if (inspection_health) inspection_health = NativePackedAllocationHealth::recovery_pending;
          group.directory = std::move(first ? *a : *b);
        }
      }
      if (change) recover_directory(index, group, *change);
      for (const auto& [physical_at, run] : group.directory.physical) {
        insert(logical, run.target, {physical_at, run.units});
        used_slots += run.units;
      }
      group.available = first_free(group.directory.physical, group.available);
      if (group.available < group_end(index)) available_groups.insert(index);
      if (!group.directory.physical.empty()) occupied_groups = groups.size() + 1;
      groups.push_back(std::move(group));
    }
    if (anchor.move) {
      const auto& range = anchor.move->range;
      const auto& digest = anchor.move->payload;
      Bytes bytes(static_cast<std::size_t>(range.units * unit));
      if (!verified_move_bytes(range.destination, bytes, digest)) {
        if (!verified_move_bytes(range.source, bytes, digest))
          fail(Code::corrupt, "dense relocation has no verified copy");
        read_fallback = range;
      }
    }
  }

  void verify_open_allocation(const AllocationObservation& observed) const {
    if (physical->extent() != physical_end ||
        read_anchor(*physical, physical_end, 0, observed.first && observed.first->anchor.sequence) != observed.first ||
        read_anchor(*physical, physical_end, 1, observed.second && observed.second->anchor.sequence) != observed.second)
      fail(Code::storage_failure, "dense allocation anchors changed since open");
    Digest directories{};
    for (std::size_t index = 0; index < groups.size(); ++index)
      directories = fold_directory_peers(directories, read_directory_peers(*physical, physical_end, index));
    if (directories != observed.directories)
      fail(Code::storage_failure, "dense allocation directories changed since open");
  }

  void verify_allocation_anchors() const {
    const OpenAnchor expected{geometry, anchor};
    const bool extended = anchor.sequence != 0;
    if (physical->extent() != physical_end || read_anchor(*physical, physical_end, 0, extended) != expected ||
        read_anchor(*physical, physical_end, 1, extended) != expected)
      fail(Code::storage_failure, "dense allocation anchor pair differs at a fence");
  }

  void verify_directory_pair(std::size_t index, std::uint64_t sequence) const {
    if (!sequence) {
      const auto peers = read_directory_peers(*physical, physical_end, index);
      if (peers.records[0] || peers.records[1])
        fail(Code::storage_failure, "unexpected dense allocation directory at a fence");
      return;
    }
    const auto expected = directory_record(geometry, index, sequence, groups[index].directory.physical);
    verify_record_copies(directory_offset(index, 0), expected, 2);
  }

  void verify_settled_allocation() const {
    verify_allocation_anchors();
    for (std::size_t index = 0; index < groups.size(); ++index)
      verify_directory_pair(index, groups[index].directory.sequence);
  }

  void verify_record_copies(std::uint64_t at, std::span<const std::byte> record, unsigned copies) const {
    Bytes readback(record.size());
    for (unsigned slot = 0; slot < copies; ++slot) {
      if (!try_read(*physical, physical_end, at + slot * unit, readback) ||
          !std::equal(readback.begin(), readback.end(), record.begin()))
        fail(Code::storage_failure, "dense allocation record differs at a fence");
    }
  }

  void write_pair(std::uint64_t base, unsigned first, std::span<const std::byte> record) {
    write(base + first * unit, record);
    flush_physical();
    verify_record_copies(base + first * unit, record, 1);
    write(base + (1 - first) * unit, record);
    flush_physical();
    verify_record_copies(base, record, 2);
  }

  void publish_anchor(const Anchor& next) {
    write_pair(anchor_offset(0), static_cast<unsigned>(next.sequence % 2), anchor_record(geometry, next));
    anchor = next;
  }

  void recover_move() {
    if (read_fallback) {
      const auto& range = *read_fallback;
      Bytes bytes(static_cast<std::size_t>(range.units * unit));
      if (!verified_move_bytes(range.source, bytes, anchor.move->payload))
        fail(Code::corrupt, "dense relocation source changed during recovery");
      write(range.destination * unit, bytes);
      flush_physical();
      if (!verified_move_bytes(range.destination, bytes, anchor.move->payload))
        fail(Code::storage_failure, "dense relocation recovery could not verify its destination");
    }
    for (const auto& repair : move_repairs) {
      if (!repair) continue;
      const auto& [index, first, both] = *repair;
      const auto& directory = groups[static_cast<std::size_t>(index)].directory;
      if (both) {
        write_pair(directory_offset(index, 0), first,
            directory_record(geometry, index, directory.sequence, directory.physical));
      } else {
        write_directory(index, first, directory.sequence);
        flush_physical();
      }
    }
    // Keep the intent authoritative until both directories have settled.
    const auto& range = anchor.move->range;
    for (const auto index : {group_at(range.destination), group_at(range.source)}) {
      const auto group = static_cast<std::size_t>(index);
      verify_directory_pair(group, groups[group].directory.sequence);
    }
    verify_allocation_anchors();
    publish_anchor({anchor.sequence + 1, {}});
    move_repairs = {};
    // Before reusing the old source, drain readers that used the verified fallback.
    const std::unique_lock lock(mutex);
    read_fallback.reset();
  }

  // Report whether this call fenced an already-settled allocation map without repair.
  bool begin_writes() {
    // The ordinary file may still contain a previous owner's cached writes.
    // Make recovered ownership stable before writing any data into its holes.
    if (!open_allocation) return false;
    flush_physical();
    verify_open_allocation(*open_allocation);
    if (anchor_repair) write(*anchor_repair * unit, anchor_record(geometry, anchor));
    for (std::size_t index = 0; index < groups.size(); ++index) {
      const auto& group = groups[index];
      if (group.repair_slot) write_directory(index, *group.repair_slot, group.directory.sequence);
    }
    const auto repaired = physical_writes_pending || anchor.move.has_value();
    if (physical_writes_pending) flush_physical();
    anchor_repair.reset();
    for (auto& group : groups) group.repair_slot.reset();
    if (anchor.move) recover_move();
    if (repaired) verify_settled_allocation();
    open_allocation.reset();
    return !repaired;
  }

  void write_directory(std::uint64_t index, unsigned slot, std::uint64_t sequence) {
    const auto& group = groups[static_cast<std::size_t>(index)];
    write(directory_offset(index, slot),
        directory_record(geometry, index, sequence, group.directory.physical));
  }

  void prepare_group(std::uint64_t index, Group& group) {
    if (!group.directory.sequence) {
      write_directory(index, 0, 1);
      write_directory(index, 1, 1);
      flush_physical();
      verify_allocation_anchors();
      verify_directory_pair(static_cast<std::size_t>(index), 1);
      group.directory.sequence = 1;
    }
    if (group.directory.sequence == maximum_sequence)
      fail(Code::limit, "dense directory generation exhausted");
  }

  void check_capacity(std::uint64_t projected, std::uint64_t slots) const {
    if (projected < logical_end() || projected > geometry.logical_limit)
      fail(Code::limit, "dense backing logical capacity");
    if (slots > count_slots(geometry.physical_limit) - used_slots)
      fail(Code::limit, "dense backing physical capacity");
  }

  void preflight(std::uint64_t projected, std::uint64_t slots) {
    check_capacity(projected, slots);
    admit(slot_end(used_slots + slots));
  }

  std::uint64_t missing_slots(std::uint64_t begin, std::uint64_t end) const {
    if (begin == end) return 0;
    const auto first = begin / unit, last = (end - 1) / unit + 1;
    auto slots = last - first;
    auto current = logical.upper_bound(first);
    if (current != logical.begin() && end_of(std::prev(current)) > first) --current;
    for (; current != logical.end() && current->first < last; ++current)
      slots -= (std::min)(last, end_of(current)) - (std::max)(first, current->first);
    return slots;
  }

  std::optional<std::uint64_t> mapped_slots(std::uint64_t begin, std::uint64_t end,
      std::uint64_t* run_visits = nullptr) const {
    if (begin == end) return 0;
    const auto first = begin / unit, last = (end - 1) / unit + 1;
    auto inside = logical.lower_bound(first);
    if (inside != logical.begin() && end_of(std::prev(inside)) > first) --inside;
    if (inside == logical.end() || inside->first >= last) return 0;
    const auto next = std::next(inside);
    if (next == logical.end() || next->first >= last) {
      if (run_visits) {
        if (!*run_visits) return {};
        --*run_visits;
      }
      return (std::min)(last, end_of(inside)) - (std::max)(first, inside->first);
    }

    const auto past = logical.lower_bound(last);
    const auto tail = end_of(std::prev(past));
    const auto clipped = ((std::max)(first, inside->first) - inside->first) + ((std::max)(last, tail) - last);
    // A selected image often owns nearly all runs. Try its complement with
    // bounded extra work before falling back to the ordinary range scan.
    const auto probe_limit = run_visits ? (std::min<std::uint64_t>)(*run_visits, 32) : 32;
    auto remaining = probe_limit;
    auto exterior = clipped;
    const auto count = [&](Runs::const_iterator cursor, Runs::const_iterator limit) {
      for (; cursor != limit && remaining; ++cursor, --remaining) exterior += cursor->second.units;
      return cursor == limit;
    };
    const bool counted_exterior = count(logical.begin(), inside) && count(past, logical.end());
    if (run_visits) *run_visits -= probe_limit - remaining;
    if (counted_exterior) return used_slots - exterior;

    std::uint64_t mapped = 0;
    if (run_visits) {
      for (; inside != past && *run_visits; ++inside, --*run_visits) mapped += inside->second.units;
      if (inside != past) return {};
    } else {
      for (; inside != past; ++inside) mapped += inside->second.units;
    }
    return mapped - clipped;
  }

  Run claim(std::uint64_t logical_at, std::uint64_t wanted) {
    // Some clients flush immediately after reclamation. If they instead
    // allocate first, settle the retired ownership before reusing its bytes.
    if (pending_release) publish();
    if (available_groups.empty()) {
      const auto index = static_cast<std::uint64_t>(groups.size());
      const auto start = payload_start(index);
      if (start >= group_end(index)) fail(Code::limit, "dense backing has no free physical range");
      if ((start + 1) * unit > admitted_end) admit((start + 1) * unit);
      groups.push_back({{}, start, {}});
      available_groups.insert(index);
    }
    const auto index = *available_groups.begin();
    auto& group = groups[static_cast<std::size_t>(index)];
    const auto at = group.available;
    const auto next = group.directory.physical.lower_bound(at);
    const auto end = next == group.directory.physical.end() ? group_end(index) : next->first;
    const auto taken = (std::min)(wanted, end - at);
    if ((at + taken) * unit > admitted_end) admit((at + taken) * unit);
    prepare_group(index, group);
    dirty_groups.insert(index);
    insert(group.directory.physical, at, {logical_at, taken});
    insert(logical, logical_at, {at, taken});
    update_membership_revision();
    occupied_groups = (std::max)(occupied_groups, static_cast<std::size_t>(index) + 1);
    used_slots += taken;
    group.available = first_free(group.directory.physical, at);
    if (group.available == group_end(index)) available_groups.erase(index);
    return {at, taken};
  }

  void remove(std::uint64_t first, std::uint64_t end) {
    const auto before=used_slots;
    while (first < end) {
      const auto next = logical.upper_bound(first);
      auto current = next;
      if (next != logical.begin() && end_of(std::prev(next)) > first) current = std::prev(next);
      if (current == logical.end() || current->first >= end) break;
      first = (std::max)(first, current->first);
      const auto until = (std::min)(end, end_of(current));
      const auto physical_at = current->second.target + first - current->first;
      const auto index = group_at(physical_at);
      auto& group = groups[static_cast<std::size_t>(index)];
      prepare_group(index, group);
      dirty_groups.insert(index);
      available_groups.insert(index);
      pending_release = true;
      erase(logical, first, until);
      erase(group.directory.physical, physical_at, physical_at + until - first);
      group.available = (std::min)(group.available, physical_at);
      used_slots -= until - first;
      first = until;
    }
    if(used_slots!=before)update_membership_revision();
    while (occupied_groups && groups[occupied_groups - 1].directory.physical.empty()) --occupied_groups;
  }

  void publish(bool reuse_reopen_fence = false) {
    // Retirement can change directory ownership after the last completed
    // physical flush, without writing data. Both directory fences still
    // precede reuse. New writes need a leading fence before changing a peer.
    const auto already_fenced = reuse_reopen_fence && append_accounting_ready();
    if (!already_fenced && (dirty_groups.empty() || !pending_release || physical_writes_pending)) flush_physical();
    if (!dirty_groups.empty()) {
      // Data reaches stable storage before either directory records its owners.
      // Separate barriers keep one usable peer during a directory update.
      for (const auto index : dirty_groups) {
        const auto sequence = groups[static_cast<std::size_t>(index)].directory.sequence + 1;
        write_directory(index, static_cast<unsigned>(sequence % 2), sequence);
      }
      flush_physical();
      for (const auto index : dirty_groups) {
        const auto sequence = groups[static_cast<std::size_t>(index)].directory.sequence + 1;
        write_directory(index, 1 - static_cast<unsigned>(sequence % 2), sequence);
      }
      flush_physical();
      // Confirm changed ownership before an upper layer can acknowledge it.
      // Managed reopen verifies the complete allocator below.
      if (!verify_reopen_fences) {
        verify_allocation_anchors();
        for (const auto index : dirty_groups) {
          const auto group = static_cast<std::size_t>(index);
          verify_directory_pair(group, groups[group].directory.sequence + 1);
        }
      }
      for (const auto index : dirty_groups) ++groups[static_cast<std::size_t>(index)].directory.sequence;
      dirty_groups.clear();
      pending_release = false;
    }
    if (verify_reopen_fences) verify_settled_allocation();
  }

  void shorten(std::uint64_t end) {
    file->shorten_file(physical_end, end);
    flush_physical();
    if (physical->extent() != end) fail(Code::storage_failure, "dense shorter extent was not confirmed");
    physical_end = end;
    admitted_end = (std::min)(admitted_end, end);
    while (!groups.empty() && group_start(groups.size() - 1) * unit >= end) {
      available_groups.erase(groups.size() - 1);
      groups.pop_back();
    }
  }

  void relocate(const TailMove& move) {
    const auto source_index = group_at(move.source), destination_index = group_at(move.destination);
    const bool cross_group = source_index != destination_index;
    auto& from = groups[static_cast<std::size_t>(source_index)];
    auto& to = groups[static_cast<std::size_t>(destination_index)];
    Directory source_after{from.directory.sequence + 1, from.directory.physical};
    std::optional<Directory> destination_after;
    if (cross_group) destination_after.emplace(Directory{to.directory.sequence + 1, to.directory.physical});
    auto& target = destination_after ? *destination_after : source_after;
    erase(source_after.physical, move.source, move.source + move.units);
    insert(target.physical, move.destination, {move.logical, move.units});
    const auto source_base = directory_offset(source_index, 0);
    const auto destination_base = directory_offset(destination_index, 0);
    const auto source_record = directory_record(geometry, source_index, source_after.sequence, source_after.physical);
    const auto destination_record = destination_after ?
        directory_record(geometry, destination_index, target.sequence, target.physical) : Bytes{};

    // Only the control thread changes the inverse index. Prepare a split
    // node privately so readers use the original map until both peers settle.
    const auto next = logical.upper_bound(move.logical);
    if (next == logical.begin()) fail(Code::corrupt, "dense relocation has no source owner");
    const auto original = std::prev(next);
    if (original->second.target + move.logical - original->first != move.source ||
        end_of(original) != move.logical + move.units)
      fail(Code::corrupt, "dense relocation disagrees with inverse ownership");
    Runs split;
    if (move.logical != original->first) split.emplace(move.logical, Run{move.destination, move.units});
    // Preallocate the source's hole-index entry before publishing any change.
    available_groups.insert(source_index);

    const auto length = static_cast<std::size_t>(move.units * unit);
    // Both halves are filled by exact reads before any consumer sees them.
    const auto scratch = std::make_unique_for_overwrite<std::byte[]>(2 * length);
    const std::span source(scratch.get(), length);
    const std::span checked(scratch.get() + length, length);
    physical->read_exact(move.source * unit, source);
    write(move.destination * unit, source);
    flush_physical();
    physical->read_exact(move.destination * unit, checked);
    if (std::memcmp(source.data(), checked.data(), length))
      fail(Code::storage_failure, "dense relocated bytes differ from their source");

    if (cross_group) {
      const MoveIntent intent{move,
          {from.directory.sequence, directory_digest(geometry, source_index, from.directory),
              digest_at_offset(source_record, digest_at)},
          {to.directory.sequence, directory_digest(geometry, destination_index, to.directory),
              digest_at_offset(destination_record, digest_at)},
          record_digest(source)};
      publish_anchor({anchor.sequence + 1, intent});
      write_pair(destination_base, static_cast<unsigned>(target.sequence % 2), destination_record);
    }
    write_pair(source_base, static_cast<unsigned>(source_after.sequence % 2), source_record);
    verify_allocation_anchors();
    if (cross_group) {
      // Recheck the destination before clearing the intent, then confirm
      // that the intent-clear fences preserved both directory pairs.
      verify_record_copies(destination_base, destination_record, 2);
      publish_anchor({anchor.sequence + 1, {}});
      verify_record_copies(destination_base, destination_record, 2);
      verify_record_copies(source_base, source_record, 2);
    }

    // Drain reads already using the previous physical location before later
    // maintenance can reuse or shorten it. Captured logical offsets survive.
    const std::unique_lock lock(mutex);
    auto current = original;
    if (split.empty()) {
      current->second.target = move.destination;
    } else {
      original->second.units = move.logical - original->first;
      current = logical.insert(next, split.extract(split.begin()));
    }
    if (current != logical.begin() && adjacent(std::prev(current), current)) {
      current = std::prev(current);
      merge_next(logical, current);
    }
    merge_next(logical, current);
    from.directory = std::move(source_after);
    from.available = first_free(from.directory.physical, (std::min)(from.available, move.source));
    if (cross_group) {
      to.directory = std::move(*destination_after);
      to.available = first_free(to.directory.physical, to.available);
      if (to.available == group_end(destination_index)) available_groups.erase(destination_index);
      while (occupied_groups && groups[occupied_groups - 1].directory.physical.empty()) --occupied_groups;
    }
  }
};

DenseVolumeBacking::DenseVolumeBacking(std::unique_ptr<Impl> state) : state_(std::move(state)) {}
DenseVolumeBacking::~DenseVolumeBacking() = default;

std::uint64_t DenseVolumeBacking::payload_capacity(std::uint64_t backing_bytes) noexcept {
  return count_slots(backing_bytes) * unit;
}

FormatEvidence probe_native_dense_anchors(const ReadOnlyFile& file, std::uint64_t geometry_limit) {
  const auto end = file.size();
  // For a classifier, absent bytes mean no evidence, but an actual failed source read is not
  // negative evidence. Do not silently classify using another parser after an I/O failure.
  auto read = [&](std::uint64_t at, std::span<std::byte> bytes) {
    if (at > end || bytes.size() > end - at) return false;
    file.read_exact_at(at, bytes.data(), bytes.size());
    return true;
  };
  FormatEvidence evidence;
  for (unsigned slot = 0; slot < 2; ++slot) {
    std::array<std::byte, digest_at> prefix{};
    if (!read(anchor_offset(slot), prefix) || std::memcmp(prefix.data(), anchor_magic, 8) != 0) continue;
    const auto version=get(prefix,8,4), extension=get(prefix,12,4);
    const auto logical=get(prefix,16), physical=get(prefix,24);
    evidence.plausible |= ((version==1 && !extension) || (version==2 && extension==anchor_extension_bytes)) &&
        logical && logical%unit==0 && count_slots(physical) && identity_at(prefix)!=StoreIdentity{};
    const auto anchor = checked_anchor(read, end, slot, false);
    if (!anchor) continue;
    if (anchor->geometry.logical_limit > geometry_limit || anchor->geometry.physical_limit > geometry_limit)
      fail(Code::limit, "dense anchor is outside ordinary-file inspection geometry");
    evidence = {true,true};
  }
  return evidence;
}

bool DenseVolumeBacking::recognizes(const StoreByteIo& io) {
  const auto end = io.extent();
  std::array<std::byte, 8> bytes;
  for (unsigned i = 0; i < 2; ++i) {
    if (try_read(io, end, anchor_offset(i), bytes) && !std::memcmp(bytes.data(), anchor_magic, bytes.size()))
      return true;
  }
  return false;
}

std::shared_ptr<DenseVolumeBacking> DenseVolumeBacking::create(std::shared_ptr<StoreByteIo> io,
    StoreIdentity volume, std::uint64_t logical_limit, std::uint64_t physical_limit) {
  const Geometry geometry{volume, logical_limit, physical_limit};
  geometry.check(Code::invalid_operation);
  if (!io || io->extent() || !valid_store_io_contract(io->contract()) || io->contract().isolated_range_reclamation)
    fail(Code::invalid_operation, "dense backing requires a new qualified ordinary stream");
  auto state = std::make_unique<Impl>(std::move(io), geometry, true, 0);
  const auto anchor = anchor_record(geometry);
  state->admit(anchor_offset(1) + anchor.size());
  state->write(anchor_offset(0), anchor);
  state->write(anchor_offset(1), anchor);
  state->flush_physical();
  state->verify_allocation_anchors();
  return std::shared_ptr<DenseVolumeBacking>(new DenseVolumeBacking(std::move(state)));
}

std::shared_ptr<DenseVolumeBacking> DenseVolumeBacking::open(std::shared_ptr<StoreByteIo> io, bool writable,
    bool retain_authority) {
  if (writable && (!valid_store_io_contract(io->contract()) || io->contract().isolated_range_reclamation))
    fail(Code::invalid_operation, "dense reopen requires a qualified ordinary stream");
  const auto end = io->extent();
  const auto a = read_anchor(*io, end, 0), b = read_anchor(*io, end, 1);
  if (!a && !b) fail(Code::corrupt, "no intact dense anchor");
  const bool first = a && (!b || a->anchor.sequence >= b->anchor.sequence);
  const auto& selected = first ? *a : *b;
  const auto& other = first ? b : a;
  if (other && (selected.geometry != other->geometry || selected.anchor.sequence - other->anchor.sequence > 1 ||
      (selected.anchor.sequence == other->anchor.sequence && selected.anchor != other->anchor)))
    fail(Code::corrupt, "dense backing anchors disagree");
  auto state = std::make_unique<Impl>(std::move(io), selected.geometry, writable, end);
  state->anchor = selected.anchor;
  if (!other || selected.anchor != other->anchor) state->anchor_repair = first ? 1 : 0;
  if (writable || retain_authority)
    state->open_allocation = AllocationObservation{a, b};
  if (!writable) {
    state->inspection_health = state->anchor_repair || state->anchor.move
        ? NativePackedAllocationHealth::recovery_pending : NativePackedAllocationHealth::settled;
  }
  state->verify_reopen_fences = writable && retain_authority;
  state->load_groups();
  return std::shared_ptr<DenseVolumeBacking>(new DenseVolumeBacking(std::move(state)));
}

void DenseVolumeBacking::finish_reopen() {
  // Advisory binding may handle its own failure. A fenced shared backing
  // still prevents returning a writable session.
  if (state_->fenced || state_->open_allocation)
    fail(Code::storage_failure, "dense allocation did not retain writable reopen authority");
  state_->verify_reopen_fences = false;
}

std::optional<NativePackedAllocationHealth> DenseVolumeBacking::read_only_allocation_health() const noexcept {
  return state_->inspection_health;
}
void DenseVolumeBacking::verify_read_allocation() const {
  if (state_->writable || !state_->open_allocation)
    fail(Code::invalid_operation, "dense read allocation was not retained");
  state_->verify_open_allocation(*state_->open_allocation);
}

StoreIdentity DenseVolumeBacking::volume_identity() const noexcept { return state_->geometry.volume; }
std::uint64_t DenseVolumeBacking::logical_limit() const noexcept { return state_->geometry.logical_limit; }
StoreIoContract DenseVolumeBacking::contract() const noexcept {
  auto contract = state_->physical->contract();
  contract.isolated_range_reclamation = state_->writable;
  contract.isolated_tail_truncation = false; // Only the outer file can be shortened.
  return contract;
}
bool DenseVolumeBacking::allows_writer() const noexcept { return state_->writable; }
bool DenseVolumeBacking::supports_reclaimable_ranges() const noexcept { return state_->writable; }
bool DenseVolumeBacking::concurrent_reads_supported() const noexcept {
  return state_->physical->concurrent_reads_supported();
}

std::uint64_t DenseVolumeBacking::extent() const {
  const std::shared_lock lock(state_->mutex);
  return state_->logical_end();
}

void DenseVolumeBacking::read_exact(std::uint64_t at, std::span<std::byte> output) const {
  const std::shared_lock lock(state_->mutex);
  const auto end = state_->logical_end();
  if (at > end || output.size() > end - at) fail(Code::corrupt, "dense read exceeds logical extent");
  while (!output.empty()) {
    const auto next = state_->logical.upper_bound(at / unit);
    const auto run = next == state_->logical.begin() ? state_->logical.end() : std::prev(next);
    const bool mapped = run != state_->logical.end() && at < end_of(run) * unit;
    auto boundary = mapped ? end_of(run) * unit : next->first * unit;
    auto position = mapped ? run->second.target * unit + at - run->first * unit : 0;
    if (state_->read_fallback) {
      const auto& range = *state_->read_fallback;
      const auto begin = range.logical * unit, limit = (range.logical + range.units) * unit;
      if (at < begin) {
        boundary = (std::min)(boundary, begin);
      } else if (at < limit) {
        boundary = (std::min)(boundary, limit);
        position = range.source * unit + at - begin;
      }
    }
    const auto count = static_cast<std::size_t>((std::min)(std::uint64_t(output.size()), boundary - at));
    if (mapped)
      state_->physical->read_exact(position, output.first(count));
    else
      std::fill_n(output.begin(), count, std::byte{});
    output = output.subspan(count);
    at += count;
  }
}

void DenseVolumeBacking::write_exact(std::uint64_t at, std::span<const std::byte> input) {
  state_->check_writer();
  const auto limit = state_->geometry.logical_limit;
  if (at > limit || input.size() > limit - at) fail(Code::limit, "dense write exceeds logical capacity");
  if (input.empty()) return;
  try {
    state_->begin_writes();
    Bytes initialized;
    while (!input.empty()) {
      std::unique_lock lock(state_->mutex);
      const auto next = state_->logical.upper_bound(at / unit);
      const auto run = next == state_->logical.begin() ? state_->logical.end() : std::prev(next);
      const bool mapped = run != state_->logical.end() && at < end_of(run) * unit;
      std::size_t count;
      if (mapped) {
        const auto physical = run->second.target * unit + at - run->first * unit;
        count = static_cast<std::size_t>((std::min)(std::uint64_t(input.size()), end_of(run) * unit - at));
        lock.unlock();
        state_->write(physical, input.first(count));
      } else if (at % unit == 0 && input.size() >= unit) {
        const auto remaining = next == state_->logical.end() ? limit / unit - at / unit : next->first - at / unit;
        const auto claimed = state_->claim(at / unit, (std::min)(std::uint64_t(input.size()) / unit, remaining));
        count = static_cast<std::size_t>(claimed.units * unit);
        state_->write(claimed.target * unit, input.first(count));
      } else {
        const auto claimed = state_->claim(at / unit, 1);
        count = static_cast<std::size_t>((std::min)(std::uint64_t(input.size()), unit - at % unit));
        // Clear all unwritten bytes before an old physical range is assigned
        // a new logical owner, including after an interrupted prior write.
        initialized.assign(unit, std::byte{});
        std::copy_n(input.begin(), count, initialized.begin() + static_cast<std::ptrdiff_t>(at % unit));
        state_->write(claimed.target * unit, initialized);
      }
      input = input.subspan(count);
      at += count;
    }
  } catch (...) {
    state_->fenced = true;
    throw;
  }
}

void DenseVolumeBacking::flush() {
  state_->check_writer();
  try {
    const auto settled_reopen = state_->begin_writes();
    state_->publish(settled_reopen && state_->verify_reopen_fences);
  } catch (...) {
    state_->fenced = true;
    throw;
  }
}

void DenseVolumeBacking::admit_write(std::uint64_t projected) {
  const std::unique_lock lock(state_->mutex);
  state_->check_writer();
  const auto end = state_->logical_end();
  if (projected < end) fail(Code::limit, "dense admission would reduce logical extent");
  state_->preflight(projected, state_->missing_slots(end, projected));
}

void DenseVolumeBacking::admit_range_write(std::uint64_t projected, std::uint64_t additional) {
  const std::unique_lock lock(state_->mutex);
  state_->check_writer();
  if (additional > projected) fail(Code::limit, "invalid dense range admission");
  state_->preflight(projected, additional / unit + (additional % unit != 0));
}

void DenseVolumeBacking::admit_contiguous_growth(std::uint64_t projected, std::uint64_t begin,
    std::uint64_t end) {
  const std::unique_lock lock(state_->mutex);
  state_->check_writer();
  if (begin > end || end > projected) fail(Code::limit, "invalid dense growth range");
  state_->preflight(projected, state_->missing_slots(begin, end));
}

void DenseVolumeBacking::check_contiguous_growth(std::uint64_t projected, std::uint64_t begin,
    std::uint64_t end) const {
  const std::shared_lock lock(state_->mutex);
  state_->check_writer();
  if (begin > end || end > projected) fail(Code::limit, "invalid dense growth range");
  state_->check_capacity(projected, state_->missing_slots(begin, end));
}

std::uint64_t DenseVolumeBacking::allocated_extent(std::uint64_t offset, std::uint64_t bytes) const {
  const std::shared_lock lock(state_->mutex);
  const auto limit = state_->geometry.logical_limit;
  if (offset > limit || bytes > limit - offset || offset % unit || bytes % unit)
    fail(Code::limit, "invalid dense allocation query");
  const auto next = state_->logical.lower_bound((offset + bytes) / unit);
  if (next == state_->logical.begin()) return 0;
  const auto end = (std::min)(offset + bytes, end_of(std::prev(next)) * unit);
  return end > offset ? end - offset : 0;
}

std::uint64_t DenseVolumeBacking::mapped_bytes(std::uint64_t offset, std::uint64_t bytes) const {
  const std::shared_lock lock(state_->mutex);
  const auto limit = state_->geometry.logical_limit;
  if (offset > limit || bytes > limit - offset || offset % unit || bytes % unit)
    fail(Code::limit, "invalid dense mapped-byte query");
  if (state_->fenced || state_->anchor.move || !state_->dirty_groups.empty())
    fail(Code::invalid_operation, "dense allocation accounting requires settled ownership");
  return *state_->mapped_slots(offset, offset + bytes) * unit;
}

std::optional<NativeDenseSealFootprint> DenseVolumeBacking::estimate_seal_footprint(DenseLogicalRange source,
    DenseLogicalRange advice, std::uint64_t sealed_bytes, std::uint64_t staging_bytes,
    std::optional<std::uint64_t> maximum_run_visits) const {
  return estimate_seal_footprints(source, advice, DenseSealCandidate{sealed_bytes, staging_bytes}, {},
      maximum_run_visits).file;
}

NativeDenseSealWorkspaceQuotes DenseVolumeBacking::estimate_seal_footprints(DenseLogicalRange source,
    DenseLogicalRange advice, std::optional<DenseSealCandidate> file, std::optional<DenseSealCandidate> private_memory,
    std::optional<std::uint64_t> maximum_run_visits) const {
  if ((!file && !private_memory) || maximum_run_visits == 0) return {};
  const std::shared_lock lock(state_->mutex);
  const auto limit = state_->geometry.logical_limit;
  const auto valid_range = [limit](DenseLogicalRange range) {
    return range.bytes && range.offset <= limit && range.bytes <= limit - range.offset &&
        range.offset % unit == 0 && range.bytes % unit == 0;
  };
  const auto valid_candidate = [source](const std::optional<DenseSealCandidate>& candidate) {
    return !candidate || (candidate->sealed_bytes && candidate->sealed_bytes <= candidate->staging_bytes &&
        candidate->staging_bytes <= source.bytes);
  };
  if (!valid_range(source) || !valid_range(advice) || !valid_candidate(file) || !valid_candidate(private_memory) ||
      (source.offset < advice.offset + advice.bytes && advice.offset < source.offset + source.bytes))
    fail(Code::invalid_operation, "invalid dense seal footprint geometry");
  if (state_->fenced || state_->anchor.move || state_->physical_writes_pending || state_->pending_release ||
      !state_->dirty_groups.empty())
    return {};
  const auto used = state_->used_slots;
  auto* run_visits = maximum_run_visits ? &*maximum_run_visits : nullptr;
  const auto source_slots = state_->mapped_slots(source.offset, source.offset + source.bytes, run_visits);
  if (!source_slots || !*source_slots) return {};
  const auto advice_mapped = state_->mapped_slots(advice.offset, advice.offset + advice.bytes, run_visits);
  if (!advice_mapped) return {};
  const auto advice_slots = advice.bytes / unit - *advice_mapped;
  const auto capacity = count_slots(state_->geometry.physical_limit);
  const auto rounded_slots = [](std::uint64_t bytes) { return 1 + (bytes - 1) / unit; };
  const auto packed = [capacity](std::uint64_t slots) -> std::optional<std::uint64_t> {
    if (slots > capacity) return {};
    return slot_end(slots);
  };
  const auto price = [&](const std::optional<DenseSealCandidate>& candidate) -> std::optional<NativeDenseSealFootprint> {
    if (!candidate) return {};
    const auto staging_slots = used + rounded_slots(candidate->staging_bytes);
    const auto staging = [&](std::uint64_t extra) -> std::optional<std::uint64_t> {
      const auto end = packed(staging_slots + extra);
      if (!end) return {};
      return (std::max)(state_->physical_end, *end);
    };
    const auto sealed_slots = used - *source_slots + rounded_slots(candidate->sealed_bytes);
    return NativeDenseSealFootprint{state_->physical_end, slot_end(used), advice_slots * unit,
        packed(sealed_slots), packed(sealed_slots + advice_slots), staging(0), staging(advice_slots)};
  };
  return {price(file), price(private_memory)};
}

std::optional<NativeDenseReclaimEstimate> DenseVolumeBacking::estimate_reclaim(DenseLogicalRange source,
    std::uint64_t append_end,std::uint64_t copy_end_bound,std::uint64_t protected_growth,
    std::optional<std::uint64_t> maximum_run_visits) const {
  if(maximum_run_visits==0)return {};
  const std::shared_lock lock(state_->mutex);
  const auto limit=state_->geometry.logical_limit;
  if(!state_->append_accounting_ready() || source.offset>limit ||
      source.bytes>limit-source.offset || source.offset%unit || source.bytes%unit ||
      !copy_end_bound || copy_end_bound>=append_end || append_end>source.bytes)return {};

  const auto used=state_->used_slots;
  const auto file_limit=state_->geometry.physical_limit;
  auto* run_visits=maximum_run_visits?&*maximum_run_visits:nullptr;
  const auto source_slots=state_->mapped_slots(source.offset,source.offset+source.bytes,run_visits);
  if(!source_slots || !*source_slots)return {};
  NativeDenseReclaimEstimate result{append_end,*source_slots*unit,copy_end_bound,state_->physical_end,file_limit};
  result.deferred_image_fits=protected_growth<=source.bytes-append_end;
  result.early_image_fits=protected_growth<=source.bytes-copy_end_bound;
  if(result.deferred_image_fits) {
    const auto append=state_->price_append(source,append_end,append_end+protected_growth,run_visits);
    if(!append)return {};
    result.deferred_file_end_bound=append->estimate.file_end_bound;
  }
  if(result.early_image_fits) {
    const auto full_slots=1+(copy_end_bound+protected_growth-1)/unit;
    result.early_file_end_bound=state_->file_end_bound(used,full_slots);
    const auto copy_peak=state_->file_end_bound(used,1+(copy_end_bound-1)/unit);
    const auto append_peak=state_->file_end_bound(used-*source_slots,full_slots);
    if(copy_peak && append_peak)result.early_file_end_after_release_bound=(std::max)(*copy_peak,*append_peak);
  }
  return result;
}

std::optional<NativeDenseAppendEstimate> DenseVolumeBacking::estimate_append(DenseLogicalRange source,
    std::uint64_t current_end,std::uint64_t required_end,std::uint64_t maximum_run_visits,
    std::optional<NativeDenseProviderSpace> provider_space) const {
  if(!maximum_run_visits)return {};
  const std::shared_lock lock(state_->mutex);
  const auto price=state_->checked_append_price(source,current_end,required_end,maximum_run_visits);
  if(!price)return {};
  return provider_space?state_->apply_provider_space(*price,*provider_space):price->estimate;
}

std::optional<NativeDenseAppendObservation> DenseVolumeBacking::observe_append(DenseLogicalRange source,
    std::uint64_t current_end,std::uint64_t required_end,std::uint64_t maximum_run_visits,
    const std::function<bool()>& can_sample) const {
  if(!maximum_run_visits)return {};
  const std::shared_lock lock(state_->mutex);
  const auto price=state_->checked_append_price(source,current_end,required_end,maximum_run_visits);
  if(!price || (can_sample && !can_sample()))return {};
  const auto provider=state_->sample_provider_space();
  if(!provider)return {};
  return NativeDenseAppendObservation{*provider,state_->apply_provider_space(*price,*provider)};
}

std::optional<DenseInteriorReclaimQuote> DenseVolumeBacking::estimate_interior_reclaim(
    std::span<const DenseLogicalRange> ranges,std::uint64_t maximum_work) const {
  if(ranges.empty() || ranges.size()>maximum_work)return {};
  const std::shared_lock lock(state_->mutex);
  if(!state_->append_accounting_ready())return {};
  auto run_visits=maximum_work-ranges.size();
  const auto limit=state_->geometry.logical_limit;
  std::uint64_t previous_end=0,retired=0;
  for(const auto range:ranges) {
    if(!valid_interior_range(range,previous_end,limit))return {};
    previous_end=range.offset+range.bytes;
    const auto mapped=state_->mapped_slots(range.offset,previous_end,&run_visits);
    if(!mapped)return {};
    retired+=*mapped;
  }
  return state_->price_interior_slots(retired);
}

DenseInteriorReclaimStep DenseVolumeBacking::advance_interior_reclaim(DenseInteriorReclaimCursor& cursor,
    std::uint64_t& work,std::size_t maximum_additional_ranges) const {
  if(cursor.ranges_.empty() || cursor.additional_retirement_.size()>maximum_additional_ranges)return {};
  const std::shared_lock lock(state_->mutex);
  const auto revision=state_->membership_revision;
  if(!state_->append_accounting_ready() || revision==maximum_sequence)return {};
  const auto owner=weak_from_this();
  if(!cursor.revision_) {
    cursor.revision_=revision;
    cursor.owner_=owner;
  } else if(*cursor.revision_!=revision || cursor.owner_.owner_before(owner) || owner.owner_before(cursor.owner_)) {
    return {};
  }

  constexpr DenseInteriorReclaimStep pending{DenseInteriorReclaimProgress::pending,{}};
  const auto& logical=state_->logical;
  const auto retirement_limit=(std::min)(cursor.maximum_retirement_slots_,slots_per_group);
  while(cursor.next_range_<cursor.ranges_.size()) {
    if(!cursor.next_slot_) {
      if(!work)return pending;
      --work;
      const auto range=cursor.ranges_[cursor.next_range_];
      if(!valid_interior_range(range,cursor.previous_end_,state_->geometry.logical_limit))return {};
      cursor.previous_end_=range.offset+range.bytes;
      cursor.next_slot_=range.offset/unit;
    }
    const auto last=cursor.previous_end_/unit;
    auto run=logical.upper_bound(*cursor.next_slot_);
    if(run!=logical.begin() && end_of(std::prev(run))>*cursor.next_slot_)--run;
    for(;run!=logical.end() && run->first<last;++run) {
      if(!work)return pending;
      --work;
      const auto end=(std::min)(last,end_of(run));
      const auto begin=(std::max)(run->first,*cursor.next_slot_);
      if(cursor.retirement_slots_<retirement_limit) {
        const auto group=group_at(run->second.target+begin-run->first);
        if(!cursor.retirement_group_ || *cursor.retirement_group_==group) {
          const auto count=(std::min)(end-begin,retirement_limit-cursor.retirement_slots_);
          const DenseLogicalRange range{begin*unit,count*unit};
          if(!cursor.retirement_group_) {
            cursor.retirement_group_=group;
            cursor.first_retirement_=range;
          } else {
            if(cursor.additional_retirement_.size()==maximum_additional_ranges)return {};
            cursor.additional_retirement_.push_back(range);
          }
          cursor.retirement_slots_+=count;
        }
      }
      cursor.retired_slots_+=end-begin;
      cursor.next_slot_=end;
    }
    cursor.next_slot_.reset();
    ++cursor.next_range_;
  }
  return {DenseInteriorReclaimProgress::complete,state_->price_interior_slots(cursor.retired_slots_)};
}

NativeDenseInteriorRetirementStep DenseVolumeBacking::retire_interior_batch(const DenseInteriorReclaimCursor& cursor) {
  using Progress=NativeDenseInteriorRetirementProgress;
  const std::unique_lock lock(state_->mutex);
  const auto owner=weak_from_this();
  if(!state_->append_accounting_ready() || state_->open_allocation || state_->verify_reopen_fences ||
      state_->membership_revision==maximum_sequence || cursor.revision_!=state_->membership_revision ||
      cursor.owner_.owner_before(owner) || owner.owner_before(cursor.owner_) ||
      cursor.next_range_!=cursor.ranges_.size() || cursor.next_slot_ || !cursor.retirement_group_)return {};
  const auto index=static_cast<std::size_t>(*cursor.retirement_group_);
  const auto& directory=state_->groups[index].directory;
  if(!directory.sequence || directory.sequence==maximum_sequence)return {};
  // Avoid a variable-length walk over empty groups in the allocation update.
  if(index && index+1==state_->occupied_groups && state_->groups[index-1].directory.physical.empty()) {
    std::uint64_t owned=0;
    for(const auto& [start,run]:directory.physical) {
      owned+=run.units;
      if(owned>cursor.retirement_slots_)break;
    }
    if(owned==cursor.retirement_slots_)return {};
  }
  try {
    state_->verify_allocation_anchors();
    state_->verify_directory_pair(index,directory.sequence);
    const auto directory_end=payload_start(index)*unit;
    if(directory_end>state_->admitted_end)state_->admit(directory_end);
  } catch(const std::runtime_error&) {
    return {};
  }
  try {
    const auto retire=[&](DenseLogicalRange range) {
      state_->remove(range.offset/unit,(range.offset+range.bytes)/unit);
    };
    retire(cursor.first_retirement_);
    for(const auto range:cursor.additional_retirement_)retire(range);
    state_->publish();
  } catch(...) {
    state_->fenced=true;
    return {Progress::failed,0,0};
  }
  return {Progress::complete,0,cursor.retirement_slots_*unit};
}

std::uint64_t DenseVolumeBacking::trailing_run_start(std::uint64_t begin, std::uint64_t end) const {
  if (begin > end || end > state_->geometry.logical_limit || begin % unit || end % unit)
    fail(Code::limit, "invalid dense retirement query");
  const std::shared_lock lock(state_->mutex);
  const auto next = state_->logical.lower_bound(end / unit);
  if (next == state_->logical.begin()) return end;
  const auto run = std::prev(next);
  if (end_of(run) * unit < end) return end;
  return (std::max)(begin, run->first * unit);
}

void DenseVolumeBacking::reclaim_range(std::uint64_t offset, std::uint64_t bytes) {
  state_->check_writer();
  const auto limit = state_->geometry.logical_limit;
  if (offset > limit || bytes > limit - offset || offset % unit || bytes % unit)
    fail(Code::limit, "invalid dense range retirement");
  if (!bytes) return;
  try {
    state_->begin_writes();
    const std::unique_lock lock(state_->mutex);
    state_->remove(offset / unit, (offset + bytes) / unit);
  } catch (...) {
    state_->fenced = true;
    throw;
  }
}

NativeDenseFileSpace DenseVolumeBacking::file_space() const {
  if (state_->fenced || state_->anchor.move || !state_->dirty_groups.empty())
    fail(Code::invalid_operation, "dense allocation accounting requires settled ownership");
  const auto retained = state_->retained_end();
  return {state_->physical_end, state_->geometry.physical_limit, state_->used_slots * unit,
      (count_slots(retained) - state_->used_slots) * unit,
      state_->physical_end > retained ? state_->physical_end - retained : 0,
      state_->file ? state_->file->allocated_file_bytes(state_->physical_end) : std::nullopt};
}

std::optional<NativeDenseProviderSpace> DenseVolumeBacking::observe_provider_space() const {
  const std::shared_lock lock(state_->mutex);
  return state_->sample_provider_space();
}

std::optional<NativeDenseOwnershipBinding> DenseVolumeBacking::ownership_binding() const {
  const std::shared_lock lock(state_->mutex);
  if(!state_->append_accounting_ready() || state_->membership_revision==maximum_sequence)return {};
  return NativeDenseOwnershipBinding{state_->membership_revision,state_->physical->content_revision()};
}
std::optional<NativeDenseOwnershipState> DenseVolumeBacking::observe_ownership_state(NativeDenseOwnershipBinding expected) const {
  const std::shared_lock lock(state_->mutex);
  if(!state_->append_accounting_ready() || state_->membership_revision==maximum_sequence ||
      expected!=NativeDenseOwnershipBinding{state_->membership_revision,state_->physical->content_revision()})return {};
  const auto provider=state_->sample_provider_space();
  if(!provider)return {};
  const auto space=file_space();
  if(provider->file_end!=space.file_end || state_->physical->content_revision()!=expected.provider_content_revision)return {};
  return NativeDenseOwnershipState{space,*provider,expected};
}

bool DenseVolumeBacking::tail_work_pending(std::uint64_t budget) const {
  return state_->tail_settled() &&
      (state_->anchor.move || state_->shorten_to(budget).has_value() || state_->tail_move(budget).has_value());
}

bool DenseVolumeBacking::tail_shorten_pending(std::uint64_t budget) const {
  return state_->tail_settled() && !state_->anchor.move && state_->shorten_to(budget).has_value();
}

bool DenseVolumeBacking::advance_tail(std::uint64_t budget) {
  if (!state_->tail_settled()) return false;
  const bool recovering = state_->anchor.move.has_value();
  const auto end = recovering ? std::optional<std::uint64_t>{} : state_->shorten_to(budget);
  const auto move = recovering || end ? std::optional<TailMove>{} : state_->tail_move(budget);
  if (!recovering && !end && !move) return false;
  try {
    state_->begin_writes();
    if (end) state_->shorten(*end);
    else if (move) state_->relocate(*move);
    return true;
  } catch (...) {
    state_->fenced = true;
    throw;
  }
}

} // namespace flitzfs::detail
