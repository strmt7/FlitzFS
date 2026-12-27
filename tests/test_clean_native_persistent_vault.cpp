// Original synthetic native producer/current/explicit-recovery/anchor-HOLD fixture.
// Parent owns redirected pipe and independently retained authority, no raw logs.
#include "clean_native_persistent_vault.hpp"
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

namespace {
namespace np=flitz::clean_native_persistent;
namespace ct=np::ct;
namespace cg=np::cg;
namespace cc=np::cc;
namespace pv=np::pv;
using np::External;
using np::Counts;
using np::auth_tag;
using np::encode_external;
using np::decode_external;
using np::produce;
using np::observe;
void check(bool x){ct::need(x,"PVA_TEST_CONTROL");}
[[nodiscard]] cg::Digest digest(std::string_view text){
    check(text.size()==64);cg::Digest out{};
    auto nibble=[](char c){check((c>='0'&&c<='9')||(c>='a'&&c<='f'));
        return static_cast<unsigned>(c<='9'?c-'0':c-'a'+10);};
    for(std::size_t i=0;i<out.size();++i)
        out[i]=static_cast<cg::Byte>(16U*nibble(text[i*2])+nibble(text[i*2+1]));
    return out;
}
cc::Anchor initial_anchor() {
    return {1, 135173, 416, 65829,
        digest("9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0"),
        digest("ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501"),
        digest("a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe"),
        digest("1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026"),
        cg::Digest{}, cg::Digest{}};
}
cc::Anchor next_anchor() {
    return {2, 135173, 416, 66073,
        digest("d9467d23538b7f5dfa6491692b12965edea4d0ff76414929e744cf402284aea1"),
        digest("5cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41"),
        digest("af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c98"),
        digest("219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239"),
        digest("1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026"), digest("ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501")};
}

cg::Bytes raw0() {
    cg::Bytes body(2 * cg::chunk_bytes + 4101, 0);
    for (std::size_t i = 0; i < cg::chunk_bytes; ++i)
        body[i] = static_cast<cg::Byte>(1 + i % 7);
    std::uint32_t x = 0x9e3779b9U;
    for (std::size_t i = cg::chunk_bytes; i < 2 * cg::chunk_bytes; ++i) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        body[i] = static_cast<cg::Byte>(x & 255U);
    }
    const std::array<cg::Byte, 5> tail{{9, 0, 9, 0, 0}};
    std::copy(tail.begin(), tail.end(), cg::Mut(body).last(5).begin());
    return body;
}


[[nodiscard]] std::array<cg::Generation,2> generations(const std::array<cc::Anchor,2>& anchors){
    const auto old=raw0();auto next=old;
    for(std::size_t at=0;at<4096;++at)next[8192+at]=static_cast<cg::Byte>((at*13)%251);
    return {cg::build_generation(cg::View(old),1,cg::Digest{}),
            cg::build_generation(cg::View(next),2,anchors[0].manifest_sha)};
}
void pipe_text(std::string_view text){
    check(!text.empty()&&text.size()<=1024);HANDLE pipe=GetStdHandle(STD_OUTPUT_HANDLE);
    check(pipe!=INVALID_HANDLE_VALUE&&pipe!=nullptr&&GetFileType(pipe)==FILE_TYPE_PIPE);
    DWORD actual=0;const DWORD expected=static_cast<DWORD>(text.size());
    ct::win(WriteFile(pipe,text.data(),expected,&actual,nullptr),"PVA_PIPE");check(actual==expected);
}
std::string checked_hex_argument(const wchar_t* raw,std::size_t width){
    check(raw!=nullptr&&width>0&&width<=64);std::string result;result.reserve(width);
    for(std::size_t at=0;at<width;++at){
        const auto ch=raw[at];check((ch>=L'0'&&ch<=L'9')||(ch>=L'a'&&ch<=L'f'));
        result.push_back(static_cast<char>(ch));
    }
    check(raw[width]==L'\0');return result;
}
void hosted() {
    check(ct::env(L"GITHUB_ACTIONS") == L"true" &&
          ct::env(L"RUNNER_ENVIRONMENT") == L"github-hosted" &&
          ct::env(L"GITHUB_REPOSITORY") == L"strmt7/FlitzFS" &&
          ct::env(L"RUNNER_OS") == L"Windows" &&
          ct::env(L"RUNNER_ARCH") == L"X64" &&
          ct::env(L"GITHUB_REF") == L"refs/heads/main" &&
          ct::env(L"GITHUB_EVENT_NAME") == L"push" &&
          ct::env(L"GITHUB_RUN_ATTEMPT") == L"1" &&
          ct::env(L"GITHUB_ACTOR") == L"strmt7" &&
          ct::env(L"GITHUB_TRIGGERING_ACTOR") == L"strmt7");
}

