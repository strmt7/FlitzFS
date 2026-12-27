// Original portable fixed-VHD/CFAPI capacity-accounting controls.
// Synthetic arithmetic only: no allocation, mount, file, driver or user data.
#include "clean_local_capacity.hpp"
#include <array>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <stdexcept>

namespace {
namespace cap=flitzfs::clean_local_capacity;
using cap::U;
constexpr U KiB=1024,MiB=1024*KiB;
constexpr U max=std::numeric_limits<U>::max();
unsigned positives=0,refusals=0,comparisons=0;
void check(bool good,const char* why){if(!good)throw std::runtime_error(why);}
cap::VolumeId volume_id(unsigned i){
    cap::Identity name{};name[0]=static_cast<unsigned char>(i);
    return {name,1000U+i};
}
cap::Volume volume(unsigned i,U total,U free,U unit=4096){
    return {volume_id(i),unit,total,free,true};
}
cap::FileCharge file(U extent,U unit=4096){
    U n=0;check(cap::round_charge(extent,unit,n),"round fixture");return {extent,n};
}
cap::Retained retained(U logical,U payload,U unit=4096){
    auto w=cap::worst(logical,unit);check(static_cast<bool>(w),"fixture extent");
    return {logical,{file(payload,unit),file(w.data->manifest,unit),
                    file(w.data->commit,unit),file(w.data->authority,unit)},true,true,true};
}
cap::Request base(bool shared=true){
    cap::Request q{};
    q.guest=volume(1,64*MiB,32*MiB);
    q.image_host=volume(2,1024*MiB,512*MiB);
    q.vault=shared?q.image_host:volume(3,1024*MiB,512*MiB);
    q.image={file(64*MiB+512),64*MiB+512,true,true,true};
    q.prior=retained(135173,65829);
    q.evidence={true,true,true,shared,true};
    q.next_logical=135173;q.guest_floor=MiB;q.vault_floor=MiB;q.host_floor=2*MiB;
    return q;
}
cap::Admission admitted(const cap::Request& q){
    const auto v=cap::plan(q);check(static_cast<bool>(v),"expected admission");
    check(!v.data->reserves_bytes&&!v.data->write_authorized&&!v.data->dehydrate_authorized&&
          !v.data->physical_savings_proven,"no authority from math");
    ++positives;return *v.data;
}
template<class Change>
void reject(cap::Reason expected,Change change,bool shared=true){
    auto q=base(shared);change(q);const auto got=cap::plan(q);
    check(!got&&got.reason==expected&&!got.data.has_value(),"directed plan refusal");
    ++refusals;
}
void arithmetic(){
    const auto empty=cap::worst(0,4096);check(empty&&empty.data->complete_wire==752&&empty.data->allocation==12288,"empty");
    const auto single=cap::worst(1,4096);check(single&&single.data->complete_wire==849&&single.data->allocation==16384,"single");
    const auto maxwire=cap::worst(16*MiB,4096);
    check(maxwire&&maxwire.data->manifest==24704&&maxwire.data->complete_wire==16802544&&
          maxwire.data->allocation==16814080,"max exact");
    const auto smaller_units=cap::worst(65537,512);
    check(smaller_units&&smaller_units.data->manifest==320&&smaller_units.data->allocation==67584,"512 exact");
    const auto large_units=cap::worst(1,2*MiB);
    check(large_units&&large_units.data->allocation==8*MiB,"2 MiB named geometry");
    U out=17;
    check(!cap::round_charge(max,4096,out)&&out==17,"round overflow untouched");
    check(!cap::add(max,1,out)&&out==17,"add overflow untouched");
    check(cap::difference(max,0).direction==cap::Direction::decrease&&
          cap::difference(max,0).magnitude==max&&cap::difference(0,max).direction==cap::Direction::increase&&
          cap::difference(0,max).magnitude==max&&cap::difference(max,max).magnitude==0,"unsigned delta");
    auto q=base();auto a=admitted(q);
    check(a.shared_host_vault&&a.retained_actual==81920&&a.prior_worst.manifest==416&&
          a.prior_worst.complete_wire==136213&&a.next_worst.allocation==151552&&
          a.two_generation_wire==272426&&a.two_generation_allocation==303104&&
          a.retained_plus_next_worst==233472&&a.guest_additional_conservative==139264&&
          a.guest_free_required==1187840&&a.vault_free_required==2248704&&
          a.host_free_required==2248704&&a.current_host_file_allocation==67194880,"same pool exact");
    q=base(false);a=admitted(q);
    check(!a.shared_host_vault&&a.vault_free_required==1200128&&a.host_free_required==2*MiB,"separate pools");
    q=base();q.prior=retained(16*MiB,16*MiB);q.next_logical=16*MiB;a=admitted(q);
    check(a.two_generation_wire==33605088&&a.two_generation_allocation==33628160&&
          a.retained_plus_next_worst==33628160,"two worst generations");
    q=base();q.prior=retained(0,0);q.next_logical=0;a=admitted(q);
    check(a.two_generation_wire==1504&&a.two_generation_allocation==24576&&a.guest_additional_conservative==0,
          "empty update");
    q=base();q.guest.available=1187840;q.image_host.available=2248704;q.vault.available=2248704;
    a=admitted(q);check(a.vault_free_required==q.vault.available,"exact shared threshold");
    q=base(false);q.guest.available=1187840;q.image_host.available=2*MiB;q.vault.available=1200128;
    a=admitted(q);check(a.vault_free_required==q.vault.available,"exact separate thresholds");
    q=base();q.prior.roles[0].allocated+=4096;a=admitted(q);
    check(a.retained_actual==86016&&a.retained_plus_next_worst==237568&&
          a.vault_free_required==2248704,"observed extra allocation not second reserve");
}
void refused_plans(){
    using R=cap::Reason;
    reject(R::evidence,[](auto& q){q.evidence.roots_joined=false;});
    reject(R::evidence,[](auto& q){q.evidence.fixed_image_separate_from_vault=false;});
    reject(R::evidence,[](auto& q){q.evidence.guest_distinct=false;});
    reject(R::evidence,[](auto& q){q.evidence.files_not_aliased=false;});
    reject(R::volume,[](auto& q){q.guest.exact=false;});
    reject(R::volume,[](auto& q){q.image_host.id.volume_guid={};});
    reject(R::volume,[](auto& q){q.vault.id.serial=0;});
    reject(R::volume,[](auto& q){q.guest.allocation_unit=768;});
    reject(R::volume,[](auto& q){q.vault.available=q.vault.capacity+1;});
    reject(R::relation,[](auto& q){q.guest.id=q.image_host.id;});
    reject(R::relation,[](auto& q){q.guest.id.volume_guid=q.image_host.id.volume_guid;});
    reject(R::relation,[](auto& q){q.guest.id.serial=q.vault.id.serial;});
    reject(R::relation,[](auto& q){--q.vault.available;});
    reject(R::relation,[](auto& q){q.vault.allocation_unit=8192;});
    reject(R::relation,[](auto& q){q.evidence.same_volume_snapshot=false;});
    reject(R::relation,[](auto& q){q.evidence.same_volume_snapshot=true;},false);
    reject(R::relation,[](auto& q){q.vault.id.serial=q.image_host.id.serial;},false);
    reject(R::image,[](auto& q){q.image.fixed=false;});
    reject(R::image,[](auto& q){q.image.ordinary=false;});
    reject(R::image,[](auto& q){q.image.exact=false;});
    reject(R::image,[](auto& q){--q.image.expected_extent;});
    reject(R::image,[](auto& q){q.image.expected_extent=q.image.file.extent=64*MiB-1;});
    reject(R::image,[](auto& q){q.image.file.allocated-=4096;});
    reject(R::image,[](auto& q){++q.image.file.allocated;});
    reject(R::image,[](auto& q){q.image_host.available=q.image_host.capacity;q.vault=q.image_host;});
    reject(R::extent,[](auto& q){q.prior.logical=16*MiB+1;});
    reject(R::extent,[](auto& q){q.next_logical=16*MiB+1;});
    reject(R::retained,[](auto& q){q.prior.exact_authority=false;});
    reject(R::retained,[](auto& q){q.prior.complete_roster=false;});
    reject(R::retained,[](auto& q){q.prior.distinct_files=false;});
    reject(R::retained,[](auto& q){q.prior.roles[0].extent=q.prior.logical+1;});
    reject(R::retained,[](auto& q){q.prior.roles[0].extent=0;});
    reject(R::retained,[](auto& q){++q.prior.roles[1].extent;});
    reject(R::retained,[](auto& q){--q.prior.roles[2].extent;});
    reject(R::retained,[](auto& q){++q.prior.roles[3].extent;});
    reject(R::allocation,[](auto& q){q.prior.roles[0].allocated-=4096;});
    reject(R::allocation,[](auto& q){++q.prior.roles[2].allocated;});
    reject(R::overflow,[](auto& q){q.prior.roles[0].allocated=max&~U{4095};});
    reject(R::overflow,[](auto& q){q.guest_floor=max;});
    reject(R::overflow,[](auto& q){q.vault_floor=max;});
    reject(R::contradictory_charge,[](auto& q){q.vault.available=q.vault.capacity;},false);
    reject(R::contradictory_charge,[](auto& q){
        q.image_host.available=q.image_host.capacity-q.image.file.allocated-40960;q.vault=q.image_host;
    });
    reject(R::guest_space,[](auto& q){q.guest.available=1187839;});
    reject(R::vault_space,[](auto& q){q.image_host.available=2248703;q.vault=q.image_host;});
    reject(R::vault_space,[](auto& q){q.vault.available=1200127;},false);
    reject(R::host_space,[](auto& q){q.image_host.available=2*MiB-1;},false);
}
cap::Sample sample(const cap::Request& q){
    cap::Sample s{};s.guest=q.guest;s.image_host=q.image_host;s.vault=q.vault;s.image=q.image;
    s.evidence=q.evidence;s.subject[0]=3;s.logical=q.prior.logical;
    s.view=file(s.logical);s.complete_role_roster=true;s.same_subject_verified=true;return s;
}
template<class Change>
void reject_sample(cap::Reason expected,Change change){
    const auto q=base();auto a=sample(q);a.vault_roles=q.prior.roles;
    change(a);const auto v=cap::account(a);
    check(!v&&v.reason==expected&&!v.data.has_value(),"directed sample refusal");++refusals;
}
void accounting(){
    const auto q=base();auto a=sample(q),b=a;
    b.vault_roles=q.prior.roles;b.guest.available+=139264;b.view.allocated=0;
    b.image_host.available-=81920;b.vault=b.image_host;
    const auto observed=cap::compare(a,b);check(static_cast<bool>(observed),"comparison known");
    const auto& c=*observed.data;
    check(c.before.host_file_allocation==67112960&&c.after.host_file_allocation==67194880&&
          c.host_file_allocation.direction==cap::Direction::increase&&c.host_file_allocation.magnitude==81920&&
          c.guest_view_allocation.direction==cap::Direction::decrease&&c.guest_view_allocation.magnitude==139264&&
          c.guest_available.direction==cap::Direction::increase&&c.guest_available.magnitude==139264&&
          !c.before.physical_savings_proven&&!c.after.physical_savings_proven&&!c.physical_savings_proven,
          "guest free increase does not imply host savings");++comparisons;
    const auto sep=base(false);a=sample(sep);b=a;
    b.vault_roles=sep.prior.roles;b.vault.available-=81920;b.guest.available+=139264;b.view.allocated=0;
    const auto separated=cap::compare(a,b);
    check(separated&&separated.data->host_file_allocation.magnitude==81920&&
          separated.data->host_file_allocation.direction==cap::Direction::increase&&
          !separated.data->physical_savings_proven,"separate volume named allocation");++comparisons;
    reject_sample(cap::Reason::sample,[](auto& s){s.complete_role_roster=false;});
    reject_sample(cap::Reason::sample,[](auto& s){s.same_subject_verified=false;});
    reject_sample(cap::Reason::sample,[](auto& s){s.subject={};});
    reject_sample(cap::Reason::sample,[](auto& s){++s.view.extent;});
    reject_sample(cap::Reason::sample,[](auto& s){s.logical=16*MiB+1;s.view.extent=s.logical;});
    reject_sample(cap::Reason::contradictory_charge,[](auto& s){++s.view.allocated;});
    reject_sample(cap::Reason::contradictory_charge,[](auto& s){s.guest.available=s.guest.capacity;});
    const std::array<cap::FileCharge,259> too_many{};
    reject_sample(cap::Reason::sample,[&](auto& s){s.vault_roles=too_many;});
    const std::array<cap::FileCharge,1> misaligned{{{1,1}}};
    reject_sample(cap::Reason::allocation,[&](auto& s){s.vault_roles=misaligned;});
    const std::array<cap::FileCharge,2> huge{{{1,max&~U{4095}},{1,4096}}};
    reject_sample(cap::Reason::overflow,[&](auto& s){s.vault_roles=huge;});
    auto bad=b;bad.subject[1]=7;
    auto r=cap::compare(a,bad);check(!r&&r.reason==cap::Reason::comparison,"subject mismatch");++refusals;
    bad=b;bad.image.file.allocated+=4096;
    r=cap::compare(a,bad);check(!r&&r.reason==cap::Reason::comparison,"fixed image changed");++refusals;
    bad=b;bad.guest.id=volume_id(4);
    r=cap::compare(a,bad);check(!r&&r.reason==cap::Reason::comparison,"guest changed");++refusals;
    bad=b;bad.vault.capacity+=MiB;
    r=cap::compare(a,bad);check(!r&&r.reason==cap::Reason::comparison,"vault geometry changed");++refusals;
}
}
int main(){
    arithmetic();refused_plans();accounting();
    check(positives==7&&comparisons==2&&refusals==60,"control count");
    std::printf("FLITZ_CLEAN_LOCAL_CAPACITY_R1 PASS admitted=%u comparisons=%u refused=%u "
                "two_max_wire=33605088 two_max_alloc4096=33628160 guest_free_gain=139264 "
                "host_named_alloc_increase=81920 actual_reserve=0 native=0 physical_savings=0 owner_data=0\n",
                positives,comparisons,refusals);
}
