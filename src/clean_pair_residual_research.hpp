#pragma once
// Original isolated FLTZPG01 paired-residual research. The verified FLTZCG01
// generation remains the incumbent. No existing wire, default, recovery commit,
// filesystem API, native provider or product authority is changed.
#include "clean_generation.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace flitzfs::clean_pair_residual_research {
namespace cg = flitzfs::clean_generation;
using cg::Byte;
using cg::Bytes;
using cg::Digest;
using cg::Mut;
using cg::View;
inline constexpr std::size_t width = 8;
inline constexpr std::size_t max_states = 1u << width;
inline constexpr std::size_t max_pair_offers = 896;
inline constexpr std::size_t max_residual_bytes = max_pair_offers * cg::chunk_bytes;
inline constexpr std::uint16_t no_partner = std::numeric_limits<std::uint16_t>::max();
inline constexpr std::uint32_t no_base = std::numeric_limits<std::uint32_t>::max();
inline constexpr std::uint32_t no_delta = std::numeric_limits<std::uint32_t>::max();
inline constexpr std::array<Byte,8> magic{'F','L','T','Z','P','G','0','1'};
inline constexpr std::size_t max_complete = cg::max_manifest + cg::max_logical + 32;
static_assert(width == 8 && cg::max_chunks == 256 && max_states == 256);
static_assert(max_residual_bytes == 58720256 && max_complete == 16801952);

struct Work {
    std::size_t singles{};
    std::size_t pairs{};
    std::size_t residual_bytes{};
    std::size_t admitted{};
};
struct Packet {
    Bytes manifest;
    Bytes payload;
    Digest manifest_sha{};
};
struct Offer {
    std::size_t incumbent_complete{};
    std::size_t paired_complete{};
    Work work{};
    std::optional<Packet> selected;
};
struct ReadResult {
    Bytes bytes;
    std::size_t stored_records{};
};

