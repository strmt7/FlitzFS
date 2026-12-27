// Original portable authored persistent external authority fixture. No native IO,
// authentication, user data, current write permission or physical durability.
#include "../src/clean_persistent_vault_authority.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace cg=flitzfs::clean_generation;
namespace pv=cg::persistent;
namespace rc=cg::recovery;
void check(bool good){if(!good)throw std::runtime_error("persistent vault fixture");}
unsigned nibble(char c){
    check((c>='0'&&c<='9')||(c>='a'&&c<='f'));
    return static_cast<unsigned>(c<='9'?c-'0':c-'a'+10);
}
cg::Bytes unhex(std::string_view text){
    check(text.size()%2==0);cg::Bytes out(text.size()/2);
    for(std::size_t i=0;i<out.size();++i)
        out[i]=static_cast<cg::Byte>(nibble(text[i*2])*16U+nibble(text[i*2+1]));
    return out;
}
cg::Digest digest(std::string_view text){
    const auto body=unhex(text);check(body.size()==32);
    cg::Digest out{};std::copy(body.begin(),body.end(),out.begin());return out;
}
std::string name(char prefix,std::uint64_t number,std::string_view suffix){
    constexpr std::string_view hex="0123456789abcdef";
    std::string out(17,'0');out[0]=prefix;
    for(std::size_t i=0;i<16;++i){
        const auto shift=static_cast<unsigned>((15-i)*4);
        out[i+1]=hex[static_cast<std::size_t>((number>>shift)&15U)];
    }
    out+=suffix;return out;
}
pv::Identity id(std::uint64_t volume,std::uint64_t number){
    pv::Identity out{volume,{}};
    for(std::size_t i=0;i<8;++i)
        out.key[15-i]=static_cast<cg::Byte>((number>>static_cast<unsigned>(i*8))&255U);
    return out;
}
constexpr std::uint64_t vault_volume=0x1020304050607080ULL,index_volume=0x8877665544332211ULL;
const auto vault=id(vault_volume,1),index=id(index_volume,2);
constexpr pv::Correlation correlation{0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,
                                      0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff};
