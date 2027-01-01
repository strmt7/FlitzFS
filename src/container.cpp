#include "flitzfs/container.hpp"
#include "zstd_frame.hpp"
#include "new_file_writer.hpp"
#include "ordinary_inspection_internal.hpp"
#include <optional>

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#ifdef FLITZFS_HAS_ZSTD
  #include <zstd.h>
  static_assert(flitzfs::detail::native_zstd_versions_supported(ZSTD_VERSION_NUMBER,ZSTD_VERSION_NUMBER),
      "Zstandard 1.6.0 or newer required");
#endif

namespace flitzfs {
namespace {
using Bytes = std::vector<std::uint8_t>;
#ifdef FLITZFS_HAS_ZSTD
bool legacy_zstd_ready() noexcept {
  return detail::native_zstd_versions_supported(ZSTD_VERSION_NUMBER,ZSTD_versionNumber());
}
#endif
constexpr std::array<std::uint8_t, 8> kMagic = {'F','L','F','S','0','0','0','1'};
constexpr std::array<std::uint8_t, 8> kFooterMagic = {'F','L','F','S','I','D','X','1'};
constexpr std::uint32_t kVersion = 1;
constexpr std::size_t kHeaderBytes = 40;
constexpr std::size_t kIndexEntryBytes = 32;
constexpr std::size_t kIndexReadBytes = 8192 * kIndexEntryBytes;
constexpr std::size_t kFooterBytes = 32;
constexpr std::uint32_t kMaxEncodedBytes = 2u * 1024u * 1024u;
constexpr std::uint64_t kMaxIndexBytes = kMaxChunks * kIndexEntryBytes;

struct WireEntry {
  std::uint64_t offset{};
  std::uint32_t stored{};
  std::uint32_t decoded{};
  std::uint32_t crc{};
  std::uint8_t codec{};
};

[[noreturn]] void fail(const std::string& message) {
  throw std::runtime_error("FlitzFS: " + message);
}

void append_u32(Bytes& out, std::uint32_t n) {
  for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(n >> (8 * i)));
}
void append_u64(Bytes& out, std::uint64_t n) {
  for (int i = 0; i < 8; ++i) out.push_back(static_cast<std::uint8_t>(n >> (8 * i)));
}
std::uint32_t get_u32(const Bytes& a, std::size_t p) {
  if (p > a.size() || a.size() - p < 4) fail("truncated 32-bit field");
  std::uint32_t n = 0;
  for (int i = 0; i < 4; ++i) n |= std::uint32_t(a[p + static_cast<std::size_t>(i)]) << (8 * i);
  return n;
}
std::uint64_t get_u64(const Bytes& a, std::size_t p) {
  if (p > a.size() || a.size() - p < 8) fail("truncated 64-bit field");
  std::uint64_t n = 0;
  for (int i = 0; i < 8; ++i) n |= std::uint64_t(a[p + static_cast<std::size_t>(i)]) << (8 * i);
  return n;
}

constexpr auto kCrcTable = [] {
  std::array<std::uint32_t, 256> table{};
  for (std::uint32_t i = 0; i < 256; ++i) {
    std::uint32_t c = i;
    for (unsigned b = 0; b < 8; ++b) c = (c >> 1) ^ ((c & 1U) ? 0xedb88320U : 0U);
    table[i] = c;
  }
  return table;
}();
#if defined(FLITZFS_LEGACY_CRC32_SLICE4_R0)
// Explicit private CRC32-IEEE evaluation option. Default remains the exact
// scalar byte table; do not confuse this polynomial with iSCSI CRC32C.
static_assert(FLITZFS_LEGACY_CRC32_SLICE4_R0 == 1, "slice-by-four option requires value 1");
constexpr auto kCrcSlice4 = [] {
  std::array<std::array<std::uint32_t, 256>, 4> tables{};
  tables[0] = kCrcTable;
  for (std::size_t lane = 1; lane < tables.size(); ++lane)
    for (std::size_t i = 0; i < tables[lane].size(); ++i) {
      const auto c = tables[lane - 1][i];
      tables[lane][i] = kCrcTable[c & 0xffU] ^ (c >> 8);
    }
  return tables;
}();
#endif
std::uint32_t crc32(const std::uint8_t* data, std::size_t length, std::uint32_t previous = 0) noexcept {
  std::uint32_t crc = ~previous;
#if defined(FLITZFS_LEGACY_CRC32_SLICE4_R0)
  std::size_t i = 0;
  for (; length - i >= 4; i += 4) {
    // Explicit LE assembly: no unaligned access, aliasing, or native byte-order assumption.
    const std::uint32_t word = std::uint32_t{data[i]} |
        (std::uint32_t{data[i + 1]} << 8) | (std::uint32_t{data[i + 2]} << 16) |
        (std::uint32_t{data[i + 3]} << 24);
    const auto t = crc ^ word;
    crc = kCrcSlice4[3][t & 0xffU] ^ kCrcSlice4[2][(t >> 8) & 0xffU] ^
        kCrcSlice4[1][(t >> 16) & 0xffU] ^ kCrcSlice4[0][t >> 24];
  }
  for (; i < length; ++i)
    crc = kCrcTable[(crc ^ data[i]) & 0xffU] ^ (crc >> 8);
#else
  for (std::size_t i = 0; i < length; ++i)
    crc = kCrcTable[(crc ^ data[i]) & 0xffU] ^ (crc >> 8);
#endif
  return ~crc;
}

void read_exact(const ReadOnlyFile& file, Bytes& bytes, std::uint64_t offset, std::size_t length) {
  bytes.resize(length);
  file.read_exact_at(offset, bytes.data(), length);
}

void validate_chunk_size(std::uint32_t value) {
  if (value < kMinChunkBytes || value > kMaxChunkBytes || (value & (value - 1U)) != 0U)
    fail("chunk size must be a power of two between 4 KiB and 1 MiB");
}

struct HeaderFields { std::uint32_t chunk_size; std::uint64_t logical, count; };
HeaderFields read_header_fields(const Bytes& header, std::uint64_t max_index_bytes) {
  if (!std::equal(kMagic.begin(), kMagic.end(), header.begin())) fail("bad container magic");
  if (get_u32(header, 8) != kVersion) fail("unsupported container version");
  const auto chunk_size = get_u32(header, 12);
  validate_chunk_size(chunk_size);
  const auto logical = get_u64(header, 16);
  const auto count = get_u64(header, 24);
  if (get_u64(header, 32) != 0) fail("unsupported header flags");
  if (count > kMaxChunks || count != logical / chunk_size + (logical % chunk_size != 0 ? 1U : 0U))
    fail("invalid or excessive chunk count");
  if (count * kIndexEntryBytes > max_index_bytes)
    fail("container exceeds index admission budget");
  return {chunk_size, logical, count};
}
struct FooterFields { std::uint64_t index_offset, index_size; std::uint32_t index_crc; };
FooterFields read_footer_fields(const Bytes& footer, std::uint64_t file_size, std::uint64_t count) {
  if (!std::equal(kFooterMagic.begin(), kFooterMagic.end(), footer.begin())) fail("bad or missing commit footer");
  const auto index_offset = get_u64(footer, 8);
  const auto index_size = get_u64(footer, 16);
  const auto index_crc = get_u32(footer, 24);
  if (get_u32(footer, 28) != 0 || index_size > kMaxIndexBytes ||
      index_size != count * kIndexEntryBytes || index_offset < kHeaderBytes ||
      index_offset > file_size - kFooterBytes ||
      index_size != (file_size - kFooterBytes) - index_offset)
    fail("index boundary or reserved field invalid");
  return {index_offset, index_size, index_crc};
}

Bytes make_header(std::uint32_t chunk, std::uint64_t logical, std::uint64_t count) {
  Bytes b(kMagic.begin(), kMagic.end());
  append_u32(b, kVersion);
  append_u32(b, chunk);
  append_u64(b, logical);
  append_u64(b, count);
  append_u64(b, 0);
  if (b.size() != kHeaderBytes) fail("internal header size mismatch");
  return b;
}
void serialize_entry(Bytes& index, const WireEntry& e) {
  append_u64(index, e.offset);
  append_u32(index, e.stored);
  append_u32(index, e.decoded);
  append_u32(index, e.crc);
  index.push_back(e.codec);
  index.push_back(0);
  index.push_back(0);
  index.push_back(0);
  append_u64(index, 0);
}

class ChunkEncoder {
 public:
  std::span<const std::uint8_t> encode(const Bytes& decoded, int level, std::uint8_t& codec) {
    codec = 0;
#ifdef FLITZFS_HAS_ZSTD
    if (!legacy_zstd_ready()) fail("unsafe or mismatched Zstandard runtime");
    if (!context_) {
      context_.reset(ZSTD_createCCtx());
      if (!context_) fail("cannot allocate Zstd encoder context");
    }
    encoded_.resize(ZSTD_compressBound(decoded.size()));
    // Each call starts an independent frame with the same parameters as
    // ZSTD_compress. Only the allocation workspace is shared across chunks.
    const auto n = ZSTD_compressCCtx(context_.get(), encoded_.data(), encoded_.size(),
                                    decoded.data(), decoded.size(), level);
    if (ZSTD_isError(n)) fail("Zstd compressor failed");
    if (n + 16 < decoded.size()) {
      codec = 1;
      return {encoded_.data(), n};
    }
#else
    (void)level;
#endif
    // The caller writes before reusing decoded; raw fallback needs no copy.
    return decoded;
  }
 private:
#ifdef FLITZFS_HAS_ZSTD
  std::unique_ptr<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)> context_{nullptr, &ZSTD_freeCCtx};
  Bytes encoded_;
#endif
};

} // namespace