namespace detail {
inline void need(bool good,const char* why) {
    cg::need(good,why);
}
inline std::size_t add(std::size_t a,std::size_t b,std::size_t bound,const char* why) {
    need(a<=bound && b<=bound-a,why);
    return a+b;
}
inline std::uint32_t u32(std::size_t n) {
    need(n<=std::numeric_limits<std::uint32_t>::max(),"PG_INTEGER");
    return static_cast<std::uint32_t>(n);
}
inline std::size_t complete(std::size_t count,std::size_t payload) {
    need(count<=cg::max_chunks && payload<=cg::max_logical,"PG_COMPLETE_EXTENT");
    const auto table=cg::manifest_header+count*cg::entry_bytes;
    return add(add(table,payload,max_complete,"PG_COMPLETE_PRICE"),32,max_complete,"PG_COMPLETE_PRICE");
}
inline View chunk(View source,std::size_t ordinal) {
    const auto count=cg::chunk_count(source.size());
    need(ordinal<count,"PG_CHUNK_INDEX");
    const auto offset=ordinal*cg::chunk_bytes;
    return source.subspan(offset,(std::min)(cg::chunk_bytes,source.size()-offset));
}
inline Bytes xor_bytes(View a,View b) {
    need(a.size()>0 && a.size()<=cg::chunk_bytes && a.size()==b.size(),"PG_XOR_EXTENT");
    Bytes out(a.size());
    for(std::size_t i=0;i<a.size();++i)
        out[i]=static_cast<Byte>(a[i]^b[i]);
    return out;
}
inline void xor_in_place(Mut a,View b) {
    need(a.size()>0 && a.size()<=cg::chunk_bytes && a.size()==b.size(),"PG_XOR_EXTENT");
    for(std::size_t i=0;i<a.size();++i)
        a[i]=static_cast<Byte>(a[i]^b[i]);
}
using Singles=std::array<std::uint32_t,width>;
using Deltas=std::array<std::uint32_t,width*width>;
using LocalPartners=std::array<std::uint16_t,width>;
struct Table {
    std::array<std::uint32_t,max_states> cost{};
    std::array<std::uint8_t,max_states> choice{};
};
inline constexpr std::uint8_t singleton=std::numeric_limits<std::uint8_t>::max();
inline std::size_t first(std::size_t mask,std::size_t count) {
    need(count>0 && count<=width && mask>0 && mask<(std::size_t{1}<<count),"PG_MASK");
    for(std::size_t i=0;i<count;++i)
        if((mask&(std::size_t{1}<<i))!=0) return i;
    need(false,"PG_MASK_EMPTY");
    return 0;
}
// Exact fixed full-cover DP, no heuristic or greedy binding; increasing mask
// only reads prior lower masks. Strict replacement preserves singleton ties,
// then the lower eligible partner ordinal among equal pair improvements.
inline Table solve(const Singles& single,const Deltas& delta,std::size_t count) {
    need(count>0 && count<=width,"PG_WINDOW_COUNT");
    for(std::size_t i=0;i<count;++i) {
        need(single[i]>0 && single[i]<=cg::chunk_bytes,"PG_SINGLE_PRICE");
        for(std::size_t j=i+1;j<count;++j) {
            const auto v=delta[i*width+j];
            need(v==no_delta || (v>0 && v<single[j]),"PG_DELTA_PRICE");
        }
    }
    Table table{};
    table.choice.fill(singleton);
    const auto end=std::size_t{1}<<count;
    constexpr auto bound=width*cg::chunk_bytes;
    for(std::size_t mask=1;mask<end;++mask) {
        const auto i=first(mask,count);
        const auto rest=mask^(std::size_t{1}<<i);
        auto best=add(single[i],table.cost[rest],bound,"PG_DP_COST");
        for(std::size_t j=i+1;j<count;++j) {
            const auto bit=std::size_t{1}<<j;
            const auto v=delta[i*width+j];
            if((rest&bit)==0 || v==no_delta) continue;
            const auto candidate=add(add(single[i],v,bound,"PG_DP_COST"),
                                     table.cost[rest^bit],bound,"PG_DP_COST");
            if(candidate<best) {
                best=candidate;
                table.choice[mask]=static_cast<std::uint8_t>(j);
            }
        }
        table.cost[mask]=u32(best);
    }
    return table;
}
inline LocalPartners choices(const Table& table,std::size_t count,std::size_t mask) {
    need(count>0 && count<=width && mask<(std::size_t{1}<<count),"PG_CHOICE_MASK");
    LocalPartners pairs{};
    pairs.fill(no_partner);
    while(mask!=0) {
        const auto i=first(mask,count);
        const auto j=table.choice[mask];
        mask^=std::size_t{1}<<i;
        if(j==singleton) continue;
        need(j>i && j<count && (mask&(std::size_t{1}<<j))!=0 &&
             pairs[i]==no_partner && pairs[j]==no_partner,"PG_CHOICE_PARTNER");
        pairs[i]=j;
        pairs[j]=static_cast<std::uint16_t>(i);
        mask^=std::size_t{1}<<j;
    }
    return pairs;
}
struct Window {
    LocalPartners partners{};
    Singles prices{};
    std::size_t old_payload{};
    std::size_t paired_payload{};
    Work work{};
};
inline Window window(std::span<const View> rows) {
    need(!rows.empty() && rows.size()<=width,"PG_WINDOW_COUNT");
    Singles single{};
    Deltas delta{};
    delta.fill(no_delta);
    Window result{};
    result.work.singles=rows.size();
    constexpr auto bound=width*cg::chunk_bytes;
    for(std::size_t i=0;i<rows.size();++i) {
        const auto data=rows[i];
        need(data.size()>0 && data.size()<=cg::chunk_bytes &&
             (i+1==rows.size() || data.size()==cg::chunk_bytes),"PG_WINDOW_GEOMETRY");
        const auto offer=cg::frame_offer(data);
        single[i]=u32(offer.wire?offer.wire->size():data.size());
        result.old_payload=add(result.old_payload,single[i],bound,"PG_WINDOW_PRICE");
    }
    for(std::size_t i=0;i<rows.size();++i) {
        for(std::size_t j=i+1;j<rows.size();++j) {
            if(rows[i].size()!=rows[j].size()) continue;
            result.work.pairs=add(result.work.pairs,1,width*(width-1)/2,"PG_PAIR_COUNT");
            result.work.residual_bytes=add(result.work.residual_bytes,rows[i].size(),
                width*(width-1)/2*cg::chunk_bytes,"PG_PAIR_WORK");
            // Only one candidate residual and one complete inner offer live
            // inside this pair iteration; only its exact accepted price survives.
            const auto residual=xor_bytes(rows[i],rows[j]);
            const auto offer=cg::frame_offer(View(residual));
            if(offer.wire && offer.wire->size()<single[j]) {
                delta[i*width+j]=u32(offer.wire->size());
                result.work.admitted=add(result.work.admitted,1,result.work.pairs,"PG_PAIR_ADMITTED");
            }
        }
    }
    const auto table=solve(single,delta,rows.size());
    const auto mask=(std::size_t{1}<<rows.size())-1;
    result.partners=choices(table,rows.size(),mask);
    result.prices=single;
    for(std::size_t i=0;i<rows.size();++i) {
        const auto b=result.partners[i];
        if(b!=no_partner && b<i) {
            const auto price=delta[static_cast<std::size_t>(b)*width+i];
            need(price!=no_delta && price<single[i],"PG_SELECTED_DELTA");
            result.prices[i]=price;
        }
        result.paired_payload=add(result.paired_payload,result.prices[i],bound,"PG_WINDOW_PRICE");
    }
    need(result.paired_payload==table.cost[mask] && result.paired_payload<=result.old_payload,"PG_WINDOW_OPTIMAL");
    return result;
}
struct Plan {
    std::array<std::uint16_t,cg::max_chunks> partners{};
    std::array<std::uint32_t,cg::max_chunks> prices{};
    std::size_t count{};
    std::size_t old_payload{};
    std::size_t paired_payload{};
    Work work{};
};
inline void accumulate(Work& a,const Work& b) {
    a.singles=add(a.singles,b.singles,cg::max_chunks,"PG_WORK_SINGLES");
    a.pairs=add(a.pairs,b.pairs,max_pair_offers,"PG_WORK_PAIRS");
    a.residual_bytes=add(a.residual_bytes,b.residual_bytes,max_residual_bytes,"PG_WORK_BYTES");
    a.admitted=add(a.admitted,b.admitted,a.pairs,"PG_WORK_ADMITTED");
}
inline Plan plan(View source) {
    Plan out{};
    out.partners.fill(no_partner);
    out.count=cg::chunk_count(source.size());
    for(std::size_t start=0;start<out.count;start+=width) {
        const auto count=(std::min)(width,out.count-start);
        std::array<View,width> views{};
        for(std::size_t i=0;i<count;++i) views[i]=chunk(source,start+i);
        const auto w=window(std::span<const View>(views).first(count));
        accumulate(out.work,w.work);
        out.old_payload=add(out.old_payload,w.old_payload,source.size(),"PG_TOTAL_PRICE");
        out.paired_payload=add(out.paired_payload,w.paired_payload,source.size(),"PG_TOTAL_PRICE");
        for(std::size_t i=0;i<count;++i) {
            const auto b=w.partners[i];
            if(b!=no_partner) {
                need(b<count && start+b<out.count,"PG_GLOBAL_PARTNER");
                out.partners[start+i]=static_cast<std::uint16_t>(start+b);
            }
            out.prices[start+i]=w.prices[i];
        }
    }
    need(out.work.singles==out.count && out.paired_payload<=out.old_payload,"PG_TOTAL_OPTIMAL");
    return out;
}
enum class Kind : std::uint32_t { raw=0, frame=1, residual=2 };
struct Entry {
    std::size_t logical_offset{};
    std::size_t logical_size{};
    Kind kind{};
    std::size_t stored_offset{};
    std::size_t stored_size{};
    std::uint32_t base=no_base;
    Digest raw_sha{};
    Digest stored_sha{};
};
inline void header(Mut table,std::size_t logical,std::size_t count,
                   std::uint64_t generation,const Digest& previous) {
    need(cg::chain_valid(generation,previous) && count==cg::chunk_count(logical) &&
         table.size()==cg::manifest_header+count*cg::entry_bytes,"PG_BUILD_HEADER");
    std::copy(magic.begin(),magic.end(),table.begin());
    cg::put(table,8,4,1);cg::put(table,12,4,cg::manifest_header);
    cg::put(table,16,8,generation);cg::put(table,24,8,logical);
    cg::put(table,32,4,count);cg::put(table,36,4,cg::entry_bytes);
    cg::put_digest(table,48,previous);
    cg::put(table,112,4,width);cg::put(table,116,4,1);
}
inline void write_entry(Mut table,std::size_t ordinal,const Entry& entry) {
    need(ordinal<cg::max_chunks && table.size()>=cg::manifest_header,"PG_WRITE_INDEX");
    const auto p=cg::manifest_header+ordinal*cg::entry_bytes;
    need(p<=table.size() && cg::entry_bytes<=table.size()-p,"PG_WRITE_INDEX");
    cg::put(table,p,8,entry.logical_offset);cg::put(table,p+8,4,entry.logical_size);
    cg::put(table,p+12,4,static_cast<std::uint32_t>(entry.kind));
    cg::put(table,p+16,8,entry.stored_offset);cg::put(table,p+24,4,entry.stored_size);
    cg::put(table,p+28,4,entry.base);
    cg::put_digest(table,p+32,entry.raw_sha);cg::put_digest(table,p+64,entry.stored_sha);
}
inline void emit(Packet& out,View source,const Plan& p,std::size_t i,bool residual) {
    need(i<p.count,"PG_EMIT_INDEX");
    const auto raw=chunk(source,i);
    const auto base=p.partners[i];
    Bytes delta;
    View material=raw;
    if(residual) {
        need(base<i && base<p.count && i/width==base/width &&
             p.partners[base]==i,"PG_EMIT_BASE");
        delta=xor_bytes(chunk(source,base),raw);
        material=View(delta);
    }
    const auto offer=cg::frame_offer(material);
    const auto kind=residual?Kind::residual:offer.wire?Kind::frame:Kind::raw;
    need(!residual || offer.wire.has_value(),"PG_RESIDUAL_OFFER");
    const View stored=offer.wire?View(*offer.wire):material;
    need(stored.size()==p.prices[i] && stored.size()>0 && stored.size()<=raw.size(),
         "PG_EMIT_PRICE");
    if(offer.wire) {
        auto check=cg::frame_decode(stored,raw.size());
        if(residual) xor_in_place(Mut(check),chunk(source,base));
        need(std::equal(check.begin(),check.end(),raw.begin(),raw.end()),"PG_ENCODER_PARITY");
    } else {
        need(!residual && offer.attempted>=raw.size(),"PG_RAW_CANONICAL");
    }
    const auto offset=out.payload.size();
    need(offset<=p.paired_payload && stored.size()<=p.paired_payload-offset,"PG_EMIT_CAP");
    const Entry e{i*cg::chunk_bytes,raw.size(),kind,offset,stored.size(),
        residual?static_cast<std::uint32_t>(base):no_base,cg::sha256(raw),cg::sha256(stored)};
    write_entry(Mut(out.manifest),i,e);
    out.payload.insert(out.payload.end(),stored.begin(),stored.end());
}
inline Packet materialize(View source,const Plan& p,std::uint64_t generation,const Digest& previous) {
    need(p.count==cg::chunk_count(source.size()) && p.paired_payload<p.old_payload &&
         p.old_payload<=source.size(),"PG_MATERIALIZE_PRICE");
    Packet out{};
    out.manifest.assign(cg::manifest_header+p.count*cg::entry_bytes,0);
    header(Mut(out.manifest),source.size(),p.count,generation,previous);
    out.payload.reserve(p.paired_payload);
    std::array<bool,cg::max_chunks> emitted{};
    for(std::size_t i=0;i<p.count;++i) {
        if(emitted[i]) continue;
        const auto b=p.partners[i];
        need(b==no_partner || (b>i && b<p.count && b/width==i/width &&
             p.partners[b]==i && !emitted[b]),"PG_EMIT_PARTNER");
        emit(out,source,p,i,false);
        emitted[i]=true;
        if(b!=no_partner) {
            emit(out,source,p,b,true);
            emitted[b]=true;
        }
    }
    for(std::size_t i=0;i<p.count;++i) need(emitted[i],"PG_EMIT_ROSTER");
    need(out.payload.size()==p.paired_payload,"PG_EMIT_TAIL");
    cg::put(Mut(out.manifest),40,8,out.payload.size());
    cg::put_digest(Mut(out.manifest),80,cg::sha256(View(out.payload)));
    out.manifest_sha=cg::sha256(View(out.manifest));
    return out;
}
} // namespace detail

