#pragma once
// Newly authored isolated generation store. No old FlitzFS store or native provider dependency.
// The only project include is the exact original private period-classification research donor.
// New wire identifiers are private to this experiment; no existing format, ABI or default changes.
#include "framed_prefix_block_research.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace flitzfs::clean_generation {
using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;
using View = std::span<const Byte>;
using Mut = std::span<Byte>;
using Digest = std::array<Byte,32>;
namespace period = flitzfs::detail::framed_prefix_research;

inline constexpr std::size_t chunk_bytes=65536;
inline constexpr std::size_t max_chunks=256;
inline constexpr std::size_t max_logical=chunk_bytes*max_chunks;
inline constexpr std::size_t manifest_header=128;
inline constexpr std::size_t entry_bytes=96;
inline constexpr std::size_t max_manifest=manifest_header+entry_bytes*max_chunks;
inline constexpr std::size_t frame_header=16;
inline constexpr std::size_t frame_record=8;
inline constexpr std::array<Byte,8> manifest_magic{'F','L','T','Z','C','G','0','1'};
inline constexpr std::array<Byte,8> frame_magic{'F','C','G','F','R','M','0','1'};
static_assert(max_logical==16777216 && max_manifest==24704);
static_assert(period::block_bytes==4096 && period::max_blocks==16);
inline void need(bool ok,const char* why){if(!ok)throw std::invalid_argument(why);}

inline std::uint64_t get(View v,std::size_t p,std::size_t n){
    need(n>0 && n<=8 && p<=v.size() && n<=v.size()-p,"CG_INTEGER_RANGE");
    std::uint64_t x=0;
    for(std::size_t i=0;i<n;++i)x|=static_cast<std::uint64_t>(v[p+i])<<(8U*i);
    return x;
}
inline void put(Mut v,std::size_t p,std::size_t n,std::uint64_t x){
    need(n>0 && n<=8 && p<=v.size() && n<=v.size()-p,"CG_INTEGER_RANGE");
    if(n<8)need(x<(std::uint64_t{1}<<(8U*n)),"CG_INTEGER_WIDTH");
    for(std::size_t i=0;i<n;++i)v[p+i]=static_cast<Byte>((x>>(8U*i))&255U);
}
inline bool zero(View bytes){
    return std::all_of(bytes.begin(),bytes.end(),[](Byte b){return b==0;});
}
inline Digest digest_at(View v,std::size_t p){
    need(p<=v.size() && 32<=v.size()-p,"CG_DIGEST_RANGE");
    Digest d{};
    std::copy_n(v.subspan(p,32).begin(),32,d.begin());
    return d;
}
inline void put_digest(Mut v,std::size_t p,const Digest& d){
    need(p<=v.size() && d.size()<=v.size()-p,"CG_DIGEST_RANGE");
    std::copy(d.begin(),d.end(),v.subspan(p,d.size()).begin());
}

