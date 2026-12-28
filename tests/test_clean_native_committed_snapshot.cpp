// Original read-only fixed synthetic committed snapshot observer fixture.
// No producer, owner data or raw authority relay.
#include "clean_native_committed_snapshot.hpp"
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
namespace cs=np::cs;
namespace sj=np::sj;
namespace dj=np::dj;
using np::External;
using np::SnapshotCounts;
using np::SnapshotMode;
void check(bool x){ct::need(x,"SNAP_TEST_CONTROL");}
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


void pipe_text(std::string_view text){
    check(!text.empty()&&text.size()<=1024);HANDLE pipe=GetStdHandle(STD_OUTPUT_HANDLE);
    check(pipe!=INVALID_HANDLE_VALUE&&pipe!=nullptr&&GetFileType(pipe)==FILE_TYPE_PIPE);
    DWORD actual=0;const DWORD expected=static_cast<DWORD>(text.size());
    ct::win(WriteFile(pipe,text.data(),expected,&actual,nullptr),"SNAP_PIPE");check(actual==expected);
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


// Deliberate preflight refusals issue no fixture root operation. The fixed
// token's positive and 35 pure refusals are in the separate portable test.
int preflight(){
    const std::array<cc::Anchor,2> anchors{initial_anchor(),next_anchor()};
    External sample{};sample.outer.volume=sample.vault.volume=sample.index.volume=0x0123456789abcdefULL;
    sample.outer.key.fill(1);sample.vault.key.fill(2);sample.index.key.fill(3);
    sample.first.fill(4);sample.tail.fill(5);
    std::size_t refused=0;SnapshotCounts fresh{};
    auto expect=[&](auto&& fn,std::string_view phase){
        try{fn();}
        catch(const ct::Failure& fault){check(fault.phase==phase);++refused;return;}
        ct::stop("SNAP_PREFLIGHT_REFUSAL");
    };
    expect([&]{static_cast<void>(np::observe_snapshot({}, "",anchors,SnapshotMode::retained_current,fresh));},
        "PVA_EXTERNAL_SHAPE");
    auto changed=anchors;changed[1].generation=3;
    expect([&]{static_cast<void>(np::observe_snapshot(sample,"",changed,SnapshotMode::retained_current,fresh));},
        "PVA_FIXED_ANCHOR");
    expect([&]{static_cast<void>(np::observe_snapshot(sample,"",anchors,static_cast<SnapshotMode>(255),fresh));},
        "SNAP_MODE");
    expect([&]{static_cast<void>(np::observe_snapshot(sample,"",anchors,SnapshotMode::reviewed_prior,fresh));},
        "SNAP_JOURNAL_TOKEN");
    SnapshotCounts dirty{};dirty.journal_reads=1;
    expect([&]{static_cast<void>(np::observe_snapshot(sample,"",anchors,SnapshotMode::reviewed_tail,dirty));},
        "SNAP_FRESH_COUNTS");
    check(refused==5&&fresh==SnapshotCounts{}&&dirty.journal_reads==1);
    pipe_text("FLITZ_CLEAN_NATIVE_SNAPSHOT_PREFLIGHT_R1 PASS refused=5 root_open=0 owner_data=0\n");
    return 0;
}
int consumer(std::wstring_view mode,wchar_t** argv){
    constexpr std::array<std::size_t,6> widths{16,32,32,32,64,64};
    std::string persistent(np::auth_tag);
    for(std::size_t i=0;i<widths.size();++i){
        persistent.push_back(' ');persistent+=checked_hex_argument(argv[i+2],widths[i]);
    }
    persistent.push_back('\n');const auto external=np::decode_external(persistent);
    std::string journal(sj::tag);
    for(std::size_t i=0;i<sj::widths.size();++i){
        journal.push_back(' ');journal+=checked_hex_argument(argv[i+8],sj::widths[i]);
    }
    journal.push_back('\n');check(journal.size()==sj::wire_extent);
    const bool current=mode==L"--retained-current",prior=mode==L"--reviewed-prior";
    check(current||prior||mode==L"--reviewed-tail");
    const auto request=current?SnapshotMode::retained_current:
        prior?SnapshotMode::reviewed_prior:SnapshotMode::reviewed_tail;
    const auto selected=prior?1U:2U;
    const std::array<cc::Anchor,2> anchors{initial_anchor(),next_anchor()};
    SnapshotCounts counts{};
    auto snapshot=np::observe_snapshot(external,journal,anchors,request,counts);
    const auto typed=snapshot.receipt();
    if(!snapshot.has_snapshot()){
        std::fprintf(stderr,"FLITZ_CLEAN_NATIVE_SNAPSHOT_R1 HOLD phase=PORTABLE_SELECTION reason=%u journal=%u vault=%u "
            "no_retry=1 no_delete=1 native_handles_known_close=1 process_close=UNOBSERVED successor=NO\n",
            static_cast<unsigned>(typed.reason),static_cast<unsigned>(typed.journal_reason),
            static_cast<unsigned>(typed.vault_reason));
        return 78;
    }
    check(typed.reason==cs::Reason::none&&typed.journal_reason==dj::HoldReason::none&&
        typed.vault_reason==pv::Reason::none&&typed.selected==selected&&typed.tail==2&&typed.logical_extent==135173&&
        typed.verified_journal_records==3&&typed.journal_tail_stage==dj::Stage::externally_retained&&
        typed.selected_authority==(prior?external.first:external.tail)&&typed.tail_authority==external.tail&&
        typed.needs_fresh_revalidation&&typed.read_only&&typed.no_delete&&
        typed.decision==(current?cs::Decision::retained_current_dirty_read_only:
            prior?cs::Decision::explicitly_reviewed_prior_read_only:cs::Decision::explicitly_reviewed_tail_read_only));
    check(counts.joined_identities==15&&counts.vault.body_reads==10&&counts.vault.metadata_only==3&&
        counts.vault.guard_closes==8&&counts.vault.final_named==8&&counts.journal_opens==3&&
        counts.journal_reads==6&&counts.journal_closes==3&&counts.journal_named==3);
    auto raw=raw0();
    if(!prior)for(std::size_t at=0;at<4096;++at)raw[8192+at]=static_cast<cg::Byte>((at*13)%251);
    const auto& anchor=anchors[selected-1];
    check(cg::sha256(cg::View(raw))==anchor.logical_sha&&snapshot.size()==raw.size());
    auto owned=std::move(snapshot);check(!snapshot.has_snapshot()&&owned.has_snapshot());
    cg::LogicalDigest stream(raw.size());std::size_t offset=0,ranges=0,logical_compared=0;
    while(offset<raw.size()){
        const auto n=(std::min)(cg::chunk_bytes,raw.size()-offset);
        const auto bytes=owned.read(offset,n);
        check(bytes.size()==n&&std::equal(bytes.begin(),bytes.end(),raw.begin()+static_cast<std::ptrdiff_t>(offset)));
        stream.append(cg::View(bytes));offset+=n;++ranges;logical_compared+=n;
    }
    check(stream.finish()==anchor.logical_sha&&ranges==3);
    for(const auto start:std::array<std::size_t,2>{cg::chunk_bytes-16,2*cg::chunk_bytes-16}){
        const auto bytes=owned.read(start,32);
        check(bytes.size()==32&&std::equal(bytes.begin(),bytes.end(),raw.begin()+static_cast<std::ptrdiff_t>(start)));
        ++ranges;logical_compared+=32;
    }
    check(owned.read(raw.size(),0).empty());++ranges;
    std::size_t refused=0;
    for(const auto off:std::array<std::size_t,2>{raw.size(),raw.size()+1}){
        try{static_cast<void>(owned.read(off,1));}
        catch(const std::invalid_argument&){++refused;}
    }
    check(ranges==6&&logical_compared==135237&&refused==2&&owned.has_snapshot());
    const std::string head=current?
        "FLITZ_CLEAN_NATIVE_SNAPSHOT_CURRENT_R1 PASS selected=2 mode=RETAINED_CURRENT":
        prior?"FLITZ_CLEAN_NATIVE_SNAPSHOT_PRIOR_R1 PASS selected=1 mode=REVIEWED_PRIOR":
              "FLITZ_CLEAN_NATIVE_SNAPSHOT_TAIL_R1 PASS selected=2 mode=REVIEWED_TAIL";
    pipe_text(head+" tail=2 journal_records=3 identities=15 vault_full=5 journal_full=3 full_reads=16 metadata_only=3 "
        "file_closes=11 final_named=11 ranges=6 logical_compared=135237 range_refused=2 moved_from_empty=1 "
        "dirty=1 read_only=1 no_delete=1 no_fallback=1 known_close=1 mark=0 reclaim=0 provider=0 owner_data=0 product=0\n");
    return 0;
}
} // namespace
int wmain(int argc,wchar_t** argv){
    try{
        hosted();check(argc>=2&&argv&&argv[1]);
        const std::wstring_view mode(argv[1]);
        if(argc==2&&mode==L"--preflight")return preflight();
        if(argc==23&&(mode==L"--retained-current"||mode==L"--reviewed-prior"||mode==L"--reviewed-tail"))
            return consumer(mode,argv);
        ct::stop("SNAP_ARGC");
    }catch(const ct::Failure& f){
        std::fprintf(stderr,"FLITZ_CLEAN_NATIVE_SNAPSHOT_R1 HOLD phase=%s code=0x%08lx no_retry=1 no_delete=1 known_cleanup=0 successor=NO\n",
            f.phase,static_cast<unsigned long>(f.code));return 78;
    }catch(...){
        std::fputs("FLITZ_CLEAN_NATIVE_SNAPSHOT_R1 HOLD phase=UNEXPECTED no_retry=1 no_delete=1 known_cleanup=0 successor=NO\n",stderr);
        return 78;
    }
}
