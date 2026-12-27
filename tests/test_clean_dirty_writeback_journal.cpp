// Original portable journal fixture. All input is fixed synthetic data.
#include "clean_dirty_writeback_journal.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace cg=flitzfs::clean_generation;
namespace j=flitzfs::clean_generation::dirty_journal;
using cg::Byte;
using cg::Digest;
using cg::Mut;
using cg::View;

namespace {
void require(bool ok,const char* why) {
    if(!ok)throw std::runtime_error(why);
}
Byte nibble(char c) {
    if(c>='0' && c<='9')return static_cast<Byte>(c-'0');
    if(c>='a' && c<='f')return static_cast<Byte>(c-'a'+10);
    throw std::runtime_error("J_TEST_HEX");
}
template<std::size_t N>
std::array<Byte,N> unhex(std::string_view hex) {
    require(hex.size()==N*2,"J_TEST_HEX_EXTENT");
    std::array<Byte,N> out{};
    for(std::size_t i=0;i<N;++i)
        out[i]=static_cast<Byte>((nibble(hex[i*2])<<4U)|nibble(hex[i*2+1]));
    return out;
}
Digest label(std::string_view s) {
    cg::Bytes bytes;
    for(char c:s)bytes.push_back(static_cast<Byte>(static_cast<unsigned char>(c)));
    return cg::sha256(View(bytes));
}
j::Encoded issued(const j::Record& r) {
    const auto encoded=j::encode_record(r);
    require(encoded.has_value(),"J_TEST_ISSUE");
    const auto decoded=j::decode_record(View(encoded->wire),encoded->whole_sha);
    require(decoded && decoded->fields==r && decoded->whole_sha==encoded->whole_sha,
        "J_TEST_ROUNDTRIP");
    return *encoded;
}
j::Record fixed_first() {
    cg::Bytes logical(4097);
    for(std::size_t i=0;i<logical.size();++i)
        logical[i]=static_cast<Byte>((i*37U+11U)&255U);
    j::Record r{};
    r.stage=j::Stage::dirty_capture;r.prior_generation=1;r.logical_extent=logical.size();
    r.identity={unhex<16>("00112233445566778899aabbccddeeff"),0x1122334455667788ULL,
        unhex<16>("112233445566778899aabbccddeeff01"),
        unhex<16>("102030405060708090a0b0c0d0e0f001")};
    r.metadata={0x01dca123456789abULL,0x01dca123456799abULL,
        label("synthetic-selected-acl")};
    r.logical_sha=cg::sha256(View(logical));
    r.prior_authority=label("synthetic-external-authority-1");
    return r;
}
constexpr std::array<std::string_view,5> known_wires{
    "464c545a57424a3101008001010000000100000000000000010000000000000002000000000000000110000001000000"
    "00112233445566778899aabbccddeeff8877665544332211112233445566778899aabbccddeeff011020304050607080"
    "90a0b0c0d0e0f001042a02b55ba342cdd30322331816b6e4bca073f33bdb80149dc74a6f949802f48397e310deb2df04"
    "70b42a6c5e7520632a305238bf01034c02255a15857da631cf7fd50378fab8b157b59bc0efba7aec533c66c008d455ac"
    "ba76ef42b8595cb800000000000000000000000000000000000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000000000000000000000ab89674523a1dc01ab99674523a1dc013832a22cbcd2b0f9"
    "21780d9d4ba577600268bda9472fbc8fea43a1459bce6101000000000000000000000000000000000000000000000000"
    "000000000000000000000000000000005bf5c6de69e321a00148d865838afdf3088f864a282dd9786b842fc02592868c",
    "464c545a57424a3101008001020000000200000000000000010000000000000002000000000000000110000001000000"
    "00112233445566778899aabbccddeeff8877665544332211112233445566778899aabbccddeeff011020304050607080"
    "90a0b0c0d0e0f001042a02b55ba342cdd30322331816b6e4bca073f33bdb80149dc74a6f949802f48397e310deb2df04"
    "70b42a6c5e7520632a305238bf01034c02255a15857da631cf7fd50378fab8b157b59bc0efba7aec533c66c008d455ac"
    "ba76ef42b8595cb8a28382bdbcf26ff16f22c0655a763592e0c6bb92d152e2fd0bedd78c33ef89eb02d8ada675e81509"
    "1986925dcff5386caeae8c48a8ddb628886cc817a2921c82ab89674523a1dc01ab99674523a1dc013832a22cbcd2b0f9"
    "21780d9d4ba577600268bda9472fbc8fea43a1459bce6101000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000065c9c711d5a0b5d83da38349c5cb4992d6a8d955047da263b5fbef6c3d418ecf",
    "464c545a57424a3101008001030000000300000000000000010000000000000002000000000000000110000001000000"
    "00112233445566778899aabbccddeeff8877665544332211112233445566778899aabbccddeeff011020304050607080"
    "90a0b0c0d0e0f001042a02b55ba342cdd30322331816b6e4bca073f33bdb80149dc74a6f949802f48397e310deb2df04"
    "70b42a6c5e7520632a305238bf01034c02255a15857da631cf7fd50378fab8b157b59bc0efba7aec533c66c008d455ac"
    "ba76ef42b8595cb8a28382bdbcf26ff16f22c0655a763592e0c6bb92d152e2fd0bedd78c33ef89ebea836b5e3650b5dd"
    "959cacef7962301a3715cc41e04083163e7fad977de36600ab89674523a1dc01ab99674523a1dc013832a22cbcd2b0f9"
    "21780d9d4ba577600268bda9472fbc8fea43a1459bce6101000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000027764afbd89d97fd2debe100ee22c338b9824ade5507859f23e4fcd609d78459",
    "464c545a57424a3101008001040000000400000000000000010000000000000002000000000000000110000001000000"
    "00112233445566778899aabbccddeeff8877665544332211112233445566778899aabbccddeeff011020304050607080"
    "90a0b0c0d0e0f001042a02b55ba342cdd30322331816b6e4bca073f33bdb80149dc74a6f949802f48397e310deb2df04"
    "70b42a6c5e7520632a305238bf01034c02255a15857da631cf7fd50378fab8b157b59bc0efba7aec533c66c008d455ac"
    "ba76ef42b8595cb8a28382bdbcf26ff16f22c0655a763592e0c6bb92d152e2fd0bedd78c33ef89eb57954ba88450f3b1"
    "86ce6d4d7960b71c49a566406fafc5a1996b11f0bfd0919dab89674523a1dc01ab99674523a1dc013832a22cbcd2b0f9"
    "21780d9d4ba577600268bda9472fbc8fea43a1459bce6101000000000000000000000000000000000000000000000000"
    "0000000000000000000000000000000052fbf36f05ab7e5ddd0e5882dff4d594e37fa9cbc2d269d1b928391a18da545a",
    "464c545a57424a3101008001010000000500000000000000020000000000000003000000000000000000000001000000"
    "00112233445566778899aabbccddeeff8877665544332211112233445566778899aabbccddeeff011020304050607080"
    "90a0b0c0d0e0f001e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855ab6d850cb48c310d"
    "c9af9a8a4e32e64a3b0e62a0c028e46a050a0a75a60c1a0ba28382bdbcf26ff16f22c0655a763592e0c6bb92d152e2fd"
    "0bedd78c33ef89eb0000000000000000000000000000000000000000000000000000000000000000eead6323fc14d1d0"
    "c90b12eac665da7b6e4f7ac0ccdbb3883e48c83a3477572cab89674523a1dc01ac99674523a1dc013832a22cbcd2b0f9"
    "21780d9d4ba577600268bda9472fbc8fea43a1459bce6101000000000000000000000000000000000000000000000000"
    "00000000000000000000000000000000a14133702727ffb31f5266ffd2779ff7172ee43537d0ddf67bd1e78dd5287b13"
};
constexpr std::array<std::string_view,5> known_digests{
    "02d8ada675e815091986925dcff5386caeae8c48a8ddb628886cc817a2921c82",
    "ea836b5e3650b5dd959cacef7962301a3715cc41e04083163e7fad977de36600",
    "57954ba88450f3b186ce6d4d7960b71c49a566406fafc5a1996b11f0bfd0919d",
    "eead6323fc14d1d0c90b12eac665da7b6e4f7ac0ccdbb3883e48c83a3477572c",
    "3d8e6033aafe193010212bd70fc2009ccff596b252706ff123c303e61f398f74"
};

using KRecords=std::array<j::Record,5>;
using KWires=std::array<j::Encoded,5>;
struct Known {
    KRecords records;
    KWires wires;
    std::array<j::Witness,5> witnesses() const {
        std::array<j::Witness,5> out{};
        for(std::size_t i=0;i<out.size();++i)
            out[i]={View(wires[i].wire),unhex<32>(known_digests[i])};
        return out;
    }
};
Known known_answers(){
    Known k{};
    auto r=fixed_first();
    const auto next=label("synthetic-external-authority-2");
    for(std::size_t i=0;i<4;++i){
        r.stage=static_cast<j::Stage>(i+1);
        if(i!=0){r.previous_record=k.wires[i-1].whole_sha;r.next_authority=next;}
        k.records[i]=r;k.wires[i]=issued(r);
    }
    r=k.records[0];r.prior_generation=2;r.prior_authority=next;
    r.previous_record=k.wires[3].whole_sha;r.logical_extent=0;
    r.logical_sha=cg::sha256(View{});++r.metadata.last_write;
    k.records[4]=r;k.wires[4]=issued(r);
    for(std::size_t i=0;i<k.wires.size();++i){
        require(k.wires[i].wire==unhex<j::record_bytes>(known_wires[i]) &&
            k.wires[i].whole_sha==unhex<32>(known_digests[i]),"J_TEST_WHOLE_KAT");
        require(cg::get(View(k.wires[i].wire),16,8)==i+1,"J_TEST_SEQUENCE_KAT");
    }
    return k;
}
j::ExternalAnchor anchor(const Known& k,std::size_t tail,std::uint64_t generation,
                        const Digest& authority){
    return {k.records[0].identity,k.records[0].prior_authority,
        unhex<32>(known_digests[tail]),generation,authority};
}
void expect_hold(j::RestartObservation actual,j::HoldReason reason) {
    require(actual.state==j::RestartState::hold && actual.reason==reason &&
        actual.verified_records==0 && actual.tail_stage==j::Stage{} &&
        actual.current_generation==0,"J_TEST_HOLD");
}
void expect_dirty(j::RestartObservation actual,std::size_t records,j::Stage stage,
                  std::uint64_t generation) {
    require(actual.state==j::RestartState::dirty_fresh_revalidation_required &&
        actual.reason==j::HoldReason::none && actual.verified_records==records &&
        actual.tail_stage==stage && actual.current_generation==generation,
        "J_TEST_DIRTY");
}
std::size_t cut_tests(const Known& k) {
    const auto rows=k.witnesses();
    const auto old=k.records[0].prior_authority;
    const auto next=k.records[1].next_authority;
    std::size_t dirty=0,held=0;
    for(std::size_t i=0;i<rows.size();++i){
        const auto prefix=std::span<const j::Witness>(rows).first(i+1);
        for(unsigned gen=1;gen<=2;++gen){
            const auto candidate=anchor(k,i,gen,gen==1?old:next);
            const auto result=j::inspect_history(prefix,candidate);
            const auto expected=i<2?1U:2U;
            if(gen==expected){
                expect_dirty(result,i+1,k.records[i].stage,gen);++dirty;
            }else{
                expect_hold(result,j::HoldReason::current_mismatch);++held;
            }
        }
    }
    require(dirty==5 && held==5,"J_TEST_CUT_TOTAL");
    return dirty+held;
}
void snapshot_lifetime(const Known& k){
    auto wire=k.wires[0].wire;
    auto expected=k.wires[0].whole_sha;
    const auto decoded=j::decode_record(View(wire),expected);
    require(decoded && decoded->fields==k.records[0],"J_TEST_SNAPSHOT_START");
    wire.fill(0);expected.fill(0);
    require(decoded->fields==k.records[0] &&
        decoded->whole_sha==k.wires[0].whole_sha,"J_TEST_SNAPSHOT_OWNED");
}
void repair_inner(j::RecordBytes& wire){
    cg::put_digest(Mut(wire),352,cg::sha256(View(wire).first(352)));
}
void repair_metadata(j::RecordBytes& wire){
    cg::put_digest(Mut(wire),136,cg::sha256(View(wire).subspan(264,48)));
    repair_inner(wire);
}
std::size_t decoder_refusals(const Known& k){
    const auto& original=k.wires[0].wire;
    std::size_t refused=0;
    const auto reject=[&](const j::RecordBytes& q){
        require(!j::decode_record(View(q),cg::sha256(View(q))),"J_TEST_DECODE_REFUSE");
        ++refused;
    };
    // These are the exact independently specified R0 byte mutations. Repair
    // the inner digest for field mutations, not for the inner-digest control.
    for(const auto offset:std::array<std::size_t,15>{0,8,10,12,13,16,24,32,43,44,136,200,232,279,312}){
        auto q=original;
        const Byte change=offset==12?Byte{255}:offset==43?Byte{255}:offset==279?Byte{128}:Byte{1};
        q[offset]^=change;repair_inner(q);reject(q);
    }
    {
        auto q=original;std::copy_n(q.begin()+72,16,q.begin()+88);
        repair_inner(q);reject(q);
    }
    for(const auto offset:std::array<std::size_t,4>{104,168,264,280}){
        auto q=original;
        std::fill_n(q.begin()+static_cast<std::ptrdiff_t>(offset),
            offset==264?8:32,Byte{});
        repair_inner(q);reject(q);
    }
    {auto q=original;q[352]^=Byte{1};reject(q);}
    const auto short_wire=View(original).first(j::record_bytes-1);
    require(!j::decode_record(short_wire,cg::sha256(short_wire)),"J_TEST_TRUNCATION");
    ++refused;
    std::array<Byte,j::record_bytes+1> extra{};
    std::copy(original.begin(),original.end(),extra.begin());
    require(!j::decode_record(View(extra),cg::sha256(View(extra))),"J_TEST_TRAILING");
    ++refused;
    require(!j::decode_record(View(original),k.wires[1].whole_sha),"J_TEST_EXTERNAL_SHA");
    ++refused;
    require(refused==24,"J_TEST_R0_REFUSALS");
    // Stronger independent geometry controls: repair both nested hashes where
    // applicable, so rejection cannot merely depend on a stale inner digest.
    for(const auto offset:std::array<std::size_t,4>{48,72,88,64}){
        auto q=original;
        std::fill_n(q.begin()+static_cast<std::ptrdiff_t>(offset),offset==64?8:16,Byte{});
        repair_inner(q);reject(q);
    }
    for(const auto offset:std::array<std::size_t,3>{264,272,280}){
        auto q=original;
        std::fill_n(q.begin()+static_cast<std::ptrdiff_t>(offset),offset==280?32:8,Byte{});
        repair_metadata(q);reject(q);
    }
    {
        auto q=original; q[271]|=Byte{128};repair_metadata(q);reject(q);
        q=original;q[279]|=Byte{128};repair_metadata(q);reject(q);
    }
    {
        auto q=k.wires[1].wire;
        std::fill_n(q.begin()+200,32,Byte{});repair_inner(q);reject(q);
        q=k.wires[1].wire;std::copy_n(q.begin()+168,32,q.begin()+200);repair_inner(q);reject(q);
        q=k.wires[1].wire;std::fill_n(q.begin()+232,32,Byte{});repair_inner(q);reject(q);
    }
    require(!j::decode_record(View(original),Digest{}),"J_TEST_ZERO_EXTERNAL");++refused;
    require(refused==37,"J_TEST_DECODE_TOTAL");
    return refused;
}
std::size_t encoder_refusals(const Known& k) {
    const auto& first=k.records[0];const auto& staged=k.records[1];
    std::size_t refused=0;
    const auto bad=[&](const j::Record& r){
        require(!j::encode_record(r),"J_TEST_ENCODE_REFUSE");++refused;
    };
    {auto q=first;q.stage=j::Stage{};bad(q);}
    {auto q=first;q.stage=static_cast<j::Stage>(255);bad(q);}
    {auto q=first;q.prior_generation=0;bad(q);}
    {auto q=first;q.prior_generation=64;bad(q);}
    {auto q=first;q.logical_extent=cg::max_logical+1;bad(q);}
    {auto q=first;q.identity.volume={};bad(q);}
    {auto q=first;q.identity.serial=0;bad(q);}
    {auto q=first;q.identity.view={};bad(q);}
    {auto q=first;q.identity.root={};bad(q);}
    {auto q=first;q.identity.root=q.identity.view;bad(q);}
    {auto q=first;q.metadata.creation=0;bad(q);}
    {auto q=first;q.metadata.last_write=std::numeric_limits<std::uint64_t>::max();bad(q);}
    {auto q=first;q.metadata.acl_sha={};bad(q);}
    {auto q=first;q.logical_sha={};bad(q);}
    {auto q=first;q.prior_authority={};bad(q);}
    {auto q=first;q.next_authority=staged.next_authority;bad(q);}
    {auto q=first;q.previous_record=staged.previous_record;bad(q);}
    {auto q=staged;q.next_authority={};bad(q);}
    {auto q=staged;q.next_authority=q.prior_authority;bad(q);}
    {auto q=staged;q.previous_record={};bad(q);}
    require(refused==20,"J_TEST_ENCODE_TOTAL");
    return refused;
}
std::size_t chain_refusals(const Known& k) {
    const auto rows=k.witnesses();
    std::size_t refused=0;
    // R0 directed geometry, all individual wire/expected-digest pairs valid.
    const std::array<std::pair<std::size_t,std::size_t>,4> pairs{{
        {0,2},{1,1},{3,1},{2,4}}};
    for(const auto& [a,b]:pairs){
        const std::array<j::Witness,2> bad{rows[a],rows[b]};
        expect_hold(j::inspect_history(bad,anchor(k,b,2,k.records[1].next_authority)),
                    j::HoldReason::chain);++refused;
    }
    // Individually canonical, re-encoded records must still fail predecessor
    // binding, same identity, chosen metadata, body or authority joins.
    const auto staged=[&](j::Record changed){
        const auto wire=issued(changed);
        const std::array<j::Witness,2> bad{rows[0],{View(wire.wire),wire.whole_sha}};
        auto a=anchor(k,1,1,k.records[0].prior_authority);
        a.expected_tail=wire.whole_sha;
        expect_hold(j::inspect_history(bad,a),j::HoldReason::chain);++refused;
    };
    {auto q=k.records[1];q.previous_record=label("different-predecessor");staged(q);}
    {auto q=k.records[1];q.identity.serial+=1;staged(q);}
    {auto q=k.records[1];q.identity.root[0]^=Byte{1};staged(q);}
    {auto q=k.records[1];q.logical_extent+=1;staged(q);}
    {auto q=k.records[1];q.logical_sha=label("different-body");staged(q);}
    {auto q=k.records[1];q.metadata.creation+=1;staged(q);}
    {auto q=k.records[1];q.metadata.last_write+=1;staged(q);}
    {auto q=k.records[1];q.metadata.acl_sha=label("different-acl");staged(q);}
    {auto q=k.records[1];q.prior_authority=label("different-prior");staged(q);}
    {
        auto q=k.records[2];q.next_authority=label("different-next");
        const auto wire=issued(q);
        const std::array<j::Witness,3> bad{rows[0],rows[1],{View(wire.wire),wire.whole_sha}};
        auto a=anchor(k,2,2,q.next_authority);a.expected_tail=wire.whole_sha;
        expect_hold(j::inspect_history(bad,a),j::HoldReason::chain);++refused;
    }
    {
        auto q=k.records[4];q.prior_authority=label("different-cross-generation");
        const auto wire=issued(q);auto bad=rows;
        bad[4]={View(wire.wire),wire.whole_sha};
        auto a=anchor(k,4,2,q.prior_authority);a.expected_tail=wire.whole_sha;
        expect_hold(j::inspect_history(bad,a),j::HoldReason::chain);++refused;
    }
    require(refused==15,"J_TEST_CHAIN_TOTAL");
    return refused;
}
std::size_t anchor_refusals(const Known& k){
    const auto rows=k.witnesses();
    const auto good=anchor(k,4,2,k.records[4].prior_authority);
    std::size_t refused=0;
    const auto check=[&](j::ExternalAnchor a,j::HoldReason reason){
        expect_hold(j::inspect_history(rows,a),reason);++refused;
    };
    {auto a=good;a.identity.serial=0;check(a,j::HoldReason::anchor);}
    {auto a=good;a.identity.serial+=1;check(a,j::HoldReason::chain);}
    {auto a=good;a.genesis_prior={};check(a,j::HoldReason::anchor);}
    {auto a=good;a.genesis_prior=label("wrong-genesis");check(a,j::HoldReason::chain);}
    {auto a=good;a.expected_tail={};check(a,j::HoldReason::anchor);}
    {auto a=good;a.expected_tail=k.wires[3].whole_sha;check(a,j::HoldReason::chain);}
    {auto a=good;a.current_authority={};check(a,j::HoldReason::anchor);}
    {auto a=good;a.current_authority=label("wrong-current");check(a,j::HoldReason::current_mismatch);}
    {auto a=good;a.current_generation=0;check(a,j::HoldReason::anchor);}
    {auto a=good;a.current_generation=65;check(a,j::HoldReason::anchor);}
    {auto a=good;a.current_generation=1;check(a,j::HoldReason::current_mismatch);}
    {
        auto bad=rows;bad[1].expected_whole=k.wires[0].whole_sha;
        expect_hold(j::inspect_history(bad,good),j::HoldReason::record);++refused;
    }
    {
        auto bad=rows;auto wire=k.wires[2].wire;wire[312]^=Byte{1};
        bad[2].wire=View(wire);
        expect_hold(j::inspect_history(bad,good),j::HoldReason::record);++refused;
    }
    expect_hold(j::inspect_history({},good),j::HoldReason::empty_or_excessive);++refused;
    expect_hold(j::inspect_history(std::span<const j::Witness>(rows).last(1),good),
        j::HoldReason::chain);++refused;
    require(refused==15,"J_TEST_ANCHOR_TOTAL");
    return refused;
}
Digest cap_authority(std::uint64_t generation) {
    std::array<Byte,8> body{};
    cg::put(Mut(body),0,8,generation);return cg::sha256(View(body));
}
std::size_t maximum_tests(){
    // Exact 63 transactions/252 records. Synthetic detached expectations only,
    // no actual files or reservation. Positive last unsaturated prefix and a
    // valid-but-saturated full prefix, then independent damage/overflow holds.
    std::vector<j::Encoded> wires(j::max_records);
    std::array<j::Witness,j::max_records+1> rows{};
    const auto first=fixed_first();
    auto r=first;r.logical_extent=0;r.logical_sha=cg::sha256(View{});
    std::size_t i=0;
    for(std::uint64_t gen=1;gen<cg::persistent::max_generations;++gen){
        r.prior_generation=gen;r.prior_authority=cap_authority(gen);
        for(unsigned stage=1;stage<=4;++stage){
            r.stage=static_cast<j::Stage>(stage);
            r.next_authority=stage==1?Digest{}:cap_authority(gen+1);
            if(i!=0)r.previous_record=wires[i-1].whole_sha;
            wires[i]=issued(r);
            rows[i]={View(wires[i].wire),wires[i].whole_sha};++i;
        }
    }
    require(i==j::max_records,"J_TEST_CAP_GENERATE");
    j::ExternalAnchor a{r.identity,cap_authority(1),wires[j::max_records-2].whole_sha,
        64,cap_authority(64)};
    expect_dirty(j::inspect_history(std::span<const j::Witness>(rows).first(j::max_records-1),a),
        j::max_records-1,j::Stage::externally_retained,64);
    a.expected_tail=wires.back().whole_sha;
    expect_hold(j::inspect_history(std::span<const j::Witness>(rows).first(j::max_records),a),
        j::HoldReason::saturated);
    rows.back()=rows[0];
    expect_hold(j::inspect_history(rows,a),j::HoldReason::empty_or_excessive);
    auto bad=rows;
    bad[j::max_records-1].expected_whole=Digest{};
    expect_hold(j::inspect_history(std::span<const j::Witness>(bad).first(j::max_records),a),
        j::HoldReason::record);
    bad=rows;bad[100].expected_whole=Digest{};
    expect_hold(j::inspect_history(std::span<const j::Witness>(bad).first(j::max_records),a),
        j::HoldReason::record);
    // Geometry pricing is separate from real allocation or admission.
    require(j::max_records==252 && j::max_index_bytes==96768 &&
        j::modeled_named_4k_cap==1032192 && j::modeled_transaction_4k==16384,
        "J_TEST_CAP_PRICE");
    return 6;
}
} // namespace

int main(){
    try{
        const auto k=known_answers();
        snapshot_lifetime(k);
        const auto cuts=cut_tests(k);
        const auto decoded=decoder_refusals(k),encoded=encoder_refusals(k);
        const auto chain=chain_refusals(k),anchors=anchor_refusals(k),maximum=maximum_tests();
        std::cout<<"FLITZ_CLEAN_DIRTY_WRITEBACK_JOURNAL PASS wire_kat=5 bytes="<<j::record_bytes
            <<" owned_snapshot=1 cuts="<<cuts<<" dirty=5 hold=5 decode_refused="<<decoded
            <<" encode_refused="<<encoded<<" chain_refused="<<chain
            <<" anchor_refused="<<anchors<<" max_controls="<<maximum
            <<" max_records="<<j::max_records<<" max_wire="<<j::max_index_bytes
            <<" named_4k="<<j::modeled_named_4k_cap<<" txn_4k="<<j::modeled_transaction_4k
            <<" auto_promote=0 clean_authority=0 mark=0 reclaim=0 delete=0 native=0 physical=0\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
