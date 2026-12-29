#include "p1_ready_go_no_child_retirement.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>

namespace n = flitzfs::p1_no_child_retire;
namespace p = flitzfs::p1_borrow_parent;
namespace l = flitzfs::p1_capture_join;
namespace c = flitzfs::p1_capture;
using R = p::Role;
using L = c::Lane;
using K = n::Kind;
constexpr l::Preallocated view{{1U,100U},
    {{{{10U,11U,12U,13U},14U,15U},{{20U,21U,22U,23U},24U,25U}}},
    100U,101U,102U,103U};
constexpr n::Attributes empty_attr{104U,n::AttributeState::empty};
constexpr n::Attributes retired_attr{104U,n::AttributeState::retired_known};
void need(bool q){if(!q)throw std::runtime_error("known-no-child exact cross-graph retirement");}
struct Fixture {
    p::Owners parent;
    l::Controller loan;
    c::Controller capture;
    void one(R r,std::uint64_t raw,bool inherit) {
        need(parent.reserve(r)&&parent.bind(r,raw,true)&&parent.flags(r,true,inherit));
    }
    void close(R r){need(parent.begin_close(r)&&parent.finish_close(r,true));}
    explicit Fixture(std::size_t mode,bool mismatch=false,bool create_success=false) {
        need(parent.reserve(R::parent_thread_check));
        need(!parent.bind(R::parent_thread_check,0U,false));
        one(R::parent_token,200U,false);one(R::ready_parent,201U,false);one(R::go_parent,202U,false);
        need(parent.reserve_pair(R::stdin_read,R::stdin_write)&&parent.bind_pair(R::stdin_read,R::stdin_write,203U,204U,true));
        need(parent.flags(R::stdin_read,true,false)&&parent.flags(R::stdin_write,true,false));
        need(parent.bind_capture_view(view)&&loan.start(view));
        need(capture.start(view.binding,{{view.output[0].capture,view.output[1].capture}}));
        if(mode==0U)return;
        one(R::ready_child,205U,true);one(R::go_child,206U,true);one(R::stdin_child,207U,true);
        need(parent.reserve(R::stdout_child)&&loan.reserve_duplicate(L::out,view.output[0]));
        need(parent.bind(R::stdout_child,208U,true)&&parent.flags(R::stdout_child,true,true));
        need(loan.bind_duplicate(L::out,mismatch?209U:208U,true,true));
        need(parent.reserve(R::stderr_child)&&loan.reserve_duplicate(L::err,view.output[1]));
        if(mode==1U){
            need(!parent.bind(R::stderr_child,0U,false)&&!loan.bind_duplicate(L::err,0U,false,false));
            return;
        }
        need(mode==2U&&!mismatch);
        need(parent.bind(R::stderr_child,210U,true)&&parent.flags(R::stderr_child,true,true));
        need(loan.bind_duplicate(L::err,210U,true,true));
        close(R::stdin_write);close(R::stdin_read);
        need(parent.reserve_process(loan,view)&&loan.reserve_child(view));
        if(create_success) {
            need(parent.bind_pair(R::process,R::primary_thread,250U,251U,true)&&loan.bind_child({250U,251U},true));
        } else {
            need(!parent.bind_pair(R::process,R::primary_thread,0U,0U,false)&&loan.bind_child({},false));
        }
    }
};
[[nodiscard]] n::Branch branch(std::size_t mode) {
    return mode==2U?n::Branch::create_failed_known:n::Branch::before_spawn;
}
[[nodiscard]] n::Attributes attrs(std::size_t mode) {return mode==2U?retired_attr:empty_attr;}
[[nodiscard]] std::vector<n::Action> expected(std::size_t mode) {
    std::vector<n::Action> a;
    const auto add=[&](K kind,R role,L lane,std::uint64_t raw,std::uint64_t second=0U,std::uint64_t record=0U){
        a.push_back({kind,role,lane,view.binding,raw,second,record,a.size()+1U});
    };
    if(mode==2U)add(K::parent_duplicate,R::stderr_child,L::err,210U);
    if(mode!=0U){
        add(K::parent_duplicate,R::stdout_child,L::out,208U);
        add(K::parent_duplicate,R::stdin_child,L::out,207U);
        add(K::parent_duplicate,R::go_child,L::out,206U);
        add(K::parent_duplicate,R::ready_child,L::out,205U);
    }
    add(K::capture_writer,R::count,L::err,24U,0U,25U);
    add(K::capture_writer,R::count,L::out,14U,0U,15U);
    add(K::capture_event,R::count,L::err,21U);
    add(K::capture_server,R::count,L::err,20U);
    add(K::capture_storage,R::count,L::err,22U,23U);
    add(K::capture_event,R::count,L::out,11U);
    add(K::capture_server,R::count,L::out,10U);
    add(K::capture_storage,R::count,L::out,12U,13U);
    if(mode!=2U){
        add(K::parent_remaining,R::stdin_write,L::out,204U);
        add(K::parent_remaining,R::stdin_read,L::out,203U);
    }
    add(K::parent_remaining,R::go_parent,L::out,202U);
    add(K::parent_remaining,R::ready_parent,L::out,201U);
    add(K::parent_remaining,R::parent_token,L::out,200U);
    return a;
}
void unknown(n::Controller& r,const n::Action& pending) {
    need(r.unknown()&&r.receipt().unknown&&!r.receipt().all_retired);
    need(r.pending()&&*r.pending()==pending);
    need(!r.reserve_next()&&!r.finish(pending,true));
}
int main() {
    std::size_t positive=0U,actions=0U,unknowncuts=0U,refused=0U;
    for(std::size_t mode=0U;mode<3U;++mode) {
        const auto plan=expected(mode);
        constexpr std::array<std::size_t,3> counts{{13U,17U,16U}};
        need(plan.size()==counts[mode]);
        {
            Fixture f(mode);
            n::Controller r(f.parent,f.loan,f.capture);
            need(r.start(view,attrs(mode),branch(mode)));
            for(const auto& step:plan) {
                const auto next=r.reserve_next();need(next&&*next==step&&!r.reserve_next());
                need(r.finish(step,true));
            }
            need(!r.reserve_next());
            const auto receipt=r.receipt();
            need(receipt.no_child_known&&receipt.all_retired&&!receipt.unknown&&!receipt.native&&!receipt.go&&
                 receipt.issued==plan.size()&&receipt.known==plan.size()&&f.parent.retired()&&
                 f.loan.verdict()==l::Verdict::no_child_shape&&f.capture.receipt().all_retired&&
                 !f.capture.receipt().capture_known&&!f.capture.receipt().natural_terminal);
            ++positive;actions+=plan.size();
        }
        for(std::size_t cut=0U;cut<plan.size();++cut) {
            Fixture f(mode);n::Controller r(f.parent,f.loan,f.capture);
            need(r.start(view,attrs(mode),branch(mode)));
            for(std::size_t i=0U;i<=cut;++i) {
                const auto next=r.reserve_next();need(next&&*next==plan[i]);
                need(r.finish(plan[i],i!=cut)==(i!=cut));
            }
            need(r.receipt().issued==cut+1U&&r.receipt().known==cut);
            unknown(r,plan[cut]);
            need(r.observed_action()==plan[cut] && r.observed_known()==false);
            ++unknowncuts;
        }
        {
            Fixture f(mode);n::Controller r(f.parent,f.loan,f.capture);
            need(r.start(view,attrs(mode),branch(mode)));
            const auto q=r.reserve_next();need(q.has_value());auto changed=*q;changed.raw^=1U;
            need(!r.finish(changed,true));unknown(r,*q);
            need(r.observed_action()==changed && r.observed_known()==true);
            ++unknowncuts;
        }
    }
    {
        Fixture f(0U);n::Controller r(f.parent,f.loan,f.capture);
        auto wrong=view;wrong.output[0].writer_record=99U;
        need(!r.start(wrong,empty_attr,n::Branch::before_spawn));++refused;
        need(!r.start(view,{14U,n::AttributeState::empty},n::Branch::before_spawn));++refused;
        need(!r.start(view,{104U,n::AttributeState::unknown},n::Branch::before_spawn));++refused;
        need(!r.start(view,empty_attr,static_cast<n::Branch>(2U)));++refused;
        need(!r.start(view,empty_attr,n::Branch::create_failed_known));++refused;
    }
    {
        Fixture f(2U);n::Controller r(f.parent,f.loan,f.capture);
        need(!r.start(view,retired_attr,n::Branch::before_spawn));++refused;
        need(!r.start(view,empty_attr,n::Branch::create_failed_known));++refused;
    }
    {
        Fixture f(0U);need(f.capture.child_outcome(view.binding,c::Child::natural_terminal));
        n::Controller r(f.parent,f.loan,f.capture);
        need(!r.start(view,empty_attr,n::Branch::before_spawn));++refused;
    }
    {
        Fixture f(0U);need(f.capture.reserve(L::out,view.output[0].capture,true).has_value());
        n::Controller r(f.parent,f.loan,f.capture);
        need(!r.start(view,empty_attr,n::Branch::before_spawn));++refused;
    }
    {
        Fixture f(1U,true);n::Controller r(f.parent,f.loan,f.capture);
        need(!r.start(view,empty_attr,n::Branch::before_spawn));++refused;
    }
    {
        Fixture f(2U,false,true);n::Controller r(f.parent,f.loan,f.capture);
        need(!r.start(view,retired_attr,n::Branch::create_failed_known));++refused;
    }
    {
        Fixture f(0U);need(f.parent.begin_close(R::stdin_write)&&!f.parent.finish_close(R::stdin_write,false));
        n::Controller r(f.parent,f.loan,f.capture);
        need(!r.start(view,empty_attr,n::Branch::before_spawn));++refused;
    }
    // Even an inconsistent external mutation in breach of exclusive access
    // must not allow a successor while the adapter still needs idle capture.
    {
        Fixture f(0U);n::Controller r(f.parent,f.loan,f.capture);
        need(r.start(view,empty_attr,n::Branch::before_spawn));
        need(f.capture.child_outcome(view.binding,c::Child::natural_terminal));
        need(!r.reserve_next()&&r.unknown());++unknowncuts;
    }
    {
        Fixture f(0U);n::Controller r(f.parent,f.loan,f.capture);
        need(r.start(view,empty_attr,n::Branch::before_spawn));
        const auto q=r.reserve_next();need(q.has_value());
        need(f.capture.reserve(L::out,view.output[0].capture,true).has_value());
        need(!r.finish(*q,true));unknown(r,*q);++unknowncuts;
    }
    need(positive==3U&&actions==46U&&unknowncuts==51U&&refused==12U);
    std::cout<<"FLITZ_P1_KNOWN_NO_CHILD_RETIREMENT state=PASS positive="<<positive<<" actions="<<actions
             <<" unknown="<<unknowncuts<<" refused="<<refused
             <<" capture_owner_distinct=YES native=NO child=NO GO=NO\n";
}
