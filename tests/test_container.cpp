#include "flitzfs/container.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

#ifdef FLITZFS_TEST_HAS_ZSTD
#include <zstd.h>
#endif

#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;

struct TempScope {
  fs::path dir;
  std::vector<fs::path> created;
  TempScope() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (int i = 0; i < 50; ++i) {
      const auto candidate = fs::temp_directory_path() /
        ("flitzfs-owned-test-" + std::to_string(stamp) + "-" + std::to_string(i));
      if (fs::create_directory(candidate)) { dir = candidate; break; }
    }
    if (dir.empty()) throw std::runtime_error("unable to create exclusive test directory");
  }
  fs::path name(const std::string& filename) {
    fs::path p = dir / filename;
    created.push_back(p);
    return p;
  }
  ~TempScope() {
    // Delete only individually recorded files inside our exclusively-created directory.
    // Never call recursive remove_all, never delete a user-supplied path.
    for (const auto& p : created) { std::error_code ec; fs::remove(p, ec); }
    std::error_code ec; fs::remove(dir, ec);
  }
};

void require(bool result, const std::string& description) {
  if (!result) throw std::runtime_error("TEST FAILED: " + description);
}
void expect_failure(const std::function<void()>& action, const std::string& description) {
  try { action(); }
  catch (const std::exception&) { return; }
  throw std::runtime_error("TEST FAILED (accepted unsafe input): " + description);
}
void put(const fs::path& p, const std::vector<unsigned char>& bytes) {
  std::ofstream output(p, std::ios::binary | std::ios::trunc);
  require(bool(output), "opening test source");
  output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  require(bool(output), "writing test source");
}
std::vector<unsigned char> load(const fs::path& p) {
  std::ifstream input(p, std::ios::binary | std::ios::ate);
  require(bool(input), "opening test result");
  const auto n = input.tellg();
  require(n >= 0, "test result size");
  std::vector<unsigned char> result(static_cast<std::size_t>(n));
  input.seekg(0);
  input.read(reinterpret_cast<char*>(result.data()), n);
  require(bool(input) || n == 0, "reading test result");
  return result;
}
void alter_byte(const fs::path& p, std::uint64_t position) {
  std::fstream f(p, std::ios::binary | std::ios::in | std::ios::out);
  require(bool(f), "open test file for intentional corruption");
  f.seekg(static_cast<std::streamoff>(position));
  char value = 0;
  f.get(value);
  require(bool(f), "read test byte");
  f.seekp(static_cast<std::streamoff>(position));
  value = static_cast<char>(static_cast<unsigned char>(value) ^ 0xa5u);
  f.put(value);
  require(bool(f), "mutate test byte");
}
std::uint64_t test_u64le(const std::vector<unsigned char>& data, std::size_t at) {
  std::uint64_t out = 0;
  for (unsigned i = 0; i < 8; ++i) out |= std::uint64_t(data[at + i]) << (8 * i);
  return out;
}
std::uint32_t test_crc32(const unsigned char* data, std::size_t length) {
  std::uint32_t crc = 0xffffffffU;
  for (std::size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (unsigned b = 0; b < 8; ++b) crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0U);
  }
  return ~crc;
}
void forge_index_field(const fs::path& original, const fs::path& target, std::size_t field) {
  auto bytes = load(original);
  const std::size_t footer = bytes.size() - 32;
  const auto start = static_cast<std::size_t>(test_u64le(bytes, footer + 8));
  const auto size = static_cast<std::size_t>(test_u64le(bytes, footer + 16));
  require(start + size == footer && field < size, "index fixture boundaries");
  bytes[start + field] ^= 0x5bu;
  const auto crc = test_crc32(bytes.data() + start, size);
  for (unsigned i = 0; i < 4; ++i) bytes[footer + 24 + i] = static_cast<unsigned char>(crc >> (i * 8));
  put(target, bytes);
}

