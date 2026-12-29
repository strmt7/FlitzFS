#include "p1_ready_go_borrow_aware_parent_owners.hpp"
#include <iostream>
#include <stdexcept>
namespace p=flitzfs::p1_borrow_parent;
namespace l=flitzfs::p1_capture_join;
using R=p::Role;
constexpr l::Preallocated view{{1U,100U},
    {{{{10U,11U,12U,13U},14U,15U},{{20U,21U,22U,23U},24U,25U}}},
    100U,101U,102U,103U};
void need(bool q){if(!q)throw std::runtime_error("borrow parent roster");}
void one(p::Owners& a,R r,std::uint64_t raw,bool inherit) {
    need(a.reserve(r)&&a.bind(r,raw,true)&&a.flags(r,true,inherit));
}
void close(p::Owners& a,R r){need(a.begin_close(r)&&a.finish_close(r,true));}
p::Owners base(std::uint64_t parent=200U) {
    p::Owners a;need(a.reserve(R::parent_thread_check));
    need(!a.bind(R::parent_thread_check,0U,false));
    one(a,R::parent_token,parent,false);
    one(a,R::ready_parent,201U,false);one(a,R::go_parent,202U,false);
    need(a.reserve_pair(R::stdin_read,R::stdin_write)&&a.bind_pair(R::stdin_read,R::stdin_write,203U,204U,true));
    need(a.flags(R::stdin_read,true,false)&&a.flags(R::stdin_write,true,false));
    return a;
}
l::Controller loan(bool wrong=false) {
    l::Controller q;need(q.start(view));
    need(q.reserve_duplicate(l::Lane::out,view.output[0])&&q.bind_duplicate(l::Lane::out,wrong?209U:208U,true,true));
    need(q.reserve_duplicate(l::Lane::err,view.output[1])&&q.bind_duplicate(l::Lane::err,210U,true,true));
    return q;
}
p::Owners prepared() {
    auto a=base();need(a.bind_capture_view(view));
    one(a,R::ready_child,205U,true);one(a,R::go_child,206U,true);
    one(a,R::stdin_child,207U,true);one(a,R::stdout_child,208U,true);one(a,R::stderr_child,210U,true);
    close(a,R::stdin_write);close(a,R::stdin_read);return a;
}
int main() {
    std::size_t positive=0U,refused=0U,unknown=0U;
    {
        auto a=prepared();auto q=loan();
        const auto ids=a.inherit_list(q,view);
        need(ids&&*ids==std::array<std::uint64_t,5>{{205U,206U,207U,208U,210U}});
        need(!a.reserve_pair(R::process,R::primary_thread));++refused;
        need(a.reserve_process(q,view)&&q.reserve_child(view));
        need(a.bind_pair(R::process,R::primary_thread,250U,251U,true)&&q.bind_child({250U,251U},true));
        ++positive;
    }
    {
        auto a=prepared();auto q=loan();
        need(a.reserve_process(q,view)&&q.reserve_child(view));
        need(!a.bind_pair(R::process,R::primary_thread,0U,0U,false)&&q.bind_child({},false));
        need(!a.reserve(R::child_token));++refused;
        while(const auto r=a.reverse_live())close(a,*r);
        need(a.retired()&&!a.unknown());++positive;
    }
    {
        auto a=base();need(!a.reserve(R::ready_child));++refused;
        while(const auto r=a.reverse_live())close(a,*r);
        need(a.retired());++positive;
    }
    {
        auto a=prepared();auto q=loan(true);
        need(!a.inherit_list(q,view)&&!a.reserve_process(q,view));refused+=2U;
        q=loan();auto wrong=view;wrong.output[1].writer_record=99U;
        need(!a.inherit_list(q,wrong));++refused;
    }
    {
        auto a=base(14U);need(!a.bind_capture_view(view)&&a.unknown());++unknown;
    }
    for(const auto raw:std::array<std::uint64_t,4>{{10U,14U,23U,100U}}) {
        auto a=base();need(a.bind_capture_view(view)&&a.reserve(R::ready_child));
        need(!a.bind(R::ready_child,raw,true)&&a.observe(R::ready_child).raw==raw&&a.unknown());
        need(!a.reverse_live()&&!a.reserve(R::go_child));++unknown;
    }
    {
        auto a=prepared();auto q=loan();need(a.reserve_process(q,view)&&q.reserve_child(view));
        need(!a.bind_pair(R::process,R::primary_thread,250U,0U,true)&&a.unknown());
        need(a.observe(R::process).raw==250U&&!a.reverse_live());++unknown;
    }
    {
        auto a=prepared();need(a.begin_close(R::stderr_child)&&!a.finish_close(R::stderr_child,false)&&a.unknown());
        need(!a.reverse_live()&&!a.begin_close(R::stdout_child));++unknown;
    }
    need(positive==3U&&refused==6U&&unknown==7U);
    std::cout<<"FLITZ_P1_BORROW_PARENT_ROSTER state=PASS positive="<<positive<<" refused="<<refused
        <<" unknown="<<unknown<<" parent_slots=16 inherited=5 capture_original_owners=0 native=NO GO=NO\n";
}
