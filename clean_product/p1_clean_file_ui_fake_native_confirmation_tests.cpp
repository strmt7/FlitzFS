// Original fake native evidence controller tests, no native or OS calls.
#include "p1_clean_file_ui_fake_native_confirmation.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
namespace u=flitzfs::clean_product::ui;
namespace cf=u::confirm;
namespace cli=u::cli;
namespace mn=u::fake_native_confirmation;
namespace cg=cf::cg;
namespace cp=flitzfs::clean_product;
namespace rec=cf::rec;
namespace {
void require(bool b){if(!b)throw std::runtime_error("fake native evidence join");}
mn::Id id(cg::Byte n){mn::Id a{};a.volume=71U;a.object[0]=n;return a;}
cg::Bytes raw(){
    cg::Bytes b(2U*cg::chunk_bytes+4101U,0U);
    for(std::size_t i=0U;i<b.size();++i)b[i]=static_cast<cg::Byte>((i*17U+3U)%251U);
    return b;
}
rec::Witness witness(const cg::Bytes& b){return {b.size(),cg::sha256(b),true,true,true,true,true,true};}
struct Data {
    cg::Bytes source=raw(),source_repeat=source,target=source,target_repeat=target;
    cg::Generation generation=cp::build_candidate(source,1U,cg::Digest{});
    cg::Bytes commit{},commit_repeat{},manifest_repeat=generation.manifest,payload_repeat=generation.payload;
    cg::Digest digest{};
    Data(){
        const auto c=rec::issue(generation,1U,cg::Digest{},cg::Digest{},witness(generation.manifest),witness(generation.payload));
        commit.assign(c.body.begin(),c.body.end());commit_repeat=commit;digest=c.sha;
    }
};
mn::Mark mark(mn::Key path,const mn::Id& i,std::size_t n,mn::Kind k){
    return {path,i,n,1U,2U,3U,k,true,true,true,true,true,true};
}
mn::ReadPair read(mn::Key path,const mn::Id& i,const cg::Bytes& a,const cg::Bytes& b){
    const auto m=mark(path,i,a.size(),mn::Kind::file);
    return {m,m,m,&a,&b,true,true,true,true};
}
mn::Roster roster(std::initializer_list<mn::Row> rows){
    mn::Roster r{};std::ranges::copy(rows,r.first.begin());r.repeat=r.first;
    r.first_count=rows.size();r.repeat_count=rows.size();
    std::reverse(r.repeat.begin(),r.repeat.begin()+static_cast<std::ptrdiff_t>(r.repeat_count));
    r.first_restart=r.repeat_restart=r.first_terminal=r.repeat_terminal=r.sdk_shape=true;
    return r;
}
mn::Bundle bundle(mn::Key path,const Data& d){
    auto m=mark(path,id(1U),0U,mn::Kind::directory);
    return {m,m,roster({{203U,id(2U),mn::Kind::file},{204U,id(3U),mn::Kind::file},{205U,id(4U),mn::Kind::file}}),
            {read(203U,id(2U),d.commit,d.commit_repeat),
             read(204U,id(3U),d.generation.manifest,d.manifest_repeat),
             read(205U,id(4U),d.generation.payload,d.payload_repeat)}};
}
std::string hex(const cg::Digest& digest){
    constexpr std::string_view chars="0123456789abcdef";std::string s;
    for(auto b:digest){s.push_back(chars[static_cast<std::size_t>(b>>4U)]);s.push_back(chars[static_cast<std::size_t>(b&15U)]);}
    return s;
}
cli::TerminalCustody custody(){return {true,true,true,true,true,true,true,true,true,true,true,true,true};}
std::string report(u::Action a,const Data& data){
    return "FLITZ_CLEAN_WINDOWS COMPLETE operation="+std::string(cli::name(a))+
        " logical="+std::to_string(data.source.size())+" expected="+hex(data.digest)+
        " known_close=YES overwrite=NO physical_durability=UNASSESSED store=NO\r\n";
}
struct Case {
    mn::LeaseFacts lease{101U,100U,{id(90U),id(91U),id(92U)},true,true,true,true,true};
    u::Dispatch dispatch{};
    cli::Ticket ticket{};
    cf::Binding binding{};
    mn::Pre pre{};
    mn::Child child{};
    mn::Post post{};
    explicit Case(u::Action a,const Data& d){
        dispatch={91U,a,1U,static_cast<u::FixtureSlot>(a==u::Action::verify?0U:2U),
                  a==u::Action::create?cg::Digest{}:d.digest};
        ticket={91U,a,dispatch.expected,d.source.size()};
        binding={101U,201U,a==u::Action::verify?0U:202U,{203U,204U,205U},
                 a==u::Action::create?id(5U):id(1U),{},{},a!=u::Action::verify,1U,dispatch.target};
        pre.event=101U;pre.ticket=91U;pre.sequence=1U;pre.action=a;
        child.event=101U;child.ticket=91U;child.sequence=2U;child.action=a;
        child.exact_image=child.exact_argv=child.standard_token=child.process_retired=child.capture_retired=true;
        post.event=101U;post.ticket=91U;post.sequence=3U;post.action=a;
        if(a==u::Action::create){
            binding.create_source=cf::SourceAnchor{d.source.size(),cg::sha256(d.source)};
            pre.source=read(201U,id(5U),d.source,d.source_repeat);
            pre.parent=roster({{201U,id(5U),mn::Kind::file}});
            pre.target_absence=mn::Absence::exact_file_not_found;
            child.mutation=mn::Mutation::create_bundle;child.target=202U;
            child.new_directory=id(1U);child.new_writers={id(2U),id(3U),id(4U)};
            child.actual_return_known=child.no_replace_return=true;
            post.bundle=bundle(202U,d);post.file=read(201U,id(5U),d.source,d.source_repeat);
            post.parent=roster({{201U,id(5U),mn::Kind::file},{202U,id(1U),mn::Kind::directory}});
        }else{
            binding.input_children={id(2U),id(3U),id(4U)};
            pre.bundle=bundle(201U,d);pre.parent=roster({{201U,id(1U),mn::Kind::directory}});
            post.bundle=bundle(201U,d);
            if(a==u::Action::restore){
                pre.target_absence=mn::Absence::exact_file_not_found;
                child.mutation=mn::Mutation::restore_rename;child.target=202U;
                child.temporary_writer=child.renamed_target=id(5U);
                child.actual_return_known=child.no_replace_return=true;
                post.file=read(202U,id(5U),d.target,d.target_repeat);
                post.parent=roster({{201U,id(1U),mn::Kind::directory},{202U,id(5U),mn::Kind::file}});
            }else{
                pre.target_absence=mn::Absence::not_applicable;post.parent=pre.parent;
            }
        }
    }
};
void no_authority(const mn::Controller& c){
    const auto& r=c.view();require(!r.native&&!r.publication&&!r.durability&&!r.cleanup&&!r.successor);
    const auto& v=c.confirmation();require(v.model_only&&!v.native_actual&&v.native_publication_unassessed&&
        v.physical_durability_unassessed&&v.residual_unassessed&&!v.auto_install_anchor&&!v.successor_authorized&&!v.cleanup_authorized);
}
void ready(cli::Bridge& bridge,mn::Controller& c,mn::Lease& lease,const Case& k){
    require(bridge.begin(k.ticket));require(c.begin(lease,bridge,k.dispatch,k.ticket,k.binding,k.pre));
    require(c.view().phase==mn::Phase::await_child);
}
void seal(cli::Bridge& bridge,u::Action a,const Data& d){
    const auto s=report(a,d);require(bridge.finish({91U,a,custody(),0,s,{}})==cli::JoinResult::report_sealed);
}
std::array<mn::Id,8U> close_ids(u::Action a,bool held=false){
    if(held||a==u::Action::verify)return {id(4U),id(3U),id(2U),id(1U),id(92U),id(91U),id(90U),{}};
    if(a==u::Action::create)return {id(4U),id(3U),id(2U),id(1U),id(5U),id(92U),id(91U),id(90U)};
    return {id(5U),id(4U),id(3U),id(2U),id(1U),id(92U),id(91U),id(90U)};
}
void retire(mn::Controller& c,u::Action a,bool held=false){
    const auto ids=close_ids(a,held);
    const auto count=held||a==u::Action::verify?7U:8U;
    for(std::size_t i=0U;i<count;++i)require(c.close({101U,91U,i,ids[i],true}));
    require(c.finish()&&c.view().known_closed==count&&c.view().close_attempts==count);
    no_authority(c);
}
template<class Edit> void pre_refusal(const Data& d,u::Action a,Edit edit){
    Case k(a,d);edit(k);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;
    require(bridge.begin(k.ticket));require(!c.begin(lease,bridge,k.dispatch,k.ticket,k.binding,k.pre));
    require(c.view().phase==mn::Phase::refused&&!lease.retired()&&!lease.fenced()&&c.view().close_attempts==0U);
    require(!c.child(bridge,k.child)&&!c.post(k.post)&&!c.close({101U,91U,0U,id(4U),true})&&!c.finish());
    no_authority(c);
}
template<class Edit> void child_refusal(const Data& d,u::Action a,Edit edit){
    Case k(a,d);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;ready(bridge,c,lease,k);seal(bridge,a,d);
    edit(k.child);require(!c.child(bridge,k.child));require(c.view().phase==mn::Phase::unknown&&lease.fenced()&&
         !lease.retired()&&c.view().post_attempts==0U&&c.view().close_attempts==0U);
    require(!c.post(k.post)&&!c.close({101U,91U,0U,id(4U),true})&&!c.finish());no_authority(c);
}
template<class Edit> void post_refusal(const Data& d,u::Action a,Edit edit){
    Case k(a,d);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;ready(bridge,c,lease,k);seal(bridge,a,d);
    require(c.child(bridge,k.child));edit(k);require(!c.post(k.post));
    require(c.view().phase==mn::Phase::unknown&&lease.fenced()&&!lease.retired()&&c.view().post_attempts==1U&&
        c.view().close_attempts==0U);
    require(!c.post(k.post)&&!c.close({101U,91U,0U,id(4U),true})&&!c.finish());no_authority(c);
}
}
int main(){
    const Data data;std::size_t positive=0U,pre=0U,child=0U,post=0U,cut=0U,extra=0U;
    for(const auto a:{u::Action::create,u::Action::verify,u::Action::restore}){
        Case k(a,data);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;
        ready(bridge,c,lease,k);seal(bridge,a,data);
        require(c.child(bridge,k.child)&&c.post(k.post));retire(c,a);
        require(lease.retired()&&!lease.fenced()&&c.view().phase==mn::Phase::confirmed&&
                c.confirmation().confirmed_logical==data.source.size()&&c.confirmation().confirmed_commit==data.digest);
        require(!c.post(k.post)&&!c.finish()&&!c.close({101U,91U,0U,id(4U),true}));++positive;
    }
    {
        const auto a=u::Action::restore;Case k(a,data);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;
        ready(bridge,c,lease,k);constexpr std::string_view held="FLITZ_CLEAN_WINDOWS HOLD reason=CLEAN_WIN_OPEN owner=KNOWN\r\n";
        require(bridge.finish({91U,a,custody(),78,{},held})==cli::JoinResult::report_sealed);
        k.child.mutation=mn::Mutation::none;k.child.target=0U;k.child.actual_return_known=false;
        k.child.no_replace_return=false;k.child.temporary_writer={};k.child.renamed_target={};
        require(c.child(bridge,k.child)&&!c.post(k.post));retire(c,a,true);
        require(c.view().phase==mn::Phase::known_hold&&lease.retired()&&c.view().post_attempts==0U);++positive;
    }
    const auto create=u::Action::create,verify=u::Action::verify,restore=u::Action::restore;
    const auto pr=[&](u::Action a,auto edit){pre_refusal(data,a,edit);++pre;};
    pr(create,[](Case& k){++k.lease.event;});
    pr(create,[](Case& k){k.lease.root=k.binding.input;});
    pr(create,[](Case& k){k.lease.local_fixed_ntfs=false;});
    pr(create,[](Case& k){k.lease.exact_ancestry=false;});
    pr(create,[](Case& k){k.lease.private_acl=false;});
    pr(create,[](Case& k){k.lease.cooperative=false;});
    pr(create,[](Case& k){k.lease.no_delete_share=false;});
    pr(create,[](Case& k){k.lease.ancestors[1]=k.lease.ancestors[0];});
    pr(create,[](Case& k){++k.lease.ancestors[2].volume;});
    pr(create,[](Case& k){++k.pre.event;});
    pr(create,[](Case& k){++k.pre.ticket;});
    pr(create,[](Case& k){k.pre.action=u::Action::verify;});
    pr(create,[](Case& k){++k.pre.sequence;});
    pr(create,[](Case& k){k.binding.input_slot=3U;});
    pr(create,[](Case& k){k.binding.target_slot=3U;});
    pr(create,[](Case& k){k.binding.children[0]=k.lease.root;});
    pr(create,[](Case& k){k.pre.parent.first_terminal=false;});
    pr(create,[](Case& k){k.pre.parent.repeat_restart=false;});
    pr(create,[](Case& k){k.pre.target_absence=mn::Absence::exists;});
    pr(create,[](Case& k){k.pre.target_absence=mn::Absence::unqualified;});
    pr(create,[](Case& k){k.pre.source->first.no_reparse=false;});
    pr(create,[](Case& k){k.pre.source->first.single_link=false;});
    pr(create,[](Case& k){k.pre.source->first.stream_exact=false;});
    pr(create,[](Case& k){k.pre.source->repeat_eof=false;});
    pr(verify,[](Case& k){k.pre.bundle->roster.sdk_shape=false;});
    pr(restore,[](Case& k){k.pre.bundle->children[2].repeat_rewound=false;});
    const auto ch=[&](u::Action a,auto edit){child_refusal(data,a,edit);++child;};
    ch(create,[](mn::Child& c){++c.event;});
    ch(create,[](mn::Child& c){++c.ticket;});
    ch(create,[](mn::Child& c){c.action=u::Action::verify;});
    ch(create,[](mn::Child& c){++c.sequence;});
    ch(create,[](mn::Child& c){c.exact_image=false;});
    ch(create,[](mn::Child& c){c.exact_argv=false;});
    ch(create,[](mn::Child& c){c.standard_token=false;});
    ch(create,[](mn::Child& c){c.process_retired=false;});
    ch(create,[](mn::Child& c){c.capture_retired=false;});
    ch(create,[](mn::Child& c){c.actual_return_known=false;});
    ch(create,[](mn::Child& c){c.no_replace_return=false;});
    ch(restore,[](mn::Child& c){c.renamed_target=id(6U);});
    const auto po=[&](u::Action a,auto edit){post_refusal(data,a,edit);++post;};
    po(create,[](Case& k){++k.post.event;});
    po(create,[](Case& k){++k.post.ticket;});
    po(create,[](Case& k){k.post.action=u::Action::restore;});
    po(create,[](Case& k){++k.post.sequence;});
    po(create,[](Case& k){k.post.bundle.roster.repeat_terminal=false;});
    po(create,[](Case& k){k.post.bundle.roster.first[1].id=id(99U);});
    po(create,[](Case& k){k.post.bundle.roster.first_count=4U;k.post.bundle.roster.repeat_count=4U;});
    po(create,[](Case& k){k.post.bundle.children[0].last.change++;});
    po(create,[](Case& k){k.post.bundle.children[1].repeat_bytes=k.post.bundle.children[1].first_bytes;});
    po(create,[](Case& k){k.post.file->first_eof=false;});
    po(create,[](Case& k){k.post.file->first.id=id(6U);});
    po(verify,[](Case& k){k.post.bundle.first.final_path_exact=false;});
    po(restore,[](Case& k){k.post.file->first.no_delete_pending=false;});
    po(restore,[](Case& k){k.post.parent.first[1].id=id(6U);});
    // Separately discriminate contemporaneous mutation return IDs from
    // valid independent post identities. A FINISHED report is insufficient.
    for(std::size_t variant=0U;variant<3U;++variant){
        const auto a=variant==2U?restore:create;
        Case k(a,data);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;
        ready(bridge,c,lease,k);seal(bridge,a,data);
        if(variant==0U)k.child.new_directory=id(9U);
        else if(variant==1U)k.child.new_writers[1]=id(9U);
        else k.child.temporary_writer=k.child.renamed_target=id(9U);
        require(c.child(bridge,k.child)&&!c.post(k.post)&&c.view().phase==mn::Phase::unknown&&lease.fenced());
        require(!c.close({101U,91U,0U,id(4U),true})&&!c.finish());no_authority(c);++extra;
    }
    {
        Case k(verify,data);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;
        ready(bridge,c,lease,k);seal(bridge,verify,data);k.child.actual_return_known=true;
        require(!c.child(bridge,k.child)&&c.view().phase==mn::Phase::unknown&&lease.fenced());no_authority(c);++extra;
    }
    {
        auto wrong=data.source;wrong[4U]=static_cast<cg::Byte>(wrong[4U]^1U);auto repeated=wrong;
        Case k(create,data);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;
        ready(bridge,c,lease,k);seal(bridge,create,data);require(c.child(bridge,k.child));
        k.post.file->first_bytes=&wrong;k.post.file->repeat_bytes=&repeated;
        require(!c.post(k.post)&&c.view().phase==mn::Phase::unknown&&lease.fenced());no_authority(c);++extra;
    }
    {
        auto wrong=data.target;wrong[4U]=static_cast<cg::Byte>(wrong[4U]^1U);auto repeated=wrong;
        Case k(restore,data);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;
        ready(bridge,c,lease,k);seal(bridge,restore,data);require(c.child(bridge,k.child));
        k.post.file->first_bytes=&wrong;k.post.file->repeat_bytes=&repeated;
        require(c.post(k.post));const auto ids=close_ids(restore);
        for(std::size_t i=0U;i<ids.size();++i)require(c.close({101U,91U,i,ids[i],true}));
        require(!c.finish()&&lease.retired()&&!lease.fenced()&&c.view().phase==mn::Phase::unknown&&
            c.confirmation().state==cf::State::fenced_unknown);no_authority(c);++extra;
    }
    // Exact first unknown retirement at each of eight possible owners.
    for(std::size_t n=0U;n<10U;++n){
        Case k(create,data);mn::Lease lease(k.lease);cli::Bridge bridge;mn::Controller c;
        ready(bridge,c,lease,k);seal(bridge,create,data);require(c.child(bridge,k.child)&&c.post(k.post));
        const auto ids=close_ids(create);
        if(n<8U){
            for(std::size_t i=0U;i<n;++i)require(c.close({101U,91U,i,ids[i],true}));
            require(!c.close({101U,91U,n,ids[n],false}));
            require(c.view().known_closed==n&&c.view().close_attempts==n+1U);
        }else if(n==8U)require(!c.close({101U,91U,1U,ids[0],true}));
        else require(!c.finish());
        require(c.view().phase==mn::Phase::unknown&&lease.fenced()&&!lease.retired()&&
            !c.close({101U,91U,0U,ids[0],true})&&!c.finish());no_authority(c);++cut;
    }
    require(positive==4U&&pre==26U&&child==12U&&post==14U&&cut==10U&&extra==6U);
    std::printf("FLITZ_FS_UI_NATIVE_EVIDENCE_FAKE_R0 PASS positive=4 pre_refused=26 child_fenced=12 post_fenced=14 retirement_unknown=10 extra_identity_data=6 full_bytes=135173 native=NO os=NO publication=UNASSESSED durability=UNASSESSED cleanup=NO successor=NO\n");
}