// Caller owns immutable source and independent generation/previous authority.
// No new packet on tie/no improvement. A refusal throws, not a fallback.
inline Offer offer(View source,std::uint64_t generation,const Digest& previous) {
    detail::need(cg::chain_valid(generation,previous),"PG_CHAIN");
    const auto p=detail::plan(source);
    Offer out{detail::complete(p.count,p.old_payload),detail::complete(p.count,p.paired_payload),p.work,std::nullopt};
    if(out.paired_complete<out.incumbent_complete)
        out.selected=detail::materialize(source,p,generation,previous);
    return out;
}

class Reader {
public:
    Reader(const Reader&)=delete;
    Reader& operator=(const Reader&)=delete;
    Reader(Reader&& other) noexcept :
        manifest_(std::move(other.manifest_)),payload_(std::move(other.payload_)),
        rows_(std::move(other.rows_)),partners_(other.partners_),generation_(other.generation_),
        logical_(other.logical_),manifest_sha_(other.manifest_sha_),live_(other.live_) {
        other.live_=false;
    }
    Reader& operator=(Reader&&)=delete;
    // Expected tuple is independently supplied. Private copies and complete
    // canonical plan/whole price validation precede any live Reader return.
    static Reader open(View manifest,View payload,std::uint64_t expected_generation,
                       const Digest& expected_manifest,const Digest& previous) {
        detail::need(manifest.size()>=cg::manifest_header && manifest.size()<=cg::max_manifest &&
            payload.size()<=cg::max_logical,"PG_OPEN_EXTENT");
        Reader r;
        r.manifest_.assign(manifest.begin(),manifest.end());
        r.payload_.assign(payload.begin(),payload.end());
        r.admit(expected_generation,expected_manifest,previous);
        r.verify_all();
        r.live_=true;
        return r;
    }
    [[nodiscard]] std::size_t size() const { detail::need(live_,"PG_READER_STATE");return logical_; }
    [[nodiscard]] std::size_t records() const { detail::need(live_,"PG_READER_STATE");return rows_.size(); }
    [[nodiscard]] std::uint64_t generation() const { detail::need(live_,"PG_READER_STATE");return generation_; }
    [[nodiscard]] Digest manifest_sha() const { detail::need(live_,"PG_READER_STATE");return manifest_sha_; }

