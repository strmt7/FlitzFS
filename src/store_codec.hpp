#pragma once
#include "flitzfs/object_store.hpp"
#include "record_digest.hpp"
#include <memory>
#include <optional>
#include <span>
#include <vector>
namespace flitzfs::detail {
inline constexpr std::uint32_t kStoreRaw=0,kStoreZstd=1,kStoreZero=2,kStorePattern=3,kStoreLz4=4,
    kStoreZstdBytePlanes=5,kStoreZstdDeltaPlanes=6;
inline constexpr std::uint32_t kStoreBytePlaneFeature=1,kStoreDeltaPlaneFeature=2;
inline constexpr std::uint32_t kStoreSupportedFeatures=kStoreBytePlaneFeature|kStoreDeltaPlaneFeature;
inline constexpr std::uint32_t store_codec_features(std::uint32_t codec) noexcept {
  switch(codec) {
    case kStoreZstdBytePlanes:return kStoreBytePlaneFeature;
    case kStoreZstdDeltaPlanes:return kStoreDeltaPlaneFeature;
    default:return 0;
  }
}
inline constexpr std::size_t kStoreMaxPatternBytes=4096;
inline constexpr std::size_t kStoreMaxMatchInputBytes=64U*1024U;
inline constexpr std::size_t kStoreMaxMatchProposals=4096;
bool store_match_sequences_available() noexcept;
inline constexpr std::size_t kStoreEncoderMemoryCap=16U*1024U*1024U;
inline constexpr std::size_t kStoreDecoderMemoryCap=2U*1024U*1024U;
inline constexpr std::size_t kStorePrefixEncoderMemoryCap=2U*1024U*1024U;
// Advance when indexed cold eligibility, trials or their resource envelope change.
inline constexpr std::uint32_t kIndexedColdEncodingRevision=2;
inline constexpr std::uint32_t indexed_cold_encoding_revision(StoreCompressionOptions options) noexcept {
  return options.experimental_cold_byte_planes?4U:kIndexedColdEncodingRevision;
}
bool store_prefix_frame(std::span<const std::byte>,std::size_t expected) noexcept;
std::optional<std::vector<std::byte>> encode_store_prefix(std::span<const std::byte> input,
    std::span<const std::byte> prefix,std::size_t exclusive_limit);
std::vector<std::byte> decode_store_prefix(std::span<const std::byte> input,
    std::span<const std::byte> prefix);
void validate_store_compression(StoreCompressionOptions options);
bool store_codec_framing(std::uint32_t codec,std::uint32_t logical,std::uint32_t stored,
    std::uint32_t features=0) noexcept;
// Prefix a standalone LZ4 block whose entire decoded suffix was checked.
// Literal insertion shifts both ends of each back-reference equally.
std::vector<std::byte> prepend_lz4_literals(std::span<const std::byte> prefix,
    std::span<const std::byte> block,std::size_t decoded_body_bytes);
struct EncodedStoreObject {
  std::uint32_t codec=kStoreRaw;
  std::vector<std::byte> payload;
  Digest decoded_digest{};
  bool used_match_proposals=false;
  std::uint32_t match_baseline_bytes=0; // CPU baseline only when hints were selected.
  bool used_lz4_candidate=false;
};
struct ColdStoreEncoding {
  std::optional<EncodedStoreObject> smaller;
  bool evaluated=false; // An incomplete trial leaves its generation eligible.
};
// Ephemeral winning-preset receipt, not a stored codec or format field.
struct ColdStoreRecipe {
  std::uint32_t codec=0,level=0,exclusive_limit=0,stored=0;
  Digest encoded_digest{};
};
struct ColdTrialObservation {
  std::optional<ColdStoreRecipe> winning;
  std::uint32_t preset_calls=0;
  // Actual vector capacity growth and simultaneous retained output buffers;
  // excludes Zstandard's separately capped context and allocator transients.
  // copied_output_bytes counts only the exceptional final right-size copy.
  std::uint32_t output_buffer_growths=0;
  std::size_t peak_output_buffer_capacity=0,copied_output_bytes=0;
};
class StoreCodecDecoder final {
 public:
  explicit StoreCodecDecoder(std::size_t allocation_cap=kStoreDecoderMemoryCap);
  ~StoreCodecDecoder();
  StoreCodecDecoder(const StoreCodecDecoder&)=delete;
  StoreCodecDecoder& operator=(const StoreCodecDecoder&)=delete;
  std::vector<std::byte> decode(std::uint32_t codec,std::span<const std::byte> payload,
                               std::uint32_t logical,std::uint32_t features=0);
  std::size_t peak_bytes() const noexcept;
 private:
  struct Impl;
  const std::size_t allocation_cap_;
  std::unique_ptr<Impl> impl_;
};
class StoreCodecEncoder final {
 public:
  explicit StoreCodecEncoder(StoreCompressionOptions options,std::size_t allocation_cap=kStoreEncoderMemoryCap);
  ~StoreCodecEncoder();
  StoreCodecEncoder(const StoreCodecEncoder&)=delete;
  StoreCodecEncoder& operator=(const StoreCodecEncoder&)=delete;
  // Takes ownership. Compression/round-trip validation finish before I/O.
  EncodedStoreObject encode(std::vector<std::byte> input);
  // Reads caller-owned input. Raw output takes its own copy.
  EncodedStoreObject encode(std::span<const std::byte> input);
  EncodedStoreObject encode_with_lz4(std::span<const std::byte> input,std::span<const std::byte> candidate,
      std::uint32_t literal_prefix_bytes=0);
  std::optional<EncodedStoreObject> verify_lz4_candidate(std::span<const std::byte> input,
      std::span<const std::byte> candidate,std::uint32_t literal_prefix_bytes);
  // Used only after independently verifying the supplied LZ4 alternative.
  std::optional<EncodedStoreObject> compare_lz4_with_cpu(std::span<const std::byte> input,std::size_t candidate_bytes);
  EncodedStoreObject encode_with_matches(std::vector<std::byte> input,std::span<const StoreMatchProposal> matches);
  /// @param input Independently checked decoded object.
  /// @param old_size Original stored payload length, as an exclusive upper bound.
  /// @param observation Optional output of actual preset calls and fully evaluated winning recipe.
  /// @return Verified smaller encoding and completeness; incomplete trials remain eligible.
  ColdStoreEncoding try_cold_encoding(std::span<const std::byte> input,std::size_t old_size,
      ColdTrialObservation* observation=nullptr);
  /// @param input Independently checked decoded object from the exact screened checkpoint.
  /// @param old_size Original stored payload length.
  /// @param recipe Ephemeral winning preset, size and encoded digest from a complete trial.
  /// @return Independently verified exact encoded frame, or empty on refusal/mismatch.
  std::optional<EncodedStoreObject> replay_cold_encoding(std::span<const std::byte> input,
      std::size_t old_size,const ColdStoreRecipe& recipe);
  std::size_t peak_bytes() const noexcept;
 private:
  EncodedStoreObject encode_compressed(std::span<const std::byte> input,bool cpu_fast);
  EncodedStoreObject verify_encoding(EncodedStoreObject,std::span<const std::byte> input);
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
}