// SHA-256 integrity witness based on the published FIPS 180-4 equations/constants,
// independently authored here. Unkeyed hashes do not authenticate an untrusted
// expected manifest. This is not a FIPS-module validation or cryptographic API.
namespace detail {
inline constexpr std::array<std::uint32_t,64> round_constants{
    0x428a2f98U,0x71374491U,0xb5c0fbcfU,0xe9b5dba5U,0x3956c25bU,0x59f111f1U,0x923f82a4U,0xab1c5ed5U,
    0xd807aa98U,0x12835b01U,0x243185beU,0x550c7dc3U,0x72be5d74U,0x80deb1feU,0x9bdc06a7U,0xc19bf174U,
    0xe49b69c1U,0xefbe4786U,0x0fc19dc6U,0x240ca1ccU,0x2de92c6fU,0x4a7484aaU,0x5cb0a9dcU,0x76f988daU,
    0x983e5152U,0xa831c66dU,0xb00327c8U,0xbf597fc7U,0xc6e00bf3U,0xd5a79147U,0x06ca6351U,0x14292967U,
    0x27b70a85U,0x2e1b2138U,0x4d2c6dfcU,0x53380d13U,0x650a7354U,0x766a0abbU,0x81c2c92eU,0x92722c85U,
    0xa2bfe8a1U,0xa81a664bU,0xc24b8b70U,0xc76c51a3U,0xd192e819U,0xd6990624U,0xf40e3585U,0x106aa070U,
    0x19a4c116U,0x1e376c08U,0x2748774cU,0x34b0bcb5U,0x391c0cb3U,0x4ed8aa4aU,0x5b9cca4fU,0x682e6ff3U,
    0x748f82eeU,0x78a5636fU,0x84c87814U,0x8cc70208U,0x90befffaU,0xa4506cebU,0xbef9a3f7U,0xc67178f2U};
inline std::uint32_t small0(std::uint32_t x){return std::rotr(x,7)^std::rotr(x,18)^(x>>3);}
inline std::uint32_t small1(std::uint32_t x){return std::rotr(x,17)^std::rotr(x,19)^(x>>10);}
inline std::uint32_t big0(std::uint32_t x){return std::rotr(x,2)^std::rotr(x,13)^std::rotr(x,22);}
inline std::uint32_t big1(std::uint32_t x){return std::rotr(x,6)^std::rotr(x,11)^std::rotr(x,25);}
inline void absorb(std::array<std::uint32_t,8>& state,View block){
    need(block.size()==64,"CG_HASH_BLOCK");
    std::array<std::uint32_t,64> words{};
    for(std::size_t i=0;i<16;++i){
        std::uint32_t w=0;
        for(std::size_t j=0;j<4;++j)w=(w<<8)|static_cast<std::uint32_t>(block[i*4+j]);
        words[i]=w;
    }
    for(std::size_t i=16;i<words.size();++i)
        words[i]=small1(words[i-2])+words[i-7]+small0(words[i-15])+words[i-16];
    auto work=state;
    for(std::size_t t=0;t<words.size();++t){
        const auto choose=(work[4]&work[5])^(~work[4]&work[6]);
        const auto majority=(work[0]&work[1])^(work[0]&work[2])^(work[1]&work[2]);
        const auto x=work[7]+big1(work[4])+choose+round_constants[t]+words[t];
        const auto y=big0(work[0])+majority;
        work={x+y,work[0],work[1],work[2],work[3]+x,work[4],work[5],work[6]};
    }
    for(std::size_t i=0;i<state.size();++i)state[i]+=work[i];
}
} // namespace detail

inline Digest sha256(View input){
    need(input.size()<=max_logical,"CG_HASH_CAP");
    std::array<std::uint32_t,8> state{0x6a09e667U,0xbb67ae85U,0x3c6ef372U,0xa54ff53aU,
        0x510e527fU,0x9b05688cU,0x1f83d9abU,0x5be0cd19U};
    const auto full=input.size()/64;
    for(std::size_t i=0;i<full;++i)detail::absorb(state,input.subspan(i*64,64));
    const auto tail=input.subspan(full*64);
    std::array<Byte,128> final{};
    std::copy(tail.begin(),tail.end(),final.begin());
    final[tail.size()]=0x80U;
    const std::size_t extent=tail.size()<56?64:128;
    const auto bits=static_cast<std::uint64_t>(input.size())*8U;
    for(std::size_t i=0;i<8;++i)final[extent-1-i]=static_cast<Byte>((bits>>(i*8U))&255U);
    for(std::size_t i=0;i<extent;i+=64)detail::absorb(state,View(final).subspan(i,64));
    Digest result{};
    for(std::size_t i=0;i<state.size();++i)
        for(std::size_t j=0;j<4;++j)result[i*4+j]=static_cast<Byte>((state[i]>>(24U-8U*j))&255U);
    return result;
}

inline std::size_t blocks(std::size_t n){
    need(n>0 && n<=chunk_bytes,"CG_CHUNK_EXTENT");
    return 1+(n-1)/period::block_bytes;
}
struct FrameOffer {
    std::size_t attempted{};
    std::optional<Bytes> wire;
};
// Distinct generic chunk wire. The prior research codec's native prefix and
// native-shaped whole wire are NOT used. Only its new original classifier is reused.
inline FrameOffer frame_offer(View raw){
    const auto count=blocks(raw.size());
    period::Descriptors descriptors{};
    period::PrefixScratch scratch{};
    std::size_t stored=0;
    for(std::size_t i=0;i<count;++i){
        const auto off=i*period::block_bytes;
        const auto n=std::min(period::block_bytes,raw.size()-off);
        const auto d=period::classify(raw.subspan(off,n),scratch);
        need(d.logical==n && d.stored<=n && d.stored<=raw.size()-stored,"CG_FRAME_CLASS");
        descriptors[i]=d;
        stored+=d.stored;
    }
    const auto data=frame_header+frame_record*count;
    const auto complete=data+stored;
    need(complete<=frame_header+frame_record*period::max_blocks+chunk_bytes,"CG_FRAME_CAP");
    if(complete>=raw.size())return {complete,std::nullopt};
    Bytes wire(complete,0);
    Mut dst(wire);
    std::copy(frame_magic.begin(),frame_magic.end(),dst.begin());
    put(dst,8,4,raw.size());put(dst,12,2,count);put(dst,14,2,frame_record);
    std::size_t emitted=0;
    for(std::size_t i=0;i<count;++i){
        const auto d=descriptors[i];
        const auto p=frame_header+i*frame_record;
        put(dst,p,2,d.logical);put(dst,p+2,2,d.stored);
        dst[p+4]=static_cast<Byte>(d.kind);
        need(d.stored<=stored-emitted,"CG_FRAME_WRITE");
        const auto src=raw.subspan(i*period::block_bytes,d.stored);
        std::copy(src.begin(),src.end(),dst.subspan(data+emitted,d.stored).begin());
        emitted+=d.stored;
    }
    need(emitted==stored,"CG_FRAME_WRITE");
    return {complete,std::move(wire)};
}

