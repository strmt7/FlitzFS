#include "p1_ready_go_capture_pipe_shape.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace p = flitzfs::p1_pipe_shape;
void require(bool ok) {
    if (!ok)
        throw std::runtime_error("local capture pipe geometry");
}
int main() {
    constexpr std::wstring_view suffix = L"0123456789abcdef0123456789abcdef";
    constexpr auto good = p::names(suffix);
    static_assert(good.has_value());
    require(std::wstring_view(good->at(0).data()) == L"\\\\.\\pipe\\flitz-p1-owned-event-0123456789abcdef0123456789abcdef-stdout");
    require(std::wstring_view(good->at(1).data()) == L"\\\\.\\pipe\\flitz-p1-owned-event-0123456789abcdef0123456789abcdef-stderr");
    require(p::exact_names(suffix, *good));
    require(p::names(L"ffffffffffffffffffffffffffffffff").has_value());
    require(p::names(L"00000000000000000000000000000000").has_value());
    std::size_t refusals = 0U;
    const auto refuse = [&](std::wstring_view x) {
        require(!p::names(x));
        ++refusals;
    };
    refuse(L"");
    refuse(suffix.substr(0U, 31U));
    refuse(L"0123456789abcdef0123456789abcdef0");
    for (const auto ch : std::array<wchar_t, 9>{{L'A', L'g', L'/', L'\\', L':', L'.', L' ', L'\0', L'\u03b1'}}) {
        std::wstring changed(suffix);
        changed[15U] = ch;
        refuse(changed);
    }
    for (std::size_t i = 0U; i < 5U; ++i) {
        auto wrong = *good;
        if (i == 0U)
            wrong[0U][2U] = L'x';
        else if (i == 1U)
            wrong[0U][31U] = L'A';
        else if (i == 2U)
            wrong[0U] = wrong[1U];
        else if (i == 3U)
            wrong[1U].back() = L'x';
        else
            std::swap(wrong[0U], wrong[1U]);
        require(!p::exact_names(suffix, wrong));
        ++refusals;
    }
    require(refusals == 17U);

    constexpr std::array<unsigned char, p::logon_sid_extent> sid{{
        1U, 3U, 0U, 0U, 0U, 0U, 0U, 5U, 5U, 0U, 0U, 0U,
        9U, 0U, 0U, 0U, 7U, 0U, 0U, 0U
    }};
    constexpr std::uint32_t mask = 0x0012008fU;
    std::array<unsigned char, p::acl_extent> acl{{
        2U, 0U, 36U, 0U, 1U, 0U, 0U, 0U, 0U, 0U, 28U, 0U,
        0x8fU, 0U, 0x12U, 0U
    }};
    for (std::size_t i = 0U; i < sid.size(); ++i)
        acl[16U + i] = sid[i];
    require(p::logon_sid(sid) && p::acl(acl, sid, mask));
    std::size_t acl_refused = 0U;
    // Every byte fixed, including exact expected SID and mask.
    for (std::size_t i = 0U; i < acl.size(); ++i) {
        auto wrong = acl;
        wrong[i] ^= 1U;
        require(!p::acl(wrong, sid, mask));
        ++acl_refused;
    }
    require(!p::acl(std::span(acl).first(35U), sid, mask));
    ++acl_refused;
    require(!p::acl(acl, sid, mask ^ 4U));
    ++acl_refused;
    auto foreign = sid;
    foreign[19U] ^= 1U;
    require(p::logon_sid(foreign) && !p::acl(acl, foreign, mask));
    ++acl_refused;
    foreign = sid;
    for (std::size_t i = 12U; i < foreign.size(); ++i)
        foreign[i] = 0U;
    require(!p::logon_sid(foreign) && !p::acl(acl, foreign, mask));
    ++acl_refused;
    require(acl_refused == 40U);
    std::cout << "FLITZ_P1_LOCAL_CAPTURE_PIPE_GEOMETRY state=PASS names=5 refused=" << refusals
              << " acl=1 acl_refused=" << acl_refused
              << " token=NO named_pipe=NO native=NO capture=NO GO=NO\n";
}