struct Reader::DecodeState {
  Bytes stored;
#ifdef FLITZFS_HAS_ZSTD
  std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context{nullptr, &ZSTD_freeDCtx};
#endif
};

Reader::Reader(ReadOnlyFile file, ContainerInfo info, std::vector<Entry> entries)
  : file_(std::move(file)), info_(info), entries_(std::move(entries)) {}
Reader::Reader(Reader&& other) noexcept
  : file_(std::move(other.file_)), info_(std::exchange(other.info_, ContainerInfo{})),
    entries_(std::move(other.entries_)), decode_state_(std::move(other.decode_state_)),
    cached_index_(std::exchange(other.cached_index_, static_cast<std::size_t>(-1))),
    cached_chunk_(std::move(other.cached_chunk_)) {}
Reader& Reader::operator=(Reader&& other) noexcept {
  if (this != &other) {
    file_ = std::move(other.file_);
    info_ = std::exchange(other.info_, ContainerInfo{});
    entries_ = std::move(other.entries_);
    decode_state_ = std::move(other.decode_state_);
    cached_index_ = std::exchange(other.cached_index_, static_cast<std::size_t>(-1));
    cached_chunk_ = std::move(other.cached_chunk_);
  }
  return *this;
}
Reader::~Reader() = default;

namespace {
#ifdef FLITZFS_HAS_ZSTD
void decode_payload(const Bytes& stored, std::span<std::byte> decoded, ZSTD_DCtx* context) {
  if (!legacy_zstd_ready()) fail("unsafe or mismatched Zstandard runtime");
  // Single-shot decompression has bounded output but windowLogMax only governs
  // streaming. Check the authored single-frame size and reject concatenated frames.
  if(!detail::native_zstd_frame(std::as_bytes(std::span<const std::uint8_t>(stored)))) fail("Zstd chunk has noncanonical frame magic");
  const auto frame_bytes = ZSTD_findFrameCompressedSize(stored.data(), stored.size());
  if (ZSTD_isError(frame_bytes) || frame_bytes != stored.size())
    fail("Zstd chunk must contain exactly one complete frame");
  const auto frame_decoded = ZSTD_getFrameContentSize(stored.data(), stored.size());
  if (frame_decoded != static_cast<unsigned long long>(decoded.size()))
    fail("Zstd frame content size disagrees with chunk index");
  const auto n = ZSTD_decompressDCtx(context, decoded.data(), decoded.size(), stored.data(), stored.size());
  if (ZSTD_isError(n) || n != decoded.size()) fail("Zstd block decompression failed");
}
#endif
} // namespace