inline Bytes frame_decode(View frame,std::size_t exact_raw){
    const auto count=blocks(exact_raw);
    const auto data=frame_header+frame_record*count;
    need(frame.size()>=data && frame.size()<exact_raw,"CG_FRAME_EXTENT");
    need(std::equal(frame_magic.begin(),frame_magic.end(),frame.begin()) &&
        get(frame,8,4)==exact_raw && get(frame,12,2)==count && get(frame,14,2)==frame_record,
        "CG_FRAME_HEADER");
    period::Descriptors descriptors{};
    std::size_t stored=0;
    for(std::size_t i=0;i<count;++i){
        const auto p=frame_header+i*frame_record;
        const auto off=i*period::block_bytes;
        const auto n=std::min(period::block_bytes,exact_raw-off);
        const auto l=get(frame,p,2),z=get(frame,p+2,2);
        const auto kind=frame[p+4];
        need(l==n && zero(frame.subspan(p+5,3)) && kind<=2,"CG_FRAME_DESCRIPTOR");
        need((kind==0 && z==l)||(kind==1 && z==0)||(kind==2 && z>0 && z<l),"CG_FRAME_KIND");
        need(stored<=frame.size()-data && z<=frame.size()-data-stored,"CG_FRAME_BODY");
        descriptors[i]={static_cast<std::uint16_t>(l),static_cast<std::uint16_t>(z),
            static_cast<period::Kind>(kind),{}};
        stored+=static_cast<std::size_t>(z);
    }
    need(stored==frame.size()-data,"CG_FRAME_BODY");
    Bytes raw(exact_raw,0);
    Mut output(raw);
    period::PrefixScratch scratch{};
    std::size_t used=0;
    for(std::size_t i=0;i<count;++i){
        const auto d=descriptors[i];
        auto out=output.subspan(i*period::block_bytes,d.logical);
        const auto bytes=frame.subspan(data+used,d.stored);
        if(d.kind==period::Kind::raw)std::copy(bytes.begin(),bytes.end(),out.begin());
        else if(d.kind==period::Kind::period)
            for(std::size_t j=0;j<out.size();++j)out[j]=bytes[j%d.stored];
        // zero blocks retain the preinitialized exact zeros.
        const auto canonical=period::classify(View(out),scratch);
        need(period::exact_descriptor(canonical,d),"CG_FRAME_CANONICAL");
        used+=d.stored;
    }
    need(used==stored,"CG_FRAME_BODY");
    return raw;
}

