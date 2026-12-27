// Original two-generation append-only recovery controls; synthetic evidence only.
#include "clean_generation_recovery.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string_view>

namespace cg=flitzfs::clean_generation;
namespace rc=flitzfs::clean_generation::recovery;
using cg::Byte;
using cg::Bytes;
using cg::Digest;
using cg::Generation;
using cg::Mut;
using cg::View;
using rc::Commit;
using rc::Decision;
using rc::Slot;
using rc::Visibility;
using rc::Witness;
static std::size_t refuses=0;
static std::size_t holds=0;
static void check(bool accepted){if(!accepted)throw std::runtime_error("clean recovery fixture");}
template<class F>static void reject(F&& operation){
    try{operation();}catch(const std::invalid_argument&){++refuses;return;}
    throw std::runtime_error("malformed commit accepted");
}
static unsigned nibble(char c){
    if(c>='0'&&c<='9')return static_cast<unsigned>(c-'0');
    if(c>='a'&&c<='f')return 10U+static_cast<unsigned>(c-'a');
    throw std::runtime_error("fixture hex");
}
static Bytes fromhex(std::string_view value){
    check(value.size()%2==0);
    Bytes result(value.size()/2);
    for(std::size_t i=0;i<result.size();++i)
        result[i]=static_cast<Byte>(16U*nibble(value[i*2])+nibble(value[i*2+1]));
    return result;
}
static Digest digesthex(std::string_view value){
    const auto bytes=fromhex(value);
    check(bytes.size()==32);
    Digest result{};
    std::copy(bytes.begin(),bytes.end(),result.begin());
    return result;
}
static Bytes body0(){
    Bytes body(2*cg::chunk_bytes+4101,0);
    for(std::size_t i=0;i<cg::chunk_bytes;++i)body[i]=static_cast<Byte>(1+i%7);
    std::uint32_t x=0x9e3779b9U;
    for(std::size_t i=cg::chunk_bytes;i<2*cg::chunk_bytes;++i){
        x^=x<<13;x^=x>>17;x^=x<<5;body[i]=static_cast<Byte>(x&255U);
    }
    const std::array<Byte,5> tail{9,0,9,0,0};
    std::copy(tail.begin(),tail.end(),Mut(body).last(5).begin());
    return body;
}
// Each Boolean is a synthetic external evidence premise, never an OS claim.
static Witness witness(View body){
    return {body.size(),cg::sha256(body),true,true,true,true,true,true};
}
static Slot full_slot(const Generation& gen,const Commit& commit){
    const View m(gen.manifest),p(gen.payload),c(commit.body);
    return {Visibility::present,m,p,c,witness(m),witness(p),witness(c)};
}
static void expect(const Slot& old,const Slot& next,const Digest& d0,const Digest& d1,
                   Decision decision,bool prior){
    const auto got=rc::recover_pair(old,next,d0,d1);
    check(got.decision==decision && got.prior_readable==prior && got.no_delete);
    if(decision==Decision::hold){
        check(got.current==0 && got.current_commit==Digest{});++holds;
    }else if(decision==Decision::prior){
        check(got.current==1 && got.current_commit==d0);
    }else check(got.current==2 && got.current_commit==d1);
}
static void issue_negatives(const Generation& gen,const Digest& prior_commit,const Digest& prior_manifest){
    const auto good_m=witness(View(gen.manifest)),good_p=witness(View(gen.payload));
    for(std::size_t which=0;which<2;++which){
        for(std::size_t change=0;change<8;++change){
            auto m=good_m,p=good_p;
            auto& target=which==0?m:p;
            switch(change){
            case 0:++target.extent;break;
            case 1:target.sha[0]^=1U;break;
            case 2:target.private_scope=false;break;
            case 3:target.same_file=false;break;
            case 4:target.writer_flush_reported=false;break;
            case 5:target.writer_close_known=false;break;
            case 6:target.cold_repeat_exact=false;break;
            case 7:target.cold_close_known=false;break;
            default:throw std::runtime_error("fixture selector");
            }
            reject([&]{static_cast<void>(rc::issue(gen,2,prior_commit,prior_manifest,m,p));});
        }
    }
    reject([&]{static_cast<void>(rc::issue(gen,2,Digest{},prior_manifest,good_m,good_p));});
    reject([&]{static_cast<void>(rc::issue(gen,2,prior_commit,Digest{},good_m,good_p));});
    reject([&]{static_cast<void>(rc::issue(gen,1,prior_commit,prior_manifest,good_m,good_p));});
}
static void decode_negatives(const Commit& good){
    const std::array<std::array<std::uint64_t,3>,10> changes{{
        {0,1,0},{8,4,2},{12,4,191},{16,8,0},{24,8,cg::max_logical+1},
        {32,4,415},{36,4,135174},{104,1,1},{136,1,1},{168,1,1}
    }};
    for(const auto& row:changes){
        auto bad=good.body;
        cg::put(Mut(bad),static_cast<std::size_t>(row[0]),static_cast<std::size_t>(row[1]),row[2]);
        const auto expected=cg::sha256(View(bad));
        reject([&]{static_cast<void>(rc::decode(View(bad),expected));});
    }
    auto wrong=good.sha;wrong[0]^=1U;
    reject([&]{static_cast<void>(rc::decode(View(good.body),wrong));});
    reject([&]{static_cast<void>(rc::decode(View(good.body).first(rc::commit_bytes-1),good.sha));});
    Bytes extra(good.body.begin(),good.body.end());extra.push_back(0);
    reject([&]{static_cast<void>(rc::decode(View(extra),cg::sha256(View(extra))));});
}
static void cuts(const Generation& next,const Commit& candidate,const Slot& old,const Digest& d0){
    Slot staging;staging.visibility=Visibility::known_absent;
    expect(old,staging,d0,candidate.sha,Decision::prior,true); // no new body
    staging.payload=View(next.payload).first(17);
    expect(old,staging,d0,candidate.sha,Decision::prior,true); // orphan partial payload
    staging.payload=View(next.payload);staging.payload_witness=witness(*staging.payload);
    expect(old,staging,d0,candidate.sha,Decision::prior,true);
    staging.manifest=View(next.manifest).first(17);
    expect(old,staging,d0,candidate.sha,Decision::prior,true); // orphan partial manifest
    staging.manifest=View(next.manifest);staging.manifest_witness=witness(*staging.manifest);
    expect(old,staging,d0,candidate.sha,Decision::prior,true); // both durable, no commit
    staging.visibility=Visibility::unknown;
    expect(old,staging,d0,candidate.sha,Decision::hold,true); // uncertain commit visibility
    staging.visibility=Visibility::present;staging.commit=View(candidate.body).first(17);
    expect(old,staging,d0,candidate.sha,Decision::hold,true); // visible incomplete commit
    staging.commit=View(candidate.body);staging.commit_witness=witness(*staging.commit);
    staging.commit_witness->writer_close_known=false;
    expect(old,staging,d0,candidate.sha,Decision::hold,true); // visible but unknown close
    staging.commit_witness=witness(*staging.commit);
    expect(old,staging,d0,candidate.sha,Decision::next,true); // exact new committed successor
}
static void recovery_negatives(const Generation& g1,const Commit& c1,const Slot& old,const Slot& next,
                               const Digest& d0,const Digest& d1){
    auto bad=old;bad.visibility=Visibility::unknown;
    expect(bad,next,d0,d1,Decision::hold,false);
    auto wrong=d0;wrong[0]^=1U;
    expect(old,next,wrong,d1,Decision::hold,false);
    bad=next;bad.visibility=Visibility::known_absent;
    expect(old,bad,d0,d1,Decision::hold,true); // contradictory visible record
    bad.commit.reset();
    expect(old,bad,d0,d1,Decision::hold,true); // contradictory record witness
    bad.commit_witness.reset();bad.manifest.reset();
    expect(old,bad,d0,d1,Decision::hold,true); // contradictory body witness
    for(std::size_t field=0;field<6;++field){
        bad=next;
        switch(field){
        case 0:bad.manifest.reset();break;
        case 1:bad.payload.reset();break;
        case 2:bad.commit.reset();break;
        case 3:bad.manifest_witness.reset();break;
        case 4:bad.payload_witness.reset();break;
        case 5:bad.commit_witness.reset();break;
        default:throw std::runtime_error("fixture selector");
        }
        expect(old,bad,d0,d1,Decision::hold,true);
    }
    bad=next;bad.payload_witness->same_file=false;
    expect(old,bad,d0,d1,Decision::hold,true);
    auto damage=g1.payload;damage[0]^=1U;
    bad=next;bad.payload=View(damage);
    expect(old,bad,d0,d1,Decision::hold,true);
    bad.payload_witness=witness(View(damage));
    expect(old,bad,d0,d1,Decision::hold,true); // self-consistent body witness, wrong committed digest
    wrong=d1;wrong[0]^=1U;
    expect(old,next,d0,wrong,Decision::hold,true);
    for(const auto offset:std::array<std::size_t,4>{40,72,104,136}){
        auto altered=c1;altered.body[offset]^=1U;
        altered.sha=cg::sha256(View(altered.body));
        bad=next;bad.commit=View(altered.body);bad.commit_witness=witness(*bad.commit);
        expect(old,bad,d0,altered.sha,Decision::hold,true); // external expected but wrong body/chain
    }
}
int main(){
    try{
        const Digest zero{};
        const auto raw0=body0();
        auto raw1=raw0;
        for(std::size_t i=0;i<4096;++i)raw1[8192+i]=static_cast<Byte>((i*13)%251);
        const auto g0=cg::build_generation(View(raw0),1,zero);
        const auto g1=cg::build_generation(View(raw1),2,g0.manifest_sha);
        const auto c0=rc::issue(g0,1,zero,zero,witness(View(g0.manifest)),witness(View(g0.payload)));
        const auto c1=rc::issue(g1,2,c0.sha,g0.manifest_sha,witness(View(g1.manifest)),witness(View(g1.payload)));
        check(c0.sha==digesthex("1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026"));
        check(c1.sha==digesthex("219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239"));
        const auto k0=fromhex("464c545a4748303101000000c000000001000000000000000510020000000000a001000025010100ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000");
        const auto k1=fromhex("464c545a4748303101000000c000000002000000000000000510020000000000a0010000190201005cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c981496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501000000000000000000000000000000000000000000000000");
        check(std::equal(c0.body.begin(),c0.body.end(),k0.begin(),k0.end()) &&
            std::equal(c1.body.begin(),c1.body.end(),k1.begin(),k1.end()));
        const auto old=full_slot(g0,c0),next=full_slot(g1,c1);
        issue_negatives(g1,c0.sha,g0.manifest_sha);
        decode_negatives(c0);
        cuts(g1,c1,old,c0.sha);
        recovery_negatives(g1,c1,old,next,c0.sha,c1.sha);
        // Both independently trusted historical bodies remain cold readable.
        const auto reader0=cg::Reader::open(View(g0.manifest),View(g0.payload),1,g0.manifest_sha,zero);
        const auto reader1=cg::Reader::open(View(g1.manifest),View(g1.payload),2,g1.manifest_sha,g0.manifest_sha);
        check(reader0.read(8192,4096)!=reader1.read(8192,4096));
        check(rc::decode(View(c0.body),c0.sha).logical==raw0.size()&&
              rc::decode(View(c1.body),c1.sha).logical==raw1.size());
        check(refuses==32&&holds==22);
        std::printf("FLITZFS_CLEAN_RECOVERY_R1 PASS commit_kats=2 commit_bytes=192 cuts=9"
            " prior_cuts=5 hold_cuts=3 next_cuts=1 refuses=%zu holds=%zu"
            " no_delete=1 native=0 durability=UNASSESSED authority=EXTERNAL rights=UNASSESSED\n",refuses,holds);
        return 0;
    }catch(const std::exception&){std::fputs("FLITZFS_CLEAN_RECOVERY_R1 HOLD\n",stderr);return 2;}
}