    [[nodiscard]] ReadResult read(std::size_t offset,std::size_t length) const {
        detail::need(live_ && offset<=logical_ && length<=cg::chunk_bytes &&
            length<=logical_-offset,"PG_READ_RANGE");
        ReadResult result{Bytes(length),0};
        std::size_t written=0;
        while(written<length) {
            const auto absolute=offset+written;
            const auto index=absolute/cg::chunk_bytes;
            detail::need(index<rows_.size(),"PG_READ_INDEX");
            const auto within=absolute-rows_[index].logical_offset;
            auto raw=decode(index,result.stored_records);
            detail::need(within<raw.size(),"PG_READ_WITHIN");
            const auto amount=(std::min)(length-written,raw.size()-within);
            detail::need(amount>0,"PG_READ_PROGRESS");
            std::copy_n(View(raw).subspan(within,amount).begin(),amount,
                        Mut(result.bytes).subspan(written,amount).begin());
            written+=amount;
        }
        detail::need(written==length && result.stored_records<=4,"PG_READ_BOUND");
        return result;
    }
private:
    Reader()=default;
    using Entry=detail::Entry;
    using Kind=detail::Kind;
    Bytes manifest_;
    Bytes payload_;
    std::vector<Entry> rows_;
    std::array<std::uint16_t,cg::max_chunks> partners_{};
    std::uint64_t generation_{};
    std::size_t logical_{};
    Digest manifest_sha_{};
    bool live_{};