std::vector<unsigned char> make_pattern(std::size_t size) {
  std::vector<unsigned char> bytes(size);
  for (std::size_t i = 0; i < size; ++i) {
    bytes[i] = static_cast<unsigned char>((i % 8192 < 5000) ? 'A' + (i % 7) : '0' + (i % 10));
  }
  return bytes;
}
std::vector<unsigned char> make_noise(std::size_t size) {
  std::vector<unsigned char> bytes(size);
  std::uint32_t x = 0xf2133c17u;
  for (auto& c : bytes) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; c = static_cast<unsigned char>(x); }
  return bytes;
}
void compare_range(flitzfs::Reader& r, const std::vector<unsigned char>& source,
                   std::uint64_t offset, std::uint32_t n) {
  const auto result = r.read(offset, n);
  require(result.size() == n, "range size");
  for (std::uint32_t i = 0; i < n; ++i)
    require(std::to_integer<unsigned char>(result[i]) == source[static_cast<std::size_t>(offset) + i], "range contents");
}

void expect_moved_reader(flitzfs::Reader& reader, const fs::path& refused) {
  const auto& info = reader.info();
  require(info.chunk_bytes == 0 && info.logical_bytes == 0 && info.container_bytes == 0 &&
          info.chunk_count == 0 && info.zstd_chunk_count == 0, "moved-from reader clears metadata");
  const auto reject_moved = [&](const std::function<void()>& operation) {
    try { operation(); }
    catch (const std::runtime_error& error) {
      require(std::string_view(error.what()) == "FlitzFS: moved-from container reader",
              "moved-from reader refuses before other admission");
      return;
    }
    throw std::runtime_error("TEST FAILED: moved-from reader admitted an operation");
  };
  require(!fs::exists(refused), "moved-from extraction output initially absent");
  reject_moved([&] { (void)reader.read(0, 0); });
  reject_moved([&] { (void)reader.read(0, 1); });
  reject_moved([&] { reader.verify_all(); });
  reject_moved([&] { reader.extract_new(refused); });
  reject_moved([&] { reader.extract_new({}, 0); });
  require(!fs::exists(refused), "moved-from extraction creates no output");
}

void assign_reader(flitzfs::Reader& destination, flitzfs::Reader& source) {
  destination = std::move(source);
}

void check_index_windows(TempScope& tmp) {
  constexpr std::size_t chunk_bytes = 4096;
  constexpr std::size_t full_chunks = 8192;
  constexpr std::size_t tail_bytes = 37;
  const auto plain = tmp.name("window-input");
  const auto archive = tmp.name("window-index.flfs");
  {
    std::ofstream output(plain, std::ios::binary);
    require(bool(output), "open index-window source");
    std::array<char, chunk_bytes> block{};
    for (std::size_t chunk = 0; chunk < full_chunks; ++chunk) {
      block.fill(chunk + 1 == full_chunks ? 'B' : 'A');
      output.write(block.data(), static_cast<std::streamsize>(block.size()));
    }
    block.fill('C');
    output.write(block.data(), tail_bytes);
    output.close();
    require(bool(output), "write index-window source");
  }
  const auto info = flitzfs::pack_new(plain, archive, {chunk_bytes, 1});
  require(info.chunk_count == full_chunks + 1, "index-window fixture crosses a full index window");
  {
    auto reader = flitzfs::Reader::open(archive);
    const auto boundary = reader.read(chunk_bytes * full_chunks - 3, 3 + tail_bytes);
    require(boundary.size() == 3 + tail_bytes, "read across index windows");
    for (std::size_t i = 0; i < boundary.size(); ++i)
      require(boundary[i] == (i < 3 ? std::byte{'B'} : std::byte{'C'}), "index-window boundary bytes");
  }
  const auto last_descriptor = fs::file_size(archive) - 64;
  alter_byte(archive, last_descriptor + 21);
  try { (void)flitzfs::Reader::open(archive); }
  catch (const std::runtime_error& error) {
    require(std::string_view(error.what()) == "FlitzFS: index checksum mismatch", "late index-window CRC diagnosis");
    return;
  }
  throw std::runtime_error("late index-window corruption was accepted");
}