ContainerInfo pack_new(const std::filesystem::path& input, const std::filesystem::path& output,
                       const PackOptions& options) {
#ifdef FLITZFS_HAS_ZSTD
  // A configured but mismatched runtime is an integration error, not
  // permission to create a differently encoded file or partially publish it.
  if (!legacy_zstd_ready()) fail("unsafe or mismatched Zstandard runtime");
#endif
  validate_chunk_size(options.chunk_bytes);
  if (options.zstd_level < 1 || options.zstd_level > 5) fail("CPU Zstd level limited to [1,5] in the safety prototype");
  if (options.max_input_bytes > kMaxExplicitInputBytes || options.max_input_bytes == 0)
    fail("input budget must be between 1 byte and 4 GiB");
  auto source = ReadOnlyFile::open(input);
  const auto logical = source.size();
  if (logical > options.max_input_bytes) fail("input exceeds explicitly configured size budget");
  const auto count = logical / options.chunk_bytes + (logical % options.chunk_bytes != 0 ? 1U : 0U);
  if (count > kMaxChunks) fail("source exceeds chunk-index resource budget");

  // Check worst-case raw payload + index before exclusive creation.
  // Compression will never increase stored payload size because raw fallback is used.
  const auto maximum_output_bytes=logical + count * kIndexEntryBytes + kHeaderBytes + kFooterBytes;
  detail::ensure_capacity_for_new_file(output, maximum_output_bytes);
  // Exclusive creation happens after validation; no path is replaced or deleted.
  detail::NewFileWriter target(output,maximum_output_bytes);
  const auto header = make_header(options.chunk_bytes, logical, count);
  target.write(header.data(), header.size());
  Bytes index;
  index.reserve(static_cast<std::size_t>(count * kIndexEntryBytes));
  std::uint64_t next_offset = kHeaderBytes;
  std::uint64_t zstd_count = 0;
  std::uint64_t remaining = logical;
  Bytes decoded;
  ChunkEncoder encoder;
  for (std::uint64_t i = 0; i < count; ++i) {
    const auto n = static_cast<std::uint32_t>((std::min)(remaining, std::uint64_t(options.chunk_bytes)));
    read_exact(source, decoded, logical - remaining, n);
    std::uint8_t codec = 0;
    const auto encoded = encoder.encode(decoded, options.zstd_level, codec);
    if (encoded.empty() || encoded.size() > kMaxEncodedBytes) fail("invalid encoded block size");
    WireEntry e{next_offset, static_cast<std::uint32_t>(encoded.size()), n, crc32(decoded.data(), decoded.size()), codec};
    target.write(encoded.data(), encoded.size());
    serialize_entry(index, e);
    next_offset += encoded.size();
    remaining -= n;
    if (codec == 1) ++zstd_count;
  }
  if (remaining != 0 || index.size() != count * kIndexEntryBytes) fail("internal index size mismatch");
  const auto index_offset = next_offset;
  target.write(index.data(), index.size());
  Bytes footer(kFooterMagic.begin(), kFooterMagic.end());
  append_u64(footer, index_offset);
  append_u64(footer, static_cast<std::uint64_t>(index.size()));
  append_u32(footer, crc32(index.data(), index.size()));
  append_u32(footer, 0);
  if (footer.size() != kFooterBytes) fail("internal footer size mismatch");
  target.write(footer.data(), footer.size());
  target.flush();
  return {options.chunk_bytes, logical, next_offset + index.size() + footer.size(), count, zstd_count};
}

