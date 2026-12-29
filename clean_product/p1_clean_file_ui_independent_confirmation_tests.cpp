// Original private in-memory independent file confirmation fixture. The
// noncopyable bridge and typed path witnesses are invented; existing clean
// file core/digest/Reader code is real. No OS, native product, Store or I/O.
#include "p1_clean_file_ui_independent_confirmation.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <initializer_list>

namespace p=flitzfs::clean_product;
namespace ui=p::ui;
namespace cli=ui::cli;
namespace cf=ui::confirm;
namespace cg=p::cg;
namespace rec=cg::recovery;

namespace {
void require(bool ok) {
    if (!ok) {
        throw std::runtime_error("independent UI file confirmation fixture");
    }
}
[[nodiscard]] std::string hex(const cg::Digest& digest) {
    constexpr std::string_view digits="0123456789abcdef";
    std::string out;
    out.reserve(64U);
    for (const auto b:digest) {
        out.push_back(digits[static_cast<std::size_t>(b>>4U)]);
        out.push_back(digits[static_cast<std::size_t>(b&15U)]);
    }
    return out;
}
[[nodiscard]] cg::Bytes known_source() {
    cg::Bytes body(2U*cg::chunk_bytes+4101U,0U);
    for (std::size_t i=0U;i<cg::chunk_bytes;++i) {
        body[i]=static_cast<cg::Byte>(1U+i%7U);
    }
    std::uint32_t x=0x9e3779b9U;
    for (std::size_t i=cg::chunk_bytes;i<2U*cg::chunk_bytes;++i) {
        x^=x<<13U;
        x^=x>>17U;
        x^=x<<5U;
        body[i]=static_cast<cg::Byte>(x&255U);
    }
    constexpr std::array<cg::Byte,5U> tail{9U,0U,9U,0U,0U};
    std::copy(tail.begin(),tail.end(),body.end()-5);
    return body;
}
[[nodiscard]] rec::Witness memory_witness(const cg::Bytes& body) {
    return {body.size(),cg::sha256(body),true,true,true,true,true,true};
}
struct Data {
    cg::Bytes original;
    cg::Generation generation;
    cg::Bytes commit;
    cg::Digest expected;
    cg::Bytes target;
    explicit Data(cg::Bytes raw):original(std::move(raw)),
        generation(p::build_candidate(original,1U,cg::Digest{})),
        target(original) {
        const auto c=rec::issue(generation,1U,cg::Digest{},cg::Digest{},
                                memory_witness(generation.manifest),memory_witness(generation.payload));
        commit.assign(c.body.begin(),c.body.end());
        expected=c.sha;
    }
};
[[nodiscard]] cf::Identity id(cg::Byte n) {
    cf::Identity identity{};
    identity.volume=71U;
    identity.object[0]=n;
    return identity;
}
[[nodiscard]] cf::BodyProof body(cf::PathKey path,cg::Byte role,const cg::Bytes& bytes) {
    return {path,id(role),bytes.size(),cg::sha256(bytes),&bytes,true,true,true,true,true};
}
[[nodiscard]] cf::Binding binding(ui::Action action,const Data& data) {
    cf::Binding result{101U,201U,action==ui::Action::verify?0U:202U,{203U,204U,205U},
                       action==ui::Action::create?id(5U):id(1U),{},{},
                       action!=ui::Action::verify,1U,
                       static_cast<ui::FixtureSlot>(action==ui::Action::verify?0U:2U)};
    if (action==ui::Action::create) {
        result.create_source=cf::SourceAnchor{data.original.size(),cg::sha256(data.original)};
    } else {
        result.input_children={id(2U),id(3U),id(4U)};
    }
    return result;
}
[[nodiscard]] ui::Dispatch dispatch(ui::Action action,const Data& data) {
    return {91U,action,1U,static_cast<ui::FixtureSlot>(action==ui::Action::verify?0U:2U),
            action==ui::Action::create?cg::Digest{}:data.expected};
}
[[nodiscard]] cli::Ticket ticket(ui::Action action,const Data& data,bool independent_logical=true) {
    return {91U,action,action==ui::Action::create?cg::Digest{}:data.expected,
            independent_logical?std::optional<std::size_t>{data.original.size()}:std::nullopt};
}
[[nodiscard]] cf::FileEvidence evidence(ui::Action action,const Data& data) {
    const auto b=binding(action,data);
    const auto path=action==ui::Action::create?b.target:b.input;
    cf::BundleProof bundle{path,id(1U),true,true,true,true,true,
                           body(b.children[0],2U,data.commit),
                           body(b.children[1],3U,data.generation.manifest),
                           body(b.children[2],4U,data.generation.payload)};
    std::optional<cf::BodyProof> file;
    if (action==ui::Action::create) {
        file=body(b.input,5U,data.original);
    } else if (action==ui::Action::restore) {
        file=body(b.target,5U,data.target);
    }
    const auto before=action==ui::Action::verify?cf::BeforeTarget::not_applicable:cf::BeforeTarget::absent;
    return {91U,action,b,bundle,file,before,true,
            action!=ui::Action::verify,action!=ui::Action::verify,true};
}
[[nodiscard]] constexpr cli::TerminalCustody custody() noexcept {
    return {true,true,true,true,true,true,true,true,true,true,true,true,true};
}
[[nodiscard]] std::string line(ui::Action action,std::size_t size,const cg::Digest& expected) {
    return "FLITZ_CLEAN_WINDOWS COMPLETE operation="+std::string(cli::name(action))+
           " logical="+std::to_string(size)+" expected="+hex(expected)+
           " known_close=YES overwrite=NO physical_durability=UNASSESSED store=NO\r\n";
}
void nonnative(const cf::Display& d) {
    require(d.model_only && !d.native_actual && d.native_publication_unassessed &&
        d.physical_durability_unassessed && d.residual_unassessed && !d.auto_install_anchor &&
        !d.successor_authorized && !d.cleanup_authorized);
}
void start(cli::Bridge& bridge,cf::Confirmation& check,ui::Action action,const Data& data,
           bool independent_logical=true) {
    require(bridge.begin(ticket(action,data,independent_logical)));
    require(check.begin(bridge,dispatch(action,data),ticket(action,data,independent_logical),binding(action,data)));
    nonnative(check.view());
    require(!check.begin(bridge,dispatch(action,data),ticket(action,data,independent_logical),binding(action,data)));
}
void report(cli::Bridge& bridge,ui::Action action,std::size_t size,const cg::Digest& commit) {
    const auto out=line(action,size,commit);
    require(bridge.finish({91U,action,custody(),0,out,{}})==cli::JoinResult::report_sealed);
}
void verify_fenced(const cf::Confirmation& check) {
    require(check.view().state==cf::State::fenced_unknown &&
            check.view().confirmed_commit==cg::Digest{} && check.view().confirmed_logical==0U);
    nonnative(check.view());
}
void positive(ui::Action action,const Data& data) {
    cli::Bridge bridge;
    cf::Confirmation check;
    start(bridge,check,action,data);
    nonnative(check.view());
    report(bridge,action,data.original.size(),data.expected);
    const auto proof=evidence(action,data);
    require(check.finish(bridge,proof)==cf::JoinResult::confirmed_model);
    require(check.view().state==cf::State::model_bytes_confirmed &&
            check.view().confirmed_commit==data.expected &&
            check.view().confirmed_logical==data.original.size());
    nonnative(check.view());
    require(check.finish(bridge,proof)==cf::JoinResult::ignored);
    require(!check.begin(bridge,dispatch(action,data),ticket(action,data),binding(action,data)));
}
template<class Mutate>
void refusal(ui::Action action,Data& data,Mutate mutate) {
    cli::Bridge bridge;
    cf::Confirmation check;
    start(bridge,check,action,data);
    report(bridge,action,data.original.size(),data.expected);
    auto proof=evidence(action,data);
    mutate(proof);
    require(check.finish(bridge,proof)==cf::JoinResult::sticky_unknown);
    verify_fenced(check);
    require(check.finish(bridge,evidence(action,data))==cf::JoinResult::ignored);
    require(!check.begin(bridge,dispatch(action,data),ticket(action,data),binding(action,data)));
}
} // namespace

