// Original synthetic independent transfer geometry controls, no native API or IO.
#include "../src/clean_cfapi_range_plan.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <vector>

namespace {
using namespace flitz::clean_cfapi;
using I = std::int64_t;
struct Failure { const char* phase; };
void need(bool good,const char* phase) { if(!good)throw Failure{phase}; }

constexpr bool fixed_constexpr(){
    TransferPlan p{};
    return plan_transfers({135173,0,-1},p)==PlanStatus::ok &&
        p.count==3 && p.ranges[0]==TransferRange{0,65536} &&
        p.ranges[1]==TransferRange{65536,65536} &&
        p.ranges[2]==TransferRange{131072,4101} &&
        validate_plan({135173,0,-1},p) && !validate_plan({135173,0,135173},p);
}
static_assert(fixed_constexpr());
static_assert(max_transfer_count==256);

TransferPlan sentinel(){
    TransferPlan p{};
    p.logical_extent=1;p.required_offset=2;p.required_length=3;p.required_to_eof=true;
    p.aligned_offset=4;p.aligned_length=5;p.count=6;
    p.ranges[0]={7,8};p.ranges[max_transfer_count-1]={9,10};
    return p;
}

struct Oracle {
    PlanStatus status{};
    std::uint32_t normalized{};
    std::vector<TransferRange> ranges;
};

// Independent page-intersection oracle. Enumerate the finite logical pages,
// keep exactly those intersecting requested bytes, then group 16 pages. Do
// not use the planner's round-up or ceiling-count arithmetic.
Oracle oracle(const Request& q){
    if(q.logical_extent<1||q.logical_extent>16777216)return {PlanStatus::invalid_logical_extent,0,{}};
    if(q.required_offset<0||q.required_offset>=q.logical_extent)return {PlanStatus::invalid_required_offset,0,{}};
    if(q.required_length==0||q.required_length<-1)return {PlanStatus::invalid_required_length,0,{}};
    const I tail=q.logical_extent-q.required_offset;
    const I n=q.required_length==-1?tail:q.required_length;
    if(n>tail)return {PlanStatus::required_overrun,0,{}};
    const I requested_end=q.required_offset+n;
    Oracle out{PlanStatus::ok,static_cast<std::uint32_t>(n),{}};
    unsigned group_pages=0;
    for(I begin=0;begin<q.logical_extent;begin+=4096){
        const I end=(std::min)(begin+4096,q.logical_extent);
        if(end<=q.required_offset||begin>=requested_end)continue;
        if(group_pages==0)out.ranges.push_back({static_cast<std::uint32_t>(begin),0});
        out.ranges.back().length+=static_cast<std::uint32_t>(end-begin);
        ++group_pages;
        if(group_pages==16)group_pages=0;
    }
    return out;
}

void check(const Request& q,unsigned& accepted,unsigned& refused,std::uint64_t& ranges){
    const auto expected=oracle(q);
    const auto old=sentinel();
    auto actual=old;
    const auto status=plan_transfers(q,actual);
    need(status==expected.status,"STATUS");
    if(status!=PlanStatus::ok){
        need(actual==old&&!validate_plan(q,actual),"REFUSAL_MUTATION");
        ++refused;return;
    }
    need(validate_plan(q,actual)&&actual.logical_extent==static_cast<std::uint32_t>(q.logical_extent)&&
         actual.required_offset==static_cast<std::uint32_t>(q.required_offset)&&
         actual.required_length==expected.normalized&&actual.required_to_eof==(q.required_length==-1),
         "REQUEST_RELATION");
    need(!expected.ranges.empty()&&expected.ranges.size()<=max_transfer_count&&
         actual.count==expected.ranges.size(),"RANGE_COUNT");
    need(actual.aligned_offset==expected.ranges.front().offset,"COVER_BEGIN");
    std::uint32_t end=actual.aligned_offset;
    for(std::size_t i=0;i<expected.ranges.size();++i){
        const auto& row=actual.ranges[i];
        need(row==expected.ranges[i]&&row.offset==end&&valid_transfer(q.logical_extent,row.offset,row.length),"RANGE_VALUE");
        if(i+1u<expected.ranges.size())need(row.length==65536,"NONFINAL_CHUNK");
        end+=row.length;
    }
    need(end==expected.ranges.back().offset+expected.ranges.back().length&&
         actual.aligned_length==end-actual.aligned_offset&&
         actual.aligned_offset<=actual.required_offset&&end>=actual.required_offset+actual.required_length&&
         end<=actual.logical_extent,"COVER_END");
    for(std::size_t i=expected.ranges.size();i<max_transfer_count;++i)
        need(actual.ranges[i]==TransferRange{},"UNUSED_ZERO");
    ++accepted;ranges+=actual.count;
}
void exact(const Request& q,const std::vector<TransferRange>& expected){
    TransferPlan p{};
    need(plan_transfers(q,p)==PlanStatus::ok&&p.count==expected.size(),"KAT_COUNT");
    for(std::size_t i=0;i<expected.size();++i)need(p.ranges[i]==expected[i],"KAT_ROW");
}

int run(){
    exact({1,0,1},{{0,1}});
    exact({4095,4094,-1},{{0,4095}});
    exact({4096,0,1},{{0,4096}});
    exact({4097,4096,1},{{4096,1}});
    exact({135173,0,-1},{{0,65536},{65536,65536},{131072,4101}});
    exact({135173,65535,2},{{61440,8192}});
    exact({135173,131073,-1},{{131072,4101}});
    exact({65537,0,-1},{{0,65536},{65536,1}});
    for(const I n:std::array<I,2>{16777215,16777216}){
        TransferPlan p{};
        need(plan_transfers({n,0,-1},p)==PlanStatus::ok&&p.count==256,"MAX_COUNT");
        for(std::size_t i=0;i<max_transfer_count;++i){
            const auto offset=static_cast<std::uint32_t>(i*65536u);
            const auto length=i==max_transfer_count-1?static_cast<std::uint32_t>(n)-offset:65536u;
            need(p.ranges[i]==TransferRange{offset,length},"MAX_RANGE");
        }
    }

    constexpr I hi=(std::numeric_limits<I>::max)();
    constexpr I lo=(std::numeric_limits<I>::min)();
    constexpr std::array<I,15> extents{lo,-1,0,1,4095,4096,4097,65535,65536,65537,135173,16777215,16777216,16777217,hi};
    unsigned accepted=0,refused=0;
    std::uint64_t ranges=0;
    for(const I n:extents){
        const I safe=n>=1&&n<=16777216?n:0;
        const std::array<I,14> offsets{lo,-1,0,1,4095,4096,4097,65535,65536,65537,
            safe? safe-1:0,safe,safe+1,hi};
        for(const I offset:offsets){
            const I tail=safe>0&&offset>=0&&offset<safe?safe-offset:0;
            const std::array<I,15> lengths{lo,-2,-1,0,1,2,4095,4096,4097,65535,65536,65537,
                tail,tail+1,hi};
            for(const I length:lengths)check({n,offset,length},accepted,refused,ranges);
        }
    }

    const Request q{135173,0,-1};
    TransferPlan p{};
    need(plan_transfers(q,p)==PlanStatus::ok,"MUTATION_SETUP");
    for(unsigned i=0;i<9;++i){
        auto bad=p;
        switch(i){
            case 0:++bad.logical_extent;break;
            case 1:++bad.required_offset;break;
            case 2:--bad.required_length;break;
            case 3:bad.required_to_eof=false;break;
            case 4:++bad.aligned_offset;break;
            case 5:--bad.aligned_length;break;
            case 6:--bad.count;break;
            case 7:++bad.ranges[0].length;break;
            case 8:bad.ranges[max_transfer_count-1]={0,1};break;
            default:throw Failure{"MUTATION_RANGE"};
        }
        need(!validate_plan(q,bad),"MUTATION_ACCEPTED");
    }
    constexpr std::array<std::array<I,3>,15> invalid{{
        {0,0,1},{16777217,0,4096},{hi,0,4096},{lo,0,4096},{135173,hi,4096},
        {135173,-1,4096},{135173,135173,1},
        {135173,1,4096},{135173,0,0},{135173,0,-1},{135173,0,65537},
        {135173,0,4095},{135173,131072,4100},{135173,131072,4102},{135173,0,hi},
    }};
    for(const auto& row:invalid)need(!valid_transfer(row[0],row[1],row[2]),"TRANSFER_ACCEPTED");
    need(valid_transfer(135173,131072,4101)&&valid_transfer(135173,61440,8192)&&
         valid_transfer(1,0,1)&&valid_transfer(16777216,16711680,65536),"TRANSFER_VALID");
    need(accepted==440u&&refused==2710u&&ranges==8671ull,"SWEEP_COUNTS");
    std::printf("FLITZ_CLEAN_CFAPI_RANGE_PLAN_R1 PASS kats=10 sweep=%u accepted=%u refused=%u ranges=%llu mutations=9 transfer_refused=15 transfer_valid=4 max_ranges=256 native=0 callback=0 durability=0\n",
        accepted+refused,accepted,refused,static_cast<unsigned long long>(ranges));
    return 0;
}
} // namespace

int main(){
    try{return run();}
    catch(const Failure& failure){std::printf("FLITZ_CLEAN_CFAPI_RANGE_PLAN_R1 HOLD phase=%s\n",failure.phase);return 1;}
    catch(...){std::puts("FLITZ_CLEAN_CFAPI_RANGE_PLAN_R1 HOLD phase=UNEXPECTED");return 1;}
}
