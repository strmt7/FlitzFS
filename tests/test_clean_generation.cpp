// Isolated original-generation format/reader fixture. Only synthetic authored bytes.
// No Windows driver, legacy store, network, owner path, filesystem write or product activation.
#include "clean_generation.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace cg=flitzfs::clean_generation;
using cg::Byte;
using cg::Bytes;
using cg::Digest;
using cg::View;
using cg::Mut;
using cg::Generation;

static std::size_t refuses=0;
static std::size_t compared=0;
static void check(bool ok){if(!ok)throw std::runtime_error("clean generation fixture assertion");}
template<class F>static void reject(F&& operation){
    try{operation();}catch(const std::invalid_argument&){++refuses;return;}
    throw std::runtime_error("malformed fixture accepted");
}
static unsigned nibble(char c){
    if(c>='0'&&c<='9')return static_cast<unsigned>(c-'0');
    if(c>='a'&&c<='f')return 10U+static_cast<unsigned>(c-'a');
    throw std::runtime_error("fixture hex");
}
static Digest hex(std::string_view value){
    check(value.size()==64);
    Digest result{};
    for(std::size_t i=0;i<32;++i)result[i]=static_cast<Byte>(16U*nibble(value[i*2])+nibble(value[i*2+1]));
    return result;
}
static Bytes from_text(std::string_view text){
    Bytes bytes;
    for(const char value:text)bytes.push_back(static_cast<Byte>(static_cast<unsigned char>(value)));
    return bytes;
}
static void hash_kats(){
    const std::array<std::pair<std::size_t,std::string_view>,10> cases{{
        {0,"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
        {1,"6e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d"},
        {55,"463eb28e72f82e0a96c0a4cc53690c571281131f672aa229e0d45ae59b598b59"},
        {56,"da2ae4d6b36748f2a318f23e7ab1dfdf45acdc9d049bd80e59de82a60895f562"},
        {63,"29af2686fd53374a36b0846694cc342177e428d1647515f078784d69cdb9e488"},
        {64,"fdeab9acf3710362bd2658cdc9a29e8f9c757fcf9811603a8c447cd1d9151108"},
        {65,"4bfd2c8b6f1eec7a2afeb48b934ee4b2694182027e6d0fc075074f2fabb31781"},
        {127,"92ca0fa6651ee2f97b884b7246a562fa71250fedefe5ebf270d31c546bfea976"},
        {128,"471fb943aa23c511f6f72f8d1652d9c880cfa392ad80503120547703e56a2be5"},
        {129,"5099c6a56203f9687f7d33f4bfdf576d31dc91f6b695ecea38b2770c87631135"}
    }};
    for(const auto& item:cases){
        Bytes bytes(item.first);
        for(std::size_t i=0;i<bytes.size();++i)bytes[i]=static_cast<Byte>(i);
        check(cg::sha256(View(bytes))==hex(item.second));
    }
    const auto abc=from_text("abc");
    check(cg::sha256(View(abc))==hex("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    const auto multiblock=from_text("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq");
    check(cg::sha256(View(multiblock))==hex("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
}

static Bytes g0_bytes(){
    Bytes body(2*cg::chunk_bytes+4101,0);
    for(std::size_t i=0;i<cg::chunk_bytes;++i)body[i]=static_cast<Byte>(i%7+1);
    std::uint32_t state=0x9e3779b9U;
    for(std::size_t i=cg::chunk_bytes;i<2*cg::chunk_bytes;++i){
        state^=state<<13;state^=state>>17;state^=state<<5;
        body[i]=static_cast<Byte>(state&255U);
    }
    const std::array<Byte,5> tail{9,0,9,0,0};
    std::copy(tail.begin(),tail.end(),Mut(body).last(5).begin());
    return body;
}
static void expect_read(const cg::Reader& reader,View body,std::size_t offset,std::size_t length){
    const auto got=reader.read(offset,length);
    const auto want=body.subspan(offset,length);
    check(got.size()==want.size()&&std::equal(got.begin(),got.end(),want.begin(),want.end()));
    compared+=length;
}
static void cold_all(const cg::Reader& reader,View body){
    check(reader.size()==body.size());
    reader.verify_all();
    for(std::size_t off=0;off<body.size();off+=cg::chunk_bytes)
        expect_read(reader,body,off,std::min(cg::chunk_bytes,body.size()-off));
    expect_read(reader,body,body.size(),0);
}
static void exact_kat(const Generation& gen,View raw,std::uint64_t number,const Digest& previous,
                      std::size_t manifest,std::size_t payload,std::string_view rawsha,
                      std::string_view mansha,std::string_view paysha){
    check(gen.manifest.size()==manifest && gen.payload.size()==payload &&
        cg::sha256(raw)==hex(rawsha) && gen.manifest_sha==hex(mansha) &&
        cg::sha256(View(gen.manifest))==hex(mansha) && cg::sha256(View(gen.payload))==hex(paysha));
    auto reader=cg::Reader::open(View(gen.manifest),View(gen.payload),number,gen.manifest_sha,previous);
    check(reader.generation()==number&&reader.manifest_sha()==gen.manifest_sha);
    cold_all(reader,raw);
}
static void reseal(Generation& gen){
    cg::put(Mut(gen.manifest),40,8,gen.payload.size());
    cg::put_digest(Mut(gen.manifest),80,cg::sha256(View(gen.payload)));
    gen.manifest_sha=cg::sha256(View(gen.manifest));
}
static void reopen(const Generation& gen,std::uint64_t number,const Digest& previous){
    const auto reader=cg::Reader::open(View(gen.manifest),View(gen.payload),number,gen.manifest_sha,previous);
    reader.verify_all();
}

static void field_negatives(const Generation& good,const Digest& previous){
    // Recomputed surrounding manifest digest does not bypass structural checks.
    const std::array<std::array<std::uint64_t,3>,17> changes{{
        {0,1,0},{8,4,2},{12,4,127},{16,8,2},{24,8,cg::max_logical+1},
        {32,4,2},{36,4,95},{40,8,1},{48,1,1},{112,1,1},
        {128,8,1},{136,4,65535},{140,4,2},{144,8,1},{152,4,0},{156,4,1},
        {128+cg::entry_bytes+16,8,0}
    }};
    for(const auto& change:changes){
        auto bad=good;
        cg::put(Mut(bad.manifest),static_cast<std::size_t>(change[0]),static_cast<std::size_t>(change[1]),change[2]);
        bad.manifest_sha=cg::sha256(View(bad.manifest));
        reject([&]{reopen(bad,1,previous);});
    }
    for(const auto offset:std::array<std::size_t,5>{80,160,192,128+cg::entry_bytes+32,128+cg::entry_bytes+64}){
        auto bad=good;bad.manifest[offset]^=1U;
        bad.manifest_sha=cg::sha256(View(bad.manifest));
        reject([&]{reopen(bad,1,previous);});
    }
    for(const auto extent:std::array<std::size_t,5>{0,127,128,good.manifest.size()-1,good.manifest.size()+1}){
        auto bad=good;bad.manifest.resize(extent);
        bad.manifest_sha=cg::sha256(View(bad.manifest));
        reject([&]{reopen(bad,1,previous);});
    }
    for(const auto extent:std::array<std::size_t,3>{0,good.payload.size()-1,good.payload.size()+1}){
        auto bad=good;bad.payload.resize(extent);reseal(bad);
        reject([&]{reopen(bad,1,previous);});
    }
    auto bad=good;bad.payload[0]^=1U;reseal(bad);
    reject([&]{reopen(bad,1,previous);}); // stored digest still original
    cg::put_digest(Mut(bad.manifest),192,cg::sha256(View(bad.payload).first(256)));
    bad.manifest_sha=cg::sha256(View(bad.manifest));
    reject([&]{reopen(bad,1,previous);}); // invalid frame magic after exact outer stored hash
    bad=good;bad.payload[256]^=1U;reseal(bad);
    cg::put_digest(Mut(bad.manifest),128+cg::entry_bytes+64,
        cg::sha256(View(bad.payload).subspan(256,cg::chunk_bytes)));
    bad.manifest_sha=cg::sha256(View(bad.manifest));
    reject([&]{reopen(bad,1,previous);}); // raw decoded hash still original
}
static void frame_negatives(){
    const Bytes source(4096,0x7fU);
    const auto offer=cg::frame_offer(View(source));
    check(offer.wire && offer.attempted==25);
    const auto wire=*offer.wire;
    check(cg::frame_decode(View(wire),source.size())==source);
    for(const auto offset:std::array<std::size_t,9>{0,8,12,14,16,18,20,21,23}){
        auto bad=wire;bad[offset]^=1U;
        reject([&]{static_cast<void>(cg::frame_decode(View(bad),source.size()));});
    }
    for(const auto extent:std::array<std::size_t,4>{0,15,24,26}){
        auto bad=wire;bad.resize(extent);
        reject([&]{static_cast<void>(cg::frame_decode(View(bad),source.size()));});
    }
    auto noncanonical=wire;noncanonical.push_back(0x7fU);
    cg::put(Mut(noncanonical),18,2,2);
    reject([&]{static_cast<void>(cg::frame_decode(View(noncanonical),source.size()));});
    reject([&]{static_cast<void>(cg::frame_decode(View(wire),source.size()+1));});
    auto altered=wire;altered.back()=0x7eU;
    const auto valid_different=cg::frame_decode(View(altered),source.size());
    check(valid_different!=source && valid_different==Bytes(source.size(),0x7eU));
    // Valid shape is not authentication; outer decoded digest is separately required.
    reject([&]{static_cast<void>(cg::frame_offer(View{}));});
    const Bytes oversize(cg::chunk_bytes+1,0);
    reject([&]{static_cast<void>(cg::frame_offer(View(oversize)));});
}
static void raw_canonical_negative(const Generation& allzero){
    auto bad=allzero;
    bad.payload.assign(cg::chunk_bytes,0);
    cg::put(Mut(bad.manifest),140,4,0);
    cg::put(Mut(bad.manifest),152,4,bad.payload.size());
    cg::put_digest(Mut(bad.manifest),192,cg::sha256(View(bad.payload)));
    reseal(bad);
    reject([&]{reopen(bad,1,Digest{});});
}
static void maxima(){
    {
        const Bytes too_large(cg::max_logical+1,0);
        reject([&]{static_cast<void>(cg::build_generation(View(too_large),1,Digest{}));});
        reject([&]{static_cast<void>(cg::sha256(View(too_large)));});
    }
    const Bytes max(cg::max_logical,0);
    const auto gen=cg::build_generation(View(max),1,Digest{});
    check(gen.manifest.size()==cg::max_manifest&&gen.payload.size()==144*cg::max_chunks);
    const auto reader=cg::Reader::open(View(gen.manifest),View(gen.payload),1,gen.manifest_sha,Digest{});
    check(reader.records()==cg::max_chunks&&reader.size()==cg::max_logical);
    expect_read(reader,View(max),cg::max_logical-cg::chunk_bytes,cg::chunk_bytes);
}

int main(){
    try{
        hash_kats();
        const Digest zero{};
        auto original=g0_bytes();const auto pristine=original;
        auto g0=cg::build_generation(View(original),1,zero);
        check(original==pristine && g0.manifest.size()+g0.payload.size()<original.size());
        exact_kat(g0,View(original),1,zero,416,65829,
            "9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0",
            "ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501",
            "a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe");
        const auto g0_manifest=g0.manifest;const auto g0_payload=g0.payload;
        auto changed=original;
        for(std::size_t i=0;i<4096;++i)changed[8192+i]=static_cast<Byte>((i*13)%251);
        check(changed!=original);
        auto g1=cg::build_generation(View(changed),2,g0.manifest_sha);
        check(g0.manifest==g0_manifest&&g0.payload==g0_payload&&original==pristine);
        exact_kat(g1,View(changed),2,g0.manifest_sha,416,66073,
            "d9467d23538b7f5dfa6491692b12965edea4d0ff76414929e744cf402284aea1",
            "5cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41",
            "af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c98");
        auto old_reader=cg::Reader::open(View(g0.manifest),View(g0.payload),1,g0.manifest_sha,zero);
        auto new_reader=cg::Reader::open(View(g1.manifest),View(g1.payload),2,g1.manifest_sha,g0.manifest_sha);
        check(old_reader.records()==3&&new_reader.records()==3);
        check(new_reader.codec(0)==cg::Codec::frame&&new_reader.codec(1)==cg::Codec::raw&&new_reader.codec(2)==cg::Codec::frame);
        expect_read(old_reader,View(original),8192,4096);
        expect_read(new_reader,View(changed),8192,4096);
        expect_read(new_reader,View(changed),cg::chunk_bytes-33,4096);
        expect_read(new_reader,View(changed),2*cg::chunk_bytes-33,4134);
        expect_read(new_reader,View(changed),changed.size()-5,5);
        // Caller mutations after a cold open cannot change the reader's private copies.
        auto copies=g1;
        auto copied_reader=cg::Reader::open(View(copies.manifest),View(copies.payload),2,copies.manifest_sha,g0.manifest_sha);
        std::fill(copies.manifest.begin(),copies.manifest.end(),0);
        std::fill(copies.payload.begin(),copies.payload.end(),0);
        auto moved=std::move(copied_reader);
        reject([&]{static_cast<void>(copied_reader.read(0,1));});
        expect_read(moved,View(changed),0,65536);
        for(const auto& pair:std::array<std::pair<std::size_t,std::size_t>,5>{{
            {changed.size()+1,0},{changed.size(),1},{0,cg::chunk_bytes+1},
            {std::numeric_limits<std::size_t>::max(),1},{1,std::numeric_limits<std::size_t>::max()}}})
            reject([&]{static_cast<void>(new_reader.read(pair.first,pair.second));});
        reject([&]{static_cast<void>(new_reader.codec(3));});
        reject([&]{static_cast<void>(cg::Reader::open(View(g1.manifest),View(g1.payload),2,g0.manifest_sha,g0.manifest_sha));});
        reject([&]{static_cast<void>(cg::Reader::open(View(g1.manifest),View(g1.payload),1,g1.manifest_sha,zero));});
        reject([&]{static_cast<void>(cg::Reader::open(View(g1.manifest),View(g1.payload),2,g1.manifest_sha,zero));});
        reject([&]{static_cast<void>(cg::build_generation(View(original),0,zero));});
        reject([&]{static_cast<void>(cg::build_generation(View(original),1,g0.manifest_sha));});
        reject([&]{static_cast<void>(cg::build_generation(View(original),2,zero));});
        field_negatives(g0,zero);
        frame_negatives();
        const Bytes empty{};
        const auto ge=cg::build_generation(View(empty),1,zero);
        exact_kat(ge,View(empty),1,zero,128,0,
            "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
            "a973840fcdb74b732f41ff40543c90aac640239aac6b0c8888dc8a24707a82b6",
            "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        const Bytes single{0};
        const auto gs=cg::build_generation(View(single),1,zero);
        exact_kat(gs,View(single),1,zero,224,1,
            "6e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d",
            "dfe16549946198fd1e3cacb57cb3315bda1dc8974bf0a65b5c7a2a214e592c26",
            "6e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d");
        const Bytes allzero(cg::chunk_bytes,0);
        const auto gz=cg::build_generation(View(allzero),1,zero);
        exact_kat(gz,View(allzero),1,zero,224,144,
            "de2f256064a0af797747c2b97505dc0b9f3df0de4f489eac731c23ae9ca9cc31",
            "7424e3a304381b9d2f420674391a3919a18a5ebd49a8c9e7af5d328b5d35fcbb",
            "930ef63d057d932106e5214cd1f0cf3c461ae2ca20c33d9542b56ebf69e9bdfc");
        raw_canonical_negative(gz);
        maxima();
        std::printf("FLITZFS_CLEAN_GENERATION_R1 PASS hash_kats=12 generation_kats=5 max_chunks=256"
            " g0_raw=135173 g0_manifest=416 g0_payload=65829 g1_manifest=416 g1_payload=66073"
            " refusals=%zu compared=%zu legacy_link=0 native=0 durability=UNASSESSED rights=UNASSESSED\n",refuses,compared);
        return 0;
    }catch(const std::exception&){std::fputs("FLITZFS_CLEAN_GENERATION_R1 HOLD\n",stderr);return 2;}
}
