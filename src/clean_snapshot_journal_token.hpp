#pragma once
// Original fixed synthetic journal receipt grammar for the read-only native
// snapshot adapter. No native handles, paths, observer-side authority minting,
// file writes or deployment. The caller must independently retain expectations.
#include "clean_dirty_writeback_journal.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace flitzfs::clean_product::snapshot_journal_token {
namespace cg=flitzfs::clean_generation;
namespace pv=cg::persistent;
namespace dj=cg::dirty_journal;
inline constexpr std::string_view tag="FLITZ_SNAPSHOT_JOURNAL1";
inline constexpr std::size_t wire_extent=631;
inline constexpr std::array<std::size_t,15> widths{16,32,32,32,32,32,16,32,32,64,64,64,64,64,16};
static_assert(tag.size()==23);
static_assert([]{std::size_t n=tag.size()+1;for(auto w:widths)n+=w+1;return n;}()==wire_extent);
struct PersistentExpected {
    pv::Identity outer{},vault{},index{};
    cg::Digest first{},tail{};
};
struct JournalExpected {
    pv::Identity root{};
    std::array<pv::Identity,3> rows{};
    std::array<cg::Digest,3> row_sha{};
    dj::ExternalAnchor anchor{};
};
enum class Reason : cg::Byte {
    none,extent,grammar,field,generation,identity_alias,digest_alias,
    persistent_shape,volume,authority_join
};
struct Result {
    Reason reason{Reason::extent};
    std::optional<JournalExpected> expected{};
};

namespace detail {
[[nodiscard]] inline bool digit(char ch,cg::Byte& out) noexcept {
    if(ch>='0'&&ch<='9'){out=static_cast<cg::Byte>(ch-'0');return true;}
    if(ch>='a'&&ch<='f'){out=static_cast<cg::Byte>(ch-'a'+10);return true;}
    return false;
}
template<std::size_t N>
[[nodiscard]] inline bool bytes(std::string_view s,std::array<cg::Byte,N>& out) noexcept {
    if(s.size()!=2*N)return false;
    bool any=false;
    for(std::size_t n=0;n<N;++n){
        cg::Byte a=0,b=0;
        if(!digit(s[2*n],a)||!digit(s[2*n+1],b))return false;
        out[n]=static_cast<cg::Byte>(static_cast<unsigned>(a)*16U+b);
        any=any||out[n]!=0;
    }
    return any;
}
[[nodiscard]] inline bool number(std::string_view s,std::uint64_t& out) noexcept {
    if(s.size()!=16)return false;
    out=0;
    for(char ch:s){cg::Byte n=0;if(!digit(ch,n))return false;out=(out<<4U)|n;}
    return out!=0;
}
template<class T,std::size_t N>
[[nodiscard]] inline bool distinct(const std::array<T,N>& values) noexcept {
    for(std::size_t i=0;i<N;++i)for(std::size_t j=i+1;j<N;++j)
        if(values[i]==values[j])return false;
    return true;
}
[[nodiscard]] inline bool persistent_shape(const PersistentExpected& p) noexcept {
    return pv::valid_identity(p.outer)&&pv::valid_identity(p.vault)&&pv::valid_identity(p.index)&&
        p.outer.volume==p.vault.volume&&p.outer.volume==p.index.volume&&
        distinct(std::array{p.outer,p.vault,p.index})&&pv::valid_digest(p.first)&&
        pv::valid_digest(p.tail)&&p.first!=p.tail;
}
}

// Exact private caller token only. The parser never opens, creates or repairs
// files, claims freshness, or promotes observed data. No raw fields on HOLD.
[[nodiscard]] inline Result parse(std::string_view text,const PersistentExpected& p) noexcept {
    auto stop=[](Reason why){return Result{why,std::nullopt};};
    if(text.size()!=wire_extent||text.back()!='\n')return stop(Reason::extent);
    if(text.substr(0,tag.size())!=tag)return stop(Reason::grammar);
    std::array<std::string_view,15> fields{};std::size_t at=tag.size();
    for(std::size_t i=0;i<fields.size();++i){
        if(text[at]!=' ')return stop(Reason::grammar);
        ++at;fields[i]=text.substr(at,widths[i]);at+=widths[i];
    }
    if(at+1!=text.size())return stop(Reason::grammar);
    JournalExpected j{};
    if(!detail::number(fields[0],j.root.volume)||!detail::bytes(fields[1],j.root.key))
        return stop(Reason::field);
    for(std::size_t i=0;i<j.rows.size();++i){
        j.rows[i].volume=j.root.volume;
        if(!detail::bytes(fields[i+2],j.rows[i].key))return stop(Reason::field);
    }
    if(!detail::bytes(fields[5],j.anchor.identity.volume)||
        !detail::number(fields[6],j.anchor.identity.serial)||
        !detail::bytes(fields[7],j.anchor.identity.view)||
        !detail::bytes(fields[8],j.anchor.identity.root))return stop(Reason::field);
    for(std::size_t i=0;i<j.row_sha.size();++i)
        if(!detail::bytes(fields[i+9],j.row_sha[i]))return stop(Reason::field);
    if(!detail::bytes(fields[12],j.anchor.genesis_prior)||
        !detail::bytes(fields[13],j.anchor.current_authority)||
        !detail::number(fields[14],j.anchor.current_generation))return stop(Reason::field);
    if(j.anchor.current_generation!=2)return stop(Reason::generation);
    j.anchor.expected_tail=j.row_sha[2];
    if(!detail::distinct(std::array{j.root,j.rows[0],j.rows[1],j.rows[2]})||
        j.anchor.identity.view==j.anchor.identity.root)return stop(Reason::identity_alias);
    if(!detail::distinct(j.row_sha)||j.anchor.genesis_prior==j.anchor.current_authority)
        return stop(Reason::digest_alias);
    if(!detail::persistent_shape(p))return stop(Reason::persistent_shape);
    if(j.root.volume!=p.outer.volume)return stop(Reason::volume);
    if(!detail::distinct(std::array{j.root,j.rows[0],j.rows[1],j.rows[2],p.outer,p.vault,p.index}))
        return stop(Reason::identity_alias);
    if(j.anchor.genesis_prior!=p.first||j.anchor.current_authority!=p.tail)
        return stop(Reason::authority_join);
    return {Reason::none,j};
}
} // namespace flitzfs::clean_product::snapshot_journal_token