detail::FormatEvidence detail::probe_container_envelope(const ReadOnlyFile& file, std::uint64_t logical_bytes,
                                                        std::uint64_t max_index_bytes) {
  const auto size = file.size();
  if (size < kFooterBytes) return {};
  Bytes header, footer;
  if (size >= kHeaderBytes) read_exact(file, header, 0, kHeaderBytes);
  read_exact(file, footer, size - kFooterBytes, kFooterBytes);
  const bool hm = header.size() == kHeaderBytes && std::equal(kMagic.begin(), kMagic.end(), header.begin());
  const bool fm = std::equal(kFooterMagic.begin(), kFooterMagic.end(), footer.begin());
  if (!hm && !fm) return {};
  // Independent placement and framing are needed to distinguish a credible torn format
  // from mere marker bytes inside an unrelated format. No I/O takes place in these checks.
  std::optional<HeaderFields> fields;
  if (hm) {
    try { fields = read_header_fields(header, kMaxIndexBytes); }
    catch (const std::runtime_error&) { /* Invalid framing is not a verified header. */ }
  }
  const auto offset = get_u64(footer, 8), index_bytes = get_u64(footer, 16);
  const bool footer_shape = fm && !get_u32(footer, 28) && index_bytes <= kMaxIndexBytes &&
      index_bytes % kIndexEntryBytes == 0 && offset >= kHeaderBytes && offset <= size - kFooterBytes &&
      index_bytes == size - kFooterBytes - offset;
  if (!fields || !fm) return {fields.has_value() || footer_shape || (hm && fm), false};
  if (!footer_shape || index_bytes != fields->count * kIndexEntryBytes) return {true, false};
  (void) read_footer_fields(footer, size, fields->count);
  if (index_bytes > max_index_bytes || fields->logical > logical_bytes)
    fail("ordinary-file container exceeds admitted index or logical bytes");
  return {true, true};
}