enum class Codec : std::uint32_t { raw=0, frame=1 };
struct Entry {
    std::size_t logical_offset{};
    std::size_t logical_size{};
    Codec codec{};
    std::size_t stored_offset{};
    std::size_t stored_size{};
    Digest raw_sha{};
    Digest stored_sha{};
};
struct Generation {
    Bytes manifest;
    Bytes payload;
    Digest manifest_sha{};
};
inline std::size_t chunk_count(std::size_t size){
    need(size<=max_logical,"CG_LOGICAL_CAP");
    return size==0?0:1+(size-1)/chunk_bytes;
}
inline bool chain_valid(std::uint64_t generation,const Digest& previous){
    return generation!=0 && (generation==1?zero(View(previous)):!zero(View(previous)));
}
inline void write_entry(Mut table,std::size_t i,const Entry& entry){
    const auto p=manifest_header+i*entry_bytes;
    put(table,p,8,entry.logical_offset);put(table,p+8,4,entry.logical_size);
    put(table,p+12,4,static_cast<std::uint32_t>(entry.codec));
    put(table,p+16,8,entry.stored_offset);put(table,p+24,4,entry.stored_size);
    put_digest(table,p+32,entry.raw_sha);put_digest(table,p+64,entry.stored_sha);
}
// Returns a complete immutable-generation candidate. Physical publication, exclusive
// file ownership, durable flush/close and generation-index CAS are caller responsibilities.
inline Generation build_generation(View source,std::uint64_t generation,const Digest& previous){
    need(chain_valid(generation,previous),"CG_CHAIN");
    const auto count=chunk_count(source.size());
    Generation result;
    result.manifest.assign(manifest_header+entry_bytes*count,0);
    Mut table(result.manifest);
    std::copy(manifest_magic.begin(),manifest_magic.end(),table.begin());
    put(table,8,4,1);put(table,12,4,manifest_header);
    put(table,16,8,generation);put(table,24,8,source.size());
    put(table,32,4,count);put(table,36,4,entry_bytes);
    put_digest(table,48,previous);
    // One bounded requested payload capacity prevents geometric reallocations;
    // each stored chunk is never larger than its original logical extent.
    result.payload.reserve(source.size());
    for(std::size_t i=0;i<count;++i){
        const auto off=i*chunk_bytes;
        const auto n=std::min(chunk_bytes,source.size()-off);
        const auto chunk=source.subspan(off,n);
        auto offer=frame_offer(chunk);
        const auto codec=offer.wire?Codec::frame:Codec::raw;
        const View stored=offer.wire?View(*offer.wire):chunk;
        need(stored.size()<=n && stored.size()<=max_logical-result.payload.size(),"CG_PAYLOAD_CAP");
        if(offer.wire){
            const auto checked=frame_decode(stored,n);
            need(std::equal(checked.begin(),checked.end(),chunk.begin(),chunk.end()),"CG_ENCODER_PARITY");
        }else need(offer.attempted>=n,"CG_RAW_CANONICAL");
        const Entry entry{off,n,codec,result.payload.size(),stored.size(),sha256(chunk),sha256(stored)};
        write_entry(table,i,entry);
        result.payload.insert(result.payload.end(),stored.begin(),stored.end());
    }
    put(table,40,8,result.payload.size());put_digest(table,80,sha256(View(result.payload)));
    result.manifest_sha=sha256(View(result.manifest));
    return result;
}

