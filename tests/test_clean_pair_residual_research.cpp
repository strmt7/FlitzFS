// Original fixed synthetic FLTZPG01 mechanism/geometry tests.
// Exact independent precommitted 12 input identities and neutral whole wire
// KATs. No natural corpus, product integration, native I/O or timing claim.
#include "clean_pair_residual_research.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace pg=flitzfs::clean_pair_residual_research;
namespace cg=flitzfs::clean_generation;
using pg::Byte;
using pg::Bytes;
using pg::Digest;
using pg::Mut;
using pg::View;
constexpr auto N=cg::chunk_bytes;
constexpr auto H=cg::manifest_header;
constexpr auto R=cg::entry_bytes;
constexpr Digest previous{};
struct Kat {
    std::string_view name;
    std::size_t logical,count,old_price,new_price,old_payload,new_payload;
    pg::Work work;
    std::string_view raw_sha,old_manifest,old_body,new_manifest,new_body;
};
constexpr std::array<Kat,12> kats{{
    {"empty",0,0,160,160,0,0,
     {0,0,0,0},
     "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855","a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6","e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
     "",""},
    {"single-random",65536,1,65792,65792,65536,65536,
     {1,0,0,0},
     "13bcf20436b20143c5ef5fc766127dd7562268425e69a317d8cb8f723fdf1219","55fa38f8ef8a32919113008429c47ca7ac0318f006f2cb99bab277e2126f3a24","13bcf20436b20143c5ef5fc766127dd7562268425e69a317d8cb8f723fdf1219",
     "",""},
    {"zero-price-tie",131072,2,640,640,288,288,
     {2,1,65536,0},
     "fa43239bcee7b97ca62f007cc68487560a39e19f74f3dde7486db3f98df8e471","dee57091c1be5b2ab1a12cb6d2d2cd61a9a6b7342610e9238f883c6f72b0d19b","7d3c26c766d2d5aba6f0760948338b88b11449fcfd017533d9864dee2b21cea4",
     "",""},
    {"duplicate-two",131072,2,131424,66032,131072,65680,
     {2,1,65536,1},
     "87fa99bf68bc1cda2ff08a8b5797db1646772cc5dd76f963122fb07e3586aa68","9478a5ee71192d8b5682def2b55370339b087fd24d75b57880ef44e0edf50d36","87fa99bf68bc1cda2ff08a8b5797db1646772cc5dd76f963122fb07e3586aa68",
     "e05003ab759eefd65d3480edabbf3c4f401c63479807787249360015ed6b8a22","6f5140630d073b910bd5f052ac71f11165b71cec323254cee0522b68236bb4c0"},
    {"near-two",131072,2,131424,66112,131072,65760,
     {2,1,65536,1},
     "5c8535abdb54f285bbf493a6d672816982e5f5abbb1e5c6ad052066b29d82484","68fce0d419f91a6edefcb5bc5aa5cdab0474168f5762f3b0c76159c6e800a94b","5c8535abdb54f285bbf493a6d672816982e5f5abbb1e5c6ad052066b29d82484",
     "6833b52ad5a9bc4f3d160df5e0d68e96ccece74f0c2170968f02a54296e710cf","5bd87089ed1355ededabd94df7a6c938fd941c9664fb3b2b0bf3bfc6d3c7ba41"},
    {"duplicate-three-tie",196608,3,197056,131664,196608,131216,
     {3,3,196608,3},
     "7cd573dae1176f1e7a775355312b2e2ff3df5e119adc52688ad9f3da57a80f19","e384ae188b8ba5138460939641e07c52a8bb2a973ba9c1466edcab7c15178560","7cd573dae1176f1e7a775355312b2e2ff3df5e119adc52688ad9f3da57a80f19",
     "d10d7d4571610b28a27eeca2adb8eb83f51b2dacf71f253d53e770612b1ee81a","3adfe53e26976247a58d963790fdda3dfa46ef0c1bd8b0d78bd54ea5d061a206"},
    {"eight-different",524288,8,525216,525216,524288,524288,
     {8,28,1835008,0},
     "c1e83d7e5bd58356ff4cc51561d6a1d3524270b5292bd60632dbf27f9b726615","9321157bbf7eaa265fbcc9a6359dbc3f5d407b87d84264e5c1d1dd8cac05e528","c1e83d7e5bd58356ff4cc51561d6a1d3524270b5292bd60632dbf27f9b726615",
     "",""},
    {"eight-duplicates",524288,8,525216,263648,524288,262720,
     {8,28,1835008,28},
     "c8011cdf3974cddbdcba79c16b719a014d6a380eb85f3368087d52c8e36cacb4","1b2454360335ed9e25b93aa044cc571d4826a0708b6e160bb99956a707f7932a","c8011cdf3974cddbdcba79c16b719a014d6a380eb85f3368087d52c8e36cacb4",
     "cc686b3ad364215ab3cc3ca08a36825aa2646f49a99df60e146aa754e5185337","2a321e73cc3c3b92aa2adc2eb8ebbd59e42169e282ec6729a91fa13e3ec8939a"},
    {"physical-permutation",262144,4,262688,132016,262144,131472,
     {4,6,393216,2},
     "b15b8acdd77d98ef9bf9e0433b1cb8a6df5b4f701016e95713a8a9da3faf8504","72a0afb7eebfaceeeaa6f0948e394fbb77cb892cca7fa7977b30d953eb11d3e8","b15b8acdd77d98ef9bf9e0433b1cb8a6df5b4f701016e95713a8a9da3faf8504",
     "52fd22a6fbc8d399ff008514a6045a71b0f5dcf71cdedc7528054b24872680c9","b37a4392508d8a3277b29b5da2b43cea9f6b5aaeb2f87fe0b8ca6aa47287f1c8"},
    {"window-cut",589824,9,590848,590848,589824,589824,
     {9,28,1835008,0},
     "0b61db98de5ec0f2ea13d3eea2e1e92249c71923f8e496522b4c0b3811d58c29","a0a0926c6ff6776a42f1de2cec0b7e211908e2322ad7dc31de141f31288c1ae6","0b61db98de5ec0f2ea13d3eea2e1e92249c71923f8e496522b4c0b3811d58c29",
     "",""},
    {"partial-tail-cross",200709,4,201253,135909,200709,135365,
     {4,3,196608,1},
     "75a3c69016c8436f1c53b8dd1628e35b67569e1ac42a6ad47a6f9388c41e8321","f6bf1feb5e427c6c6f9b53dd492c1b3096de3227ea3bf342d7dd1db6a58f3e5e","75a3c69016c8436f1c53b8dd1628e35b67569e1ac42a6ad47a6f9388c41e8321",
     "cca661745c09c5da0adcfda5d8257d4674b3152dbeb6df00a4192737867c7c1e","cbb7ddc66f54c23603aecff05fa13b59b5f5181381bf5f065ad3f095a1389fdc"},
    {"max-geometry",16777216,256,61600,61600,36864,36864,
     {256,896,58720256,0},
     "080acf35a507ac9849cfcba47dc2ad83e01b75663a516279c8b9d243b719643e","d092d1b48860380aa6db1fc9e5076bb59ccdfb37916cdcfab982ffc4bbc1b2d3","9e4774d93650aea6ee8f7474181d37f3cced77b3c051ef0e7f1bb7023b9169fb",
     "",""}
}};
void need(bool good,const char* why) {
    if(!good) throw std::runtime_error(why);
}
std::string hex(const Digest& d) {
    constexpr std::string_view alphabet="0123456789abcdef";
    std::string s;
    s.reserve(64);
    for(const auto b:d) {
        s.push_back(alphabet[static_cast<std::size_t>(b>>4U)]);
        s.push_back(alphabet[static_cast<std::size_t>(b&15U)]);
    }
    return s;
}
void put32(Bytes& b,std::size_t p,std::uint32_t x) {cg::put(Mut(b),p,4,x);}
void put64(Bytes& b,std::size_t p,std::uint64_t x) {cg::put(Mut(b),p,8,x);}
void fill(Bytes& output,std::size_t ordinal,std::uint32_t seed,
          std::initializer_list<Byte> period={}) {
    const auto offset=ordinal*N;
    need(offset<output.size() && seed!=0,"FIXED_FILL");
    const auto length=(std::min)(N,output.size()-offset);
    auto state=seed;
    for(std::size_t i=0;i<length;++i) {
        state^=state<<13U;state^=state>>17U;state^=state<<5U;
        const Byte x=period.size()?period.begin()[i%period.size()]:Byte{0};
        output[offset+i]=static_cast<Byte>((state&255U)^static_cast<std::uint32_t>(x));
    }
}
Bytes fixture(std::size_t which) {
    need(which<kats.size(),"FIXED_CASE");
    Bytes raw(kats[which].logical,0);
    switch(which) {
        case 0: case 2: case 11: break;
        case 1: fill(raw,0,0x10a0b001U);break;
        case 3: fill(raw,0,0x10a0b002U);fill(raw,1,0x10a0b002U);break;
        case 4: fill(raw,0,0x10a0b003U);fill(raw,1,0x10a0b003U,{0x81,0x33,0x51,0x19,0xa7});break;
        case 5: for(std::size_t i=0;i<3;++i)fill(raw,i,0x10a0b004U);break;
        case 6: for(std::size_t i=0;i<8;++i)fill(raw,i,0x10a0b100U+static_cast<std::uint32_t>(i));break;
        case 7: for(std::size_t i=0;i<8;++i)fill(raw,i,0x10a0b005U);break;
        case 8:
            fill(raw,0,0x10a0b006U);fill(raw,1,0x10a0b007U);
            fill(raw,2,0x10a0b006U,{4,5,6});fill(raw,3,0x10a0b007U,{11,13,17,19});
            break;
        case 9:
            for(std::size_t i=0;i<9;++i)fill(raw,i,0x10a0b200U+static_cast<std::uint32_t>((std::min)(i,std::size_t{7})));
            break;
        case 10:
            fill(raw,0,0x10a0b008U);fill(raw,1,0x10a0b009U);
            fill(raw,2,0x10a0b009U,{17,23,41});fill(raw,3,0x10a0b008U);
            break;
        default: need(false,"FIXED_CASE");
    }
    return raw;
}
void source_kat() {
    Bytes raw(2*N+4101,0);
    for(std::size_t i=0;i<N;++i)raw[i]=static_cast<Byte>(i%7+1);
    fill(raw,1,0x9e3779b9U);
    constexpr std::array<Byte,5> tail{9,0,9,0,0};
    std::copy(tail.begin(),tail.end(),Mut(raw).last(tail.size()).begin());
    const auto old=cg::build_generation(View(raw),1,previous);
    need(hex(cg::sha256(View(raw)))=="9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0" &&
         old.manifest.size()==416 && old.payload.size()==65829 &&
         hex(old.manifest_sha)=="ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501" &&
         hex(cg::sha256(View(old.payload)))=="a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe",
         "OLD_FULL_G0");
}
struct Stats {
    std::size_t offered{},kept{},complete{},crossed{},compared{},touched{},refused{},extra_refused{};
};
void read_control(const pg::Reader& reader,View raw,std::size_t offset,std::size_t length,
                  bool cross,Stats& stats) {
    const auto result=reader.read(offset,length);
    const auto expected=raw.subspan(offset,length);
    need(result.bytes.size()==length &&
        std::equal(result.bytes.begin(),result.bytes.end(),expected.begin(),expected.end()) &&
        result.stored_records<=4,"RANGE_COMPARE");
    stats.compared+=length;
    stats.touched=(std::max)(stats.touched,result.stored_records);
    if(cross)++stats.crossed;else ++stats.complete;
}
void run_cases(Stats& stats) {
    for(std::size_t i=0;i<kats.size();++i) {
        const auto& k=kats[i];
        const auto raw=fixture(i);
        need(raw.size()==k.logical && hex(cg::sha256(View(raw)))==k.raw_sha,"INPUT_KAT");
        const auto old=cg::build_generation(View(raw),1,previous);
        need(old.manifest.size()==H+k.count*R && old.payload.size()==k.old_payload &&
            hex(old.manifest_sha)==k.old_manifest && hex(cg::sha256(View(old.payload)))==k.old_body &&
            old.manifest.size()+old.payload.size()+32==k.old_price,"OLD_WHOLE_KAT");
        const auto offered=pg::offer(View(raw),1,previous);
        need(offered.incumbent_complete==k.old_price && offered.paired_complete==k.new_price &&
            offered.work.singles==k.work.singles && offered.work.pairs==k.work.pairs &&
            offered.work.residual_bytes==k.work.residual_bytes && offered.work.admitted==k.work.admitted,
            "PRICE_WORK_KAT");
        if(k.new_manifest.empty()) {
            need(!offered.selected && offered.paired_complete==offered.incumbent_complete,"STRICT_KEEP");
            ++stats.kept;
            continue;
        }
        need(offered.selected.has_value() && offered.paired_complete<offered.incumbent_complete,"STRICT_OFFER");
        const auto& p=*offered.selected;
        need(p.manifest.size()==H+k.count*R && p.payload.size()==k.new_payload &&
            p.manifest.size()+p.payload.size()+32==k.new_price &&
            hex(p.manifest_sha)==k.new_manifest &&
            hex(cg::sha256(View(p.payload)))==k.new_body,"NEW_WHOLE_KAT");
        // Whole hashes include the exact disjoint pair grammar, logical rows,
        // physical ordering, reserved bytes and all stored/raw role digests.
        const auto reader=pg::Reader::open(View(p.manifest),View(p.payload),1,p.manifest_sha,previous);
        need(reader.size()==raw.size() && reader.records()==k.count &&
            reader.generation()==1 && reader.manifest_sha()==p.manifest_sha,"READER_AUTHORITY");
        for(std::size_t j=0;j<k.count;++j) {
            const auto offset=j*N;
            read_control(reader,View(raw),offset,(std::min)(N,raw.size()-offset),false,stats);
        }
        for(std::size_t j=1;j<k.count;++j) {
            const auto offset=j*N-17;
            read_control(reader,View(raw),offset,(std::min)(N,raw.size()-offset),true,stats);
        }
        read_control(reader,View(raw),raw.size(),0,false,stats);
        ++stats.offered;
    }
    need(stats.offered==6 && stats.kept==6 && stats.complete==29 &&
        stats.crossed==17 && stats.compared==2498587 && stats.touched==4,"CASE_ROSTER");
}
struct Exhaustive {
    std::size_t cost=std::numeric_limits<std::size_t>::max();
    pg::detail::LocalPartners partners{};
};
void complete_covers(std::size_t mask,std::size_t subtotal,const pg::detail::Singles& single,
                     const pg::detail::Deltas& delta,pg::detail::LocalPartners& path,Exhaustive& out) {
    if(mask==0) {
        if(subtotal<out.cost) {out.cost=subtotal;out.partners=path;}
        return;
    }
    std::size_t i=0;
    while((mask&(std::size_t{1}<<i))==0)++i;
    const auto rest=mask&~(std::size_t{1}<<i);
    // Enumerate complete leaves, not cached recurrence or candidate table.
    complete_covers(rest,subtotal+single[i],single,delta,path,out);
    for(std::size_t j=i+1;j<pg::width;++j) {
        const auto bit=std::size_t{1}<<j;
        const auto d=delta[i*pg::width+j];
        if(!(rest&bit) || d==pg::no_delta)continue;
        path[i]=static_cast<std::uint16_t>(j);
        path[j]=static_cast<std::uint16_t>(i);
        complete_covers(rest&~bit,subtotal+single[i]+d,single,delta,path,out);
        path[i]=path[j]=pg::no_partner;
    }
}
std::size_t dp_controls() {
    std::size_t checked=0;
    for(std::size_t mode=0;mode<4;++mode) {
        pg::detail::Singles single{};
        pg::detail::Deltas delta{};
        single.fill(4096);
        delta.fill(pg::no_delta);
        if(mode==1) {
            for(std::size_t i=0;i<pg::width;++i)
                for(std::size_t j=i+1;j<pg::width;++j)delta[i*pg::width+j]=144;
        } else if(mode==2) {
            delta[1]=1;delta[2]=2;delta[pg::width+3]=2;
        } else if(mode==3) {
            for(std::size_t i=0;i<pg::width;++i)
                single[i]=static_cast<std::uint32_t>(1024+53*i);
            for(std::size_t i=0;i<pg::width;++i)
                for(std::size_t j=i+1;j<pg::width;++j)
                    if((i+j)%3!=0)delta[i*pg::width+j]=static_cast<std::uint32_t>(17+(31*i+19*j)%503);
        }
        const auto table=pg::detail::solve(single,delta,pg::width);
        for(std::size_t mask=0;mask<pg::max_states;++mask) {
            pg::detail::LocalPartners path{};
            path.fill(pg::no_partner);
            Exhaustive best{};
            complete_covers(mask,0,single,delta,path,best);
            need(table.cost[mask]==best.cost &&
                pg::detail::choices(table,pg::width,mask)==best.partners,"ALL_MASK_LEAVES");
            ++checked;
        }
    }
    need(checked==1024,"MASK_ROSTER");
    return checked;
}
template<class F> void refusal(F&& f,const char* expected,std::size_t& count) {
    bool refused=false;
    try {std::forward<F>(f)();}
    catch(const std::invalid_argument& e) {
        need(std::string_view(e.what())==expected,"REFUSAL_REASON");
        refused=true;
    }
    need(refused,"UNEXPECTED_ACCEPT");
    ++count;
}
template<class F> void changed(const pg::Packet& original,F&& mutate,const char* reason,
                               std::size_t& count) {
    auto packet=original;
    std::forward<F>(mutate)(packet);
    // Test-only re-anchored synthetic malformed bytes, not a way to promote
    // untrusted expected digests or bypass independent authority in production.
    packet.manifest_sha=cg::sha256(View(packet.manifest));
    refusal([&]{
        (void)pg::Reader::open(View(packet.manifest),View(packet.payload),1,packet.manifest_sha,previous);
    },reason,count);
}
void repair_payload_sha(pg::Packet& p,std::size_t row) {
    const auto offset=static_cast<std::size_t>(cg::get(View(p.manifest),row+16,8));
    const auto stored=static_cast<std::size_t>(cg::get(View(p.manifest),row+24,4));
    cg::put_digest(Mut(p.manifest),row+64,cg::sha256(View(p.payload).subspan(offset,stored)));
    cg::put_digest(Mut(p.manifest),80,cg::sha256(View(p.payload)));
}
pg::Packet cross_window_packet() {
    const auto raw=fixture(9);
    pg::Packet out{};
    out.manifest.assign(H+9*R,0);
    pg::detail::header(Mut(out.manifest),raw.size(),9,1,previous);
    const Bytes zeros(N,0);
    const auto residual=cg::frame_offer(View(zeros));
    need(residual.wire.has_value() && residual.wire->size()==144,"CROSS_FRAME");
    for(std::size_t i=0;i<9;++i) {
        const auto chunk=View(raw).subspan(i*N,N);
        const auto stored=i==8?View(*residual.wire):chunk;
        const auto base=i==8?7U:pg::no_base;
        const auto kind=i==8?pg::detail::Kind::residual:pg::detail::Kind::raw;
        pg::detail::Entry e{i*N,N,kind,out.payload.size(),stored.size(),base,
            cg::sha256(chunk),cg::sha256(stored)};
        pg::detail::write_entry(Mut(out.manifest),i,e);
        out.payload.insert(out.payload.end(),stored.begin(),stored.end());
    }
    cg::put(Mut(out.manifest),40,8,out.payload.size());
    cg::put_digest(Mut(out.manifest),80,cg::sha256(View(out.payload)));
    out.manifest_sha=cg::sha256(View(out.manifest));
    return out;
}
void controls(Stats& stats) {
    const auto raw=fixture(8);
    auto original=pg::offer(View(raw),1,previous);
    need(original.selected.has_value(),"CONTROL_BASE");
    const auto& p=*original.selected;
    auto& count=stats.refused;
    refusal([&]{(void)pg::Reader::open(View(p.manifest),View(p.payload),1,Digest{},previous);},"PG_EXPECTED",count);
    changed(p,[](auto& x){x.manifest[4]='C';},"PG_HEADER",count);
    changed(p,[](auto& x){put32(x.manifest,8,2);},"PG_HEADER",count);
    changed(p,[](auto& x){put32(x.manifest,12,127);},"PG_HEADER",count);
    changed(p,[](auto& x){put64(x.manifest,16,2);},"PG_HEADER",count);
    changed(p,[](auto& x){x.manifest[48]=1;},"PG_HEADER",count);
    Digest wrong{};wrong[0]=1;
    refusal([&]{(void)pg::Reader::open(View(p.manifest),View(p.payload),1,p.manifest_sha,wrong);},"PG_EXPECTED",count);
    refusal([&]{(void)pg::Reader::open(View(p.manifest),View(p.payload),0,p.manifest_sha,previous);},"PG_EXPECTED",count);
    changed(p,[](auto& x){put32(x.manifest,112,4);},"PG_HEADER",count);
    changed(p,[](auto& x){put32(x.manifest,116,2);},"PG_HEADER",count);
    changed(p,[](auto& x){x.manifest[127]=1;},"PG_HEADER",count);
    changed(p,[](auto& x){put64(x.manifest,24,cg::max_logical+1);},"PG_LOGICAL_CAP",count);
    changed(p,[](auto& x){put32(x.manifest,32,5);},"PG_TABLE",count);
    changed(p,[](auto& x){put32(x.manifest,36,95);},"PG_TABLE",count);
    changed(p,[](auto& x){put64(x.manifest,40,x.payload.size()+1);},"PG_TABLE",count);
    changed(p,[](auto& x){x.manifest[80]^=1;},"PG_TABLE",count);
    changed(p,[](auto& x){x.payload.push_back(0);},"PG_TABLE",count);
    changed(p,[](auto& x){x.manifest.push_back(0);},"PG_TABLE",count);
    constexpr auto p0=H,p2=H+2*R,p3=H+3*R;
    changed(p,[](auto& x){put64(x.manifest,p2,2*N+1);},"PG_ROW",count);
    changed(p,[](auto& x){put32(x.manifest,p2+8,static_cast<std::uint32_t>(N-1));},"PG_ROW",count);
    changed(p,[](auto& x){put32(x.manifest,p2+12,3);},"PG_ROW",count);
    changed(p,[](auto& x){put32(x.manifest,p2+24,0);},"PG_ROW",count);
    changed(p,[](auto& x){put32(x.manifest,p2+24,static_cast<std::uint32_t>(N+1));},"PG_ROW",count);
    changed(p,[](auto& x){put32(x.manifest,p0+28,0);},"PG_BASE_SENTINEL",count);
    changed(p,[](auto& x){put32(x.manifest,p2+28,2);},"PG_BASE_SCOPE",count);
    changed(p,[](auto& x){put32(x.manifest,p2+28,3);},"PG_BASE_SCOPE",count);
    changed(p,[](auto& x){put32(x.manifest,p3+28,2);},"PG_BASE_IDENTITY",count);
    changed(p,[](auto& x){put32(x.manifest,p3+28,0);},"PG_BASE_IDENTITY",count);
    changed(p,[](auto& x){put64(x.manifest,p2+16,0);},"PG_PHYSICAL_ORDER",count);
    changed(p,[](auto& x){put64(x.manifest,p2+16,cg::get(View(x.manifest),p2+16,8)+1);},"PG_PHYSICAL_ORDER",count);
    changed(p,[](auto& x){x.manifest[p2+64]^=1;},"PG_STORED_SHA",count);
    changed(p,[](auto& x){x.manifest[p2+32]^=1;},"PG_RAW_SHA",count);
    changed(p,[](auto& x){
        const auto offset=static_cast<std::size_t>(cg::get(View(x.manifest),p2+16,8));
        x.payload[offset+21]=1;repair_payload_sha(x,p2);
    },"CG_FRAME_DESCRIPTOR",count);
    changed(p,[](auto& x){
        const auto offset=static_cast<std::size_t>(cg::get(View(x.manifest),p2+16,8));
        x.payload[offset]^=1;repair_payload_sha(x,p2);
    },"CG_FRAME_HEADER",count);
    {
        const auto triple=fixture(5);
        auto plan=pg::detail::plan(View(triple));
        plan.partners[0]=1;plan.partners[1]=0;plan.partners[2]=pg::no_partner;
        plan.prices[0]=static_cast<std::uint32_t>(N);
        plan.prices[1]=144;plan.prices[2]=static_cast<std::uint32_t>(N);
        const auto tie=pg::detail::materialize(View(triple),plan,1,previous);
        refusal([&]{(void)pg::Reader::open(View(tie.manifest),View(tie.payload),1,tie.manifest_sha,previous);},
            "PG_OPTIMAL_PARTNER",count);
    }
    {
        const auto zero=fixture(2);
        auto old=cg::build_generation(View(zero),1,previous);
        std::copy(pg::magic.begin(),pg::magic.end(),old.manifest.begin());
        put32(old.manifest,112,static_cast<std::uint32_t>(pg::width));put32(old.manifest,116,1);
        for(std::size_t i=0;i<2;++i)put32(old.manifest,H+i*R+28,pg::no_base);
        const auto expected=cg::sha256(View(old.manifest));
        refusal([&]{(void)pg::Reader::open(View(old.manifest),View(old.payload),1,expected,previous);},
            "PG_COMPLETE_PRICE",count);
    }
    {
        const auto cross=cross_window_packet();
        refusal([&]{(void)pg::Reader::open(View(cross.manifest),View(cross.payload),1,cross.manifest_sha,previous);},
            "PG_BASE_SCOPE",count);
    }
    auto r=pg::Reader::open(View(p.manifest),View(p.payload),1,p.manifest_sha,previous);
    refusal([&]{(void)r.read(std::numeric_limits<std::size_t>::max(),1);},"PG_READ_RANGE",count);
    refusal([&]{(void)r.read(0,N+1);},"PG_READ_RANGE",count);
    refusal([&]{(void)r.read(r.size(),1);},"PG_READ_RANGE",count);
    {
        const Bytes over(cg::max_logical+1,0);
        refusal([&]{(void)pg::offer(View(over),1,previous);},"CG_LOGICAL_CAP",count);
    }
    need(count==41,"DIRECTED_ROSTER");
    auto& extra=stats.extra_refused;
    changed(p,[](auto& x){put64(x.manifest,24,std::numeric_limits<std::uint64_t>::max());},"PG_LOGICAL_CAP",extra);
    changed(p,[](auto& x){put64(x.manifest,p2+16,std::numeric_limits<std::uint64_t>::max());},"PG_ROW",extra);
    refusal([&]{(void)cg::Reader::open(View(p.manifest),View(p.payload),1,p.manifest_sha,previous);},"CG_HEADER",extra);
    // A caller-retained expected current digest is distinct across generations.
    const auto second=pg::offer(View(raw),2,p.manifest_sha);
    need(second.selected.has_value(),"SECOND_GENERATION_OFFER");
    auto next=pg::Reader::open(View(second.selected->manifest),View(second.selected->payload),2,
        second.selected->manifest_sha,p.manifest_sha);
    need(next.generation()==2 && next.manifest_sha()!=p.manifest_sha,"SECOND_GENERATION");
    refusal([&]{(void)pg::Reader::open(View(second.selected->manifest),View(second.selected->payload),2,
        second.selected->manifest_sha,wrong);},"PG_HEADER",extra);
    auto copied=p;
    auto owned=pg::Reader::open(View(copied.manifest),View(copied.payload),1,copied.manifest_sha,previous);
    std::fill(copied.manifest.begin(),copied.manifest.end(),Byte{0});
    std::fill(copied.payload.begin(),copied.payload.end(),Byte{0});
    auto moved=std::move(owned);
    refusal([&]{(void)owned.read(0,1);},"PG_READ_RANGE",extra);
    const auto all=moved.read(2*N-17,N);
    const auto expect=View(raw).subspan(2*N-17,N);
    need(all.bytes.size()==N && std::equal(all.bytes.begin(),all.bytes.end(),expect.begin(),expect.end()),"PRIVATE_MOVE_COPY");
    need(extra==5,"EXTRA_ROSTER");
}
} // namespace

int main() {
    try {
        source_kat();
        const auto masks=dp_controls();
        Stats stats{};
        run_cases(stats);
        controls(stats);
        std::cout<<"FLITZ_PAIR_RESIDUAL_RESEARCH_PASS fixed_cases=12 old_g0=1 offered="<<stats.offered
                 <<" kept="<<stats.kept<<" exhaustive_masks="<<masks
                 <<" complete_ranges="<<stats.complete<<" crossed_ranges="<<stats.crossed
                 <<" logical_compared="<<stats.compared<<" max_stored_records="<<stats.touched
                 <<" directed_refused="<<stats.refused<<" extra_refused="<<stats.extra_refused
                 <<" max_chunks=256 max_pairs=896 max_residual_logical_bytes=58720256"
                 <<" private_copy_move=1 external_generation=1 old_wire_unchanged=1"
                 <<" native=0 corpus=0 product=0 timing=0\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"FLITZ_PAIR_RESIDUAL_RESEARCH_HOLD "<<e.what()<<"\n";
        return 78;
    }
}