Reader Reader::open(const std::filesystem::path& container, std::uint64_t max_index_bytes) {
  if (max_index_bytes > kMaxIndexBytes) fail("index admission budget exceeds hard limit");
  return parse_admitted(ReadOnlyFile::open(container), max_index_bytes);
}

ContainerInfo Reader::verify_pinned(ReadOnlyFile file, std::uint64_t max_logical_bytes,
                                    std::uint64_t max_index_bytes) {
  if (max_index_bytes > kMaxIndexBytes) fail("index admission budget exceeds hard limit");
  if (max_logical_bytes == 0 || max_logical_bytes > kMaxExplicitInputBytes)
    fail("invalid logical verification budget");
  file.verify_shared_pin();
  auto reader = parse_admitted(std::move(file), max_index_bytes);
  if (reader.info_.logical_bytes > max_logical_bytes) fail("verification exceeds logical byte budget");
  reader.verify_all();
  reader.file_.verify_shared_pin();
  return reader.info_;
}

Reader Reader::parse_admitted(ReadOnlyFile f, std::uint64_t max_index_bytes) {
  const auto file_size = f.size();
  if (file_size < kHeaderBytes + kFooterBytes) fail("container is too short");

  Bytes header;
  read_exact(f, header, 0, kHeaderBytes);
  const auto [chunk_size, logical, count] = read_header_fields(header, max_index_bytes);
  Bytes footer;
  read_exact(f, footer, file_size - kFooterBytes, kFooterBytes);
  const auto [index_offset, index_size, index_crc] = read_footer_fields(footer, file_size, count);

  Bytes index;
  std::vector<Entry> entries;
  entries.reserve(static_cast<std::size_t>(count));
  std::uint64_t expected_offset = kHeaderBytes;
  std::uint64_t decoded_total = 0;
  std::uint64_t zstd_count = 0;
  std::uint32_t checksum = 0;
  bool invalid_descriptor = false;
  for (std::uint64_t checked = 0; checked < index_size;) {
    const auto length = static_cast<std::size_t>((std::min)(index_size - checked, std::uint64_t(kIndexReadBytes)));
    read_exact(f, index, index_offset + checked, length);
    checked += length;
    checksum = crc32(index.data(), index.size(), checksum);
    if (invalid_descriptor) continue;
    for (std::size_t p = 0; p < index.size(); p += kIndexEntryBytes) {
      const auto offset = get_u64(index, p);
      const auto stored = get_u32(index, p + 8);
      const auto decoded = get_u32(index, p + 12);
      const auto check = get_u32(index, p + 16);
      const auto codec = index[p + 20];
      const auto expected_decoded = static_cast<std::uint32_t>((std::min)(logical - decoded_total, std::uint64_t(chunk_size)));
      if (offset != expected_offset || stored == 0 || stored > kMaxEncodedBytes ||
          decoded != expected_decoded || (codec != 0 && codec != 1) ||
          (codec == 0 && stored != decoded) ||
          index[p + 21] != 0 || index[p + 22] != 0 || index[p + 23] != 0 ||
          get_u64(index, p + 24) != 0 ||
          expected_offset > index_offset || stored > index_offset - expected_offset) {
        invalid_descriptor = true;
        break;
      }
      entries.push_back({offset, stored, decoded, check, codec});
      expected_offset += stored;
      decoded_total += decoded;
      if (codec == 1) ++zstd_count;
    }
  }
  // Keep the checksum diagnosis when corrupted bytes also break a descriptor.
  if (checksum != index_crc) fail("index checksum mismatch");
  if (invalid_descriptor) fail("invalid block descriptor");
  if (expected_offset != index_offset || decoded_total != logical) fail("index spans do not match container");
  ContainerInfo info{chunk_size, logical, file_size, count, zstd_count};
  return Reader(std::move(f), info, std::move(entries));
}

