#include "p1_ready_go_parent_contract.hpp"
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>

namespace p = flitzfs::p1_parent_launch;
void require(bool ok) {
    if (!ok)
        throw std::runtime_error("parent startup contract");
}
constexpr std::wstring_view image = L"C:\\Owned\\run\\flitz-p1-ready-go-test.exe";
constexpr std::wstring_view root = L"C:\\Owned\\flitz-p1-owned-fixture-0123456789abcdef0123456789abcdef";
bool bind(p::Owners& own, p::Role r, std::uintptr_t n, bool inherit) {
    return own.reserve(r) && own.bind(r, n, true) && own.inherit_observed(r, true, inherit);
}
bool close(p::Owners& own, p::Role r) {
    return own.begin_close(r) && own.finish_close(r, true);
}
p::Owners ready() {
    p::Owners o;
    using R = p::Role;
    require(o.reserve(R::parent_thread_check));
    require(!o.bind(R::parent_thread_check, 0U, false) && !o.unknown());
    require(bind(o, R::parent_token, 101U, false));
    require(bind(o, R::ready_parent, 102U, false));
    require(bind(o, R::go_parent, 103U, false));
    for (const auto first : {R::stdin_read, R::stdout_read, R::stderr_read}) {
        const auto n = p::index(first);
        const auto second = static_cast<R>(n + 1U);
        require(o.reserve_pair(first, second) && o.bind_pair(first, second, n + 100U, n + 101U, true));
        require(o.inherit_observed(first, true, false) && o.inherit_observed(second, true, false));
    }
    for (std::size_t i = 0; i < p::inherited_roles.size(); ++i)
        require(bind(o, p::inherited_roles[i], 200U + i, true));
    for (const auto r : {R::stdin_read, R::stdin_write, R::stdout_write, R::stderr_write})
        require(close(o, r));
    return o;
}
int main() {
    using R = p::Role;
    std::size_t argv_pass = 0U, argv_refuse = 0U, graph_pass = 0U, graph_refuse = 0U;
    for (std::size_t i = 0; i < p::fx::model::direct_count; ++i) {
        const auto command = p::command(image, root, i, 200U, 201U);
        require(command.has_value() && command->units < command->value.size() &&
                command->value[command->units] == L'\0');
        const std::wstring exact = L"\"" + std::wstring(image) + L"\" \"" +
            std::wstring(p::profile_arg) + L"\" \"" + std::to_wstring(i) +
            L"\" \"200\" \"201\" \"" + std::wstring(root) + L"\"";
        require(std::wstring_view(command->value.data(), command->units) == exact);
        ++argv_pass;
    }
    for (const auto bad : {L"C:\\Owned\\other.exe", L"c:\\Owned\\flitz-p1-ready-go-test.exe",
                           L"C:\\..\\flitz-p1-ready-go-test.exe",
                           L"C:\\CON\\flitz-p1-ready-go-test.exe",
                           L"C:\\Own ed\\flitz-p1-ready-go-test.exe",
                           L"\\\\server\\file\\flitz-p1-ready-go-test.exe",
                           L"C:\\Owned\\flitz-p1-ready-go-test.exe\\",
                           L"C:\\Owned\\flitz-p1-ready-go-test.exe:stream"}) {
        require(!p::command(bad, root, 0U, 11U, 12U));
        ++argv_refuse;
    }
    for (const auto bad : {L"C:\\Owned\\flitz-p1-owned-fixture-ABCDEF0123456789abcdef0123456789",
                           L"C:\\Owned\\fixture", L"C:\\Owned\\flitz-p1-owned-fixture-0123456789abcdef"}) {
        require(!p::command(image, bad, 0U, 11U, 12U));
        ++argv_refuse;
    }
    require(!p::command(image, root, p::fx::model::direct_count, 11U, 12U));
    require(!p::command(image, root, 0U, 0U, 12U));
    require(!p::command(image, root, 0U, 11U, 11U));
    require(!p::command(image, root, 0U, std::numeric_limits<std::uintptr_t>::max(), 12U));
    argv_refuse += 4U;
    std::size_t event_pass = 0U, event_refuse = 0U;
    const std::wstring suffix = L"0123456789abcdef0123456789abcdef";
    const auto path_roles = [&](std::wstring_view prefix) {
        const std::wstring event = std::wstring(prefix) + L"\\flitz-p1-owned-event-" + suffix;
        return std::array<std::wstring, 4>{{
            event + L"\\image\\flitz-p1-ready-go-test.exe", event + L"\\image",
            event + L"\\scratch", event + L"\\flitz-p1-owned-fixture-" + suffix}};
    };
    const auto admitted = [](const std::array<std::wstring, 4>& paths) {
        return p::event_paths(paths[0], paths[1], paths[2], paths[3]);
    };
    const auto good = path_roles(L"C:\\Owned");
    const auto second = path_roles(L"D:\\Scratch");
    require(admitted(good) && admitted(second));
    event_pass += 2U;
    std::vector<std::array<std::wstring, 4>> bad_events;
    auto wrong = good; wrong[0] = L"C:\\Owned\\foreign.exe"; bad_events.push_back(wrong);
    wrong = good; wrong[1] = L"C:\\image"; bad_events.push_back(wrong);
    wrong = good; wrong[2] = p::parent_of(wrong[2]); bad_events.push_back(wrong);
    wrong = good; wrong[3].replace(wrong[3].size() - 32U, 32U, 32U, L'f'); bad_events.push_back(wrong);
    wrong = good; wrong[3] = L"C:\\flitz-p1-owned-fixture-" + suffix; bad_events.push_back(wrong);
    for (const auto& pair : {std::pair{L"flitz-p1-owned-event-", L"foreign-"},
                             std::pair{L"0123456789abcdef0123456789abcdef",
                                       L"0123456789ABCDEF0123456789ABCDEF"},
                             std::pair{L"\\Owned\\", L"\\..\\"},
                             std::pair{L"\\Owned\\", L"\\CON\\"}}) {
        wrong = good;
        for (auto& path : wrong) {
            const auto pos = path.find(pair.first);
            if (pos != std::wstring::npos)
                path.replace(pos, std::char_traits<wchar_t>::length(pair.first), pair.second);
        }
        bad_events.push_back(wrong);
    }
    bad_events.push_back({L"C:\\image\\flitz-p1-ready-go-test.exe", L"C:\\image",
                          L"C:\\scratch", L"C:\\flitz-p1-owned-fixture-" + suffix});
    for (const auto& candidate : bad_events) {
        require(!admitted(candidate));
        ++event_refuse;
    }
    require(event_pass == 2U && event_refuse == 10U);
    auto o = ready();
    const auto list = o.inherit_list();
    require(list && *list == std::array<std::uintptr_t, 5>{{200U, 201U, 202U, 203U, 204U}});
    ++graph_pass;
    require(o.reserve_pair(R::process, R::primary_thread) &&
            o.bind_pair(R::process, R::primary_thread, 301U, 302U, true));
    require(o.inherit_observed(R::process, true, false) && o.inherit_observed(R::primary_thread, true, false));
    ++graph_pass;
    require(!o.inherit_list() && o.reverse_live() == R::primary_thread);
    ++graph_refuse;
    for (auto index = p::index(R::stderr_child) + 1U; index > p::index(R::ready_child); --index)
        require(close(o, static_cast<R>(index - 1U)));
    while (const auto role = o.reverse_live())
        require(close(o, *role));
    require(o.retired());
    ++graph_pass;
    for (unsigned variant = 0U; variant < 5U; ++variant) {
        auto bad = ready();
        require(bad.reserve_pair(R::process, R::primary_thread));
        const auto a = variant == 0U || variant == 4U ? 0U : variant == 2U ? 200U : 301U;
        const auto b = variant == 1U ? 301U : variant == 3U ? 0U : 302U;
        require(!bad.bind_pair(R::process, R::primary_thread, a, b, variant < 3U));
        require(bad.unknown() && bad.observation(R::process).raw == a &&
                bad.observation(R::primary_thread).raw == b &&
                !bad.begin_close(R::ready_parent) && !bad.inherit_list() && !bad.reverse_live());
        ++graph_refuse;
    }
    auto unresolved = ready();
    require(!unresolved.reserve(R::process) && !unresolved.reserve_pair(R::process, R::child_token));
    require(unresolved.reserve_pair(R::process, R::primary_thread));
    require(!unresolved.bind(R::process, 301U, true) &&
            !unresolved.begin_close(R::ready_parent) && !unresolved.reverse_live());
    ++graph_refuse;
    auto partial = ready();
    require(partial.reserve_pair(R::process, R::primary_thread));
    require(!partial.bind_pair(R::process, R::primary_thread, 0U, 0U, false));
    require(!partial.unknown() && partial.observation(R::process).state == p::State::no_owner);
    ++graph_pass;
    for (const auto role : p::inherited_roles) {
        auto bad = ready();
        require(bad.begin_close(role) && !bad.finish_close(role, false));
        require(bad.unknown() && bad.observation(role).raw != 0U &&
                !bad.inherit_list() && !bad.begin_close(R::ready_parent) && !bad.retired());
        ++graph_refuse;
    }
    require(argv_pass == 18U && argv_refuse == 15U && graph_pass == 4U && graph_refuse == 12U);
    std::cout << "FLITZ_P1_PARENT_STARTUP_CONTRACT_PURE state=PASS argv_positive=" << argv_pass
              << " argv_refused=" << argv_refuse << " graph_positive=" << graph_pass
              << " graph_refused=" << graph_refuse
              << " event_positive=" << event_pass << " event_refused=" << event_refuse
              << " fixed_slots=20 inherited=5 native=NO create_process=NO go=NO\n";
}