void check_reused_workspaces(TempScope& tmp) {
  // Alternate entropy classes so reused state must handle compressed, raw and
  // short chunks without a dictionary or history dependency between frames.
  constexpr std::size_t chunk = 4096;
  auto bytes = make_noise(chunk * 8u + 137u);
  for (std::size_t block = 0; block < 8; block += 2)
    std::fill_n(bytes.begin() + static_cast<std::ptrdiff_t>(block * chunk), chunk,
                static_cast<unsigned char>('A' + block));
  const auto input = tmp.name("reuse-input");
  put(input, bytes);
  for (int level = 1; level <= 5; ++level) {
    flitzfs::PackOptions options;
    options.chunk_bytes = chunk;
    options.zstd_level = level;
    const auto archive = tmp.name("reuse-" + std::to_string(level) + ".flfs");
    const auto info = flitzfs::pack_new(input, archive, options);
    const auto wire = load(archive);
    const auto index = static_cast<std::size_t>(test_u64le(wire, wire.size() - 24u));
    require(info.chunk_count == 9, "mixed workspace chunk count");
    for (std::size_t block = 0; block < info.chunk_count; ++block) {
      const auto offset = static_cast<std::size_t>(test_u64le(wire, index + block * 32u));
      const auto logical = (std::min)(chunk, bytes.size() - block * chunk);
      const auto codec = wire[index + block * 32u + 20u];
      // Independent old one-shot encoder is the byte-compatibility oracle.
#ifdef FLITZFS_TEST_HAS_ZSTD
      std::vector<unsigned char> legacy(ZSTD_compressBound(logical));
      const auto size = ZSTD_compress(legacy.data(), legacy.size(), bytes.data() + block * chunk, logical, level);
      require(!ZSTD_isError(size), "legacy one-shot encoding");
      const bool compressed = size + 16 < logical;
      require(codec == (compressed ? 1 : 0), "unchanged raw fallback choice");
      if (compressed) {
        require(std::equal(legacy.begin(), legacy.begin() + static_cast<std::ptrdiff_t>(size),
                           wire.begin() + static_cast<std::ptrdiff_t>(offset)), "byte-identical independent Zstd frame");
      } else
#endif
      {
        require(codec == 0, "raw build or incompressible chunk");
        require(std::equal(bytes.begin() + static_cast<std::ptrdiff_t>(block * chunk),
                           bytes.begin() + static_cast<std::ptrdiff_t>(block * chunk + logical),
                           wire.begin() + static_cast<std::ptrdiff_t>(offset)), "byte-identical raw payload");
      }
    }
    auto reader = flitzfs::Reader::open(archive);
    reader.verify_all();
    for (std::size_t block = 9; block-- > 0;)
      compare_range(reader, bytes, block * chunk,
                    static_cast<std::uint32_t>((std::min)(chunk, bytes.size() - block * chunk)));
    auto moved = std::move(reader);
    expect_moved_reader(reader, tmp.name("move-ctor-refused-" + std::to_string(level)));
    // The transferred last-chunk cache must remain coherent before a scrub.
    compare_range(moved, bytes, 0, chunk);
    moved.verify_all();
    compare_range(moved, bytes, chunk - 5, 2u * chunk + 17u);
    auto assigned = flitzfs::Reader::open(archive);
    assigned = std::move(moved);
    expect_moved_reader(moved, tmp.name("move-assign-refused-" + std::to_string(level)));
    compare_range(assigned, bytes, 0, static_cast<std::uint32_t>(bytes.size()));
    assign_reader(assigned, assigned);
    compare_range(assigned, bytes, 0, static_cast<std::uint32_t>(bytes.size()));

    // Poison compressed frame B after successfully reading compressed frame A.
    // Failed B must neither expose A's stale cache identity nor poison the next
    // independent decode. Corruption exists before opening the backing handle.
    auto corrupted = wire;
    const auto bad_offset = static_cast<std::size_t>(test_u64le(wire, index + 2u * 32u));
    corrupted[bad_offset] ^= 0xffu;
    const auto damaged = tmp.name("reuse-bad-" + std::to_string(level) + ".flfs");
    put(damaged, corrupted);
    auto bad = flitzfs::Reader::open(damaged);
    compare_range(bad, bytes, 0, chunk);
    expect_failure([&] { (void)bad.read(2u * chunk, chunk); }, "corrupt reused-context frame");
    compare_range(bad, bytes, 0, chunk);
    compare_range(bad, bytes, 4u * chunk, chunk);
    expect_failure([&] { bad.verify_all(); }, "verification bypasses cache on corruption");
    compare_range(bad, bytes, 0, chunk);
    const auto refused = tmp.name("reuse-refused-" + std::to_string(level));
    expect_failure([&] { bad.extract_new(refused); }, "corruption refuses extraction before creation");
    require(!fs::exists(refused), "corrupt extraction creates no output");
    const auto restored = tmp.name("reuse-restored-" + std::to_string(level));
    assigned.extract_new(restored);
    require(load(restored) == bytes && load(input) == bytes, "workspace reuse preserves extraction and source");
  }
}