rc::Witness authored_witness(cg::View body){
    // These are synthetic constructor facts solely for deterministic wire KATs.
    return {body.size(),cg::sha256(body),true,true,true,true,true,true};
}
struct Owned {
    cg::Bytes raw{};
    cg::Generation generation{};
    rc::Commit commit{};
    pv::Record record{};
    pv::RecordBytes authority{};
    cg::Digest authority_sha{};
    std::array<std::string,4> names{};
};
struct Kat {std::string_view manifest,payload,commit,authority,authority_sha;};
constexpr std::array<Kat,3> kats{{
    {"464c545a43473031010000008000000001000000000000000000000000000000000000006000000000000000000000000000000000000000000000000000000000000000000000000000000000000000e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b85500000000000000000000000000000000","","464c545a4748303101000000c0000000010000000000000000000000000000008000000000000000a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b85500000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000",
     "464c545a5641303101000000b0010000010000000000000000000000000000008000000000000000e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b85560092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000008070605040302010000000000000000000000000000000011122334455667788000000000000000000000000000000021122334455667788000000000000000000000000000000658070605040302010000000000000000000000000000000cb8070605040302010000000000000000000000000000000cc8070605040302010000000000000000000000000000000cd00112233445566778899aabbccddeeff0000000000000000","3177069a5232bf4fb7896ea9207114dee7e88861d794d74df84e0260d3c165da"},
    {"464c545a4347303101000000800000000200000000000000010000000000000001000000600000000100000000000000a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6df7e70e5021544f4834bbee64a9e3789febc4be81470df629cad6ddb03320a5c000000000000000000000000000000000000000000000000010000000000000000000000000000000100000000000000df7e70e5021544f4834bbee64a9e3789febc4be81470df629cad6ddb03320a5cdf7e70e5021544f4834bbee64a9e3789febc4be81470df629cad6ddb03320a5c","42","464c545a4748303101000000c000000002000000000000000100000000000000e0000000010000009d722e10f59c8e603d8c0b6d42820f631992fb312d2c43b760ce9d5aed067ae7df7e70e5021544f4834bbee64a9e3789febc4be81470df629cad6ddb03320a5c60092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681dea973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6000000000000000000000000000000000000000000000000",
     "464c545a5641303101000000b001000002000000000000000100000000000000e000000001000000df7e70e5021544f4834bbee64a9e3789febc4be81470df629cad6ddb03320a5c9d722e10f59c8e603d8c0b6d42820f631992fb312d2c43b760ce9d5aed067ae7df7e70e5021544f4834bbee64a9e3789febc4be81470df629cad6ddb03320a5c83004171b28245766d8d55d2768cc0099c95ca3d698127c48f17dc386d149239a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b660092dd30b29f03398cc1d6239b34cb4f8ef3912a7d3acefa74704c4872681de3177069a5232bf4fb7896ea9207114dee7e88861d794d74df84e0260d3c165da8070605040302010000000000000000000000000000000011122334455667788000000000000000000000000000000021122334455667788000000000000000000000000000000668070605040302010000000000000000000000000000000ce8070605040302010000000000000000000000000000000cf8070605040302010000000000000000000000000000000d000112233445566778899aabbccddeeff0000000000000000","64dc9ce410a944f4943d44eb6fa1df65709f79d8c31f6e893487f48166b05af9"},
    {"464c545a43473031010000008000000003000000000000000110000000000000010000006000000020000000000000009d722e10f59c8e603d8c0b6d42820f631992fb312d2c43b760ce9d5aed067ae74e10cc69c03653292d67a9cb32163c52e1bbeaf1877056c7d7c9226f283bb5a2000000000000000000000000000000000000000000000000011000000100000000000000000000002000000000000000b587fa297299ce9c602e58292b51379402bf7b1074f6b18679c2fb871c917ca84e10cc69c03653292d67a9cb32163c52e1bbeaf1877056c7d7c9226f283bb5a2","46434746524d3031011000000200080000100000010000000100000001000000","464c545a4748303101000000c000000003000000000000000110000000000000e00000002000000098f008e168438e50b47fa6da10c3ccf69106b410ffb64e8138bf701ae54c797d4e10cc69c03653292d67a9cb32163c52e1bbeaf1877056c7d7c9226f283bb5a283004171b28245766d8d55d2768cc0099c95ca3d698127c48f17dc386d1492399d722e10f59c8e603d8c0b6d42820f631992fb312d2c43b760ce9d5aed067ae7000000000000000000000000000000000000000000000000",
     "464c545a5641303101000000b001000003000000000000000110000000000000e000000020000000b587fa297299ce9c602e58292b51379402bf7b1074f6b18679c2fb871c917ca898f008e168438e50b47fa6da10c3ccf69106b410ffb64e8138bf701ae54c797d4e10cc69c03653292d67a9cb32163c52e1bbeaf1877056c7d7c9226f283bb5a2f7dba7c632df1574a16633e5880560a5e0c26609398e74c3d4203c05b354c72d9d722e10f59c8e603d8c0b6d42820f631992fb312d2c43b760ce9d5aed067ae783004171b28245766d8d55d2768cc0099c95ca3d698127c48f17dc386d14923964dc9ce410a944f4943d44eb6fa1df65709f79d8c31f6e893487f48166b05af98070605040302010000000000000000000000000000000011122334455667788000000000000000000000000000000021122334455667788000000000000000000000000000000678070605040302010000000000000000000000000000000d18070605040302010000000000000000000000000000000d28070605040302010000000000000000000000000000000d300112233445566778899aabbccddeeff0000000000000000","fec22b9430d73d8e21c9e0c4dd78cb8bf1d8d541a4b2faab74d47b05328f2a3b"}
}};
struct Fixture {
    std::array<Owned,pv::max_generations> rows{};
    std::array<std::array<std::string,2>,pv::max_generations> orphan_names{};
    std::size_t count{};
    explicit Fixture(std::size_t n):count(n){
        check(n>=1&&n<=rows.size());cg::Digest prev_manifest{},prev_commit{},prev_authority{};
        for(std::size_t i=0;i<n;++i){
            auto& x=rows[i];const auto number=static_cast<std::uint64_t>(i)+1;
            if(i==1)x.raw={0x42};
            if(i==2)x.raw.resize(4097,0);
            x.generation=cg::build_generation(cg::View(x.raw),number,prev_manifest);
            x.commit=rc::issue(x.generation,number,prev_commit,prev_manifest,
                authored_witness(cg::View(x.generation.manifest)),authored_witness(cg::View(x.generation.payload)));
            x.record={number,x.raw.size(),x.generation.manifest.size(),x.generation.payload.size(),
                cg::sha256(cg::View(x.raw)),x.generation.manifest_sha,cg::sha256(cg::View(x.generation.payload)),
                x.commit.sha,prev_manifest,prev_commit,prev_authority,vault,index,id(index_volume,100+number),
                id(vault_volume,200+number*3),id(vault_volume,201+number*3),id(vault_volume,202+number*3),correlation};
            x.authority=pv::encode_record(x.record);
            x.authority_sha=cg::sha256(cg::View(x.authority));
            check(pv::decode_record(cg::View(x.authority))==x.record);
            x.names={name('a',number,".auth"),name('g',number,".payload"),
                     name('g',number,".manifest"),name('g',number,".commit")};
            orphan_names[i]={name('g',number+1,".payload"),name('g',number+1,".manifest")};
            if(i<kats.size()){
                const auto& k=kats[i];
                check(x.generation.manifest==unhex(k.manifest)&&x.generation.payload==unhex(k.payload)&&
                      std::ranges::equal(x.commit.body,unhex(k.commit))&&
                      std::ranges::equal(x.authority,unhex(k.authority))&&x.authority_sha==digest(k.authority_sha));
            }
            prev_manifest=x.record.manifest_sha;prev_commit=x.record.commit_sha;prev_authority=x.authority_sha;
        }
    }
    pv::External external(std::size_t selected,std::size_t tail,pv::Mode mode)const{
        check(selected>=1&&selected<=tail&&tail<=count);
        return {mode,mode==pv::Mode::retained_current?pv::Provenance::independently_retained:
            pv::Provenance::explicitly_reviewed,vault,index,correlation,selected,tail,
            rows[selected-1].authority_sha,rows[tail-1].authority_sha};
    }
};
pv::File file(std::string_view name0,const pv::Identity& id0,std::size_t extent,
              std::optional<cg::View> body={}){
    return {name0,id0,extent,true,true,true,true,true,true,true,true,body.has_value(),body};
}
struct Observation {
    pv::Scope scope{};
    std::vector<pv::ObservedGeneration> history{};
    std::vector<pv::File> orphans{};
};
Observation observed(const Fixture& f,std::size_t selected,std::size_t tail,std::size_t orphans){
    check(tail>=1&&tail<=f.count&&selected>=1&&selected<=tail&&orphans<=2);
    Observation o;
    o.scope.vault=vault;o.scope.index=index;o.scope.index_roles=tail;o.scope.data_roles=3*tail+orphans;
    o.scope.vault_depth=2;o.scope.index_depth=3;
    o.scope.private_scope=o.scope.ordinary_local_ntfs=o.scope.known_root_chains=o.scope.root_disjoint=true;
    o.scope.outside_projection_and_package=o.scope.roots_user_selected=o.scope.own_acl=true;
    o.scope.exact_rosters=o.scope.repeated_rosters=o.scope.all_guards_held_through_join=true;
    o.scope.all_known_close=o.scope.final_named_repeat=true;
    o.scope.next_authority_absent=o.scope.next_commit_absent=true;
    o.scope.next_payload_absent=orphans==0;o.scope.next_manifest_absent=orphans<2;
    for(std::size_t i=0;i<tail;++i){
        const auto& x=f.rows[i];const bool chosen=i+1==selected;
        auto body=[&](cg::View v)->std::optional<cg::View>{if(chosen)return v;return {};};
        o.history.push_back({file(x.names[0],x.record.authority,pv::record_bytes,cg::View(x.authority)),
            {file(x.names[1],x.record.payload,x.record.payload_extent,body(cg::View(x.generation.payload))),
             file(x.names[2],x.record.manifest,x.record.manifest_extent,body(cg::View(x.generation.manifest))),
             file(x.names[3],x.record.commit,rc::commit_bytes,body(cg::View(x.commit.body)))}});
    }
    for(std::size_t i=0;i<orphans;++i)
        o.orphans.push_back(file(f.orphan_names[tail-1][i],id(vault_volume,500+i),7));
    return o;
}
pv::Selection recover(const pv::External& e,const Observation& o){
    return pv::reopen(e,o.scope,o.history,o.orphans);
}
void refused(const pv::External& e,const Observation& o){
    auto r=recover(e,o);check(r.receipt().decision==pv::Decision::hold&&
        r.receipt().reason!=pv::Reason::none&&!r.has_reader()&&r.receipt().no_delete);
}
template<class F> void invalid(F invoke){
    bool rejected=false;try{invoke();}catch(const std::invalid_argument&){rejected=true;}check(rejected);
}
std::size_t positive_controls(const Fixture& f){
    std::size_t count=0;
    for(std::size_t tail=1;tail<=3;++tail){
        {
            auto result=recover(f.external(tail,tail,pv::Mode::retained_current),observed(f,tail,tail,0));
            check(result.receipt().decision==pv::Decision::current_selected&&result.has_reader()&&
                result.receipt().indexed==tail&&result.receipt().metadata_only_data==3*(tail-1)&&
                result.receipt().selected_data==3&&result.receipt().orphan_roles==0);
            auto copy=std::move(result);
            check(!result.has_reader()&&result.receipt().decision==pv::Decision::hold);
            auto reader=std::move(copy).take_current_reader();
            check(!copy.has_reader()&&reader.generation()==tail&&reader.read(0,reader.size())==f.rows[tail-1].raw);
            invalid([&]{static_cast<void>(std::move(copy).take_current_reader());});
            ++count;
        }
        for(std::size_t chosen=1;chosen<=tail;++chosen){
            for(std::size_t orphan=0;orphan<=2;++orphan){
                const auto external=f.external(chosen,tail,pv::Mode::explicit_read_only);
                auto result=recover(external,observed(f,chosen,tail,orphan));
                const auto& receipt=result.receipt();
                check(receipt.decision==pv::Decision::recovery_read_only&&receipt.selected==chosen&&receipt.tail==tail&&
                    receipt.selected_authority_sha==external.selected_authority_sha&&
                    receipt.tail_authority_sha==external.tail_authority_sha&&receipt.indexed==tail&&
                    receipt.metadata_only_data==3*(tail-1)&&receipt.selected_data==3&&
                    receipt.orphan_roles==orphan&&result.has_reader());
                invalid([&]{static_cast<void>(std::move(result).take_current_reader());});
                check(result.read(0,f.rows[chosen-1].raw.size())==f.rows[chosen-1].raw);
                ++count;
            }
        }
    }
    check(count==21);return count;
}
std::size_t selection_refusals(const Fixture& f){
    std::size_t count=0;
    auto run=[&](auto mutation,bool recovery=false,std::size_t orphan=0){
        auto e=f.external(recovery?2U:3U,3,recovery?pv::Mode::explicit_read_only:pv::Mode::retained_current);
        auto o=observed(f,recovery?2U:3U,3,orphan);mutation(e,o);refused(e,o);++count;
    };
    run([](auto& e,auto&){e.mode=pv::Mode::none;});
    run([](auto& e,auto&){e.provenance=pv::Provenance::explicitly_reviewed;});
    run([](auto& e,auto&){e.selected=2;});
    run([](auto& e,auto&){e.selected_authority_sha[0]^=1;});
    run([](auto& e,auto&){e.tail_authority_sha[0]^=1;});
    run([](auto& e,auto&){e.dataset[0]^=1;});
    run([](auto& e,auto&){e.index.key[0]^=1;});
    run([](auto&,auto& o){o.scope.private_scope=false;});
    run([](auto&,auto& o){o.scope.root_disjoint=false;});
    run([](auto&,auto& o){o.scope.all_known_close=false;});
    run([](auto&,auto& o){o.scope.next_commit_absent=false;});
    run([](auto&,auto& o){o.history.erase(o.history.begin()+1);});
    run([](auto&,auto& o){std::swap(o.history[0],o.history[1]);});
    run([](auto&,auto& o){o.history.push_back(o.history.back());});
    run([](auto&,auto& o){o.history[1].authority.identity.key[0]^=1;});
    run([](auto&,auto& o){o.history[1].authority.known_close=false;});
    run([](auto&,auto& o){o.history[1].authority.name="a0000000000000003.auth";});
    run([](auto&,auto& o){--o.scope.data_roles;});
    run([](auto&,auto& o){o.history[1].data[0].identity=o.history[0].data[0].identity;});
    run([](auto&,auto& o){o.history[1].data[1].repeated_mark=false;});
    run([](auto&,auto& o){++o.history[1].data[2].extent;});
    const auto altered=cg::Bytes(32,0);
    run([&](auto&,auto& o){o.history[2].data[0].body=cg::View(altered);});
    run([](auto&,auto&){},false,1);
    run([](auto&,auto& o){o.scope.exact_rosters=false;});
    run([](auto&,auto& o){o.scope.next_commit_absent=false;},true,2);
    run([](auto&,auto& o){o.history.pop_back();});
    run([](auto&,auto& o){o.orphans[1].name="g0000000000000004.commit";},true,2);
    run([](auto&,auto& o){o.orphans[0].identity=o.history[0].data[0].identity;},true,1);
    run([](auto&,auto& o){o.orphans[0].known_close=false;},true,1);
    check(count==29);
    // Source design-specific controls: never read unselected encoded bodies,
    // never infer authentication/selection from metadata, no unknown closure.
    run([&](auto&,auto& o){o.history[0].data[0].body=cg::View(f.rows[0].generation.payload);});
    run([](auto&,auto& o){o.history[0].data[0].repeated_body=true;});
    run([](auto&,auto& o){o.history[2].data[0].repeated_body=false;});
    run([](auto&,auto& o){o.history[0].authority.no_alternate_streams=false;});
    run([](auto&,auto& o){o.history[0].data[0].read_share_only=false;});
    run([](auto&,auto& o){o.scope.roots_user_selected=false;});
    run([](auto&,auto& o){o.scope.outside_projection_and_package=false;});
    run([](auto&,auto& o){o.scope.vault_depth=17;});
    run([](auto&,auto& o){o.scope.all_guards_held_through_join=false;});
    run([](auto&,auto& o){o.scope.final_named_repeat=false;});
    run([](auto&,auto& o){o.orphans[0].extent=cg::max_logical+1;},true,1);
    run([](auto&,auto& o){o.orphans[1].extent=cg::max_manifest+1;},true,2);
    run([&](auto&,auto& o){o.orphans[0].body=cg::View(f.rows[0].generation.payload);},true,1);
    run([](auto& e,auto&){e.provenance=pv::Provenance::independently_retained;},true,0);
    check(count==43);
    // Re-pin synthetic structurally valid but conflicting candidate bodies so
    // these controls reach the chain, global identity and actual Reader gates,
    // rather than only refusing stale outer hashes.
    auto repin=[&](pv::Record changed,auto mutate){
        auto e=f.external(3,3,pv::Mode::retained_current);
        auto o=observed(f,3,3,0);
        const auto body=pv::encode_record(changed);
        e.selected_authority_sha=e.tail_authority_sha=cg::sha256(cg::View(body));
        o.history[2].authority.body=cg::View(body);
        mutate(o);refused(e,o);++count;
    };
    {
        auto changed=f.rows[2].record;changed.previous_manifest[0]^=1;
        repin(changed,[](auto&){});
    }
    {
        auto changed=f.rows[2].record;changed.payload=f.rows[0].record.payload;
        repin(changed,[&](auto& o){o.history[2].data[0].identity=changed.payload;});
    }
    {
        auto changed=f.rows[2].record;changed.logical_sha[0]^=1;
        repin(changed,[](auto&){});
    }
    {
        auto changed=f.rows[2].record;changed.previous_authority[0]^=1;
        repin(changed,[](auto&){});
    }
    check(count==47);return count;
}
constexpr std::array<std::string_view,25> refusal_hashes{
    "a6512cc378aad4386f4e34744def3c62f03458948515f9568040ab65708277d4",
    "21c4de771c326a4e0c3d946b631c43e01dbef77c5363b2c13e0154c625f38f3c",
    "6b029c7a5cfa694ce22280f6359a390dd9b6e575bbbca6a1975a88eeae637a04",
    "2d07e38c6bbe1214afd5819129bd3b5a11621860b63db6cacacb032000b7d096",
    "3cdc6a3e2486402713cf721ce52a5da9f289c97ba558c83a405ca4b130133951",
    "4a1c22af9291e85776eeb5b2879c15d966a143f314edd54192aa69fe3cd3fe18",
    "2356e83f10b16e4c0e39eae24cd178260bb8045495561255db82ac3cb4812c3d",
    "8cf50d7ac6688c8da796ee4a8da217e461c63e5128ee96ea96b5a1cae891180a",
    "8ee44d9ca7cfc09983f626456d8965873785b9a4088b1e10db25d1c270a5f9f5",
    "8850068592a45a91c1214b5689622affd8817bd4e96b37ef9876bb10ab1b2fd7",
    "56d6a98b74274c2cea33cf154c692f42365d123dff051f8543d10d829d98ebd1",
    "d87fc0500dff68d91367fbbd7077276eb126d8c06db277aff5867ec135f8f839",
    "6affdc0c711b99517aa33ff6c3e6c55b319043bd9e953d0f01dbeb15615afaf8",
    "ae1dc5526f3bdd8f7d8cc7700a040e4eefc035b7e46fad3f7307e5e5bdf2a4b5",
    "9558d3b99fa183a7bb86d8965b0c7c7e1f7919e76ee9f637e0f397713aeb3b7d",
    "c7fb1a2fbd44364392fb07c535dbd473c8de627410eb0ebd71dbbbcae65a8db9",
    "d8ec86f13956d3fac09614be51298a435ae41776da05925a5cef9a310e8d2c7b",
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    "e08e7fd3ee3f0b67581f795a5aa5b0e7dccc767e2d2657866a107dbb75cbb2e3",
    "39352b992163e9549a10f06b01bf2abb520b212714639bd57159b1375fba3ddc",
    "eafe5f3fe225a46dd73b713ed80c54068e9ff3edaa0fab0514009b19a933d787",
    "661d5a1ddbe032610da4b1e4b5c33cc5079171ef5551f62d7a2cab465a3fec7b",
    "7ee9c0f1cb26f51043bc6f6898e6ee10db68b1c704232c240070610bb65f31cf",
    "ff6c64d4094b54ac1519840d7b96dbebf35653dd5f2482fdde449061b88cff21",
    "92f6be4049045cf6e214b6c5da11123876be76cac8a953a47452990d94d90a14"
};
std::size_t record_refusals(const Fixture& f){
    std::size_t count=0;
    auto run=[&](auto mutation){
        auto body=f.rows[2].authority;cg::Mut bytes(body);mutation(bytes);
        check(cg::sha256(cg::View(body))==digest(refusal_hashes[count]));
        invalid([&]{static_cast<void>(pv::decode_record(cg::View(body)));});++count;
    };
    auto clear=[](cg::Mut b,std::size_t p,std::size_t n){std::ranges::fill(b.subspan(p,n),cg::Byte{0});};
    run([](cg::Mut b){b[0]^=1;});
    run([](cg::Mut b){b[8]^=0x40;});
    run([](cg::Mut b){b[12]^=1;});
    run([&](cg::Mut b){clear(b,16,8);});
    run([](cg::Mut b){cg::put(b,16,8,65);});
    run([](cg::Mut b){cg::put(b,24,8,16777217);});
    run([](cg::Mut b){cg::put(b,32,4,225);});
    run([](cg::Mut b){cg::put(b,36,4,4098);});
    run([&](cg::Mut b){clear(b,40,32);});
    run([&](cg::Mut b){clear(b,136,32);});
    run([&](cg::Mut b){clear(b,232,32);});
    run([&](cg::Mut b){clear(b,264,8);});
    run([](cg::Mut b){cg::put(b,312,8,1);});
    run([&](cg::Mut b){clear(b,344,16);});
    run([](cg::Mut b){std::ranges::copy(b.subspan(336,24),b.subspan(360,24).begin());});
    run([&](cg::Mut b){clear(b,408,16);});
    run([](cg::Mut b){b[431]^=1;});
    constexpr std::array<std::size_t,8> extents{0,7,15,39,263,407,431,433};
    for(auto extent:extents){
        cg::Bytes body(extent,0);const auto n=std::min(body.size(),f.rows[2].authority.size());
        std::ranges::copy(cg::View(f.rows[2].authority).first(n),body.begin());
        check(cg::sha256(cg::View(body))==digest(refusal_hashes[count]));
        invalid([&]{static_cast<void>(pv::decode_record(cg::View(body)));});++count;
    }
    check(count==25);return count;
}
void max_controls(){
    Fixture all(pv::max_generations);
    auto e=all.external(64,64,pv::Mode::retained_current);
    auto o=observed(all,64,64,0);
    auto result=recover(e,o);
    check(result.has_reader()&&result.receipt().indexed==64&&result.receipt().metadata_only_data==189&&
        result.receipt().selected_data==3&&result.read(0,0).empty());
    auto old=all.external(1,64,pv::Mode::explicit_read_only);
    auto old_obs=observed(all,1,64,0);
    auto early=recover(old,old_obs);
    check(early.has_reader()&&early.receipt().decision==pv::Decision::recovery_read_only&&early.read(0,0).empty());
    old_obs.history.push_back(old_obs.history.back());refused(old,old_obs);
    auto prefix=observed(all,1,63,2);
    auto before=all.external(1,63,pv::Mode::explicit_read_only);
    auto orphan=recover(before,prefix);
    check(orphan.has_reader()&&orphan.receipt().orphan_roles==2);
    auto impossible=observed(all,1,64,1);refused(old,impossible);
    check(pv::max_index_bytes==27648&&pv::max_data_roles==194&&pv::max_file_guards==258);
}
} // namespace
int main(){
    try{
        const Fixture f(3);
        const auto positive=positive_controls(f),refused_count=selection_refusals(f),records=record_refusals(f);
        max_controls();
        std::printf("FLITZ_CLEAN_PERSISTENT_VAULT_R1 PASS record_bytes=432 kat=3 selections=%zu "
            "selection_refused=%zu record_refused=%zu metadata_only=YES max_generations=64 "
            "max_index_bytes=27648 max_data_roles=194 max_file_guards=258 max_controls=5 "
            "no_delete=1 no_write=1 no_authentication=1 native=0 restart=0 physical=0 owner_data=0\n",
            positive,refused_count,records);return 0;
    }catch(const std::exception&){std::fputs("FLITZ_CLEAN_PERSISTENT_VAULT_R1 HOLD\n",stderr);return 2;}
}
