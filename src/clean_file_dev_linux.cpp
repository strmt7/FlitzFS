// Explicit Linux development fixture for the independent clean core.
// Fixed synthetic G0 only. No installation, product file API, mount, legacy
// link, arbitrary input body, deletion, overwrite or automatic retry.
#include "clean_file_core.hpp"
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <dirent.h>
#include <fcntl.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

namespace p = flitzfs::clean_product;
namespace cg = p::cg;

namespace {
constexpr std::string_view root_name = "flitz-clean-file-dev-r1";
constexpr char manifest_name[] = "manifest.cg1";
constexpr char payload_name[] = "payload.cg1";
constexpr std::size_t manifest_extent = 416U;
constexpr std::size_t payload_extent = 65829U;
constexpr std::size_t logical_extent = 135173U;
constexpr std::string_view expected_manifest =
    "ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501";
constexpr std::string_view expected_payload =
    "a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe";
constexpr std::string_view expected_logical =
    "9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0";
void require(bool ok) {
    if (!ok) throw std::runtime_error("clean file development fixture");
}

class Fd {
public:
    explicit Fd(int value) : value_(value) { require(value_ >= 0); }
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;
    Fd(Fd&& other) noexcept : value_(std::exchange(other.value_, -1)) {}
    Fd& operator=(Fd&&) = delete;
    ~Fd() { if (value_ >= 0) (void)::close(value_); }
    [[nodiscard]] int get() const { require(value_ >= 0); return value_; }
    void close_known() {
        const int value = std::exchange(value_, -1); // no retry on unknown close
        require(value >= 0 && ::close(value) == 0);
    }
    void transfer_to_directory_stream() { require(value_ >= 0); value_ = -1; }
private:
    int value_;
};

class DirectoryStream {
public:
    explicit DirectoryStream(Fd& owner) : stream_(::fdopendir(owner.get())) {
        require(stream_ != nullptr);
        owner.transfer_to_directory_stream();
    }
    DirectoryStream(const DirectoryStream&) = delete;
    DirectoryStream& operator=(const DirectoryStream&) = delete;
    ~DirectoryStream() { if (stream_) (void)::closedir(stream_); }
    [[nodiscard]] DIR* get() const { require(stream_ != nullptr); return stream_; }
    void close_known() {
        DIR* stream = std::exchange(stream_, nullptr);
        require(stream != nullptr && ::closedir(stream) == 0);
    }
private:
    DIR* stream_;
};

struct stat held_stat(const Fd& fd) {
    struct stat value{};
    require(::fstat(fd.get(), &value) == 0);
    return value;
}
struct stat named_stat(int parent, const char* name) {
    struct stat value{};
    require(::fstatat(parent, name, &value, AT_SYMLINK_NOFOLLOW) == 0);
    return value;
}
bool directory_same(const struct stat& a, const struct stat& b) {
    return S_ISDIR(a.st_mode) && S_ISDIR(b.st_mode) &&
           a.st_dev == b.st_dev && a.st_ino == b.st_ino &&
           a.st_mode == b.st_mode && a.st_uid == b.st_uid &&
           a.st_gid == b.st_gid;
}
bool exact_private_dir(const struct stat& a) {
    return S_ISDIR(a.st_mode) && a.st_uid == ::geteuid() &&
           (a.st_mode & static_cast<mode_t>(07777U)) == static_cast<mode_t>(0700U);
}
bool exact_private_file(const struct stat& a, std::size_t extent) {
    return S_ISREG(a.st_mode) && a.st_uid == ::geteuid() && a.st_nlink == 1 &&
           (a.st_mode & static_cast<mode_t>(07777U)) == static_cast<mode_t>(0600U) &&
           a.st_size >= 0 && static_cast<std::uintmax_t>(a.st_size) == extent;
}
bool file_same(const struct stat& a, const struct stat& b) {
    return S_ISREG(a.st_mode) && S_ISREG(b.st_mode) &&
           a.st_dev == b.st_dev && a.st_ino == b.st_ino &&
           a.st_mode == b.st_mode && a.st_uid == b.st_uid &&
           a.st_gid == b.st_gid && a.st_nlink == b.st_nlink &&
           a.st_size == b.st_size && a.st_mtim.tv_sec == b.st_mtim.tv_sec &&
           a.st_mtim.tv_nsec == b.st_mtim.tv_nsec &&
           a.st_ctim.tv_sec == b.st_ctim.tv_sec && a.st_ctim.tv_nsec == b.st_ctim.tv_nsec;
}
constexpr int dir_flags = O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC;
constexpr int file_flags = O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC;

std::vector<std::string> split_root(std::string_view path) {
    require(path.size() > 1U && path.size() <= 512U && path.front() == '/' && path.back() != '/');
    std::vector<std::string> result;
    std::size_t start = 1U;
    while (start < path.size()) {
        const auto slash = path.find('/', start);
        const auto stop = slash == std::string_view::npos ? path.size() : slash;
        const auto part = path.substr(start, stop - start);
        require(!part.empty() && part.size() <= 128U && part != "." && part != ".." && result.size() < 16U);
        for (char c : part) {
            require((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.');
        }
        result.emplace_back(part);
        start = stop + 1U;
    }
    require(!result.empty() && result.back() == root_name);
    return result;
}

class Root {
public:
    explicit Root(std::string_view path) {
        const auto parts = split_root(path);
        chain_.reserve(parts.size() + 1U);
        Fd slash(::open("/", dir_flags));
        const auto birth = held_stat(slash);
        require(directory_same(birth, named_stat(AT_FDCWD, "/")));
        chain_.push_back(Node{std::move(slash), "/", birth});
        for (const auto& part : parts) {
            Fd next(::openat(chain_.back().fd.get(), part.c_str(), dir_flags));
            const auto mark = held_stat(next);
            require(directory_same(mark, named_stat(chain_.back().fd.get(), part.c_str())));
            chain_.push_back(Node{std::move(next), part, mark});
        }
        require(exact_private_dir(chain_.back().mark));
        repeat();
    }
    Root(const Root&) = delete;
    Root& operator=(const Root&) = delete;
    [[nodiscard]] int fd() const { require(!chain_.empty()); return chain_.back().fd.get(); }
    void repeat() const {
        require(!chain_.empty() && exact_private_dir(held_stat(chain_.back().fd)));
        for (std::size_t i = 0; i < chain_.size(); ++i) {
            const auto& node = chain_[i];
            const int parent = i == 0U ? AT_FDCWD : chain_[i - 1U].fd.get();
            require(directory_same(node.mark, held_stat(node.fd)) &&
                    directory_same(node.mark, named_stat(parent, node.leaf.c_str())));
        }
    }
    void roster(bool populated) const {
        repeat();
        Fd duplicate(::openat(fd(), ".", dir_flags)); // fresh directory description, not dup offset
        require(directory_same(chain_.back().mark, held_stat(duplicate)));
        DirectoryStream stream(duplicate);
        bool dot = false, dotdot = false, manifest = false, payload = false;
        std::size_t count = 0U;
        while (true) {
            errno = 0;
            const auto* entry = ::readdir(stream.get());
            if (!entry) { require(errno == 0); break; }
            require(++count <= 4U);
            const std::string_view name(entry->d_name);
            if (name == ".") { require(!dot); dot = true; }
            else if (name == "..") { require(!dotdot); dotdot = true; }
            else if (name == manifest_name) { require(!manifest); manifest = true; }
            else if (name == payload_name) { require(!payload); payload = true; }
            else require(false);
        }
        stream.close_known();
        require(dot && dotdot && manifest == populated && payload == populated &&
                count == (populated ? 4U : 2U));
        repeat();
    }
    void close_known() {
        repeat();
        for (auto i = chain_.size(); i > 0U;) {
            --i;
            const auto& node = chain_[i];
            const int parent = i == 0U ? AT_FDCWD : chain_[i - 1U].fd.get();
            require(directory_same(node.mark, named_stat(parent, node.leaf.c_str())));
            chain_[i].fd.close_known();
            require(directory_same(node.mark, named_stat(parent, node.leaf.c_str())));
        }
    }
private:
    struct Node { Fd fd; std::string leaf; struct stat mark; };
    std::vector<Node> chain_;
};

cg::Digest from_hex(std::string_view text) {
    require(text.size() == 64U);
    const auto digit = [](char value) -> unsigned {
        if (value >= '0' && value <= '9') return static_cast<unsigned>(value - '0');
        if (value >= 'a' && value <= 'f') return 10U + static_cast<unsigned>(value - 'a');
        require(false); return 0U;
    };
    cg::Digest result{};
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i] = static_cast<cg::Byte>(16U * digit(text[2U*i]) + digit(text[2U*i+1U]));
    return result;
}

cg::Bytes fixture() {
    cg::Bytes body(logical_extent, 0U);
    for (std::size_t i = 0; i < cg::chunk_bytes; ++i)
        body[i] = static_cast<cg::Byte>(i % 7U + 1U);
    std::uint32_t state = 0x9e3779b9U;
    for (std::size_t i = cg::chunk_bytes; i < 2U * cg::chunk_bytes; ++i) {
        state ^= state << 13U; state ^= state >> 17U; state ^= state << 5U;
        body[i] = static_cast<cg::Byte>(state & 255U);
    }
    const std::array<cg::Byte,5> tail{9U,0U,9U,0U,0U};
    std::copy(tail.begin(), tail.end(), cg::Mut(body).last(5U).begin());
    require(cg::sha256(cg::View(body)) == from_hex(expected_logical));
    return body;
}

cg::Bytes read_exact(const Fd& fd, std::size_t extent) {
    require(extent <= cg::max_logical && ::lseek(fd.get(), 0, SEEK_SET) == 0);
    cg::Bytes bytes(extent);
    std::size_t offset = 0U;
    while (offset < extent) {
        const auto count = ::read(fd.get(), bytes.data() + offset,
                                  (std::min)(extent - offset, cg::chunk_bytes));
        require(count > 0 && static_cast<std::uintmax_t>(count) <= extent - offset);
        offset += static_cast<std::size_t>(count);
    }
    cg::Byte extra{};
    require(::read(fd.get(), &extra, 1U) == 0);
    return bytes;
}
cg::Bytes read_twice(const Fd& fd, const struct stat& mark, std::size_t extent) {
    require(exact_private_file(mark, extent) && file_same(mark, held_stat(fd)));
    auto bytes = read_exact(fd, extent);
    require(file_same(mark, held_stat(fd)));
    const auto second = read_exact(fd, extent);
    require(bytes == second && file_same(mark, held_stat(fd)));
    return bytes;
}
void write_all(const Fd& fd, cg::View body) {
    std::size_t offset = 0U;
    while (offset < body.size()) {
        const auto count = ::write(fd.get(), body.data() + offset,
                                   (std::min)(body.size() - offset, cg::chunk_bytes));
        require(count > 0 && static_cast<std::uintmax_t>(count) <= body.size() - offset);
        offset += static_cast<std::size_t>(count);
    }
}
struct stat new_body(const Root& root, const char* leaf, cg::View body) {
    require(!body.empty() && body.size() <= cg::max_logical);
    root.repeat();
    Fd file(::openat(root.fd(), leaf, O_RDWR | O_CREAT | O_EXCL | file_flags,
                     static_cast<mode_t>(0600U)));
    const auto birth = held_stat(file);
    require(exact_private_file(birth, 0U) && file_same(birth, named_stat(root.fd(), leaf)));
    write_all(file, body);
    require(::fsync(file.get()) == 0); // call success, not power-loss proof
    const auto final = held_stat(file);
    require(exact_private_file(final, body.size()) &&
            final.st_dev == birth.st_dev && final.st_ino == birth.st_ino);
    const auto observed = read_twice(file, final, body.size());
    require(std::ranges::equal(observed, body));
    require(file_same(final, named_stat(root.fd(), leaf)));
    file.close_known();
    require(file_same(final, named_stat(root.fd(), leaf)));
    root.repeat();
    return final;
}

void compare_reader(const cg::Reader& reader, cg::View body) {
    require(reader.size() == logical_extent && reader.records() == 3U &&
            reader.generation() == 1U && reader.manifest_sha() == from_hex(expected_manifest));
    require(reader.codec(0U) == cg::Codec::frame && reader.codec(1U) == cg::Codec::raw &&
            reader.codec(2U) == cg::Codec::frame);
    const auto compare = [&](std::size_t begin, std::size_t extent) {
        const auto got = p::read_range(reader, begin, extent);
        const auto expected = body.subspan(begin, extent);
        require(std::ranges::equal(got, expected));
    };
    compare(0U, cg::chunk_bytes);
    compare(cg::chunk_bytes, cg::chunk_bytes);
    compare(2U * cg::chunk_bytes, 4101U);
    compare(cg::chunk_bytes - 4096U, 8192U);
    compare(logical_extent, 0U);
    require(p::read_range_digest(reader, 2U * cg::chunk_bytes, 4101U) ==
            cg::sha256(body.last(4101U)));
}

void produce(Root& root) {
    root.roster(false);
    const auto body = fixture();
    const cg::Digest zero{};
    const auto candidate = p::build_candidate(body, 1U, zero);
    const p::ExpectedAnchor expected{1U, from_hex(expected_manifest), zero};
    require(candidate.manifest.size() == manifest_extent &&
            candidate.payload.size() == payload_extent &&
            candidate.manifest_sha == expected.manifest &&
            cg::sha256(candidate.payload) == from_hex(expected_payload));
    const auto reader = p::open_candidate(candidate.manifest, candidate.payload, expected);
    compare_reader(reader, body);
    const auto pm = new_body(root, payload_name, candidate.payload);
    const auto mm = new_body(root, manifest_name, candidate.manifest);
    require((pm.st_dev != mm.st_dev || pm.st_ino != mm.st_ino) && ::fsync(root.fd()) == 0);
    root.roster(true);
    require(file_same(pm, named_stat(root.fd(), payload_name)) &&
            file_same(mm, named_stat(root.fd(), manifest_name)));
    root.close_known();
    std::puts("FLITZFS_CLEAN_FILE_DEV_PRODUCE PASS logical=135173 manifest=416 payload=65829 "
              "new_files=2 held_repeat=2 file_sync=2 dir_sync=1 known_close=YES successor=EXTERNAL "
              "legacy_link=NO native_windows=NO power_loss=UNASSESSED product=NO");
}

void verify(Root& root) {
    root.roster(true);
    Fd manifest(::openat(root.fd(), manifest_name, O_RDONLY | file_flags));
    Fd payload(::openat(root.fd(), payload_name, O_RDONLY | file_flags));
    const auto mm = held_stat(manifest), pm = held_stat(payload);
    require((mm.st_dev != pm.st_dev || mm.st_ino != pm.st_ino) &&
            exact_private_file(mm, manifest_extent) && exact_private_file(pm, payload_extent) &&
            file_same(mm, named_stat(root.fd(), manifest_name)) &&
            file_same(pm, named_stat(root.fd(), payload_name)));
    const auto mb = read_twice(manifest, mm, manifest_extent);
    const auto pb = read_twice(payload, pm, payload_extent);
    require(file_same(mm, held_stat(manifest)) && file_same(pm, held_stat(payload)));
    payload.close_known();
    manifest.close_known();
    require(file_same(mm, named_stat(root.fd(), manifest_name)) &&
            file_same(pm, named_stat(root.fd(), payload_name)));
    root.roster(true);
    const p::ExpectedAnchor expected{1U, from_hex(expected_manifest), cg::Digest{}};
    require(cg::sha256(mb) == expected.manifest && cg::sha256(pb) == from_hex(expected_payload));
    const auto reader = p::open_candidate(mb, pb, expected);
    const auto original = fixture();
    compare_reader(reader, original);
    require(file_same(mm, named_stat(root.fd(), manifest_name)) &&
            file_same(pm, named_stat(root.fd(), payload_name)));
    root.close_known();
    std::puts("FLITZFS_CLEAN_FILE_DEV_VERIFY PASS logical=135173 records=3 ranges=5 tail=4101 "
              "cross=8192 file_reads=2 held_repeat=2 known_close=YES independent_expected=FIXED_G0 "
              "legacy_link=NO native_windows=NO power_loss=UNASSESSED product=NO");
}
}

int main(int argc, char** argv) {
    try {
        require(argc == 3 && argv[1] && argv[2]);
        const std::string_view mode(argv[1]);
        require(mode == "--produce-fixture" || mode == "--verify-fixture");
        Root root(argv[2]);
        if (mode == "--produce-fixture") produce(root);
        else verify(root);
        return 0;
    } catch (...) {
        std::fputs("FLITZFS_CLEAN_FILE_DEV_HOLD successor=NO\n", stderr);
        return 78;
    }
}
