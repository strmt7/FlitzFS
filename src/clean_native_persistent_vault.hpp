#pragma once
// Original fixed synthetic hosted native external-vault transport. The
// underlying portable selector owns immutable compressed Reader bytes.
// This interface is not a general path/dataset writer, projection or mount.
#include "cfapi_standalone_transport.hpp"
#include "clean_persistent_vault_authority.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace flitz::clean_native_persistent {
namespace ct=flitz::standalone_cfapi;
namespace cg=flitzfs::clean_generation;
namespace pv=cg::persistent;
namespace rc=cg::recovery;
namespace cc=cg::cold;

inline constexpr std::string_view auth_tag="FLITZ_PERSIST_AUTH1";
inline constexpr std::size_t authority_bytes=auth_tag.size()+6+16+3*32+2*64+1;
static_assert(authority_bytes==266);

struct Counts {
    std::size_t writes{},cold_reads{},cold_closes{},guard_opens{},guard_reads{},guard_closes{},
        body_reads{},metadata_only{},final_named{},fragments{},logical_bytes{};
    friend bool operator==(const Counts&,const Counts&)=default;
};
struct External {
    pv::Identity outer{},vault{},index{};
    cg::Digest first{},tail{};
    friend bool operator==(const External&,const External&)=default;
};
// Callers must serialize and keep source bytes immutable during these calls.
// The private external anchor is produced from immutable candidate bytes
// before persistence and returned only after known native writer/read closure.
// No observed dictionary/self-minted digest can replace the caller authority.
[[nodiscard]] External produce(const std::array<cg::Generation,2>&,
    const std::array<cc::Anchor,2>&,Counts&);
// Cold current/prior synthetic selection. All separate file/dir owners
// must be known retired before the pure selector publishes any Reader.
// Exact deliberate negative is an authored wrong-anchor control only.
[[nodiscard]] pv::Selection observe(const External&,const std::array<cc::Anchor,2>&,
    std::size_t selected,bool negative,Counts&);
[[nodiscard]] std::string encode_external(const External&);
[[nodiscard]] External decode_external(std::string_view);
} // namespace flitz::clean_native_persistent
