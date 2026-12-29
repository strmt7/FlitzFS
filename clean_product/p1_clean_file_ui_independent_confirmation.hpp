#pragma once
// Original independent file-confirmation model for one typed clean-file CLI
// report. A FINISHED report is not file ownership. These private, portable
// witnesses are premises only; an actual Win32 adapter must establish them
// from qualified retained paths/handles and independent repeated body reads.
// No OS, process, file, Store, entitlement, mount, cleanup or retry authority.
#include "p1_clean_file_ui_cli_receipt.hpp"
#include "clean_generation_recovery.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace flitzfs::clean_product::ui::confirm {
namespace cg = flitzfs::clean_generation;
namespace rec = cg::recovery;

using PathKey = std::uint64_t;
struct Identity {
    std::uint64_t volume{};
    std::array<cg::Byte,16U> object{};
    friend constexpr bool operator==(const Identity&,const Identity&) = default;
};
[[nodiscard]] constexpr bool exact_identity(const Identity& id) noexcept {
    return id.volume != 0U && id.object != std::array<cg::Byte,16U>{};
}
struct SourceAnchor {
    std::size_t extent{};
    cg::Digest sha{};
    friend constexpr bool operator==(const SourceAnchor&,const SourceAnchor&) = default;
};
struct Binding {
    std::uint64_t event{};
    PathKey input{};
    PathKey target{};
    // Exact independently controlled private bundle-child paths: commit,
    // manifest and payload. A directory's path is input for inspect/restore
    // and target for create. No strings or native handles are represented.
    std::array<PathKey,3U> children{};
    // Frozen independent pre-operation identities. CREATE retains the
    // requested source extent/digest; VERIFY/RESTORE retain the input bundle
    // directory and exact three existing child identities. A new target was
    // independently observed absent before admission.
    Identity input_identity{};
    std::array<Identity,3U> input_children{};
    std::optional<SourceAnchor> create_source{};
    bool target_absent_before{};
    FixtureSlot input_slot{};
    FixtureSlot target_slot{};
    friend constexpr bool operator==(const Binding&,const Binding&) = default;
};
[[nodiscard]] constexpr bool exact_binding(const Binding& b,Action action) noexcept {
    if (!b.event || !b.input || !valid_action(action) || !exact_identity(b.input_identity) ||
        !valid_slot(b.input_slot) ||
        (action == Action::verify ? (b.target != 0U || b.target_absent_before || b.target_slot != 0U) :
         (!b.target || b.target == b.input || !b.target_absent_before ||
          !valid_slot(b.target_slot) || b.target_slot == b.input_slot))) {
        return false;
    }
    for (std::size_t i=0U;i<b.children.size();++i) {
        if (!b.children[i] || b.children[i]==b.input || b.children[i]==b.target) {
            return false;
        }
        for (std::size_t j=0U;j<i;++j) {
            if (b.children[i]==b.children[j]) {
                return false;
            }
        }
    }
    if (action==Action::create) {
        if (!b.create_source || b.create_source->extent>cg::max_logical ||
            b.create_source->sha==cg::Digest{} ||
            b.input_children!=std::array<Identity,3U>{}) {
            return false;
        }
    } else {
        if (b.create_source) {
            return false;
        }
        for (std::size_t i=0U;i<b.input_children.size();++i) {
            const auto& id=b.input_children[i];
            if (!exact_identity(id) || id.volume!=b.input_identity.volume || id==b.input_identity) {
                return false;
            }
            for (std::size_t j=0U;j<i;++j) {
                if (b.input_children[j]==id) {
                    return false;
                }
            }
        }
    }
    return true;
}
struct BodyProof {
    PathKey path{};
    Identity identity{};
    std::size_t extent{};
    cg::Digest sha{};
    // The caller supplies a valid, stable borrowed const standard-vector
    // object and its owned bytes for this call only. No raw span or pointer
    // to unmanaged storage is accepted. Distinct file-role vectors must be
    // distinct objects. No input is mutated, even after a failed comparison.
    const cg::Bytes* bytes{};
    bool regular{};
    bool single_link{};
    bool no_reparse{};
    bool repeated_same_view{};
    bool known_retirement{};
};
struct BundleProof {
    PathKey path{};
    Identity identity{};
    bool directory{};
    bool no_reparse{};
    bool exact_three_children{};
    bool repeated_same_view{};
    bool known_retirement{};
    BodyProof commit{};
    BodyProof manifest{};
    BodyProof payload{};
};
enum class BeforeTarget : std::uint8_t { unknown, not_applicable, absent };
struct FileEvidence {
    std::uint64_t ticket{};
    Action action{};
    Binding binding{};
    BundleProof bundle{};
    std::optional<BodyProof> file{}; // Source for CREATE; new target for RESTORE; no file for VERIFY.
    BeforeTarget before_target{BeforeTarget::unknown};
    bool independently_bound_paths{};
    bool new_target_identity{};
    bool no_replace_observed{};
    bool terminal_file_owners_retired{};
};
enum class State : std::uint8_t {
    idle, awaiting_report, model_bytes_confirmed, held_report, fenced_unknown
};
enum class JoinResult : std::uint8_t { ignored, confirmed_model, held, sticky_unknown };
struct Display {
    State state{State::idle};
    std::uint64_t ticket{};
    Action action{};
    std::size_t confirmed_logical{};
    cg::Digest confirmed_commit{};
    bool model_only{true};
    bool native_actual{false};
    bool native_publication_unassessed{true};
    bool physical_durability_unassessed{true};
    bool residual_unassessed{true};
    bool auto_install_anchor{false};
    bool successor_authorized{false};
    bool cleanup_authorized{false};
};
[[nodiscard]] constexpr std::string_view status(const Display& d) noexcept {
    switch (d.state) {
        case State::idle: return "No independent file confirmation.";
        case State::awaiting_report: return "Waiting for the owned report and independent file evidence.";
        case State::model_bytes_confirmed: return "Independent model bytes match. Native durability unassessed.";
        case State::held_report: return "Operation reported held. Residue unassessed; do not retry or remove it.";
        case State::fenced_unknown: return "Independent result or retirement unknown. Further work disabled.";
    }
    return "Operation unavailable.";
}
[[nodiscard]] inline bool same_ticket(const Dispatch& d,const cli::Ticket& t) noexcept {
    return exact_dispatch(d) && cli::exact_ticket(t) && d.ticket==t.id && d.action==t.action &&
           d.expected==t.external_expected;
}
[[nodiscard]] inline bool body_shape(const BodyProof& b,PathKey path,std::size_t cap) noexcept {
    return path!=0U && b.path==path && exact_identity(b.identity) && b.bytes!=nullptr &&
           b.regular && b.single_link && b.no_reparse && b.repeated_same_view &&
           b.known_retirement && b.extent<=cap && b.bytes->size()==b.extent;
}
[[nodiscard]] inline bool distinct_roles(const BundleProof& p,
                                          const std::optional<BodyProof>& file) noexcept {
    std::array<Identity,5U> ids{p.identity,p.commit.identity,p.manifest.identity,p.payload.identity,{}};
    std::size_t count=4U;
    if (file) {
        ids[count++]=file->identity;
    }
    for (std::size_t i=0U;i<count;++i) {
        if (!exact_identity(ids[i]) || ids[i].volume!=ids[0].volume) {
            return false;
        }
        for (std::size_t j=0U;j<i;++j) {
            if (ids[i]==ids[j]) {
                return false;
            }
        }
    }
    std::array<const cg::Bytes*,4U> bodies{p.commit.bytes,p.manifest.bytes,p.payload.bytes,nullptr};
    count=3U;
    if (file) {
        bodies[count++]=file->bytes;
    }
    for (std::size_t i=0U;i<count;++i) {
        if (!bodies[i]) {
            return false;
        }
        for (std::size_t j=0U;j<i;++j) {
            if (bodies[i]==bodies[j]) {
                return false;
            }
        }
    }
    return true;
}
[[nodiscard]] inline bool evidence_shape(const FileEvidence& e,const Dispatch& d,
                                         const Binding& b) noexcept {
    if (e.ticket!=d.ticket || e.action!=d.action || e.binding!=b ||
        !exact_binding(b,d.action) || b.input_slot!=d.input || b.target_slot!=d.target ||
        !e.independently_bound_paths ||
        !e.terminal_file_owners_retired) {
        return false;
    }
    const auto path=d.action==Action::create?b.target:b.input;
    const auto& p=e.bundle;
    if (p.path!=path || !exact_identity(p.identity) || !p.directory ||
        !p.no_reparse || !p.exact_three_children || !p.repeated_same_view ||
        !p.known_retirement ||
        !body_shape(p.commit,b.children[0],rec::commit_bytes) ||
        p.commit.extent!=rec::commit_bytes ||
        !body_shape(p.manifest,b.children[1],cg::max_manifest) ||
        p.manifest.extent<cg::manifest_header ||
        !body_shape(p.payload,b.children[2],cg::max_logical)) {
        return false;
    }
    if (d.action==Action::verify) {
        if (e.file || e.before_target!=BeforeTarget::not_applicable ||
            e.new_target_identity || e.no_replace_observed) {
            return false;
        }
    } else {
        const auto file_path=d.action==Action::create?b.input:b.target;
        if (!e.file || !body_shape(*e.file,file_path,cg::max_logical) ||
            e.before_target!=BeforeTarget::absent || !e.new_target_identity ||
            !e.no_replace_observed) {
            return false;
        }
    }
    if (d.action==Action::create) {
        if (!e.file || e.file->identity!=b.input_identity || !b.create_source ||
            e.file->extent!=b.create_source->extent || e.file->sha!=b.create_source->sha) {
            return false;
        }
    } else if (p.identity!=b.input_identity ||
               std::array<Identity,3U>{p.commit.identity,p.manifest.identity,p.payload.identity}!=b.input_children) {
        return false;
    }
    return distinct_roles(p,e.file);
}
[[nodiscard]] inline bool body_hash(const BodyProof& b) {
    return cg::sha256(cg::View(*b.bytes))==b.sha;
}
class Confirmation {
public:
    Confirmation()=default;
    Confirmation(const Confirmation&)=delete;
    Confirmation& operator=(const Confirmation&)=delete;
    [[nodiscard]] const Display& view() const noexcept { return display_; }

