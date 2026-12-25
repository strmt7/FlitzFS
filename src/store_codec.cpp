#include "store_codec.hpp"
#include "byte_planes.hpp"
#include "zstd_frame.hpp"
#include "repeat_bytes.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#ifdef FLITZFS_HAS_LZ4
#include <lz4.h>
#include "lz4_version.hpp"
static_assert(flitzfs::detail::native_lz4_versions_supported(LZ4_VERSION_NUMBER,LZ4_VERSION_NUMBER),
    "LZ4 1.12.0 or newer required");
#endif
#ifdef FLITZFS_STORE_HAS_ZSTD
#define ZSTD_STATIC_LINKING_ONLY
#include <zstd.h>
#include <zstd_errors.h>
#include "store_zstd_budget.hpp"
static_assert(flitzfs::detail::native_zstd_versions_supported(ZSTD_VERSION_NUMBER,ZSTD_VERSION_NUMBER),
    "Zstandard 1.6.0 or newer required");
#endif

namespace flitzfs {
bool store_lz4_available() noexcept {
#ifdef FLITZFS_HAS_LZ4
  return detail::native_lz4_versions_supported(LZ4_VERSION_NUMBER,LZ4_versionNumber());
#else
  return false;
#endif
}
std::uint32_t store_zstd_version() noexcept {
#ifdef FLITZFS_STORE_HAS_ZSTD
  return ZSTD_versionNumber();
#else
  return 0;
#endif
}
bool store_zstd_available() noexcept {
#ifdef FLITZFS_STORE_HAS_ZSTD
  return detail::native_zstd_versions_supported(ZSTD_VERSION_NUMBER,store_zstd_version());
#else
  return false;
#endif
}
namespace detail {
namespace {
using Bytes=std::vector<std::byte>;
bool equal_bytes(std::span<const std::byte> first,std::span<const std::byte> second) noexcept {
  return first.size()==second.size() &&
      (first.empty() || std::memcmp(first.data(),second.data(),first.size())==0);
}
constexpr std::size_t plane_prefix_bytes=24,plane_width=4,plane_extent_bytes=64U*1024U;
constexpr char plane_extent_magic[]="FLTXPE01";
constexpr std::array plane_header{std::byte{1},std::byte{4},std::byte{24},std::byte{0}};
constexpr std::array delta_plane_header{std::byte{1},std::byte{4},std::byte{24},std::byte{1}};
bool plane_extent(std::span<const std::byte> input) noexcept {
  return input.size()>=plane_prefix_bytes+plane_width && input.size()<=plane_prefix_bytes+plane_extent_bytes &&
      std::memcmp(input.data(),plane_extent_magic,8)==0;
}
[[noreturn]] void fail(const char* message) {
  throw std::runtime_error(std::string("FlitzFS store codec: ")+message);
}
#ifdef FLITZFS_STORE_HAS_ZSTD
using Budget=ZstdAllocationBudget;
void checked(std::size_t code,const char* operation) {if(ZSTD_isError(code))fail(operation);}
#endif
// KMP over at most 8192 sampled bytes proposes the shortest period <=4096;
// verify EVERY input byte before admitting it. No probabilistic equality.
std::size_t pattern_period(std::span<const std::byte> input) {
  if(input.size()<2) return 0;
  constexpr std::size_t probe_width=8,sample_limit=2*kStoreMaxPatternBytes;
  const auto n=(std::min)(input.size(),sample_limit);
  if(n>=kStoreMaxPatternBytes+probe_width) {
    // Any admitted period must repeat the first eight bytes at its offset.
    // Stop screening dense candidates and let the bounded KMP scan continue.
    auto candidates=input.subspan(1,kStoreMaxPatternBytes);
    for(unsigned attempt=0;attempt<32;++attempt) {
      if(candidates.empty())return 0;
      const auto* match=static_cast<const std::byte*>(std::memchr(candidates.data(),
          std::to_integer<unsigned char>(input.front()),candidates.size()));
      if(!match)return 0;
      const auto period=static_cast<std::size_t>(match-input.data());
      if(std::memcmp(input.data(),match,probe_width)==0) {
        const auto overlap=n-period;
        if(std::memcmp(input.data(),match,overlap)==0) {
          // Earlier offsets failed the prefix check. Verify the suffix
          // beyond the sample before accepting this shortest period.
          return std::memcmp(input.data()+overlap,input.data()+n,input.size()-n)==0?period:0;
        }
        break;
      }
      // Many matches in a short prefix make individual probes expensive.
      if(attempt==7 && period<128)break;
      candidates=input.subspan(period+1,kStoreMaxPatternBytes-period);
    }
  }
  std::array<std::uint16_t,sample_limit> prefix{};
  for(std::size_t i=1;i<n;++i) {
    auto j=std::size_t(prefix[i-1]);
    while(j && input[i]!=input[j]) j=prefix[j-1];
    if(input[i]==input[j]) ++j;
    prefix[i]=static_cast<std::uint16_t>(j);
  }
  const auto period=n-prefix[n-1];
  if(!period || period>kStoreMaxPatternBytes || period>=input.size()) return 0;
  // KMP already established the period in [0,n). Check only the suffix.
  if(n<input.size() && std::memcmp(input.data()+n-period,input.data()+n,input.size()-n)!=0) return 0;
  return period;
}
}
bool store_match_sequences_available() noexcept {
#ifdef FLITZFS_STORE_HAS_SEQUENCE_API
  return store_zstd_available();
#else
  return false;
#endif
}
void validate_store_compression(StoreCompressionOptions options) {
  if((options.mode!=StoreCompressionMode::raw && options.mode!=StoreCompressionMode::automatic && options.mode!=StoreCompressionMode::fast) ||
      options.zstd_level<1 || options.zstd_level>9 ||
      (options.require_zstd && (options.mode!=StoreCompressionMode::automatic || !store_zstd_available())) ||
      (options.experimental_cold_byte_planes && (options.mode==StoreCompressionMode::raw || !store_zstd_available())))
    fail("invalid policy or required bounded Zstandard unavailable");
#ifdef FLITZFS_STORE_HAS_ZSTD
  // Preserve the explicitly raw/fast paths, but do not silently downgrade an
  // automatic writer whose configured transactional codec has the wrong ABI.
  if(options.mode==StoreCompressionMode::automatic && !store_zstd_available())
    fail("unsafe or mismatched Zstandard runtime");
#endif
}
bool store_prefix_frame(std::span<const std::byte> payload,std::size_t expected) noexcept {
#ifdef FLITZFS_STORE_HAS_ZSTD
  if(!store_zstd_available() || !native_zstd_frame(payload) || !expected ||
      expected>kStoreMaxMatchInputBytes || payload.size()>=expected)return false;
  ZSTD_frameHeader frame{};
  if(ZSTD_getFrameHeader(&frame,payload.data(),payload.size())!=0 || frame.frameContentSize!=expected ||
      frame.dictID || !frame.checksumFlag || frame.windowSize>2*expected)return false;
  return ZSTD_findFrameCompressedSize(payload.data(),payload.size())==payload.size();
#else
  (void)payload;(void)expected;
  return false;
#endif
}
std::optional<std::vector<std::byte>> encode_store_prefix(std::span<const std::byte> input,
    std::span<const std::byte> prefix,std::size_t exclusive_limit) {
#ifdef FLITZFS_STORE_HAS_ZSTD
  if(!store_zstd_available() || input.empty() || input.size()!=prefix.size() ||
      input.size()>kStoreMaxMatchInputBytes || exclusive_limit<=1 || exclusive_limit>input.size())return {};
  const auto trial=[&](int level,std::size_t limit)->std::optional<Bytes> {
    if(limit<=1)return {};
    Budget budget{kStorePrefixEncoderMemoryCap};
    std::unique_ptr<ZSTD_CCtx,decltype(&ZSTD_freeCCtx)> context(
        ZSTD_createCCtx_advanced(budget.callbacks()),&ZSTD_freeCCtx);
    if(!context ||
        ZSTD_isError(ZSTD_CCtx_setParameter(context.get(),ZSTD_c_compressionLevel,level)) ||
        ZSTD_isError(ZSTD_CCtx_setParameter(context.get(),ZSTD_c_windowLog,17)) ||
        ZSTD_isError(ZSTD_CCtx_setParameter(context.get(),ZSTD_c_nbWorkers,0)) ||
        ZSTD_isError(ZSTD_CCtx_setParameter(context.get(),ZSTD_c_contentSizeFlag,1)) ||
        ZSTD_isError(ZSTD_CCtx_setParameter(context.get(),ZSTD_c_checksumFlag,1)) ||
        ZSTD_isError(ZSTD_CCtx_refPrefix(context.get(),prefix.data(),prefix.size())))return {};
    Bytes payload(limit-1);
    const auto bytes=ZSTD_compress2(context.get(),payload.data(),payload.size(),input.data(),input.size());
    if(ZSTD_isError(bytes) || !bytes || bytes>=limit)return {};
    payload.resize(bytes);
    if(!store_prefix_frame(payload,input.size()))return {};
    return payload;
  };
  auto baseline=trial(3,exclusive_limit);
  // Small frames can favor the faster parser. Keep its result when the
  // optimal parser cannot beat it or fit the same allocator budget.
  auto stronger=trial(13,baseline?baseline->size():exclusive_limit);
  if(stronger)return stronger;
  return baseline;
#else
  (void)input;(void)prefix;(void)exclusive_limit;
  return {};
#endif
}
std::vector<std::byte> decode_store_prefix(std::span<const std::byte> input,
    std::span<const std::byte> prefix) {
#ifdef FLITZFS_STORE_HAS_ZSTD
  if(!store_zstd_available())fail("prefixed Zstandard recovery unavailable");
  if(!store_prefix_frame(input,prefix.size()))fail("invalid prefixed Zstandard frame");
  Budget budget{kStoreDecoderMemoryCap};
  std::unique_ptr<ZSTD_DCtx,decltype(&ZSTD_freeDCtx)> context(
      ZSTD_createDCtx_advanced(budget.callbacks()),&ZSTD_freeDCtx);
  if(!context)fail("prefixed Zstandard decoder memory admission");
  checked(ZSTD_DCtx_refPrefix(context.get(),prefix.data(),prefix.size()),"Zstandard prefix binding");
  Bytes output(prefix.size());
  const auto bytes=ZSTD_decompressDCtx(context.get(),output.data(),output.size(),input.data(),input.size());
  if(ZSTD_isError(bytes) || bytes!=output.size())fail("prefixed Zstandard decoding failed");
  return output;
#else
  (void)input;(void)prefix;
  fail("prefixed Zstandard recovery unavailable");
#endif
}
bool store_codec_framing(std::uint32_t codec,std::uint32_t logical,std::uint32_t stored,
    std::uint32_t features) noexcept {
  if(logical>kStoreMaxObjectBytes || stored>logical) return false;
  switch(codec) {
    case kStoreRaw:return stored==logical;
    case kStoreZero:return logical>0 && stored==0;
    case kStorePattern:return stored>0 && stored<=kStoreMaxPatternBytes && stored<logical;
    case kStoreLz4:return logical>0 && stored>0 && stored<logical;
    case kStoreZstd:return stored>0 && stored<logical;
    case kStoreZstdBytePlanes:
    case kStoreZstdDeltaPlanes:return (features&store_codec_features(codec))!=0 &&
        logical>=plane_prefix_bytes+plane_width &&
        logical<=plane_prefix_bytes+plane_extent_bytes && stored>plane_header.size() && stored<logical;
    default:return false;
  }
}
struct StoreCodecDecoder::Impl {
#ifdef FLITZFS_STORE_HAS_ZSTD
  explicit Impl(std::size_t cap):budget{cap} {}
  Budget budget;
  std::unique_ptr<ZSTD_DCtx,decltype(&ZSTD_freeDCtx)> context{nullptr,&ZSTD_freeDCtx};
#endif
};
struct StoreCodecEncoder::Impl {
  StoreCompressionOptions options;
  StoreCodecDecoder verifier;
#ifdef FLITZFS_STORE_HAS_ZSTD
  Budget budget{kStoreEncoderMemoryCap};
  std::unique_ptr<ZSTD_CCtx,decltype(&ZSTD_freeCCtx)> context{nullptr,&ZSTD_freeCCtx};
#endif
  std::size_t allocation_limit=0,lz4_peak=0;
  std::vector<std::max_align_t> lz4_state;
  explicit Impl(StoreCompressionOptions o,std::size_t cap):options(o),allocation_limit(cap){
#ifdef FLITZFS_STORE_HAS_ZSTD
    budget.limit=cap;
#else
    (void)cap;
#endif
  }
#ifdef FLITZFS_STORE_HAS_ZSTD
  ZSTD_CCtx* encoding_context() noexcept {
    if(!store_zstd_available())return nullptr;
    if(!context)context.reset(ZSTD_createCCtx_advanced(budget.callbacks()));
    return context.get();
  }
  ZSTD_CCtx* prepare_context() {
    auto* cctx=encoding_context();
    if(!cctx)fail("compressor memory admission");
    checked(ZSTD_CCtx_reset(cctx,ZSTD_reset_session_and_parameters),"compressor reset");
    checked(ZSTD_CCtx_setParameter(cctx,ZSTD_c_compressionLevel,options.zstd_level),"compression level");
    checked(ZSTD_CCtx_setParameter(cctx,ZSTD_c_windowLog,20),"compression window");
    checked(ZSTD_CCtx_setParameter(cctx,ZSTD_c_hashLog,18),"compression hash table");
    checked(ZSTD_CCtx_setParameter(cctx,ZSTD_c_chainLog,18),"compression chain table");
    checked(ZSTD_CCtx_setParameter(cctx,ZSTD_c_nbWorkers,0),"single-threaded compression");
    checked(ZSTD_CCtx_setParameter(cctx,ZSTD_c_contentSizeFlag,1),"compression size field");
    checked(ZSTD_CCtx_setParameter(cctx,ZSTD_c_checksumFlag,1),"compression checksum");
    return cctx;
  }
#endif
};
StoreCodecDecoder::StoreCodecDecoder(std::size_t cap):allocation_cap_(cap) {
  if(cap>kStoreDecoderMemoryCap) fail("decoder allocation cap exceeds hard ceiling");
}
StoreCodecDecoder::~StoreCodecDecoder()=default;
StoreCodecEncoder::StoreCodecEncoder(StoreCompressionOptions options,std::size_t cap) {
  validate_store_compression(options);
  if(cap>kStoreEncoderMemoryCap) fail("encoder allocation cap exceeds hard ceiling");
  impl_=std::make_unique<Impl>(options,cap);
}
StoreCodecEncoder::~StoreCodecEncoder()=default;
std::size_t StoreCodecDecoder::peak_bytes() const noexcept {
#ifdef FLITZFS_STORE_HAS_ZSTD
  return impl_?impl_->budget.peak:0;
#else
  return 0;
#endif
}
std::size_t StoreCodecEncoder::peak_bytes() const noexcept {
#ifdef FLITZFS_STORE_HAS_ZSTD
  return impl_->budget.peak+impl_->lz4_peak;
#else
  return impl_->lz4_peak;
#endif
}
std::vector<std::byte> StoreCodecDecoder::decode(std::uint32_t codec,
    std::span<const std::byte> payload,std::uint32_t logical,std::uint32_t features) {
  if(payload.size()>(std::numeric_limits<std::uint32_t>::max)() ||
      !store_codec_framing(codec,logical,static_cast<std::uint32_t>(payload.size()),features))
    fail("unknown codec or invalid stored/logical extent");
  if(codec==kStoreRaw)return Bytes(payload.begin(),payload.end());
  if(codec==kStoreZero)return Bytes(logical);
  const bool planar=store_codec_features(codec)!=0;
  if(planar) {
    const auto& header=codec==kStoreZstdDeltaPlanes?delta_plane_header:plane_header;
    if(!std::ranges::equal(payload.first(header.size()),header))fail("unknown byte-plane envelope");
    payload=payload.subspan(header.size());
  }
  if(codec==kStoreZstd || planar) {
    if(!native_zstd_frame(payload))fail("noncanonical Zstandard magic");
    if(!store_zstd_available())fail("Zstandard recovery unavailable");
  }
  if(codec==kStoreLz4 && !store_lz4_available()) fail("LZ4 recovery unavailable");
  Bytes output(logical);
  if(codec==kStorePattern) repeat_bytes(payload,output);
  else if(codec==kStoreLz4) {
#ifdef FLITZFS_HAS_LZ4
    const auto n=LZ4_decompress_safe(reinterpret_cast<const char*>(payload.data()),
        reinterpret_cast<char*>(output.data()),static_cast<int>(payload.size()),static_cast<int>(logical));
    if(n<0 || static_cast<std::uint32_t>(n)!=logical)fail("LZ4 decoding failed");
#else
    fail("LZ4 recovery unavailable");
#endif
  } else {
#ifdef FLITZFS_STORE_HAS_ZSTD
    // Reject concatenation, skippable/unknown-size frames and dictionaries.
    const auto frame=ZSTD_findFrameCompressedSize(payload.data(),payload.size());
    const auto content=ZSTD_getFrameContentSize(payload.data(),payload.size());
    if(ZSTD_isError(frame) || frame!=payload.size() || content!=logical ||
        ZSTD_getDictID_fromFrame(payload.data(),payload.size())!=0) fail("noncanonical Zstandard frame");
    if(!impl_)impl_=std::make_unique<Impl>(allocation_cap_);
    if(!impl_->context) {
      impl_->context.reset(ZSTD_createDCtx_advanced(impl_->budget.callbacks()));
      if(!impl_->context) fail("decoder memory admission");
    }
    // Single-pass output is explicitly bounded; streaming window limits do not
    // apply here. The custom allocator independently caps all library memory.
    const auto n=ZSTD_decompressDCtx(impl_->context.get(),output.data(),output.size(),
                                   payload.data(),payload.size());
    if(ZSTD_isError(n) || n!=output.size()) fail("Zstandard decoding failed");
#else
    fail("Zstandard recovery unavailable");
#endif
  }
  if(!planar)return output;
  if(!plane_extent(output))fail("invalid native byte-plane extent");
  Bytes restored(logical);
  std::copy_n(output.begin(),plane_prefix_bytes,restored.begin());
  auto body=std::span(output).subspan(plane_prefix_bytes);
  if(codec==kStoreZstdDeltaPlanes)restore_plane_deltas(body,plane_width);
  restore_byte_planes(body,std::span(restored).subspan(plane_prefix_bytes),plane_width);
  return restored;
}
EncodedStoreObject StoreCodecEncoder::encode(Bytes input) {
  auto result=encode_compressed(input,true);
  if(result.codec==kStoreRaw) {
    result.payload=std::move(input);
    return result;
  }
  return verify_encoding(std::move(result),input);
}
EncodedStoreObject StoreCodecEncoder::encode(std::span<const std::byte> input) {
  return verify_encoding(encode_compressed(input,true),input);
}
EncodedStoreObject StoreCodecEncoder::encode_compressed(std::span<const std::byte> input,bool cpu_fast) {
  if(input.size()>kStoreMaxObjectBytes)fail("object exceeds codec limit");
  EncodedStoreObject result;
  if(impl_->options.mode==StoreCompressionMode::raw || input.empty())return result;
  // Equal adjacent bytes establish a single repeated value across the input.
  const bool uniform=std::memcmp(input.data()+1,input.data(),input.size()-1)==0;
  if(uniform && input.front()==std::byte{0})result.codec=kStoreZero;
  else if(const auto period=uniform && input.size()>1?1:pattern_period(input)) {
    result.codec=kStorePattern;
    result.payload.assign(input.begin(),input.begin()+static_cast<std::ptrdiff_t>(period));
  }
#ifdef FLITZFS_STORE_HAS_ZSTD
  // Zero and a one-byte motif cannot be improved by a complete Zstandard frame.
  if(impl_->options.mode==StoreCompressionMode::automatic && store_zstd_available() && result.codec!=kStoreZero && !(result.codec==kStorePattern && result.payload.size()==1)) {
    auto* context=impl_->prepare_context();
    Bytes candidate(ZSTD_compressBound(input.size()));
    const auto n=ZSTD_compress2(context,candidate.data(),candidate.size(),input.data(),input.size());
    if(ZSTD_isError(n)) fail("bounded Zstandard compression failed");
    const auto best=result.codec==kStoreRaw?input.size():result.payload.size();
    if(n<best && n+16<=input.size()) {
      candidate.resize(n);result.codec=kStoreZstd;result.payload=std::move(candidate);
    }
  }
#endif
#ifdef FLITZFS_HAS_LZ4
  if(cpu_fast && impl_->options.mode==StoreCompressionMode::fast && store_lz4_available() &&
      result.codec!=kStoreZero && !(result.codec==kStorePattern && result.payload.size()==1)) {
    static_assert(alignof(std::max_align_t)>=8);
    // The official extState API initializes caller-owned, 8-byte-aligned state.
    // No hidden compressor allocation or streaming dictionary dependency.
    const auto size=LZ4_sizeofState();
    if(size>0 && static_cast<std::size_t>(size)<=65536U) {
      const auto words=(static_cast<std::size_t>(size)+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t);
      const auto state_bytes=words*sizeof(std::max_align_t);
      if(state_bytes<=impl_->allocation_limit) {
        try {
          if(impl_->lz4_state.empty())impl_->lz4_state.resize(words);
          impl_->lz4_peak=(std::max)(impl_->lz4_peak,state_bytes);
          Bytes candidate(input.size()); // Strictly nonexpanding output capacity.
          const auto n=LZ4_compress_fast_extState(impl_->lz4_state.data(),
              reinterpret_cast<const char*>(input.data()),reinterpret_cast<char*>(candidate.data()),
              static_cast<int>(input.size()),static_cast<int>(candidate.size()),1);
          const auto best=result.codec==kStoreRaw?input.size():result.payload.size();
          if(n>0 && static_cast<std::size_t>(n)<best) {
            candidate.resize(static_cast<std::size_t>(n));
            result.codec=kStoreLz4;result.payload=std::move(candidate);
          }
        }catch(const std::bad_alloc&){} // Pressure keeps the already-owned raw/pattern result.
      }
    }
  }
#else
  (void)cpu_fast;
#endif
  return result;
}
EncodedStoreObject StoreCodecEncoder::verify_encoding(EncodedStoreObject result,std::span<const std::byte> input) {
  if(result.codec==kStoreRaw) {
    result.payload.assign(input.begin(),input.end());
    return result;
  }
  // Compressed candidates remain private until independent CPU readback.
  const auto decoded=impl_->verifier.decode(result.codec,result.payload,static_cast<std::uint32_t>(input.size()),
      store_codec_features(result.codec));
  if(!equal_bytes(decoded,input))fail("compression round-trip mismatch");
  result.decoded_digest=record_digest(input);
  return result;
}
#ifdef FLITZFS_STORE_HAS_ZSTD
namespace {
constexpr std::size_t cold_block_bytes=128U*1024U;
Bytes cold_plane_extent(std::span<const std::byte> input) {
  Bytes transformed(input.size());
  std::copy_n(input.begin(),plane_prefix_bytes,transformed.begin());
  transpose_byte_planes(input.subspan(plane_prefix_bytes),
      std::span(transformed).subspan(plane_prefix_bytes),plane_width);
  return transformed;
}
ColdStoreEncoding cold_encode_preset(ZSTD_CCtx* ctx,std::span<const std::byte> source,
    ZSTD_compressionParameters preset,std::size_t limit,std::uint32_t codec,Bytes& candidate,
    ColdTrialObservation* observation=nullptr) {
  if(limit<=16)return {};
  if(ZSTD_isError(ZSTD_CCtx_reset(ctx,ZSTD_reset_session_and_parameters)) ||
      ZSTD_isError(ZSTD_CCtx_setCParams(ctx,preset)) ||
      ZSTD_isError(ZSTD_CCtx_setParameter(ctx,ZSTD_c_nbWorkers,0)) ||
      ZSTD_isError(ZSTD_CCtx_setParameter(ctx,ZSTD_c_contentSizeFlag,1)) ||
      ZSTD_isError(ZSTD_CCtx_setParameter(ctx,ZSTD_c_checksumFlag,1)))return {};
  try {
    const auto before=candidate.capacity();
    candidate.resize(limit-1);
    if(observation && candidate.capacity()>before)++observation->output_buffer_growths;
    const auto& header=codec==kStoreZstdDeltaPlanes?delta_plane_header:plane_header;
    const auto overhead=store_codec_features(codec)?header.size():0;
    const auto size=ZSTD_compress2(ctx,candidate.data()+overhead,candidate.size()-overhead,source.data(),source.size());
    if(ZSTD_isError(size))return {{},ZSTD_getErrorCode(size)==ZSTD_error_dstSize_tooSmall};
    if(overhead)std::ranges::copy(header,candidate.begin());
    candidate.resize(overhead+size);
    return {EncodedStoreObject{codec,std::move(candidate)},true};
  }catch(const std::bad_alloc&) {return {};}
}
} // namespace
#endif
ColdStoreEncoding StoreCodecEncoder::try_cold_encoding(
    std::span<const std::byte> input,std::size_t old_size,ColdTrialObservation* observation) {
  if(observation)*observation={};
#ifdef FLITZFS_STORE_HAS_ZSTD
  // Indexed data fits one native extent and its envelope. Bound a trial to
  // one Zstandard block, and charge the same allocator as foreground encoding.
  if(impl_->options.mode==StoreCompressionMode::raw || !store_zstd_available() ||
      input.empty() || input.size()>cold_block_bytes || old_size>input.size())return {};
  if(old_size<=16)return {{},true};
  auto level=ZSTD_maxCLevel();
  auto params=ZSTD_getCParams(level,input.size(),0);
  auto bytes=ZSTD_estimateCCtxSize_usingCParams(params);
  while(!ZSTD_isError(bytes) && bytes>impl_->allocation_limit) {
    if(--level<=impl_->options.zstd_level)return {{},true};
    params=ZSTD_getCParams(level,input.size(),0);
    bytes=ZSTD_estimateCCtxSize_usingCParams(params);
  }
  if(ZSTD_isError(bytes))return {};
  auto* ctx=impl_->encoding_context();
  if(!ctx)return {};
  std::optional<ColdStoreRecipe> winning;
  // Size-dependent presets use different match parsers. Recorded cold
  // trials on public data found smaller frames at the middle preset.
  constexpr int alternate_level=13;
  std::optional<ZSTD_compressionParameters> alternative;
  if(level>alternate_level) {
    const auto middle=ZSTD_getCParams(alternate_level,input.size(),0);
    const auto scratch=ZSTD_estimateCCtxSize_usingCParams(middle);
    if(!ZSTD_isError(scratch) && scratch<=impl_->allocation_limit)alternative=middle;
  }

  ColdStoreEncoding best;
  std::size_t winning_limit=0;
  {
    // The exclusive bound decreases across all presets/codecs. Keep at most
    // the current winner and one local reusable output vector. A successful
    // trial takes the scratch; the previous winner becomes the next scratch.
    // Release unused scratch before independently verifying the winner.
    Bytes scratch;
    const auto limit=[&]{return best.smaller?best.smaller->payload.size():old_size;};
    const auto encode=[&](std::span<const std::byte> source,ZSTD_compressionParameters preset,
        std::uint32_t codec,int selected_level) {
      const auto upper=limit();
      auto trial=cold_encode_preset(ctx,source,preset,upper,codec,scratch,observation);
      if(observation) {
        ++observation->preset_calls;
        const auto capacity=(trial.smaller?trial.smaller->payload.capacity():scratch.capacity())+
            (best.smaller?best.smaller->payload.capacity():0);
        observation->peak_output_buffer_capacity=(std::max)(observation->peak_output_buffer_capacity,capacity);
        if(trial.smaller)winning=ColdStoreRecipe{codec,static_cast<std::uint32_t>(selected_level),
            static_cast<std::uint32_t>(upper),static_cast<std::uint32_t>(trial.smaller->payload.size())};
      }
      if(trial.smaller) {
        if(best.smaller)scratch=std::move(best.smaller->payload);
        best.smaller=std::move(trial.smaller);
        winning_limit=upper;
      }
      best.evaluated=trial.evaluated;
    };
    const auto trial_presets=[&](std::span<const std::byte> source,std::uint32_t codec) {
      encode(source,params,codec,level);
      if(best.evaluated && alternative && limit()>16)encode(source,*alternative,codec,alternate_level);
    };

    trial_presets(input,kStoreZstd);
    if(impl_->options.experimental_cold_byte_planes && best.evaluated && limit()>16 && plane_extent(input)) {
      try {
        auto transformed=cold_plane_extent(input);
        auto planes=std::span(transformed).subspan(plane_prefix_bytes);
        for(const auto codec:{kStoreZstdBytePlanes,kStoreZstdDeltaPlanes}) {
          if(!best.evaluated || limit()<=16)break;
          if(codec==kStoreZstdDeltaPlanes)encode_plane_deltas(planes,plane_width);
          trial_presets(transformed,codec);
        }
      }catch(const std::bad_alloc&) {best.evaluated=false;}
    }
  }

  // Reusing the larger old buffer can leave the final frame with more
  // capacity than a fresh winning preset would have allocated. Once scratch
  // has been released, optionally right-size just that exceptional winner.
  // Allocation refusal preserves the already completed encoding.
  if(best.smaller && best.smaller->payload.capacity()>=winning_limit) {
    try {
      auto& payload=best.smaller->payload;
      Bytes compact(payload.begin(),payload.end());
      if(observation) {
        ++observation->output_buffer_growths;
        observation->copied_output_bytes+=compact.size();
        observation->peak_output_buffer_capacity=(std::max)(observation->peak_output_buffer_capacity,
            payload.capacity()+compact.capacity());
      }
      if(compact.capacity()<payload.capacity())payload=std::move(compact);
    }catch(const std::bad_alloc&) {}
  }

  try {
    if(best.smaller)best.smaller=verify_encoding(std::move(*best.smaller),input);
    if(observation && best.evaluated && best.smaller && winning) {
      winning->encoded_digest=record_digest(best.smaller->payload);
      observation->winning=*winning;
    }
    return best;
  }catch(const std::bad_alloc&) {return {};}
#else
  (void)input;(void)old_size;
  return {};
#endif
}
std::optional<EncodedStoreObject> StoreCodecEncoder::replay_cold_encoding(
    std::span<const std::byte> input,std::size_t old_size,const ColdStoreRecipe& recipe) {
#ifdef FLITZFS_STORE_HAS_ZSTD
  const bool planar=recipe.codec==kStoreZstdBytePlanes || recipe.codec==kStoreZstdDeltaPlanes;
  if(impl_->options.mode==StoreCompressionMode::raw || !store_zstd_available() ||
      input.empty() || input.size()>cold_block_bytes || old_size>input.size() ||
      recipe.exclusive_limit>old_size || recipe.exclusive_limit<=16 ||
      !recipe.stored || recipe.stored>=recipe.exclusive_limit ||
      !recipe.level || recipe.level>static_cast<std::uint32_t>(ZSTD_maxCLevel()) ||
      (recipe.codec!=kStoreZstd && (!planar || !impl_->options.experimental_cold_byte_planes || !plane_extent(input))))
    return {};
  const auto params=ZSTD_getCParams(static_cast<int>(recipe.level),input.size(),0);
  const auto estimate=ZSTD_estimateCCtxSize_usingCParams(params);
  if(ZSTD_isError(estimate) || estimate>impl_->allocation_limit)return {};
  auto* ctx=impl_->encoding_context();
  if(!ctx)return {};
  try {
    Bytes transformed;
    auto source=input;
    if(planar) {
      transformed=cold_plane_extent(input);
      if(recipe.codec==kStoreZstdDeltaPlanes)
        encode_plane_deltas(std::span(transformed).subspan(plane_prefix_bytes),plane_width);
      source=transformed;
    }
    Bytes scratch;
    auto trial=cold_encode_preset(ctx,source,params,recipe.exclusive_limit,recipe.codec,scratch);
    if(!trial.evaluated || !trial.smaller || trial.smaller->payload.size()!=recipe.stored ||
        record_digest(trial.smaller->payload)!=recipe.encoded_digest)return {};
    return verify_encoding(std::move(*trial.smaller),input);
  }catch(const std::bad_alloc&) {return {};}
  catch(const std::runtime_error&) {return {};} // Optional receipt; ordinary trial remains authoritative.
#else
  (void)input;(void)old_size;(void)recipe;
  return {};
#endif
}
Bytes prepend_lz4_literals(std::span<const std::byte> prefix,std::span<const std::byte> block,
    std::size_t decoded_body_bytes) {
  if(prefix.empty() || block.empty() || block.size()>=decoded_body_bytes ||
      decoded_body_bytes>kStoreMaxObjectBytes || prefix.size()>kStoreMaxObjectBytes-decoded_body_bytes)
    return {};
  const auto token=std::to_integer<unsigned>(block.front());
  std::size_t literals=token>>4,header=1;
  if(literals==15) {
    unsigned extension;
    do {
      if(header==block.size())return {};
      extension=std::to_integer<unsigned>(block[header++]);
      literals+=extension;
      if(literals>decoded_body_bytes)return {};
    }while(extension==255);
  }
  if(literals>decoded_body_bytes || literals>block.size()-header)return {};
  const auto combined=prefix.size()+literals;
  const auto extended=combined>=15;
  const auto token_bytes=extended?2+(combined-15)/255:1;
  const auto remaining=block.subspan(header);
  const auto size=token_bytes+prefix.size()+remaining.size();
  if(size>=prefix.size()+decoded_body_bytes)return {};

  Bytes result;
  result.reserve(size);
  result.push_back(static_cast<std::byte>(((std::min)(combined,std::size_t{15})<<4)|(token&15U)));
  if(extended) {
    auto extra=combined-15;
    while(extra>=255){result.push_back(std::byte{255});extra-=255;}
    result.push_back(static_cast<std::byte>(extra));
  }
  // Inserting bytes before the first literal shifts both ends of each match.
  // The existing offsets, match-length extensions and final literals remain valid.
  result.insert(result.end(),prefix.begin(),prefix.end());
  result.insert(result.end(),remaining.begin(),remaining.end());
  return result;
}
std::optional<EncodedStoreObject> StoreCodecEncoder::verify_lz4_candidate(std::span<const std::byte> input,
    std::span<const std::byte> candidate,std::uint32_t literal_prefix_bytes) {
  if(input.size()>kStoreMaxObjectBytes)fail("object exceeds codec limit");
  if(impl_->options.mode==StoreCompressionMode::raw || candidate.empty() ||
      literal_prefix_bytes>=input.size() || candidate.size()>=input.size()-literal_prefix_bytes ||
      !store_lz4_available())
    return {};

  // Validate independently of the prefix. An LZ4 block cannot use newly
  // prepended metadata as a dictionary to pass validation.
  const auto suffix=input.subspan(literal_prefix_bytes);
  Bytes owned;
  try {
    const auto decoded=impl_->verifier.decode(kStoreLz4,candidate,static_cast<std::uint32_t>(suffix.size()));
    if(equal_bytes(decoded,suffix)) {
      if(literal_prefix_bytes)
        owned=prepend_lz4_literals(input.first(literal_prefix_bytes),candidate,suffix.size());
      else
        owned.assign(candidate.begin(),candidate.end());
    }
  }catch(const std::exception&) {
    owned.clear();
  }
  if(owned.empty())return {};
  return EncodedStoreObject{kStoreLz4,std::move(owned),record_digest(input),false,0,true};
}
std::optional<EncodedStoreObject> StoreCodecEncoder::compare_lz4_with_cpu(
    std::span<const std::byte> input,std::size_t candidate_bytes) {
  auto baseline=encode_compressed(input,false);
  const auto best=baseline.codec==kStoreRaw?input.size():baseline.payload.size();
  if(candidate_bytes>=best)return verify_encoding(std::move(baseline),input);
  return {};
}
EncodedStoreObject StoreCodecEncoder::encode_with_lz4(std::span<const std::byte> input,
    std::span<const std::byte> candidate,std::uint32_t literal_prefix_bytes) {
  if(auto verified=verify_lz4_candidate(input,candidate,literal_prefix_bytes)) {
    if(auto cpu=compare_lz4_with_cpu(input,verified->payload.size()))return std::move(*cpu);
    return std::move(*verified);
  }
  return encode(input);
}
EncodedStoreObject StoreCodecEncoder::encode_with_matches(Bytes input,std::span<const StoreMatchProposal> matches) {
#ifdef FLITZFS_STORE_HAS_SEQUENCE_API
  if(store_match_sequences_available() && impl_->options.mode==StoreCompressionMode::automatic &&
      input.size()<=kStoreMaxMatchInputBytes && !matches.empty() && matches.size()<=kStoreMaxMatchProposals) {
    auto baseline=encode(std::span<const std::byte>(input));
    // Zero and a one-byte motif cannot be beaten by a Zstandard frame.
    if(baseline.payload.size()<16)return baseline;
    try {
      std::vector<ZSTD_Sequence> sequences;
      sequences.reserve(matches.size());
      std::uint32_t cursor=0;
      for(const auto& match:matches) {
        const auto [position,distance,length]=match;
        if(position<cursor || position>input.size() || !distance || distance>position ||
            length<4 || length>input.size()-position ||
            !std::equal(input.begin()+position,input.begin()+position+length,input.begin()+position-distance))
          return baseline;
        sequences.push_back({distance,position-cursor,length,0});
        cursor=position+length;
      }
      auto* context=impl_->prepare_context();
      checked(ZSTD_CCtx_setParameter(context,ZSTD_c_validateSequences,1),"sequence validation");
      checked(ZSTD_CCtx_setParameter(context,ZSTD_c_minMatch,4),"sequence minimum match");
      Bytes candidate(ZSTD_compressBound(input.size()));
      const auto n=ZSTD_compressSequences(context,candidate.data(),candidate.size(),
          sequences.data(),sequences.size(),input.data(),input.size());
      if(ZSTD_isError(n) || n>baseline.payload.size() || n+16>input.size())return baseline;
      candidate.resize(n);
      if(const auto decoded=impl_->verifier.decode(kStoreZstd,candidate,static_cast<std::uint32_t>(input.size()));
          !equal_bytes(decoded,input))return baseline;
      return {kStoreZstd,std::move(candidate),record_digest(input),true,
          static_cast<std::uint32_t>(baseline.payload.size())};
    }catch(const std::exception&) {
      // An optional suggestion cannot prevent the ordinary CPU result.
      impl_->context.reset();
    }
    return baseline;
  }
#else
  (void)matches;
#endif
  return encode(std::move(input));
}
} // namespace detail
} // namespace flitzfs