int main() {
    Data data(known_source());
    const auto pinned=ui::parse_expected("1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026");
    require(pinned && *pinned==data.expected && data.original.size()==135173U);
    Data empty(cg::Bytes{});
    for (const auto action:{ui::Action::create,ui::Action::verify,ui::Action::restore}) {
        positive(action,data);
        positive(action,empty);
    }
    unsigned refused=0U;
    const auto reject=[&](ui::Action action,auto mutation) {
        refusal(action,data,mutation);
        ++refused;
    };
    using E=cf::FileEvidence;
    reject(ui::Action::create,[](E& e){e.action=ui::Action::restore;});
    reject(ui::Action::create,[](E& e){++e.binding.event;});
    reject(ui::Action::create,[](E& e){e.independently_bound_paths=false;});
    reject(ui::Action::create,[](E& e){e.terminal_file_owners_retired=false;});
    reject(ui::Action::create,[](E& e){++e.bundle.path;});
    reject(ui::Action::create,[](E& e){e.bundle.directory=false;});
    reject(ui::Action::create,[](E& e){e.bundle.no_reparse=false;});
    reject(ui::Action::create,[](E& e){e.bundle.exact_three_children=false;});
    reject(ui::Action::create,[](E& e){e.bundle.repeated_same_view=false;});
    reject(ui::Action::create,[](E& e){e.bundle.known_retirement=false;});
    reject(ui::Action::create,[](E& e){e.bundle.commit.identity=e.bundle.identity;});
    reject(ui::Action::create,[](E& e){++e.bundle.manifest.identity.volume;});
    reject(ui::Action::create,[](E& e){e.bundle.payload.identity=e.bundle.manifest.identity;});
    reject(ui::Action::create,[](E& e){e.bundle.commit.bytes=nullptr;});
    reject(ui::Action::create,[](E& e){
        e.bundle.payload.bytes=e.bundle.manifest.bytes;
        e.bundle.payload.extent=e.bundle.manifest.extent;
        e.bundle.payload.sha=e.bundle.manifest.sha;
    });
    reject(ui::Action::create,[](E& e){e.bundle.commit.extent=rec::commit_bytes+1U;});
    reject(ui::Action::create,[](E& e){e.bundle.manifest.extent=cg::max_manifest+1U;});
    reject(ui::Action::restore,[](E& e){e.file->extent=cg::max_logical+1U;});
    reject(ui::Action::create,[](E& e){e.bundle.payload.regular=false;});
    reject(ui::Action::create,[](E& e){e.bundle.commit.single_link=false;});
    reject(ui::Action::create,[](E& e){e.bundle.manifest.no_reparse=false;});
    reject(ui::Action::create,[](E& e){e.bundle.payload.repeated_same_view=false;});
    reject(ui::Action::create,[](E& e){e.bundle.commit.known_retirement=false;});
    reject(ui::Action::restore,[](E& e){e.file->known_retirement=false;});
    reject(ui::Action::create,[](E& e){e.file.reset();});
    reject(ui::Action::restore,[](E& e){e.before_target=cf::BeforeTarget::unknown;});
    reject(ui::Action::restore,[](E& e){e.new_target_identity=false;});
    reject(ui::Action::restore,[](E& e){e.no_replace_observed=false;});
    reject(ui::Action::restore,[](E& e){e.file->path=e.binding.input;});
    reject(ui::Action::verify,[](E& e){e.before_target=cf::BeforeTarget::absent;});
    reject(ui::Action::verify,[](E& e){e.no_replace_observed=true;});
    reject(ui::Action::verify,[&](E& e){e.file=body(202U,5U,data.target);});
    reject(ui::Action::create,[](E& e){e.bundle.commit.sha[0]^=1U;});
    reject(ui::Action::verify,[](E& e){e.bundle.manifest.sha[0]^=1U;});
    reject(ui::Action::restore,[](E& e){e.file->sha[0]^=1U;});
    // Valid alternate owned vector and recomputed digest cannot make
    // malformed bundle or independent-source mismatch acceptable.
    auto corrupt_commit=data.commit;
    corrupt_commit[0]^=1U;
    reject(ui::Action::verify,[&](E& e){e.bundle.commit=body(e.bundle.commit.path,2U,corrupt_commit);});
    auto corrupt_manifest=data.generation.manifest;
    corrupt_manifest[0]^=1U;
    reject(ui::Action::verify,[&](E& e){e.bundle.manifest=body(e.bundle.manifest.path,3U,corrupt_manifest);});
    auto corrupt_payload=data.generation.payload;
    require(!corrupt_payload.empty());corrupt_payload[0]^=1U;
    reject(ui::Action::verify,[&](E& e){e.bundle.payload=body(e.bundle.payload.path,4U,corrupt_payload);});
    auto corrupt_file=data.original;
    corrupt_file.back()^=1U;
    reject(ui::Action::create,[&](E& e){e.file=body(e.binding.input,5U,corrupt_file);});
    reject(ui::Action::restore,[&](E& e){e.file=body(e.binding.target,5U,corrupt_file);});
    reject(ui::Action::create,[](E& e){e.file->identity=id(6U);});
    reject(ui::Action::verify,[](E& e){e.bundle.identity=id(6U);});
    reject(ui::Action::restore,[](E& e){e.bundle.payload.identity=id(6U);});
    require(refused==43U);
    unsigned sequence=0U;
    {
        cli::Bridge bridge,other;
        cf::Confirmation check;
        start(bridge,check,ui::Action::create,data);
        require(other.begin(ticket(ui::Action::create,data)));
        report(other,ui::Action::create,data.original.size(),data.expected);
        require(check.finish(other,evidence(ui::Action::create,data))==cf::JoinResult::sticky_unknown);
        verify_fenced(check);++sequence;
    }
    {
        cli::Bridge bridge;
        cf::Confirmation check;
        start(bridge,check,ui::Action::verify,data);
        report(bridge,ui::Action::verify,data.original.size(),data.expected);
        auto stale=evidence(ui::Action::verify,data);--stale.ticket;
        require(check.finish(bridge,stale)==cf::JoinResult::ignored &&
                check.view().state==cf::State::awaiting_report);
        require(check.finish(bridge,evidence(ui::Action::verify,data))==cf::JoinResult::confirmed_model);
        ++sequence;
    }
    {
        cli::Bridge bridge;
        cf::Confirmation check;
        start(bridge,check,ui::Action::restore,data);
        constexpr std::string_view held="FLITZ_CLEAN_WINDOWS HOLD reason=CLEAN_WIN_OPEN owner=KNOWN\r\n";
        require(bridge.finish({91U,ui::Action::restore,custody(),78,{},held})==cli::JoinResult::report_sealed);
        auto incomplete=evidence(ui::Action::restore,data);incomplete.file.reset();
        require(check.finish(bridge,incomplete)==cf::JoinResult::held &&
                check.view().state==cf::State::held_report);
        nonnative(check.view());
        require(check.finish(bridge,evidence(ui::Action::restore,data))==cf::JoinResult::ignored);
        ++sequence;
    }
    {
        cli::Bridge bridge;
        cf::Confirmation check;
        start(bridge,check,ui::Action::restore,data);
        constexpr std::string_view held="FLITZ_CLEAN_WINDOWS HOLD reason=CLEAN_WIN_OPEN owner=UNKNOWN\r\n";
        require(bridge.finish({91U,ui::Action::restore,custody(),78,{},held})==cli::JoinResult::sticky_unknown);
        require(check.finish(bridge,evidence(ui::Action::restore,data))==cf::JoinResult::sticky_unknown);
        verify_fenced(check);++sequence;
    }
    {
        cli::Bridge bridge;
        cf::Confirmation check;
        start(bridge,check,ui::Action::verify,data,false);
        report(bridge,ui::Action::verify,data.original.size()+1U,data.expected);
        require(check.finish(bridge,evidence(ui::Action::verify,data))==cf::JoinResult::sticky_unknown);
        verify_fenced(check);++sequence;
    }
    {
        cli::Bridge bridge;
        cf::Confirmation check;
        start(bridge,check,ui::Action::create,data);
        require(check.finish(bridge,evidence(ui::Action::create,data))==cf::JoinResult::sticky_unknown);
        verify_fenced(check);++sequence;
    }
    {
        // A different well-formed generated bundle and matching CREATE
        // report must still refuse when independently retained source bytes
        // differ from the cold-decoded result.
        Data different(corrupt_file);
        require(different.expected!=data.expected && different.original.size()==data.original.size());
        cli::Bridge bridge;
        cf::Confirmation check;
        start(bridge,check,ui::Action::create,data);
        report(bridge,ui::Action::create,different.original.size(),different.expected);
        auto proof=evidence(ui::Action::create,data);
        proof.bundle=evidence(ui::Action::create,different).bundle;
        require(check.finish(bridge,proof)==cf::JoinResult::sticky_unknown);
        verify_fenced(check);++sequence;
    }
    unsigned begin_refused=0U;
    for (unsigned index=0U;index<9U;++index) {
        cli::Bridge bridge;
        cf::Confirmation check;
        auto d=dispatch(ui::Action::create,data);
        auto t=ticket(ui::Action::create,data);
        auto b=binding(ui::Action::create,data);
        require(bridge.begin(t));
        switch (index) {
            case 0U: b.event=0U;break;
            case 1U: b.target=b.input;break;
            case 2U: b.children[1]=b.children[0];break;
            case 3U: b.create_source.reset();break;
            case 4U: b.target_absent_before=false;break;
            case 5U: ++d.ticket;break;
            case 6U: ++b.create_source->extent;break;
            case 7U: b.input_slot=3U;break;
            case 8U: b.target_slot=3U;break;
            default: throw std::runtime_error("fixed begin refusal");
        }
        require(!check.begin(bridge,d,t,b) && check.view().state==cf::State::idle);
        nonnative(check.view());
        ++begin_refused;
    }
    for (const bool wrong_digest:{false,true}) {
        cli::Bridge bridge;
        cf::Confirmation check;
        const auto d=dispatch(ui::Action::verify,data);
        const auto t=ticket(ui::Action::verify,data);
        auto foreign=t;
        if (wrong_digest) {
            foreign.external_expected[0]^=1U;
        } else {
            ++*foreign.independently_expected_logical;
        }
        require(cli::exact_ticket(foreign) && bridge.begin(foreign) &&
                bridge.matches_ticket(foreign) && !bridge.matches_ticket(t) &&
                bridge.view().ticket==t.id && bridge.view().action==t.action);
        require(!check.begin(bridge,d,t,binding(ui::Action::verify,data)) &&
                check.view().state==cf::State::idle);
        nonnative(check.view());
        ++begin_refused;
    }
    require(sequence==7U && begin_refused==11U && data.original==data.target && data.expected==*pinned);
    std::puts("FLITZ_CLEAN_UI_INDEPENDENT_FILE_CONFIRMATION_PURE positive=6 refused=43 sequence=7 begin_refused=11 logical=135173 all_bytes=EXACT known_retirement=MODEL no_overwrite=MODEL native=NO publication=UNASSESSED durability=UNASSESSED successor=NO cleanup=NO");
}
