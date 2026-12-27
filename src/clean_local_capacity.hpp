#pragma once
// Original portable accounting for the prospective independent fixed-VHD/CFAPI
// research route. No mount, allocation, file access, authority or mutation.
// The caller must independently verify every supplied native observation.
#include "clean_generation.hpp"
#include "clean_generation_recovery.hpp"
#include "clean_persistent_vault_authority.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace flitzfs::clean_local_capacity {
namespace cg=flitzfs::clean_generation;
namespace rc=flitzfs::clean_generation::recovery;
namespace pv=flitzfs::clean_generation::persistent;
using U=std::uint64_t;
using Identity=std::array<cg::Byte,16>;
struct VolumeId {
    Identity volume_guid{};
    U serial{};
    constexpr bool operator==(const VolumeId&) const=default;
};
struct Volume {
    VolumeId id{};
    U allocation_unit{},capacity{},available{};
    bool exact{};
};
struct FileCharge {U extent{},allocated{};};
struct FixedImage {
    FileCharge file{};
    U expected_extent{};
    bool fixed{},ordinary{},exact{};
};
struct Retained {
    U logical{};
    // Payload, manifest, commit, external authority, in this exact order.
    std::array<FileCharge,4> roles{};
    bool exact_authority{},complete_roster{},distinct_files{};
};
struct Evidence {
    // All facts must come from the caller's independent native observation.
    // These are not self-authenticating booleans or authorization tokens.
    bool roots_joined{},fixed_image_separate_from_vault{},guest_distinct{};
    bool same_volume_snapshot{},files_not_aliased{};
};
enum class Reason : std::uint8_t {
    none, evidence, volume, relation, image, extent, retained, allocation,
    overflow, contradictory_charge, guest_space, vault_space, host_space,
    sample, comparison
};
template<class T> struct Checked {
    Reason reason{Reason::none};
    std::optional<T> data{};
    constexpr explicit operator bool()const noexcept{return reason==Reason::none&&data.has_value();}
};
template<class T> constexpr Checked<T> refuse(Reason why)noexcept{return {why,std::nullopt};}
template<class T> constexpr Checked<T> accept(T data)noexcept{return {Reason::none,data};}
constexpr bool positive_id(const Identity& id)noexcept{
    for(auto byte:id)if(byte!=0)return true;
    return false;
}
constexpr bool volume_id(const VolumeId& id)noexcept{return id.serial!=0&&positive_id(id.volume_guid);}
// A partial identity match is not enough to prove either same or distinct.
constexpr bool distinct_volume_id(const VolumeId& a,const VolumeId& b)noexcept{
    return a.volume_guid!=b.volume_guid&&a.serial!=b.serial;
}
constexpr bool valid_unit(U unit)noexcept{
    // Bounded research geometry, not a claim that every supported NTFS
    // volume actually has one of these sizes.
    return unit>=512&&unit<=2U*1024U*1024U&&(unit&(unit-1))==0;
}
constexpr bool volume(const Volume& v)noexcept{
    return v.exact&&volume_id(v.id)&&valid_unit(v.allocation_unit)&&
        v.capacity>0&&v.available<=v.capacity;
}
constexpr bool add(U left,U right,U& out)noexcept{
    if(right>std::numeric_limits<U>::max()-left)return false;
    out=left+right;return true;
}
constexpr bool round_charge(U extent,U unit,U& out)noexcept{
    if(!valid_unit(unit))return false;
    const U remainder=extent&(unit-1);
    if(remainder==0){out=extent;return true;}
    return add(extent,unit-remainder,out);
}
constexpr bool allocated(const FileCharge& f,U unit)noexcept{
    U minimum=0;
    return round_charge(f.extent,unit,minimum)&&f.allocated>=minimum&&
        (f.allocated&(unit-1))==0;
}
constexpr bool charge_fits(U available,U capacity,U occupied)noexcept{
    return available<=capacity&&occupied<=capacity-available;
}
constexpr bool same_volume_geometry(const Volume& a,const Volume& b)noexcept{
    return a.id==b.id&&a.capacity==b.capacity&&a.allocation_unit==b.allocation_unit;
}
constexpr bool same_snapshot(const Volume& a,const Volume& b)noexcept{
    return same_volume_geometry(a,b)&&a.available==b.available;
}
struct GenerationCharge {
    U logical{},payload{},manifest{},commit{},authority{};
    U complete_wire{},allocation{};
};
constexpr Checked<GenerationCharge> worst(U logical,U unit)noexcept{
    if(logical>cg::max_logical)return refuse<GenerationCharge>(Reason::extent);
    if(!valid_unit(unit))return refuse<GenerationCharge>(Reason::volume);
    const U chunks=logical==0?0:1+(logical-1)/cg::chunk_bytes;
    const U manifest=cg::manifest_header+chunks*cg::entry_bytes;
    const std::array<U,4> bodies{logical,manifest,rc::commit_bytes,pv::record_bytes};
    GenerationCharge result{logical,logical,manifest,rc::commit_bytes,pv::record_bytes,0,0};
    for(U body:bodies){
        U rounded=0,next=0;
        if(!round_charge(body,unit,rounded)||!add(result.complete_wire,body,next))
            return refuse<GenerationCharge>(Reason::overflow);
        result.complete_wire=next;
        if(!add(result.allocation,rounded,next))return refuse<GenerationCharge>(Reason::overflow);
        result.allocation=next;
    }
    return accept(result);
}
struct Request {
    Volume guest{},image_host{},vault{};
    FixedImage image{};
    Retained prior{};
    Evidence evidence{};
    U next_logical{},guest_floor{},vault_floor{},host_floor{};
};
struct Admission {
    GenerationCharge prior_worst{},next_worst{};
    U two_generation_wire{},two_generation_allocation{};
    U retained_actual{},retained_plus_next_worst{};
    U guest_additional_conservative{},guest_free_required{};
    U vault_free_required{},host_free_required{};
    U current_host_file_allocation{};
    bool shared_host_vault{};
    // Admission does not reserve bytes, authorize a write or dehydration,
    // certify a native volume or prove physical net storage savings.
    bool reserves_bytes=false,write_authorized=false,dehydrate_authorized=false;
    bool physical_savings_proven=false;
};
constexpr Reason relation(const Volume& guest,const Volume& host,const Volume& vault,
                          const Evidence& e)noexcept{
    if(!e.roots_joined||!e.fixed_image_separate_from_vault||!e.guest_distinct||
       !e.files_not_aliased)return Reason::evidence;
    if(!volume(guest)||!volume(host)||!volume(vault))return Reason::volume;
    if(!distinct_volume_id(guest.id,host.id)||!distinct_volume_id(guest.id,vault.id))return Reason::relation;
    if(host.id==vault.id){
        if(!e.same_volume_snapshot||!same_snapshot(host,vault))return Reason::relation;
    }else if(e.same_volume_snapshot||!distinct_volume_id(host.id,vault.id))return Reason::relation;
    return Reason::none;
}
constexpr bool valid_image(const FixedImage& image,const Volume& guest,const Volume& host)noexcept{
    return image.fixed&&image.ordinary&&image.exact&&image.expected_extent>0&&
        image.file.extent==image.expected_extent&&image.file.extent>=guest.capacity&&
        allocated(image.file,host.allocation_unit)&&
        charge_fits(host.available,host.capacity,image.file.allocated);
}
constexpr Checked<Admission> plan(const Request& q)noexcept{
    const auto joined=relation(q.guest,q.image_host,q.vault,q.evidence);
    if(joined!=Reason::none)return refuse<Admission>(joined);
    if(!valid_image(q.image,q.guest,q.image_host))return refuse<Admission>(Reason::image);
    const auto old=worst(q.prior.logical,q.vault.allocation_unit);
    const auto next=worst(q.next_logical,q.vault.allocation_unit);
    if(!old)return refuse<Admission>(old.reason);
    if(!next)return refuse<Admission>(next.reason);
    if(!q.prior.exact_authority||!q.prior.complete_roster||!q.prior.distinct_files)
        return refuse<Admission>(Reason::retained);
    const auto& files=q.prior.roles;
    // The verified old compressed payload may be smaller than the source.
    // The other three wire extents must follow the actual original formats.
    if(files[0].extent>q.prior.logical||
       ((q.prior.logical==0)!=(files[0].extent==0))||
       files[1].extent!=old.data->manifest||files[2].extent!=rc::commit_bytes||
       files[3].extent!=pv::record_bytes)return refuse<Admission>(Reason::retained);
    Admission out{};
    out.prior_worst=*old.data;out.next_worst=*next.data;
    for(const auto& f:files){
        if(!allocated(f,q.vault.allocation_unit))return refuse<Admission>(Reason::allocation);
        U total=0;
        if(!add(out.retained_actual,f.allocated,total))return refuse<Admission>(Reason::overflow);
        out.retained_actual=total;
    }
    if(!add(old.data->complete_wire,next.data->complete_wire,out.two_generation_wire)||
       !add(old.data->allocation,next.data->allocation,out.two_generation_allocation)||
       !add(out.retained_actual,next.data->allocation,out.retained_plus_next_worst)||
       !round_charge(q.next_logical,q.guest.allocation_unit,out.guest_additional_conservative)||
       !add(q.image.file.allocated,out.retained_actual,out.current_host_file_allocation))
        return refuse<Admission>(Reason::overflow);
    if(!charge_fits(q.vault.available,q.vault.capacity,out.retained_actual))
        return refuse<Admission>(Reason::contradictory_charge);
    out.shared_host_vault=q.image_host.id==q.vault.id;
    if(out.shared_host_vault&&!charge_fits(q.image_host.available,q.image_host.capacity,out.current_host_file_allocation))
        return refuse<Admission>(Reason::contradictory_charge);
    // Current old roles already consume the observed free-space charge.
    // Reserve only new worst-case bytes plus the caller's explicit floor.
    // On the same filesystem use one shared pool and the larger of the two
    // floors, not two independent credits for the same free bytes.
    const U shared_floor=q.host_floor>q.vault_floor?q.host_floor:q.vault_floor;
    if(!add(out.guest_additional_conservative,q.guest_floor,out.guest_free_required)||
       !add(next.data->allocation,out.shared_host_vault?shared_floor:q.vault_floor,out.vault_free_required))
        return refuse<Admission>(Reason::overflow);
    out.host_free_required=out.shared_host_vault?out.vault_free_required:q.host_floor;
    if(q.guest.available<out.guest_free_required)return refuse<Admission>(Reason::guest_space);
    if(q.vault.available<out.vault_free_required)return refuse<Admission>(Reason::vault_space);
    if(q.image_host.available<out.host_free_required)return refuse<Admission>(Reason::host_space);
    return accept(out);
}
struct Sample {
    Volume guest{},image_host{},vault{};
    FixedImage image{};
    Evidence evidence{};
    Identity subject{};U logical{};
    FileCharge view{};
    std::span<const FileCharge> vault_roles{};
    bool complete_role_roster{},same_subject_verified{};
};
struct Charge {
    U image_file_allocation{},vault_file_allocation{},host_file_allocation{};
    U guest_view_allocation{},guest_available{};
    std::size_t vault_roles{};
    // These are observed named regular-file allocations; they are not whole
    // physical disk/metadata/allocator charge or storage savings.
    bool physical_savings_proven=false;
};
constexpr Checked<Charge> account(const Sample& q)noexcept{
    const auto joined=relation(q.guest,q.image_host,q.vault,q.evidence);
    if(joined!=Reason::none)return refuse<Charge>(joined);
    if(!valid_image(q.image,q.guest,q.image_host))return refuse<Charge>(Reason::image);
    if(!q.complete_role_roster||!q.same_subject_verified||!positive_id(q.subject)||
       q.logical>cg::max_logical||q.view.extent!=q.logical||
       q.vault_roles.size()>pv::max_file_guards)return refuse<Charge>(Reason::sample);
    // A dehydrated guest view may allocate less than its logical extent.
    // Do not impose ordinary-file allocation or use it as host accounting.
    if((q.view.allocated&(q.guest.allocation_unit-1))!=0||
       !charge_fits(q.guest.available,q.guest.capacity,q.view.allocated))
        return refuse<Charge>(Reason::contradictory_charge);
    Charge out{};out.image_file_allocation=q.image.file.allocated;
    out.guest_view_allocation=q.view.allocated;out.guest_available=q.guest.available;
    out.vault_roles=q.vault_roles.size();
    for(const auto& f:q.vault_roles){
        if(!allocated(f,q.vault.allocation_unit))return refuse<Charge>(Reason::allocation);
        U total=0;
        if(!add(out.vault_file_allocation,f.allocated,total))return refuse<Charge>(Reason::overflow);
        out.vault_file_allocation=total;
    }
    if(!add(out.image_file_allocation,out.vault_file_allocation,out.host_file_allocation))
        return refuse<Charge>(Reason::overflow);
    if(!charge_fits(q.vault.available,q.vault.capacity,out.vault_file_allocation)||
       (q.image_host.id==q.vault.id&&!charge_fits(q.image_host.available,q.image_host.capacity,out.host_file_allocation)))
        return refuse<Charge>(Reason::contradictory_charge);
    return accept(out);
}
enum class Direction : std::uint8_t {equal,increase,decrease};
struct Difference {Direction direction{Direction::equal};U magnitude{};};
constexpr Difference difference(U before,U after)noexcept{
    if(before<after)return {Direction::increase,after-before};
    if(before>after)return {Direction::decrease,before-after};
    return {};
}
struct Comparison {
    Charge before{},after{};
    Difference host_file_allocation{},guest_view_allocation{},guest_available{};
    bool physical_savings_proven=false;
};
constexpr Checked<Comparison> compare(const Sample& before,const Sample& after)noexcept{
    const auto a=account(before),b=account(after);
    if(!a)return refuse<Comparison>(a.reason);
    if(!b)return refuse<Comparison>(b.reason);
    if(before.subject!=after.subject||before.logical!=after.logical||
       !same_volume_geometry(before.guest,after.guest)||
       !same_volume_geometry(before.image_host,after.image_host)||
       !same_volume_geometry(before.vault,after.vault)||
       before.image.expected_extent!=after.image.expected_extent||
       before.image.file.extent!=after.image.file.extent||
       before.image.file.allocated!=after.image.file.allocated)
        return refuse<Comparison>(Reason::comparison);
    return accept(Comparison{*a.data,*b.data,
        difference(a.data->host_file_allocation,b.data->host_file_allocation),
        difference(a.data->guest_view_allocation,b.data->guest_view_allocation),
        difference(a.data->guest_available,b.data->guest_available),false});
}
static_assert(worst(cg::max_logical,4096).data->complete_wire==16802544);
static_assert(worst(cg::max_logical,4096).data->allocation==16814080);
}