class Reader {
public:
    Reader(const Reader&)=delete;
    Reader& operator=(const Reader&)=delete;
    Reader(Reader&& other) noexcept:
        manifest_(std::move(other.manifest_)),payload_(std::move(other.payload_)),
        entries_(std::move(other.entries_)),generation_(other.generation_),logical_(other.logical_),
        manifest_sha_(other.manifest_sha_),live_(other.live_){other.live_=false;}
    Reader& operator=(Reader&&)=delete;
    // The independently trusted expected tuple is required; this function cannot
    // promote its own untrusted manifest hash into an authority decision.
    static Reader open(View manifest,View payload,std::uint64_t expected_generation,
                       const Digest& expected_manifest,const Digest& expected_previous){
        need(manifest.size()>=manifest_header && manifest.size()<=max_manifest &&
            payload.size()<=max_logical,"CG_OPEN_EXTENT");
        Reader reader;
        // Parse and verify private copies, not caller aliases. No plaintext is
        // published until every record and its decoded digest pass.
        reader.manifest_.assign(manifest.begin(),manifest.end());
        reader.payload_.assign(payload.begin(),payload.end());
        reader.admit(expected_generation,expected_manifest,expected_previous);
        reader.live_=true;
        reader.verify_all();
        return reader;
    }
    [[nodiscard]] std::size_t size()const{need(live_,"CG_READER_STATE");return logical_;}
    [[nodiscard]] std::uint64_t generation()const{need(live_,"CG_READER_STATE");return generation_;}
    [[nodiscard]] Digest manifest_sha()const{need(live_,"CG_READER_STATE");return manifest_sha_;}
    [[nodiscard]] std::size_t records()const{need(live_,"CG_READER_STATE");return entries_.size();}
    [[nodiscard]] Codec codec(std::size_t index)const{
        need(live_ && index<entries_.size(),"CG_RECORD_INDEX");return entries_[index].codec;
    }
    void verify_all()const{
        need(live_,"CG_READER_STATE");
        std::size_t compared=0;
        for(const auto& record:entries_){
            const auto raw=decode_record(record);
            need(raw.size()==record.logical_size && raw.size()<=logical_-compared,"CG_VERIFY_ALL");
            compared+=raw.size();
        }
        need(compared==logical_,"CG_VERIFY_ALL");
    }
    // A bounded ordinary random range. All touched records are verified again;
    // a cross-record failure publishes no partial result.
    [[nodiscard]] Bytes read(std::size_t offset,std::size_t length)const{
        need(live_ && offset<=logical_ && length<=chunk_bytes && length<=logical_-offset,"CG_READ_RANGE");
        Bytes result(length);
        std::size_t written=0;
        while(written<length){
            const auto absolute=offset+written;
            const auto index=absolute/chunk_bytes;
            need(index<entries_.size(),"CG_READ_INDEX");
            const auto& record=entries_[index];
            const auto within=absolute-record.logical_offset;
            const auto raw=decode_record(record);
            need(within<raw.size(),"CG_READ_OFFSET");
            const auto amount=std::min(length-written,raw.size()-within);
            auto dst=Mut(result).subspan(written,amount);
            const auto src=View(raw).subspan(within,amount);
            std::copy(src.begin(),src.end(),dst.begin());
            written+=amount;
        }
        return result;
    }
private:
    Reader()=default;
    Bytes manifest_;
    Bytes payload_;
    std::vector<Entry> entries_;
    std::uint64_t generation_{};
    std::size_t logical_{};
    Digest manifest_sha_{};
    bool live_{};
    void admit(std::uint64_t expected_generation,const Digest& expected_manifest,const Digest& previous){
        const View table(manifest_);
        const View payload(payload_);
        manifest_sha_=sha256(table);
        need(manifest_sha_==expected_manifest && chain_valid(expected_generation,previous),"CG_EXPECTED_MANIFEST");
        need(std::equal(manifest_magic.begin(),manifest_magic.end(),table.begin()) &&
            get(table,8,4)==1 && get(table,12,4)==manifest_header &&
            get(table,16,8)==expected_generation && digest_at(table,48)==previous &&
            zero(table.subspan(112,16)),"CG_HEADER");
        generation_=expected_generation;
        const auto logical=get(table,24,8);
        need(logical<=max_logical,"CG_LOGICAL_CAP");
        logical_=static_cast<std::size_t>(logical);
        const auto count=chunk_count(logical_);
        need(get(table,32,4)==count && get(table,36,4)==entry_bytes &&
            table.size()==manifest_header+entry_bytes*count &&
            get(table,40,8)==payload.size() && sha256(payload)==digest_at(table,80),"CG_TABLE");
        std::size_t stored_next=0;
        entries_.reserve(count);
        for(std::size_t i=0;i<count;++i){
            const auto p=manifest_header+i*entry_bytes;
            const auto off=i*chunk_bytes;
            const auto n=std::min(chunk_bytes,logical_-off);
            const auto codec=get(table,p+12,4),stored=get(table,p+24,4);
            need(get(table,p,8)==off && get(table,p+8,4)==n &&
                get(table,p+16,8)==stored_next && get(table,p+28,4)==0 &&
                codec<=1 && stored>0 && stored<=n &&
                ((codec==0 && stored==n)||(codec==1 && stored<n)) &&
                stored_next<=payload.size() && stored<=payload.size()-stored_next,"CG_RECORD");
            const Entry e{off,n,static_cast<Codec>(codec),stored_next,static_cast<std::size_t>(stored),
                digest_at(table,p+32),digest_at(table,p+64)};
            entries_.push_back(e);
            stored_next+=e.stored_size;
        }
        need(stored_next==payload.size(),"CG_PAYLOAD_TAIL");
    }
    [[nodiscard]] Bytes decode_record(const Entry& record)const{
        const View stored=View(payload_).subspan(record.stored_offset,record.stored_size);
        need(sha256(stored)==record.stored_sha,"CG_STORED_DIGEST");
        Bytes raw;
        if(record.codec==Codec::raw){
            need(!frame_offer(stored).wire,"CG_RAW_CANONICAL");
            raw.assign(stored.begin(),stored.end());
        }else raw=frame_decode(stored,record.logical_size);
        need(raw.size()==record.logical_size && sha256(View(raw))==record.raw_sha,"CG_RAW_DIGEST");
        return raw;
    }
};
} // namespace flitzfs::clean_generation