void Reader::read_chunk(std::size_t index) {
  // A failed read must never retain a cache identity for overwritten bytes.
  cached_index_ = static_cast<std::size_t>(-1);
  if (index >= entries_.size()) fail("chunk out of range");
  const auto& e = entries_[index];
#ifdef FLITZFS_HAS_ZSTD
  // Raw legacy chunks remain recoverable without the incompatible codec.
  if (e.codec != 0 && !legacy_zstd_ready()) fail("unsafe or mismatched Zstandard runtime");
#endif
  cached_chunk_.resize(e.decoded_bytes);
  if (e.codec == 0) {
    // Descriptor admission already established equal stored/decoded extents.
    file_.read_exact_at(e.offset, cached_chunk_.data(), cached_chunk_.size());
  } else {
#ifdef FLITZFS_HAS_ZSTD
    if (!decode_state_) decode_state_ = std::make_unique<DecodeState>();
    auto& state = *decode_state_;
    read_exact(file_, state.stored, e.offset, e.stored_bytes);
    if (!state.context) {
      state.context.reset(ZSTD_createDCtx());
      if (!state.context) fail("cannot allocate Zstd decoder context");
    }
    try {
      decode_payload(state.stored, cached_chunk_, state.context.get());
    } catch (...) {
      // Do not reuse state left by an unsuccessful codec operation.
      state.context.reset();
      throw;
    }
#else
    fail("container needs Zstandard; this build was compiled without it");
#endif
  }
  if (crc32(reinterpret_cast<const std::uint8_t*>(cached_chunk_.data()), cached_chunk_.size()) != e.crc32)
    fail("chunk CRC mismatch");
  cached_index_ = index;
}

std::vector<std::byte> Reader::read(std::uint64_t offset, std::uint32_t length) {
  // A verified container, even an empty logical one, has both a header and footer.
  // ReadOnlyFile transfers the handle and resets the source's physical size to zero.
  if (!file_.size()) fail("moved-from container reader");
  if (length > kMaxSingleReadBytes) fail("read request exceeds 4 MiB budget");
  if (offset > info_.logical_bytes || length > info_.logical_bytes - offset)
    fail("read exceeds logical end of container");
  std::vector<std::byte> result(length);
  std::uint64_t current = offset;
  std::size_t destination = 0;
  while (destination < result.size()) {
    const auto block_index = static_cast<std::size_t>(current / info_.chunk_bytes);
    const auto within = static_cast<std::size_t>(current % info_.chunk_bytes);
    if (cached_index_ != block_index) {
      read_chunk(block_index);
    }
    if (within >= cached_chunk_.size()) fail("read offset outside decoded block");
    const auto amount = (std::min)(result.size() - destination, cached_chunk_.size() - within);
    std::memcpy(result.data() + destination, cached_chunk_.data() + within, amount);
    destination += amount;
    current += amount;
  }
  return result;
}

void Reader::verify_all() {
  if (!file_.size()) fail("moved-from container reader");
  // Always touch the backing payloads rather than relying on the small read cache.
  cached_index_ = static_cast<std::size_t>(-1);
  cached_chunk_.clear();
  for (std::size_t i = 0; i < entries_.size(); ++i) read_chunk(i);
  cached_index_ = static_cast<std::size_t>(-1);
  cached_chunk_.clear();
}

void Reader::extract_new(const std::filesystem::path& output, std::uint64_t max_output_bytes) {
  if (!file_.size()) fail("moved-from container reader");
  if (max_output_bytes == 0 || max_output_bytes > kMaxExplicitInputBytes ||
      info_.logical_bytes > max_output_bytes) fail("extraction exceeds configured size budget");
  detail::ensure_capacity_for_new_file(output, info_.logical_bytes);
  // Verify first: on known corruption, refuse before creating any output.
  // Concurrent modification of the backing file remains outside this preview's guarantees.
  verify_all();
  detail::NewFileWriter target(output,info_.logical_bytes);
  for (std::size_t i = 0; i < entries_.size(); ++i) {
    read_chunk(i);
    target.write(cached_chunk_.data(), cached_chunk_.size());
  }
  target.flush();
}

} // namespace flitzfs