int main() {
  try {
    TempScope tmp;
    check_reused_workspaces(tmp);
    check_index_windows(tmp);
    const auto empty = tmp.name("empty-input");
    const auto empty_container = tmp.name("empty.flfs");
    const auto empty_result = tmp.name("empty-extracted");
    put(empty, {});
    const auto empty_info = flitzfs::pack_new(empty, empty_container);
    require(empty_info.chunk_count == 0 && empty_info.logical_bytes == 0, "empty info");
    auto r0 = flitzfs::Reader::open(empty_container);
    r0.verify_all();
    require(r0.read(0, 0).empty(), "empty range");
    expect_failure([&] { (void)r0.read(0, 1); }, "empty range beyond EOF");
    auto empty_moved = std::move(r0);
    expect_moved_reader(r0, tmp.name("empty-move-ctor-refused"));
    require(empty_moved.info().chunk_bytes == empty_info.chunk_bytes &&
            empty_moved.info().container_bytes == empty_info.container_bytes &&
            empty_moved.info().logical_bytes == 0, "empty verified container retains physical ownership");
    empty_moved.verify_all();
    require(empty_moved.read(0, 0).empty(), "moved-to empty range");
    r0 = std::move(empty_moved);
    expect_moved_reader(empty_moved, tmp.name("empty-move-assign-refused"));
    require(r0.info().chunk_bytes == empty_info.chunk_bytes &&
            r0.info().container_bytes == empty_info.container_bytes &&
            r0.info().logical_bytes == 0, "moved-from reader can be reinitialized");
    assign_reader(r0, r0);
    r0.verify_all();
    require(r0.read(0, 0).empty(), "self-moved valid empty range");
    r0.extract_new(empty_result);
    require(fs::file_size(empty_result) == 0, "empty extraction");

    const auto source = tmp.name("original-data");
    const auto archive = tmp.name("original.flfs");
    const auto restored = tmp.name("restored-data");
    const auto pattern = make_pattern(512u * 1024u + 137u);
    put(source, pattern);
    auto info = flitzfs::pack_new(source, archive);
    require(info.logical_bytes == pattern.size() && info.chunk_count == 5, "chunking");
    auto reader = flitzfs::Reader::open(archive);
    reader.verify_all();
    compare_range(reader, pattern, 0, 33);
    compare_range(reader, pattern, 128u * 1024u - 19u, 110);
    compare_range(reader, pattern, pattern.size() - 17u, 17);
    compare_range(reader, pattern, 0, static_cast<std::uint32_t>(pattern.size()));
    // Bounded property-style check of randomly placed independent requests.
    std::uint32_t x = 0x87b4d5a1u;
    for (unsigned trial = 0; trial < 120; ++trial) {
      x ^= x << 13; x ^= x >> 17; x ^= x << 5;
      const auto offset = static_cast<std::uint64_t>(x % pattern.size());
      const auto n = static_cast<std::uint32_t>((std::min)(std::uint64_t(1 + ((x >> 3) % 16384)),
                                                         static_cast<std::uint64_t>(pattern.size()) - offset));
      compare_range(reader, pattern, offset, n);
    }
    require(reader.read(pattern.size(), 0).empty(), "EOF zero range");
    expect_failure([&] { (void)reader.read(pattern.size(), 1); }, "range beyond EOF");
    expect_failure([&] { (void)reader.read(0, flitzfs::kMaxSingleReadBytes + 1u); }, "unbounded read");
    reader.extract_new(restored);
    require(load(restored) == pattern, "lossless extraction");

    const auto source_noise = tmp.name("noise-input");
    const auto archive_noise = tmp.name("noise.flfs");
    const auto noise = make_noise(245u * 1024u + 19u);
    put(source_noise, noise);
    auto noisy_info = flitzfs::pack_new(source_noise, archive_noise);
    require(noisy_info.logical_bytes == noise.size(), "noise size");
    auto rnoise = flitzfs::Reader::open(archive_noise);
    rnoise.verify_all();
    compare_range(rnoise, noise, 117u * 1024u, 60u * 1024u);

    const auto sentinel = tmp.name("sentinel-exists");
    put(sentinel, {1, 2, 3, 4});
    expect_failure([&] { (void)flitzfs::pack_new(source, sentinel); }, "pack must not overwrite");
    expect_failure([&] { reader.extract_new(sentinel); }, "extract must not overwrite");
    expect_failure([&] { (void)flitzfs::pack_new(source, source); }, "same input and output");
    require(load(sentinel) == std::vector<unsigned char>({1, 2, 3, 4}), "existing target stays unchanged");
    require(load(source) == pattern, "source stays unchanged");
    flitzfs::PackOptions tiny_budget;
    tiny_budget.max_input_bytes = 16;
    const auto refused_archive = tmp.dir / "budget-refused.flfs";
    expect_failure([&] { (void)flitzfs::pack_new(source, refused_archive, tiny_budget); }, "pack budget guard");
    require(!fs::exists(refused_archive), "budget failure creates no target");
    const auto refused_extract = tmp.dir / "extract-budget-refused";
    expect_failure([&] { reader.extract_new(refused_extract, 16); }, "extract budget guard");
    require(!fs::exists(refused_extract), "extract budget failure creates no target");
    for (std::uint32_t chunk : {4u*1024u, 64u*1024u, 1024u*1024u}) {
      flitzfs::PackOptions setting; setting.chunk_bytes = chunk;
      const auto variable = tmp.name("chunk-" + std::to_string(chunk) + ".flfs");
      (void)flitzfs::pack_new(source, variable, setting);
      auto v = flitzfs::Reader::open(variable);
      v.verify_all();
      compare_range(v, pattern, 2000, 17000);
    }

    const auto broken_data = tmp.name("broken-payload.flfs");
    fs::copy_file(archive, broken_data, fs::copy_options::none);
    alter_byte(broken_data, 40);
    auto broken_reader = flitzfs::Reader::open(broken_data);
    expect_failure([&] { broken_reader.verify_all(); }, "payload corruption detected");

    const auto broken_index = tmp.name("broken-index.flfs");
    fs::copy_file(archive, broken_index, fs::copy_options::none);
    alter_byte(broken_index, fs::file_size(broken_index) - 32u - 3u);
    expect_failure([&] { (void)flitzfs::Reader::open(broken_index); }, "index/footer corruption detected");

    // Forge index entries AND fix their CRC: descriptor checks must reject them
    // even when their accidental-corruption checksum is valid.
    for (std::size_t position : {0u, 8u, 12u, 20u, 21u, 24u}) {
      const auto forged = tmp.name("forged-descriptor-" + std::to_string(position) + ".flfs");
      forge_index_field(archive, forged, position);
      expect_failure([&] { (void)flitzfs::Reader::open(forged); }, "forged index descriptor rejection");
    }
    const auto forged_crc = tmp.name("forged-block-crc.flfs");
    forge_index_field(archive, forged_crc, 16);
    auto wrong_crc = flitzfs::Reader::open(forged_crc);
    expect_failure([&] { wrong_crc.verify_all(); }, "forged block CRC rejected on decode");

#ifndef _WIN32
    const auto source_link = tmp.name("source-symlink");
    fs::create_symlink(source, source_link);
    expect_failure([&] { (void)flitzfs::pack_new(source_link, tmp.dir / "symlink-output.flfs"); },
                   "symbolic input refused");
    const auto archive_link = tmp.name("archive-symlink");
    fs::create_symlink(archive, archive_link);
    expect_failure([&] { (void)flitzfs::Reader::open(archive_link); }, "symbolic container refused");
    const auto output_link = tmp.name("output-symlink");
    fs::create_symlink(sentinel, output_link);
    expect_failure([&] { (void)flitzfs::pack_new(source, output_link); }, "symbolic output never overwritten");
    require(load(sentinel) == std::vector<unsigned char>({1, 2, 3, 4}), "symbolic output target unchanged");
    // Two sibling private test roots. The directory symlink points only to
    // the other owned root; no user path, device or external namespace.
    {
      TempScope alias_target;
      require(alias_target.dir.parent_path() == tmp.dir.parent_path(), "owned sibling fixture roots");
      const auto target_witness=alias_target.name("witness.bin");
      const auto pack_elsewhere=alias_target.name("alias-pack.flfs");
      const auto extract_elsewhere=alias_target.name("alias-restore.bin");
      const auto traversal_elsewhere=alias_target.name("traversal-pack.flfs");
      put(target_witness,{7,11,13,17});
      const auto parent_alias=tmp.name("output-parent-symlink");
      fs::create_directory_symlink(alias_target.dir,parent_alias);
      require(fs::is_symlink(fs::symlink_status(parent_alias)), "symbolic parent fixture");
      expect_failure([&] { (void)flitzfs::pack_new(source,parent_alias/pack_elsewhere.filename()); },
                     "output parent symlink must not create elsewhere");
      require(!fs::exists(pack_elsewhere), "parent-symlink pack refusal creates no output");
      auto alias_reader=flitzfs::Reader::open(archive);
      expect_failure([&] { alias_reader.extract_new(parent_alias/extract_elsewhere.filename()); },
                     "restore parent symlink must not create elsewhere");
      require(!fs::exists(extract_elsewhere), "parent-symlink restore refusal creates no output");
      const auto traversed=tmp.dir/".."/alias_target.dir.filename()/traversal_elsewhere.filename();
      expect_failure([&] { (void)flitzfs::pack_new(source,traversed); }, "explicit parent traversal rejected");
      require(!fs::exists(traversal_elsewhere), "parent traversal pack refusal creates no output");
      const auto ordinary_pack=alias_target.name("ordinary-pack.flfs");
      const auto ordinary_restore=alias_target.name("ordinary-restore.bin");
      (void)flitzfs::pack_new(source,alias_target.dir/"."/ordinary_pack.filename());
      auto ordinary_reader=flitzfs::Reader::open(ordinary_pack);
      ordinary_reader.extract_new(ordinary_restore);
      require(load(ordinary_restore)==load(source), "ordinary sibling path roundtrip preserved");
      require(load(target_witness)==std::vector<unsigned char>({7,11,13,17}), "owned external sibling witness unchanged");
    }
#endif

    const auto incomplete = tmp.name("incomplete.flfs");
    fs::copy_file(archive, incomplete, fs::copy_options::none);
    fs::resize_file(incomplete, fs::file_size(incomplete) - 15u);
    expect_failure([&] { (void)flitzfs::Reader::open(incomplete); }, "missing commit footer");

    const auto fake_count = tmp.name("fake-count.flfs");
    fs::copy_file(archive, fake_count, fs::copy_options::none);
    alter_byte(fake_count, 26);
    expect_failure([&] { (void)flitzfs::Reader::open(fake_count); }, "tampered count rejected before allocation");

    for (std::uint64_t j = 0; j < 12u; ++j) {
      auto mutation = tmp.name("mutated-" + std::to_string(j) + ".flfs");
      fs::copy_file(archive, mutation, fs::copy_options::none);
      const auto extent = fs::file_size(mutation);
      require(std::in_range<std::uint64_t>(extent) && extent > j, "metadata mutation offset extent");
      const auto offset = j % 2u == 0u ? j : static_cast<std::uint64_t>(extent) - 1u - j;
      alter_byte(mutation, offset);
      expect_failure([&] { (void)flitzfs::Reader::open(mutation); }, "damaged metadata rejection");
    }


#ifndef _WIN32
    // The open must fail immediately on a FIFO, never blocking while waiting
    // for a peer. The fixture belongs exclusively to this test directory.
    const auto fifo = tmp.name("not-a-file-fifo");
    require(::mkfifo(fifo.c_str(), 0600) == 0, "create FIFO fixture");
    expect_failure([&] { (void)flitzfs::Reader::open(fifo); }, "FIFO is not an archive");
    expect_failure([&] { (void)flitzfs::pack_new(fifo, tmp.dir / "fifo-refused.flfs"); }, "FIFO is not an input");
    require(!fs::exists(tmp.dir / "fifo-refused.flfs"), "FIFO refusal creates no output");

    // Once opened, reads refer to the same OS file handle even after rename.
    const auto pinned = tmp.name("pin-before-rename.flfs");
    const auto renamed = tmp.name("pinned-after-rename.flfs");
    fs::copy_file(archive, pinned, fs::copy_options::none);
    auto pinned_reader = flitzfs::Reader::open(pinned);
    fs::rename(pinned, renamed);
    compare_range(pinned_reader, pattern, 128u * 1024u - 10u, 37u);
#endif

    // Forge a valid metadata index that points to a zstd frame plus trailing
    // garbage. A single frame is required: valid CRC metadata is not enough.
    const auto single_input = tmp.name("one-frame-input");
    const auto single_archive = tmp.name("one-frame.flfs");
    put(single_input, make_pattern(64u * 1024u));
    const auto single_info = flitzfs::pack_new(single_input, single_archive);
    if (single_info.zstd_chunk_count == 1) {
      auto bytes = load(single_archive);
      const auto old_footer = bytes.size() - 32u;
      const auto old_index = static_cast<std::size_t>(test_u64le(bytes, old_footer + 8u));
      require(bytes[old_index + 20u] == 1u, "single-frame test uses zstd");
      bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(old_index), 0xffu);
      const auto index = old_index + 1u;
      const auto footer = old_footer + 1u;
      const auto encoded = static_cast<std::uint32_t>(bytes[index + 8u]) |
          (static_cast<std::uint32_t>(bytes[index + 9u]) << 8) |
          (static_cast<std::uint32_t>(bytes[index + 10u]) << 16) |
          (static_cast<std::uint32_t>(bytes[index + 11u]) << 24);
      for (unsigned i = 0; i < 4; ++i)
        bytes[index + 8u + i] = static_cast<unsigned char>((encoded + 1u) >> (8u * i));
      for (unsigned i = 0; i < 8; ++i)
        bytes[footer + 8u + i] = static_cast<unsigned char>(static_cast<std::uint64_t>(index) >> (8u * i));
      const auto crc = test_crc32(bytes.data() + index, 32u);
      for (unsigned i = 0; i < 4; ++i)
        bytes[footer + 24u + i] = static_cast<unsigned char>(crc >> (8u * i));
      const auto trailing = tmp.name("trailing-frame-garbage.flfs");
      put(trailing, bytes);
      auto malformed = flitzfs::Reader::open(trailing);
      expect_failure([&] { malformed.verify_all(); }, "trailing zstd bytes rejected");
    }

    expect_failure([&] { flitzfs::PackOptions bad; bad.chunk_bytes = 12345; (void)flitzfs::pack_new(source, tmp.dir / "bad.flfs", bad); }, "bad chunk size");
    expect_failure([&] { flitzfs::PackOptions bad; bad.zstd_level = 99; (void)flitzfs::pack_new(source, tmp.dir / "badlevel.flfs", bad); }, "unbounded codec level");

    std::cout << "PASS: empty, lossless, random reads, CPU codecs, no-clobber, resource bounds, and corruption tests\n";
    return 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
