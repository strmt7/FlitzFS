#pragma once
// Original fixed cooperative private-fixture evidence handoff, pure fake only.
// No Win32, token, process, path string, I/O, native authority or cleanup.
// Caller keeps its nonmoving fake lease and Bridge alive until retirement;
// raw boolean observations below are test premises, never OS assertions.
#include "p1_clean_file_ui_independent_confirmation.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace flitzfs::clean_product::ui::fake_native_confirmation {
namespace cf=confirm;
namespace cg=cf::cg;
using Id=cf::Identity;
using Key=cf::PathKey;
enum class Kind:std::uint8_t {file,directory};
enum class Phase:std::uint8_t {idle,await_child,await_post,retiring,known_hold,confirmed,refused,unknown};
enum class Mutation:std::uint8_t {none,create_bundle,restore_rename};
enum class Absence:std::uint8_t {not_applicable,exact_file_not_found,exists,unqualified};
struct Mark {
    Key path{};
    Id id{};
    std::size_t extent{};
    std::uint64_t creation{},write{},change{};
    Kind kind{};
    bool disk{},single_link{},no_reparse{},stream_exact{},no_delete_pending{},final_path_exact{};
    friend constexpr bool operator==(const Mark&,const Mark&)=default;
};
struct ReadPair {
    Mark first{},middle{},last{};
    const cg::Bytes* first_bytes{};
    const cg::Bytes* repeat_bytes{};
    bool first_rewound{},repeat_rewound{},first_eof{},repeat_eof{};
};
struct Row {
    Key path{};
    Id id{};
    Kind kind{};
    friend constexpr bool operator==(const Row&,const Row&)=default;
};
struct Roster {
    std::array<Row,4U> first{},repeat{};
    std::size_t first_count{},repeat_count{};
    bool first_restart{},repeat_restart{},first_terminal{},repeat_terminal{},sdk_shape{};
};
struct Bundle {
    Mark first{},last{};
    Roster roster{};
    std::array<ReadPair,3U> children{};
};
struct LeaseFacts {
    std::uint64_t event{};
    Key root{};
    std::array<Id,3U> ancestors{};
    bool local_fixed_ntfs{},exact_ancestry{},private_acl{},cooperative{},no_delete_share{};
};
class Lease final {
public:
    explicit Lease(LeaseFacts facts) noexcept:facts_(facts){}
    Lease(const Lease&)=delete;
    Lease& operator=(const Lease&)=delete;
    Lease(Lease&&)=delete;
    Lease& operator=(Lease&&)=delete;
    [[nodiscard]] bool retired() const noexcept {return retired_;}
    [[nodiscard]] bool fenced() const noexcept {return fenced_;}
private:
    friend class Controller;
    LeaseFacts facts_{};
    bool bound_{},retired_{},fenced_{};
};
struct Pre {
    std::uint64_t event{},ticket{},sequence{};
    ui::Action action{};
    std::optional<ReadPair> source{};
    std::optional<Bundle> bundle{};
    Absence target_absence{Absence::unqualified};
    Roster parent{};
};
struct Child {
    std::uint64_t event{},ticket{},sequence{};
    ui::Action action{};
    bool exact_image{},exact_argv{},standard_token{},process_retired{},capture_retired{},actual_return_known{};
    Mutation mutation{};
    Key target{};
    Id new_directory{};
    std::array<Id,3U> new_writers{};
    Id temporary_writer{},renamed_target{};
    bool no_replace_return{};
};
struct Post {
    std::uint64_t event{},ticket{},sequence{};
    ui::Action action{};
    Bundle bundle{};
    std::optional<ReadPair> file{};
    Roster parent{};
};
struct Close {
    std::uint64_t event{},ticket{};
    std::size_t ordinal{};
    Id owner{};
    bool known{};
};
struct Result {
    Phase phase{Phase::idle};
    std::size_t close_attempts{},known_closed{},post_attempts{};
    bool native{false},publication{false},durability{false},cleanup{false},successor{false};
};
[[nodiscard]] constexpr bool distinct_ids(const auto& ids,std::uint64_t volume) noexcept {
    for(std::size_t i=0U;i<ids.size();++i){
        if(!cf::exact_identity(ids[i])||ids[i].volume!=volume)return false;
        for(std::size_t j=0U;j<i;++j)if(ids[i]==ids[j])return false;
    }
    return true;
}
[[nodiscard]] constexpr bool lease_shape(const LeaseFacts& f) noexcept {
    return f.event!=0U&&f.root!=0U&&f.local_fixed_ntfs&&f.exact_ancestry&&f.private_acl&&
        f.cooperative&&f.no_delete_share&&distinct_ids(f.ancestors,f.ancestors[0].volume);
}
[[nodiscard]] constexpr bool mark_shape(const Mark& m,Key path,Kind kind,std::uint64_t volume,
                                        std::size_t cap) noexcept {
    return path!=0U&&m.path==path&&cf::exact_identity(m.id)&&m.id.volume==volume&&m.kind==kind&&
        m.creation!=0U&&m.write!=0U&&m.change!=0U&&m.disk&&m.no_reparse&&m.no_delete_pending&&
        m.final_path_exact&&(kind==Kind::directory?m.extent==0U:
            (m.single_link&&m.stream_exact&&m.extent<=cap));
}
[[nodiscard]] inline bool read_shape(const ReadPair& p,Key path,std::uint64_t volume,std::size_t cap) {
    return mark_shape(p.first,path,Kind::file,volume,cap)&&p.first==p.middle&&p.first==p.last&&
        p.first_bytes&&p.repeat_bytes&&p.first_bytes!=p.repeat_bytes&&
        p.first_rewound&&p.repeat_rewound&&p.first_eof&&p.repeat_eof&&
        p.first_bytes->size()==p.first.extent&&p.repeat_bytes->size()==p.first.extent&&
        *p.first_bytes==*p.repeat_bytes;
}
[[nodiscard]] constexpr bool roster_shape(const Roster& r,std::uint64_t volume) noexcept {
    if(!r.first_restart||!r.repeat_restart||!r.first_terminal||!r.repeat_terminal||
       !r.sdk_shape||r.first_count>4U||r.repeat_count!=r.first_count)return false;
    for(std::size_t i=0U;i<r.first_count;++i){
        const auto& row=r.first[i];
        if(row.path==0U||!cf::exact_identity(row.id)||row.id.volume!=volume||
           (row.kind!=Kind::file&&row.kind!=Kind::directory))return false;
        for(std::size_t j=0U;j<i;++j)
            if(row.path==r.first[j].path||row.id==r.first[j].id)return false;
        std::size_t matches=0U;
        for(std::size_t j=0U;j<r.repeat_count;++j)if(row==r.repeat[j])++matches;
        if(matches!=1U)return false;
    }
    for(std::size_t i=r.first_count;i<r.first.size();++i)
        if(r.first[i]!=Row{}||r.repeat[i]!=Row{})return false;
    return true;
}
[[nodiscard]] constexpr bool member(const Roster& r,Key path,const Id& id,Kind kind) noexcept {
    if(r.first_count>r.first.size())return false;
    for(std::size_t i=0U;i<r.first_count;++i)
        if(r.first[i]==Row{path,id,kind})return true;
    return false;
}
[[nodiscard]] constexpr bool absent(const Roster& r,Key path) noexcept {
    if(r.first_count>r.first.size())return false;
    for(std::size_t i=0U;i<r.first_count;++i)if(r.first[i].path==path)return false;
    return true;
}
[[nodiscard]] inline bool bundle_shape(const Bundle& b,Key path,const std::array<Key,3U>& children,
                                       std::uint64_t volume) {
    if(!mark_shape(b.first,path,Kind::directory,volume,0U)||b.first!=b.last||
       !roster_shape(b.roster,volume)||b.roster.first_count!=3U)return false;
    const std::array<std::size_t,3U> caps{cf::rec::commit_bytes,cg::max_manifest,cg::max_logical};
    std::array<Id,4U> ids{b.first.id,{},{},{}};
    for(std::size_t i=0U;i<children.size();++i){
        const auto& c=b.children[i];
        if(!read_shape(c,children[i],volume,caps[i])||!member(b.roster,children[i],c.first.id,Kind::file))
            return false;
        if((i==0U&&c.first.extent!=cf::rec::commit_bytes)||(i==1U&&c.first.extent<cg::manifest_header))
            return false;
        ids[i+1U]=c.first.id;
        for(std::size_t j=0U;j<i;++j)
            if(c.first_bytes==b.children[j].first_bytes||c.first_bytes==b.children[j].repeat_bytes||
               c.repeat_bytes==b.children[j].first_bytes||c.repeat_bytes==b.children[j].repeat_bytes)return false;
    }
    return distinct_ids(ids,volume);
}
struct SavedBody {
    Mark mark{};
    cg::Bytes bytes{};
};
struct SavedBundle {
    Mark mark{};
    std::array<SavedBody,3U> children{};
};
class Controller final {
public:
    Controller()=default;
    Controller(const Controller&)=delete;
    Controller& operator=(const Controller&)=delete;
    Controller(Controller&&)=delete;
    Controller& operator=(Controller&&)=delete;
    [[nodiscard]] const Result& view() const noexcept {return result_;}
    [[nodiscard]] const cf::Display& confirmation() const noexcept {return confirmation_.view();}
    [[nodiscard]] bool begin(Lease& lease,const cli::Bridge& bridge,const Dispatch& dispatch,
                             const cli::Ticket& ticket,const cf::Binding& binding,const Pre& pre) {
        if(result_.phase!=Phase::idle)return false;
        if(lease.bound_||lease.retired_||lease.fenced_||!lease_shape(lease.facts_)||
           binding.event!=lease.facts_.event||pre.event!=binding.event||pre.ticket!=ticket.id||
           pre.action!=ticket.action||pre.sequence!=1U||binding.input==lease.facts_.root||
           binding.target==lease.facts_.root||!cf::exact_binding(binding,ticket.action)||
           !cf::same_ticket(dispatch,ticket)||!bridge.matches_ticket(ticket)||
           bridge.view().state!=cli::State::awaiting||
           binding.input_slot!=dispatch.input||binding.target_slot!=dispatch.target)
            return refuse();
        const auto volume=lease.facts_.ancestors[0].volume;
        if(!roster_shape(pre.parent,volume)||pre.parent.first_count!=1U||
           std::find(binding.children.begin(),binding.children.end(),lease.facts_.root)!=binding.children.end())return refuse();
        try{
            if(ticket.action==Action::create){
                if(!pre.source||pre.bundle||!read_shape(*pre.source,binding.input,volume,cg::max_logical)||
                   pre.source->first.id!=binding.input_identity||!binding.create_source||
                   pre.source->first.extent!=binding.create_source->extent||
                   cg::sha256(*pre.source->first_bytes)!=binding.create_source->sha||
                   !member(pre.parent,binding.input,binding.input_identity,Kind::file))
                    return refuse();
                before_file_=save(*pre.source);
                if(!add(pre.source->first.id,lease.facts_))return refuse();
            }else{
                if(pre.source||!pre.bundle||!bundle_shape(*pre.bundle,binding.input,binding.children,volume)||
                   pre.bundle->first.id!=binding.input_identity||
                   !member(pre.parent,binding.input,binding.input_identity,Kind::directory))
                    return refuse();
                for(std::size_t i=0U;i<3U;++i)
                    if(pre.bundle->children[i].first.id!=binding.input_children[i])return refuse();
                before_bundle_=save(*pre.bundle);
                if(!trusted_pre_bundle(*before_bundle_,ticket)||!add_bundle(*before_bundle_,lease.facts_))return refuse();
            }
            if(ticket.action==Action::verify){
                if(pre.target_absence!=Absence::not_applicable)return refuse();
            }else if(pre.target_absence!=Absence::exact_file_not_found||!absent(pre.parent,binding.target))
                return refuse();
            if(!confirmation_.begin(bridge,dispatch,ticket,binding))return refuse();
        }catch(...){return refuse();}
        // A pre-refusal never transfers ownership. The original fake lender
        // retains its graph; staged IDs below become owned only on this join.
        lease.bound_=true;lease_=&lease;bridge_=&bridge;binding_=binding;ticket_=ticket;
        result_.phase=Phase::await_child;return true;
    }
    [[nodiscard]] bool child(const cli::Bridge& bridge,const Child& c) noexcept {
        if(result_.phase!=Phase::await_child)return false;
        child_attempt_=c;
        if(&bridge!=bridge_||!bridge.matches_ticket(ticket_)||!same(c.event,c.ticket,c.action)||
           c.sequence!=2U||!c.exact_image||!c.exact_argv||!c.standard_token||!c.process_retired||
           !c.capture_retired)return fence();
        if(bridge.view().state==cli::State::known_hold){
            if(!no_mutation(c))return fence();
            known_hold_=true;result_.phase=Phase::retiring;return true;
        }
        if(bridge.view().state!=cli::State::complete_report||!bridge.view().reported_owner_known)
            return fence();
        const auto volume=lease_->facts_.ancestors[0].volume;
        if(ticket_.action==Action::verify){
            if(!no_mutation(c))return fence();
        }else if(ticket_.action==Action::create){
            const std::array<Id,4U> ids{c.new_directory,c.new_writers[0],c.new_writers[1],c.new_writers[2]};
            if(c.mutation!=Mutation::create_bundle||!c.actual_return_known||!c.no_replace_return||
               c.target!=binding_.target||!distinct_ids(ids,volume)||c.temporary_writer!=Id{}||c.renamed_target!=Id{}||
               !fresh(ids))return fence();
        }else{
            if(c.mutation!=Mutation::restore_rename||!c.actual_return_known||!c.no_replace_return||
               c.target!=binding_.target||!cf::exact_identity(c.temporary_writer)||c.temporary_writer.volume!=volume||
               c.temporary_writer!=c.renamed_target||c.new_directory!=Id{}||c.new_writers!=std::array<Id,3U>{}||
               !fresh(std::array<Id,1U>{c.temporary_writer}))return fence();
        }
        child_=c;result_.phase=Phase::await_post;return true;
    }
    [[nodiscard]] bool post(const Post& p) {
        if(result_.phase!=Phase::await_post)return false;
        ++result_.post_attempts;
        const auto volume=lease_->facts_.ancestors[0].volume;
        const auto path=ticket_.action==Action::create?binding_.target:binding_.input;
        if(!same(p.event,p.ticket,p.action)||p.sequence!=3U||!roster_shape(p.parent,volume)||
           p.parent.first_count!=(ticket_.action==Action::verify?1U:2U)||!bundle_shape(p.bundle,path,binding_.children,volume)||
           !member(p.parent,path,p.bundle.first.id,Kind::directory))return fence();
        try{
            if(ticket_.action==Action::create){
                if(!p.file||!read_shape(*p.file,binding_.input,volume,cg::max_logical)||
                   !before_file_||!matches(*before_file_,*p.file)||!vectors_disjoint(*p.file,p.bundle)||
                   !member(p.parent,binding_.input,p.file->first.id,Kind::file)||p.bundle.first.id!=child_.new_directory)
                    return fence();
                for(std::size_t i=0U;i<3U;++i)
                    if(p.bundle.children[i].first.id!=child_.new_writers[i])return fence();
                post_bundle_=save(p.bundle);
                if(!add_bundle(*post_bundle_,lease_->facts_))return fence();
            }else{
                if(!before_bundle_||!matches(*before_bundle_,p.bundle))return fence();
                if(ticket_.action==Action::verify){
                    if(p.file)return fence();
                }else{
                    if(!p.file||!read_shape(*p.file,binding_.target,volume,cg::max_logical)||
                       p.file->first.id!=child_.renamed_target||!vectors_disjoint(*p.file,p.bundle)||
                       !member(p.parent,binding_.target,p.file->first.id,Kind::file)||
                       !add(p.file->first.id,lease_->facts_))return fence();
                    post_file_=save(*p.file);
                }
            }
        }catch(...){return fence();}
        result_.phase=Phase::retiring;return true;
    }
    // Fake independent native owner closures in exact reverse order. Lease
    // ancestors are separately original owners, retired after all own files.
    [[nodiscard]] bool close(const Close& c) noexcept {
        if(result_.phase!=Phase::retiring)return false;
        if(c.event!=binding_.event||c.ticket!=ticket_.id||c.ordinal!=result_.close_attempts||
           result_.known_closed>=used_+lease_->facts_.ancestors.size()){first_unknown_close_=c;return fence();}
        const auto index=result_.known_closed;
        const Id expected=index<used_?owners_[used_-1U-index]:
            lease_->facts_.ancestors[lease_->facts_.ancestors.size()-1U-(index-used_)];
        if(c.owner!=expected){first_unknown_close_=c;return fence();}
        ++result_.close_attempts;
        if(!c.known){first_unknown_close_=c;return fence();}
        ++result_.known_closed;return true;
    }
    [[nodiscard]] bool finish() noexcept {
        if(result_.phase!=Phase::retiring)return false;
        if(result_.known_closed!=used_+lease_->facts_.ancestors.size()||
           result_.known_closed!=result_.close_attempts)return fence();
        lease_->retired_=true;
        cf::FileEvidence ev{};
        ev.ticket=ticket_.id;ev.action=ticket_.action;ev.binding=binding_;
        if(known_hold_){
            if(confirmation_.finish(*bridge_,ev)!=cf::JoinResult::held)return fence();
            result_.phase=Phase::known_hold;return true;
        }
        const auto& bundle=ticket_.action==Action::create?post_bundle_:before_bundle_;
        if(!bundle)return fence();
        try{
            const auto& b=*bundle;
            ev.bundle={b.mark.path,b.mark.id,true,true,true,true,true,
                       proof(b.children[0]),proof(b.children[1]),proof(b.children[2])};
            if(ticket_.action==Action::create){if(!before_file_)return fence();ev.file=proof(*before_file_);}
            else if(ticket_.action==Action::restore){if(!post_file_)return fence();ev.file=proof(*post_file_);}
            ev.before_target=ticket_.action==Action::verify?cf::BeforeTarget::not_applicable:cf::BeforeTarget::absent;
            ev.independently_bound_paths=true;ev.terminal_file_owners_retired=true;
            ev.new_target_identity=ticket_.action!=Action::verify;ev.no_replace_observed=ticket_.action!=Action::verify;
            if(confirmation_.finish(*bridge_,ev)!=cf::JoinResult::confirmed_model)return fence();
        }catch(...){return fence();}
        result_.phase=Phase::confirmed;return true;
    }
private:
    static bool no_mutation(const Child& c)noexcept{
        return c.mutation==Mutation::none&&!c.actual_return_known&&!c.no_replace_return&&c.target==0U&&
            c.new_directory==Id{}&&c.new_writers==std::array<Id,3U>{}&&c.temporary_writer==Id{}&&c.renamed_target==Id{};
    }
    static bool vectors_disjoint(const ReadPair& p,const Bundle& b)noexcept{
        for(const auto& q:b.children)
            if(p.first_bytes==q.first_bytes||p.first_bytes==q.repeat_bytes||p.repeat_bytes==q.first_bytes||p.repeat_bytes==q.repeat_bytes)return false;
        return true;
    }
    static bool trusted_pre_bundle(const SavedBundle& b,const cli::Ticket& t){
        const auto record=cf::rec::decode(cg::View(b.children[0].bytes),t.external_expected);
        if(record.generation!=1U||record.previous_commit!=cg::Digest{}||record.previous_manifest!=cg::Digest{}||
           record.manifest_extent!=b.children[1].bytes.size()||record.payload_extent!=b.children[2].bytes.size()||
           record.manifest_sha!=cg::sha256(b.children[1].bytes)||record.payload_sha!=cg::sha256(b.children[2].bytes)||
           (t.independently_expected_logical&&record.logical!=*t.independently_expected_logical))return false;
        const auto reader=flitzfs::clean_product::open_candidate(cg::View(b.children[1].bytes),cg::View(b.children[2].bytes),
            {1U,record.manifest_sha,cg::Digest{}});
        if(reader.size()!=record.logical)return false;
        for(std::size_t offset=0U;offset<reader.size();){
            const auto n=std::min(cg::chunk_bytes,reader.size()-offset);
            if(flitzfs::clean_product::read_range(reader,offset,n).size()!=n)return false;
            offset+=n;
        }
        return true;
    }
    static SavedBody save(const ReadPair& p){return {p.first,*p.first_bytes};}
    static SavedBundle save(const Bundle& b){
        return {b.first,{save(b.children[0]),save(b.children[1]),save(b.children[2])}};
    }
    static bool matches(const SavedBody& s,const ReadPair& p){return s.mark==p.first&&s.bytes==*p.first_bytes;}
    static bool matches(const SavedBundle& s,const Bundle& b){
        if(s.mark!=b.first)return false;
        for(std::size_t i=0U;i<3U;++i)if(!matches(s.children[i],b.children[i]))return false;
        return true;
    }
    static cf::BodyProof proof(const SavedBody& b){
        return {b.mark.path,b.mark.id,b.bytes.size(),cg::sha256(b.bytes),&b.bytes,true,true,true,true,true};
    }
    bool same(std::uint64_t event,std::uint64_t ticket,Action action)const noexcept{
        return event==binding_.event&&ticket==ticket_.id&&action==ticket_.action;
    }
    bool add(const Id& id,const LeaseFacts& l) noexcept{
        if(!cf::exact_identity(id)||id.volume!=l.ancestors[0].volume||used_>=owners_.size()||
           std::find(l.ancestors.begin(),l.ancestors.end(),id)!=l.ancestors.end()||
           std::find(owners_.begin(),owners_.begin()+static_cast<std::ptrdiff_t>(used_),id)!=owners_.begin()+static_cast<std::ptrdiff_t>(used_))return false;
        owners_[used_++]=id;return true;
    }
    bool add_bundle(const SavedBundle& b,const LeaseFacts& l) noexcept{
        std::array<Id,4U> ids{b.mark.id,b.children[0].mark.id,b.children[1].mark.id,b.children[2].mark.id};
        if(!fresh(ids,l))return false;
        for(const auto& id:ids)if(!add(id,l))return false;
        return true;
    }
    template<std::size_t N> bool fresh(const std::array<Id,N>& ids,const LeaseFacts& l) const noexcept{
        if(!distinct_ids(ids,l.ancestors[0].volume)||N>owners_.size()-used_)return false;
        for(const auto& id:ids){
            if(std::find(l.ancestors.begin(),l.ancestors.end(),id)!=l.ancestors.end())return false;
            for(std::size_t i=0U;i<used_;++i)if(owners_[i]==id)return false;
        }
        return true;
    }
    template<std::size_t N> bool fresh(const std::array<Id,N>& ids)const noexcept{return fresh(ids,lease_->facts_);}
    bool refuse()noexcept{result_.phase=Phase::refused;return false;}
    bool fence()noexcept{result_.phase=Phase::unknown;if(lease_&&!lease_->retired_)lease_->fenced_=true;return false;}
    Lease* lease_{};
    const cli::Bridge* bridge_{};
    cf::Confirmation confirmation_{};
    cf::Binding binding_{};
    cli::Ticket ticket_{};
    Child child_{};
    std::optional<Child> child_attempt_{};
    std::optional<Close> first_unknown_close_{};
    std::optional<SavedBody> before_file_{},post_file_{};
    std::optional<SavedBundle> before_bundle_{},post_bundle_{};
    std::array<Id,5U> owners_{};
    std::size_t used_{};
    bool known_hold_{};
    Result result_{};
};
} // namespace flitzfs::clean_product::ui::fake_native_confirmation