void authority_controls(){
    External sample;sample.outer.volume=sample.vault.volume=sample.index.volume=0x0123456789abcdefULL;
    sample.outer.key.fill(1);sample.vault.key.fill(2);sample.index.key.fill(3);
    sample.first.fill(4);sample.tail.fill(5);
    const auto literal="FLITZ_PERSIST_AUTH1 0123456789abcdef 01010101010101010101010101010101 "
        "02020202020202020202020202020202 03030303030303030303030303030303 "
        "0404040404040404040404040404040404040404040404040404040404040404 "
        "0505050505050505050505050505050505050505050505050505050505050505\n";
    const auto body=encode_external(sample);check(body==literal&&decode_external(body)==sample);
    std::size_t refused=0;
    for(std::size_t i=0;i<13;++i){
        auto changed=body;
        switch(i){
        case 0:changed.pop_back();break;
        case 1:changed.push_back('\n');break;
        case 2:changed[auth_tag.size()]='\t';break;
        case 3:changed[0]='f';break;
        case 4:changed[20]='F';break;
        case 5:changed[37]='z';break;
        case 6:changed.replace(20,16,16,'0');break;
        case 7:changed.replace(37,32,32,'0');break;
        case 8:changed.replace(70,32,changed.substr(37,32));break;
        case 9:changed.replace(103,32,changed.substr(70,32));break;
        case 10:changed.replace(136,64,64,'0');break;
        case 11:changed.replace(201,64,64,'0');break;
        case 12:changed.replace(201,64,changed.substr(136,64));break;
        default:ct::stop("PVA_CONTROL");
        }
        try{static_cast<void>(decode_external(changed));}
        catch(const ct::Failure&){++refused;continue;}
        ct::stop("PVA_EXTERNAL_REFUSAL");
    }
    check(refused==13);
}
void preflight_controls(const std::array<cg::Generation,2>& source,
                        const std::array<cc::Anchor,2>& anchors){
    std::size_t refused=0;
    auto expect=[&](auto&& fn,std::string_view phase){
        try{fn();}
        catch(const ct::Failure& fault){check(fault.phase==phase);++refused;return;}
        ct::stop("PVA_PREFLIGHT_REFUSAL");
    };
    auto changed=anchors;changed[1].generation=3;Counts fresh;
    expect([&]{static_cast<void>(produce(source,changed,fresh));},"PVA_FIXED_ANCHOR");
    changed=anchors;changed[1].previous_commit={};
    expect([&]{static_cast<void>(produce(source,changed,fresh));},"PVA_FIXED_CHAIN");
    auto malformed=source;check(!malformed[1].payload.empty());
    malformed[1].payload[0]=static_cast<cg::Byte>(malformed[1].payload[0]^1U);
    expect([&]{static_cast<void>(produce(malformed,anchors,fresh));},"PVA_INPUT");
    const External invalid{};
    expect([&]{static_cast<void>(observe(invalid,anchors,2,false,fresh));},"PVA_EXTERNAL_SHAPE");
    Counts dirty;dirty.writes=1;
    expect([&]{static_cast<void>(produce(source,anchors,dirty));},"PVA_FRESH_COUNTS");
    check(refused==5&&fresh==Counts{}&&dirty.writes==1);
}
int producer(){
    const std::array<cc::Anchor,2> anchors{initial_anchor(),next_anchor()};
    const auto source=generations(anchors);preflight_controls(source,anchors);
    Counts counts;const auto external=produce(source,anchors,counts);
    check(counts.writes==8&&counts.cold_reads==16&&counts.cold_closes==8&&
          counts.guard_opens==18&&counts.guard_reads==36&&counts.guard_closes==18&&counts.final_named==26);
    const auto authority=encode_external(external);check(decode_external(authority)==external);
    const std::string receipt="FLITZ_CLEAN_NATIVE_PERSISTENT_PRODUCER_R1 PASS generations=2 identities=11 "
        "writer_flush_close=8 cold_reads=16 cold_closes=8 guard_open=18 guard_reads=36 guard_close=18 "
        "final_named=26 authority_bytes=266 authority_refused=13 preflight_refused=5 known_close=1 no_delete=1 no_overwrite=1 "
        "physical_powerloss=0 provider=0 owner_data=0\n";
    pipe_text(receipt+authority);return 0;
}
int consumer(std::wstring_view mode,wchar_t** argv){
    constexpr std::array<std::size_t,6> widths{16,32,32,32,64,64};
    std::string text(auth_tag);
    for(std::size_t i=0;i<widths.size();++i){text.push_back(' ');text+=checked_hex_argument(argv[i+2],widths[i]);}
    text.push_back('\n');const auto external=decode_external(text);
    const bool prior=mode==L"--prior-reviewed",negative=mode==L"--hold-anchor";
    check(prior||negative||mode==L"--current");
    const auto selected=prior?1U:2U;
    const std::array<cc::Anchor,2> anchors{initial_anchor(),next_anchor()};
    Counts counts;auto result=observe(external,anchors,selected,negative,counts);
    check(counts.body_reads==10&&counts.metadata_only==3&&counts.guard_closes==8&&counts.final_named==8);
    if(negative){
        check(result.receipt().decision==pv::Decision::hold&&result.receipt().reason==pv::Reason::authority&&
              !result.has_reader()&&result.receipt().no_delete);
        bool read_refused=false,move_refused=false;
        try{static_cast<void>(result.read(0,1));}catch(const std::invalid_argument&){read_refused=true;}
        try{static_cast<void>(std::move(result).take_current_reader());}catch(const std::invalid_argument&){move_refused=true;}
        check(read_refused&&move_refused);
        pipe_text("FLITZ_CLEAN_NATIVE_PERSISTENT_HOLD_R1 PASS deliberate_anchor_hold=1 selected=0 "
            "body_reads=10 metadata_only=3 file_closes=8 final_named=8 read_refused=1 move_refused=1 "
            "no_delete=1 no_fallback=1 known_close=1 prior_flush_evidence=0 provider=0 owner_data=0\n");
        return 0;
    }
    const auto& receipt=result.receipt();const auto& a=anchors[selected-1];
    check(receipt.decision==(prior?pv::Decision::recovery_read_only:pv::Decision::current_selected)&&
        receipt.reason==pv::Reason::none&&receipt.selected==selected&&receipt.tail==2&&
        receipt.indexed==2&&receipt.metadata_only_data==3&&receipt.selected_data==3&&receipt.orphan_roles==0&&
        receipt.selected_authority_sha==(prior?external.first:external.tail)&&receipt.tail_authority_sha==external.tail&&
        receipt.no_delete&&result.has_reader());
    std::optional<cg::Reader> reader;
    if(prior){
        bool refused=false;
        try{static_cast<void>(std::move(result).take_current_reader());}catch(const std::invalid_argument&){refused=true;}
        check(refused&&result.has_reader());
    }else{
        reader.emplace(std::move(result).take_current_reader());
        check(!result.has_reader()&&reader->generation()==a.generation&&reader->manifest_sha()==a.manifest_sha);
        bool refused=false;
        try{static_cast<void>(std::move(result).take_current_reader());}catch(const std::invalid_argument&){refused=true;}
        check(refused);
    }
    cg::LogicalDigest stream(a.logical);std::size_t off=0;
    while(off<a.logical){
        const auto n=(std::min)(cg::chunk_bytes,a.logical-off);
        const auto bytes=prior?result.read(off,n):reader->read(off,n);
        check(bytes.size()==n);stream.append(cg::View(bytes));off+=n;
        ++counts.fragments;counts.logical_bytes+=n;
    }
    check(stream.finish()==a.logical_sha&&counts.fragments==3&&counts.logical_bytes==135173);
    pipe_text(prior?
        "FLITZ_CLEAN_NATIVE_PERSISTENT_PRIOR_R1 PASS selected=1 tail=2 mode=EXPLICIT_READ_ONLY "
        "body_reads=10 metadata_only=3 file_closes=8 final_named=8 fragments=3 logical_compared=135173 "
        "current_move_refused=1 no_delete=1 no_fallback=1 known_close=1 prior_flush_evidence=0 provider=0 owner_data=0\n":
        "FLITZ_CLEAN_NATIVE_PERSISTENT_CURRENT_R1 PASS selected=2 tail=2 mode=RETAINED_CURRENT "
        "body_reads=10 metadata_only=3 file_closes=8 final_named=8 fragments=3 logical_compared=135173 "
        "second_move_refused=1 no_delete=1 no_fallback=1 known_close=1 prior_flush_evidence=0 provider=0 owner_data=0\n");
    return 0;
}
} // namespace
int wmain(int argc,wchar_t** argv){
    try{
        hosted();authority_controls();check(argc>=2&&argv&&argv[1]);
        const std::wstring_view mode(argv[1]);
        if(argc==2&&mode==L"--produce")return producer();
        if(argc==8&&(mode==L"--current"||mode==L"--prior-reviewed"||mode==L"--hold-anchor"))return consumer(mode,argv);
        ct::stop("PVA_ARGC");
    }catch(const ct::Failure& f){
        std::fprintf(stderr,"FLITZ_CLEAN_NATIVE_PERSISTENT_R1 HOLD phase=%s code=0x%08lx no_retry=1 no_delete=1 known_cleanup=0\n",
            f.phase,static_cast<unsigned long>(f.code));return 78;
    }catch(...){
        std::fputs("FLITZ_CLEAN_NATIVE_PERSISTENT_R1 HOLD phase=UNEXPECTED no_retry=1 no_delete=1 known_cleanup=0\n",stderr);
        return 78;
    }
}