    void admit(std::uint64_t generation,const Digest& expected,const Digest& previous) {
        const View table(manifest_),payload(payload_);
        manifest_sha_=cg::sha256(table);
        detail::need(cg::chain_valid(generation,previous) && manifest_sha_==expected,"PG_EXPECTED");
        detail::need(std::equal(magic.begin(),magic.end(),table.begin()) &&
            cg::get(table,8,4)==1 && cg::get(table,12,4)==cg::manifest_header &&
            cg::get(table,16,8)==generation && cg::digest_at(table,48)==previous &&
            cg::get(table,112,4)==width && cg::get(table,116,4)==1 &&
            cg::zero(table.subspan(120,8)),"PG_HEADER");
        const auto logical=cg::get(table,24,8);
        detail::need(logical<=cg::max_logical,"PG_LOGICAL_CAP");
        logical_=static_cast<std::size_t>(logical);
        generation_=generation;
        const auto count=cg::chunk_count(logical_);
        detail::need(cg::get(table,32,4)==count && cg::get(table,36,4)==cg::entry_bytes &&
            table.size()==cg::manifest_header+count*cg::entry_bytes &&
            cg::get(table,40,8)==payload.size() && payload.size()<=logical_ &&
            cg::sha256(payload)==cg::digest_at(table,80),"PG_TABLE");
        partners_.fill(no_partner);
        rows_.reserve(count);
        for(std::size_t i=0;i<count;++i) {
            const auto p=cg::manifest_header+i*cg::entry_bytes;
            const auto off=i*cg::chunk_bytes;
            const auto n=(std::min)(cg::chunk_bytes,logical_-off);
            const auto kind=cg::get(table,p+12,4);
            const auto offset=cg::get(table,p+16,8);
            const auto stored=cg::get(table,p+24,4);
            const auto base=cg::get(table,p+28,4);
            detail::need(cg::get(table,p,8)==off && cg::get(table,p+8,4)==n &&
                kind<=2 && stored>0 && stored<=n &&
                ((kind==0 && stored==n)||(kind!=0 && stored<n)) &&
                offset<=payload.size() && stored<=payload.size()-offset,"PG_ROW");
            if(kind==2) {
                detail::need(base<i && base/width==i/width,"PG_BASE_SCOPE");
                const auto b=static_cast<std::size_t>(base);
                detail::need(rows_[b].kind!=Kind::residual && rows_[b].base==no_base &&
                    rows_[b].logical_size==n && partners_[b]==no_partner,"PG_BASE_IDENTITY");
                partners_[b]=static_cast<std::uint16_t>(i);
                partners_[i]=static_cast<std::uint16_t>(b);
            } else {
                detail::need(base==no_base,"PG_BASE_SENTINEL");
            }
            rows_.push_back(Entry{off,n,static_cast<Kind>(kind),static_cast<std::size_t>(offset),
                static_cast<std::size_t>(stored),static_cast<std::uint32_t>(base),
                cg::digest_at(table,p+32),cg::digest_at(table,p+64)});
        }
        std::size_t cursor=0;
        const auto consume=[&](std::size_t i) {
            const auto& e=rows_[i];
            detail::need(e.stored_offset==cursor,"PG_PHYSICAL_ORDER");
            cursor=detail::add(cursor,e.stored_size,payload.size(),"PG_PHYSICAL_EXTENT");
        };
        for(std::size_t i=0;i<count;++i) {
            if(rows_[i].kind==Kind::residual) continue;
            consume(i);
            const auto b=partners_[i];
            if(b!=no_partner) {
                detail::need(b>i && b<count,"PG_PHYSICAL_PARTNER");
                consume(b);
            }
        }
        detail::need(cursor==payload.size(),"PG_PHYSICAL_TAIL");
    }
    View stored(std::size_t index,std::size_t& touched) const {
        detail::need(index<rows_.size(),"PG_DECODE_INDEX");
        const auto& e=rows_[index];
        const auto v=View(payload_).subspan(e.stored_offset,e.stored_size);
        detail::need(cg::sha256(v)==e.stored_sha,"PG_STORED_SHA");
        ++touched;
        return v;
    }
    Bytes independent(std::size_t index,std::size_t& touched) const {
        detail::need(index<rows_.size() && rows_[index].kind!=Kind::residual,"PG_INDEPENDENT_BASE");
        const auto& e=rows_[index];
        const auto v=stored(index,touched);
        Bytes raw;
        if(e.kind==Kind::raw) {
            detail::need(!cg::frame_offer(v).wire,"PG_RAW_CANONICAL");
            raw.assign(v.begin(),v.end());
        } else {
            raw=cg::frame_decode(v,e.logical_size);
        }
        detail::need(raw.size()==e.logical_size && cg::sha256(View(raw))==e.raw_sha,"PG_RAW_SHA");
        return raw;
    }
    Bytes decode(std::size_t index,std::size_t& touched) const {
        detail::need(index<rows_.size(),"PG_DECODE_INDEX");
        const auto& e=rows_[index];
        if(e.kind!=Kind::residual) return independent(index,touched);
        const auto v=stored(index,touched);
        auto raw=cg::frame_decode(v,e.logical_size);
        {
            detail::need(e.base<index && e.base/width==index/width,"PG_DECODE_BASE");
            const auto b=independent(e.base,touched);
            detail::xor_in_place(Mut(raw),View(b));
        }
        detail::need(raw.size()==e.logical_size && cg::sha256(View(raw))==e.raw_sha,"PG_RAW_SHA");
        const auto o=cg::frame_offer(View(raw));
        const auto price=o.wire?o.wire->size():raw.size();
        detail::need(e.stored_size<price,"PG_RESIDUAL_PRICE");
        return raw;
    }
    void verify_all() const {
        // Only a fixed logical window (<=524288 bytes) is retained for
        // independent complete-plan recomputation, not full plaintext.
        std::size_t old=0,new_price=0,compared=0;
        for(std::size_t start=0;start<rows_.size();start+=width) {
            const auto count=(std::min)(width,rows_.size()-start);
            std::array<Bytes,width> scratch{};
            std::array<View,width> views{};
            std::size_t touched=0;
            for(std::size_t i=0;i<count;++i) {
                scratch[i]=decode(start+i,touched);
                views[i]=View(scratch[i]);
                compared=detail::add(compared,scratch[i].size(),logical_,"PG_VERIFY_EXTENT");
            }
            detail::need(touched<=2*count,"PG_VERIFY_TOUCHED");
            const auto w=detail::window(std::span<const View>(views).first(count));
            old=detail::add(old,w.old_payload,logical_,"PG_VERIFY_PRICE");
            new_price=detail::add(new_price,w.paired_payload,logical_,"PG_VERIFY_PRICE");
            for(std::size_t i=0;i<count;++i) {
                const auto b=w.partners[i];
                const auto expected=b==no_partner?no_partner:static_cast<std::uint16_t>(start+b);
                detail::need(partners_[start+i]==expected,"PG_OPTIMAL_PARTNER");
                detail::need(rows_[start+i].stored_size==w.prices[i],"PG_OPTIMAL_PRICE");
            }
        }
        detail::need(compared==logical_ && new_price==payload_.size() &&
            detail::complete(rows_.size(),new_price)<detail::complete(rows_.size(),old),"PG_COMPLETE_PRICE");
    }
};
} // namespace flitzfs::clean_pair_residual_research