    // The exact Bridge object must outlive the one-shot confirmation. This is
    // a stable, private model borrow only, never a process or owner handle.
    // Calls are single-threaded; Bridge, witnesses and valid borrowed vector
    // objects/bytes must remain alive and stable during each call.
    [[nodiscard]] bool begin(const cli::Bridge& bridge,const Dispatch& d,
                             const cli::Ticket& t,const Binding& b) noexcept {
        if (bridge_ || display_.state!=State::idle || !same_ticket(d,t) ||
            !exact_binding(b,d.action) || b.input_slot!=d.input || b.target_slot!=d.target ||
            (d.action==Action::create && t.independently_expected_logical &&
             *t.independently_expected_logical!=b.create_source->extent) ||
            !bridge.matches_ticket(t) || bridge.view().state!=cli::State::awaiting ||
            bridge.view().ticket!=t.id || bridge.view().action!=t.action) {
            return false;
        }
        bridge_=&bridge;
        dispatch_=d;
        ticket_=t;
        binding_=b;
        display_.ticket=d.ticket;
        display_.action=d.action;
        display_.state=State::awaiting_report;
        return true;
    }

    [[nodiscard]] JoinResult finish(const cli::Bridge& bridge,const FileEvidence& evidence) noexcept {
        if (!bridge_ || display_.state!=State::awaiting_report ||
            evidence.ticket!=ticket_.id) {
            return JoinResult::ignored;
        }
        if (&bridge!=bridge_ || !bridge.matches_ticket(ticket_) || evidence.action!=ticket_.action || evidence.binding!=binding_ ||
            bridge.view().ticket!=ticket_.id || bridge.view().action!=ticket_.action) {
            return fence();
        }
        const auto& report=bridge.view();
        if (report.state==cli::State::known_hold) {
            // Known child-report retirement does not qualify residual file
            // owners. No independent read or cleanup is attempted here.
            display_.state=State::held_report;
            return JoinResult::held;
        }
        if (report.state!=cli::State::complete_report || !report.reported_owner_known ||
            report.reported_commit==cg::Digest{} || report.reported_logical>cg::max_logical ||
            (ticket_.independently_expected_logical &&
             *ticket_.independently_expected_logical!=report.reported_logical) ||
            (ticket_.action!=Action::create && report.reported_commit!=ticket_.external_expected) ||
            !evidence_shape(evidence,dispatch_,binding_)) {
            return fence();
        }
        // Authority for VERIFY/RESTORE comes only from the external Ticket.
        // For CREATE the newly reported commit is checked against its bytes
        // and the independent original source, never installed as an anchor.
        const auto expected=ticket_.action==Action::create?report.reported_commit:ticket_.external_expected;
        try {
            const auto& p=evidence.bundle;
            if (!body_hash(p.commit) || !body_hash(p.manifest) || !body_hash(p.payload) ||
                (evidence.file && !body_hash(*evidence.file))) {
                return fence();
            }
            const auto record=rec::decode(cg::View(*p.commit.bytes),expected);
            if (record.generation!=1U || record.previous_commit!=cg::Digest{} ||
                record.previous_manifest!=cg::Digest{} ||
                record.manifest_extent!=p.manifest.extent ||
                record.payload_extent!=p.payload.extent ||
                record.manifest_sha!=p.manifest.sha || record.payload_sha!=p.payload.sha ||
                record.logical!=report.reported_logical) {
                return fence();
            }
            const auto reader=flitzfs::clean_product::open_candidate(
                cg::View(*p.manifest.bytes),cg::View(*p.payload.bytes),
                {1U,record.manifest_sha,cg::Digest{}});
            if (reader.size()!=record.logical ||
                (evidence.file && evidence.file->extent!=reader.size())) {
                return fence();
            }
            // Read every bounded logical chunk, including VERIFY. A matching
            // digest on a compressed payload is not decoded-byte equivalence.
            for (std::size_t offset=0U;offset<reader.size();) {
                const auto n=std::min(cg::chunk_bytes,reader.size()-offset);
                const auto bytes=flitzfs::clean_product::read_range(reader,offset,n);
                if (bytes.size()!=n ||
                    (evidence.file && !std::equal(bytes.begin(),bytes.end(),
                         evidence.file->bytes->begin()+static_cast<std::ptrdiff_t>(offset)))) {
                    return fence();
                }
                offset+=n;
            }
            // Input vectors and all model witness premises must remain stable
            // during this call; repeat the full body hash and extent before the
            // independent model receipt. No new expected anchor or I/O follows.
            if (!evidence_shape(evidence,dispatch_,binding_) ||
                !body_hash(p.commit) || !body_hash(p.manifest) || !body_hash(p.payload) ||
                (evidence.file && !body_hash(*evidence.file))) {
                return fence();
            }
        } catch (...) {
            return fence();
        }
        display_.confirmed_commit=expected;
        display_.confirmed_logical=report.reported_logical;
        display_.state=State::model_bytes_confirmed;
        return JoinResult::confirmed_model;
    }
private:
    [[nodiscard]] JoinResult fence() noexcept {
        display_.state=State::fenced_unknown;
        display_.confirmed_commit={};
        display_.confirmed_logical=0U;
        return JoinResult::sticky_unknown;
    }
    const cli::Bridge* bridge_{};
    Dispatch dispatch_{};
    cli::Ticket ticket_{};
    Binding binding_{};
    Display display_{};
};
} // namespace flitzfs::clean_product::ui::confirm
