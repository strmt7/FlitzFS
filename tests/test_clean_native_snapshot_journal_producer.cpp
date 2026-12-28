// Original separate sterile committed-snapshot journal producer fixture.
// Only the fixed hosted runner-temp sibling is created; no owner data,
// overwrite, delete, provider operation or mark. External producer authority
// remains private to the independently retaining process owner.
#include "clean_native_committed_snapshot.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
namespace np=flitz::clean_native_persistent;
namespace ct=np::ct;
namespace cg=np::cg;
namespace pv=np::pv;
namespace cc=np::cc;
namespace dj=np::dj;
namespace sj=np::sj;
using np::External;
constexpr std::array<const wchar_t*,2> root_names{L"vault",L"index"};
constexpr std::array<const wchar_t*,3> journal_names{
    L"j0000000000000001.wbj",L"j0000000000000002.wbj",L"j0000000000000003.wbj"};
void check(bool good,const char* why){ct::need(good,why);}
[[nodiscard]] pv::Identity identity(const FILE_ID_INFO& native) {
    pv::Identity value{native.VolumeSerialNumber,{}};
    static_assert(sizeof(native.FileId.Identifier)==16);
    std::copy(std::begin(native.FileId.Identifier),std::end(native.FileId.Identifier),value.key.begin());
    check(pv::valid_identity(value),"PVA_ID");return value;
}
[[nodiscard]] DWORD extent(std::size_t n) {
    check(n<=ct::body_extent_cap,"PVA_EXTENT");return static_cast<DWORD>(n);
}
[[nodiscard]] cg::Digest digest(cg::View body) {
    const auto strong=cg::sha256(body);
    check(ct::sha(body.data(),extent(body.size()))==strong,"PVA_DUAL_HASH");
    return strong;
}
[[nodiscard]] std::wstring child(const ct::Dir& d,const wchar_t* leaf){
    auto path=d.name+L"\\"+leaf;
    check(ct::local_name(path),"PVA_PATH");return path;
}
void absent(const std::wstring& path,bool directory=false){
    check(ct::local_name(path),"PVA_PATH");
    HANDLE h=CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES|READ_CONTROL,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
        FILE_FLAG_OPEN_REPARSE_POINT|(directory?FILE_FLAG_BACKUP_SEMANTICS:0U),nullptr);
    if(h!=INVALID_HANDLE_VALUE){ct::close(h);ct::stop("PVA_ABSENT_PRESENT");}
    check(GetLastError()==ERROR_FILE_NOT_FOUND,"PVA_ABSENCE_UNKNOWN");
}
template<std::size_t N>
void roster(const ct::Dir& d,const std::array<const wchar_t*,N>& names,std::size_t n,bool directories){
    check(n<=N,"PVA_ROSTER_CAP");WIN32_FIND_DATAW entry{};
    HANDLE h=FindFirstFileW((d.name+L"\\*").c_str(),&entry);
    if(h==INVALID_HANDLE_VALUE){check(n==0&&GetLastError()==ERROR_FILE_NOT_FOUND,"PVA_ROSTER_OPEN");return;}
    std::array<bool,N> seen{};std::size_t visited=0;bool valid=true;
    for(;;){
        if(std::wcscmp(entry.cFileName,L".")!=0&&std::wcscmp(entry.cFileName,L"..")!=0){
            ++visited;std::size_t at=0;
            while(at<n&&std::wcscmp(entry.cFileName,names[at])!=0)++at;
            if(visited>n||at==n||seen[at]||
                ((entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0)!=directories||
                (entry.dwFileAttributes&ct::bad_attrs)!=0){valid=false;break;}
            seen[at]=true;
        }
        if(!FindNextFileW(h,&entry)){if(GetLastError()!=ERROR_NO_MORE_FILES)valid=false;break;}
    }
    const auto old=std::exchange(h,INVALID_HANDLE_VALUE);ct::win(FindClose(old),"PVA_ROSTER_CLOSE");
    check(valid&&visited==n,"PVA_ROSTER");
}
// Held-file stream query: fixed one-row shape. No path-based stream
// enumeration or ADS body read. Unknown/noncanonical stream facts HOLD.
void unnamed_stream(HANDLE h,DWORD n){
    alignas(LONGLONG) std::array<unsigned char,4096> body{};
    ct::win(GetFileInformationByHandleEx(h,FileStreamInfo,body.data(),
        static_cast<DWORD>(body.size())),"PVA_STREAM_QUERY");
    constexpr std::wstring_view canonical=L"::$DATA";
    constexpr auto off=offsetof(FILE_STREAM_INFO,StreamName);
    static_assert(off+canonical.size()*sizeof(wchar_t)<=4096);
    DWORD next=0,len=0;LARGE_INTEGER size{},allocation{};
    std::memcpy(&next,body.data()+offsetof(FILE_STREAM_INFO,NextEntryOffset),sizeof(next));
    std::memcpy(&len,body.data()+offsetof(FILE_STREAM_INFO,StreamNameLength),sizeof(len));
    std::memcpy(&size,body.data()+offsetof(FILE_STREAM_INFO,StreamSize),sizeof(size));
    std::memcpy(&allocation,body.data()+offsetof(FILE_STREAM_INFO,StreamAllocationSize),sizeof(allocation));
    check(next==0&&len==canonical.size()*sizeof(wchar_t)&&size.QuadPart==n&&
        allocation.QuadPart>=0&&std::memcmp(body.data()+off,canonical.data(),len)==0,
        "PVA_STREAM_SHAPE");
}
struct Proof {ct::Mark mark{};std::size_t extent{};cg::Digest sha{};};
void repeat_file(HANDLE h,ct::Token& principal,const ct::Mark& mark,std::size_t n){
    check(h!=INVALID_HANDLE_VALUE&&h!=nullptr&&GetFileType(h)==FILE_TYPE_DISK,"PVA_FILE_TYPE");
    ct::own_acl(h,principal,false);
    check(ct::stable(mark,ct::ordinary(h,false,extent(n))),"PVA_FILE_MARK");
    unnamed_stream(h,extent(n));
}
[[nodiscard]] cg::Digest read_twice(HANDLE h,ct::Token& principal,const ct::Mark& mark,cg::Bytes& body){
    repeat_file(h,principal,mark,body.size());
    ct::win(SetFilePointerEx(h,ct::li(0),nullptr,FILE_BEGIN),"PVA_SEEK");
    const auto n=extent(body.size());DWORD offset=0;
    while(offset<n){
        DWORD got=0;const DWORD take=(std::min)(static_cast<DWORD>(cg::chunk_bytes),n-offset);
        ct::win(ReadFile(h,body.data()+offset,take,&got,nullptr),"PVA_READ");
        check(got==take,"PVA_READ_EXTENT");offset+=take;
    }
    unsigned char extra=0;DWORD got=1;ct::win(ReadFile(h,&extra,1,&got,nullptr),"PVA_EOF");
    check(got==0,"PVA_EOF");const auto sha=digest(cg::View(body));
    cg::Bytes repeated(body.size());
    ct::read_verified_held(h,principal,mark,repeated,sha);
    check(repeated==body&&digest(cg::View(repeated))==sha,"PVA_BODY_REPEAT");
    repeat_file(h,principal,mark,body.size());return sha;
}
void check(bool good){check(good,"SNAP_PRODUCER_CONTROL");}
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
    check(text.size()==468U+sj::wire_extent);HANDLE pipe=GetStdHandle(STD_OUTPUT_HANDLE);
    check(pipe!=INVALID_HANDLE_VALUE&&pipe!=nullptr&&GetFileType(pipe)==FILE_TYPE_PIPE);
    DWORD actual=0;const DWORD expected=static_cast<DWORD>(text.size());
    ct::win(WriteFile(pipe,text.data(),expected,&actual,nullptr),"SNAP_PRODUCER_PIPE");check(actual==expected);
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


struct ProducerCounts {
    std::size_t writes{},cold_reads{},cold_closes{},initial_named{},guard_opens{},guard_reads{},guard_closes{},final_named{};
};
class JournalScope final {
public:
    explicit JournalScope(const External& external):
        principal(ct::token()),parents(ct::hold_chain(ct::env(L"RUNNER_TEMP"))){
        check(!parents.empty()&&parents.size()+2<=16,"SNAP_PRODUCER_DEPTH");
        ancestors();outer=ct::hold_dir(child(parents.back(),L"flitz-clean-persistent-native-r1"));
        admit(outer.key);check(identity(outer.key)==external.outer,"SNAP_PRODUCER_OUTER");
        ct::repeat_owned_dir(outer,principal);roster(outer,root_names,2,true);
        vault=ct::hold_dir(child(outer,root_names[0]));admit(vault.key);
        ct::repeat_owned_dir(vault,principal);ancestors();ct::repeat_owned_dir(outer,principal);
        index=ct::hold_dir(child(outer,root_names[1]));admit(index.key);
        check(identity(vault.key)==external.vault&&identity(index.key)==external.index,"SNAP_PRODUCER_VAULT_IDS");
        old_roots();root.name=child(parents.back(),L"flitz-clean-committed-snapshot-journal-r0");
    }
    JournalScope(const JournalScope&)=delete;
    JournalScope& operator=(const JournalScope&)=delete;
    void ancestors()const{for(const auto& a:parents)ct::repeat_dir(a);}
    void old_roots(){
        ancestors();ct::repeat_owned_dir(outer,principal);roster(outer,root_names,2,true);
        ct::repeat_owned_dir(vault,principal);ct::repeat_owned_dir(index,principal);
        ancestors();ct::repeat_owned_dir(outer,principal);
    }
    void admit(const FILE_ID_INFO& key){
        const auto value=identity(key);
        check(value.volume==identity(parents.front().key).volume&&used<ids.size(),"SNAP_PRODUCER_ID_SCOPE");
        for(const auto& a:parents)check(!ct::same(a.key,key),"SNAP_PRODUCER_ID_ANCESTOR");
        for(std::size_t i=0;i<used;++i)check(ids[i]!=value,"SNAP_PRODUCER_ID_ALIAS");
        ids[used++]=value;
    }
    void create_root(){
        old_roots();absent(root.name,true);old_roots();
        root=ct::create_dir(root.name,principal);admit(root.key);repeat();
    }
    void repeat(){
        old_roots();ct::repeat_owned_dir(root,principal);
        roster(root,journal_names,written,false);old_roots();ct::repeat_owned_dir(root,principal);
    }
    [[nodiscard]] std::wstring name(std::size_t row)const{
        check(row<journal_names.size(),"SNAP_PRODUCER_ROLE");return child(root,journal_names[row]);
    }
    void close_known(){
        repeat();ct::close(root.h);old_roots();
        ct::close(index.h);ct::close(vault.h);ct::close(outer.h);
        for(std::size_t i=parents.size();i>0;--i)ct::close(parents[i-1].h);
    }
    ct::Token principal;
    std::vector<ct::Dir> parents;
    ct::Dir outer{INVALID_HANDLE_VALUE,{},{}},vault{INVALID_HANDLE_VALUE,{},{}},
        index{INVALID_HANDLE_VALUE,{},{}},root{INVALID_HANDLE_VALUE,{},{}};
    std::array<pv::Identity,7> ids{};std::size_t used{},written{};
};

// The old fixed PERSIST current observation is separately revalidated before
// any new journal creation. All its native owners and the temporary private
// portable Selection retire first. This is not a simultaneous atomic join;
// the later committed snapshot observer checks the authority again.
void verify_prior(const External& external,const std::array<cc::Anchor,2>& anchors){
    np::Counts counts{};auto selected=np::observe(external,anchors,2,false,counts);
    const auto& receipt=selected.receipt();
    check(receipt.decision==pv::Decision::current_selected&&receipt.reason==pv::Reason::none&&
        receipt.selected==2&&receipt.tail==2&&receipt.selected_authority_sha==external.tail&&
        receipt.tail_authority_sha==external.tail&&receipt.no_delete&&selected.has_reader(),
        "SNAP_PRODUCER_PRIOR_AUTHORITY");
    check(counts.body_reads==10&&counts.metadata_only==3&&counts.guard_closes==8&&counts.final_named==8,
        "SNAP_PRODUCER_PRIOR_COUNTS");
    auto raw=raw0();
    for(std::size_t i=0;i<4096;++i)raw[8192+i]=static_cast<cg::Byte>((i*13)%251);
    cg::LogicalDigest stream(raw.size());std::size_t off=0,fragments=0;
    while(off<raw.size()){
        const auto n=(std::min)(cg::chunk_bytes,raw.size()-off);
        const auto b=selected.read(off,n);
        check(b.size()==n&&std::equal(b.begin(),b.end(),raw.begin()+static_cast<std::ptrdiff_t>(off)),
            "SNAP_PRODUCER_PRIOR_BYTES");
        stream.append(cg::View(b));off+=n;++fragments;
    }
    check(fragments==3&&off==135173&&stream.finish()==anchors[1].logical_sha,"SNAP_PRODUCER_PRIOR_LOGICAL");
}

// These are synthetic projection identity and metadata fields, not observed
// NTFS projection fields, an actual ACL, or native timestamp authority.
[[nodiscard]] dj::Identity projection_identity(){
    dj::Identity id{};id.volume.fill(0x11);id.serial=0x1020304050607080ULL;
    id.view.fill(0x21);id.root.fill(0x31);return id;
}
[[nodiscard]] dj::Metadata projection_metadata(){
    constexpr std::array<cg::Byte,5> synthetic_acl{1,3,5,7,9};
    return {132537600000000000ULL,132537600000000001ULL,digest(cg::View(synthetic_acl))};
}
[[nodiscard]] std::array<dj::Encoded,3> authored(const External& external,
        const std::array<cc::Anchor,2>& anchors,dj::ExternalAnchor& expected){
    constexpr std::array<dj::Stage,3> stages{dj::Stage::dirty_capture,
        dj::Stage::immutable_prepared,dj::Stage::externally_retained};
    const auto id=projection_identity();const auto metadata=projection_metadata();
    std::array<dj::Encoded,3> rows{};cg::Digest previous{};
    for(std::size_t i=0;i<rows.size();++i){
        dj::Record row{stages[i],1,anchors[1].logical,id,metadata,anchors[1].logical_sha,
            external.first,i==0?cg::Digest{}:external.tail,previous};
        const auto result=dj::encode_record(row);
        check(result.has_value(),"SNAP_PRODUCER_ENCODE");rows[i]=*result;
        check(digest(cg::View(rows[i].wire))==rows[i].whole_sha,"SNAP_PRODUCER_AUTHORED_DIGEST");
        previous=rows[i].whole_sha;
    }
    check(rows[0].whole_sha!=rows[1].whole_sha&&rows[0].whole_sha!=rows[2].whole_sha&&
        rows[1].whole_sha!=rows[2].whole_sha,
        "SNAP_PRODUCER_DIGEST_ALIAS");
    expected={id,external.first,rows[2].whole_sha,2,external.tail};
    const std::array<dj::Witness,3> witnesses{{
        {cg::View(rows[0].wire),rows[0].whole_sha},{cg::View(rows[1].wire),rows[1].whole_sha},
        {cg::View(rows[2].wire),rows[2].whole_sha}}};
    const auto checked=dj::inspect_history(witnesses,expected);
    check(checked.state==dj::RestartState::dirty_fresh_revalidation_required&&checked.reason==dj::HoldReason::none&&
        checked.verified_records==3&&checked.current_generation==2&&checked.tail_stage==dj::Stage::externally_retained,
        "SNAP_PRODUCER_AUTHORED_CHAIN");
    return rows;
}
void named_repeat(JournalScope& s,std::size_t row,const Proof& proof,ProducerCounts& counts){
    s.repeat();
    HANDLE named=ct::opened(s.name(row),GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    repeat_file(named,s.principal,proof.mark,proof.extent);ct::close(named);
    ++counts.final_named;s.repeat();
}
[[nodiscard]] Proof persist(JournalScope& s,std::size_t row,const dj::Encoded& authored_row,
        ProducerCounts& counts){
    check(row==s.written&&row<journal_names.size(),"SNAP_PRODUCER_WRITE_ORDER");
    const auto path=s.name(row);s.repeat();absent(path);s.repeat();
    auto descriptor=ct::descriptor(s.principal,false);
    SECURITY_ATTRIBUTES security{sizeof(security),descriptor,FALSE};
    HANDLE writer=ct::opened(path,GENERIC_READ|GENERIC_WRITE|READ_CONTROL,0,
        CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,&security);
    auto old=std::exchange(descriptor,nullptr);
    check(LocalFree(old)==nullptr,"SNAP_PRODUCER_DESCRIPTOR_FREE");
    const auto birth=ct::ordinary(writer,false,0);repeat_file(writer,s.principal,birth,0);s.admit(birth.key);
    // Exact independently authored row bytes and digest already fixed before
    // this sole CREATE_NEW. Never derive the expected digest from disk.
    const cg::View body(authored_row.wire);
    check(digest(body)==authored_row.whole_sha,"SNAP_PRODUCER_AUTHORED_REPEAT");
    const auto written=ct::persist_new_held(writer,s.principal,birth,body);
    check(ct::same(written.key,birth.key),"SNAP_PRODUCER_WRITTEN_ID");
    repeat_file(writer,s.principal,written,body.size());
    ct::close(writer);++counts.writes;++s.written;s.repeat();
    HANDLE cold=ct::opened(path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    const auto mark=ct::ordinary(cold,false,extent(body.size()));
    // The writer mark is stable while held. The cold mark can be established
    // only after close; do not assume that native timestamps are final early.
    check(ct::same(mark.key,birth.key),"SNAP_PRODUCER_COLD_ID");
    cg::Bytes observed(body.size());
    check(read_twice(cold,s.principal,mark,observed)==authored_row.whole_sha&&
        std::equal(observed.begin(),observed.end(),body.begin()),"SNAP_PRODUCER_COLD_BODY");
    counts.cold_reads+=2;s.repeat();repeat_file(cold,s.principal,mark,body.size());
    ct::close(cold);++counts.cold_closes;
    const Proof p{mark,body.size(),authored_row.whole_sha};
    // Named confirmation at initial cold close; final named confirmations
    // after the full held group are counted separately.
    s.repeat();HANDLE named=ct::opened(path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,
        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    repeat_file(named,s.principal,p.mark,p.extent);ct::close(named);++counts.initial_named;s.repeat();
    return p;
}
void final_group(JournalScope& s,const std::array<Proof,3>& proof,
        const std::array<dj::Encoded,3>& rows,ProducerCounts& counts){
    std::array<HANDLE,3> held{};held.fill(INVALID_HANDLE_VALUE);
    for(std::size_t i=0;i<held.size();++i){
        s.repeat();held[i]=ct::opened(s.name(i),GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,
            OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
        repeat_file(held[i],s.principal,proof[i].mark,proof[i].extent);++counts.guard_opens;
    }
    for(std::size_t i=0;i<held.size();++i){
        s.repeat();cg::Bytes observed(proof[i].extent);
        check(read_twice(held[i],s.principal,proof[i].mark,observed)==rows[i].whole_sha&&
            std::equal(observed.begin(),observed.end(),rows[i].wire.begin()),"SNAP_PRODUCER_GROUP_BODY");
        counts.guard_reads+=2;
    }
    s.repeat();
    for(std::size_t i=0;i<held.size();++i)repeat_file(held[i],s.principal,proof[i].mark,proof[i].extent);
    s.repeat();
    for(std::size_t i=held.size();i>0;--i){ct::close(held[i-1]);++counts.guard_closes;}
    for(std::size_t i=0;i<held.size();++i)named_repeat(s,i,proof[i],counts);
}
void append_hex(std::string& out,cg::View bytes){
    constexpr std::string_view hex="0123456789abcdef";
    out.push_back(' ');
    for(const auto byte:bytes){out.push_back(hex[byte>>4U]);out.push_back(hex[byte&15U]);}
}
void append_number(std::string& out,std::uint64_t number){
    constexpr std::string_view hex="0123456789abcdef";out.push_back(' ');
    for(std::size_t i=16;i>0;--i)out.push_back(hex[static_cast<std::size_t>((number>>((i-1)*4U))&15U)]);
}
[[nodiscard]] std::string encode_token(const sj::JournalExpected& expected,const External& external){
    std::string text(sj::tag);text.reserve(sj::wire_extent);
    append_number(text,expected.root.volume);append_hex(text,expected.root.key);
    for(const auto& id:expected.rows)append_hex(text,id.key);
    append_hex(text,expected.anchor.identity.volume);append_number(text,expected.anchor.identity.serial);
    append_hex(text,expected.anchor.identity.view);append_hex(text,expected.anchor.identity.root);
    for(const auto& sha:expected.row_sha)append_hex(text,sha);
    append_hex(text,expected.anchor.genesis_prior);append_hex(text,expected.anchor.current_authority);
    append_number(text,expected.anchor.current_generation);text.push_back('\n');
    const auto parsed=sj::parse(text,{external.outer,external.vault,external.index,external.first,external.tail});
    check(parsed.reason==sj::Reason::none&&parsed.expected.has_value(),"SNAP_PRODUCER_TOKEN");
    const auto& got=*parsed.expected;
    check(got.root==expected.root&&got.rows==expected.rows&&got.row_sha==expected.row_sha&&
        got.anchor.identity==expected.anchor.identity&&got.anchor.genesis_prior==expected.anchor.genesis_prior&&
        got.anchor.expected_tail==expected.anchor.expected_tail&&got.anchor.current_generation==expected.anchor.current_generation&&
        got.anchor.current_authority==expected.anchor.current_authority,"SNAP_PRODUCER_TOKEN_REPEAT");
    return text;
}
int producer(wchar_t** argv){
    constexpr std::array<std::size_t,6> widths{16,32,32,32,64,64};
    std::string persistent(np::auth_tag);
    for(std::size_t i=0;i<widths.size();++i){
        persistent.push_back(' ');persistent+=checked_hex_argument(argv[i+2],widths[i]);
    }
    persistent.push_back('\n');const auto external=np::decode_external(persistent);
    const std::array<cc::Anchor,2> anchors{initial_anchor(),next_anchor()};
    sj::JournalExpected expected{};
    // First bind complete authored rows. No native root operation has begun.
    const auto rows=authored(external,anchors,expected.anchor);
    verify_prior(external,anchors);
    JournalScope scope(external);scope.create_root();
    expected.root=identity(scope.root.key);
    std::array<Proof,3> proof{};ProducerCounts counts{};
    for(std::size_t i=0;i<proof.size();++i){
        proof[i]=persist(scope,i,rows[i],counts);
        expected.rows[i]=identity(proof[i].mark.key);
        // This is the prior authored digest, never the cold observed digest.
        expected.row_sha[i]=rows[i].whole_sha;
    }
    check(scope.used==7&&scope.written==3,"SNAP_PRODUCER_IDENTITIES");
    final_group(scope,proof,rows,counts);
    check(counts.writes==3&&counts.cold_reads==6&&counts.cold_closes==3&&counts.initial_named==3&&counts.guard_opens==3&&
        counts.guard_reads==6&&counts.guard_closes==3&&counts.final_named==3,"SNAP_PRODUCER_COUNTS");
    scope.close_known();
    // Private caller relay only, after all known native closes. The parent
    // must independently retain it only after the process and pipe owners
    // close. This fixture does not establish durable external storage.
    const auto token=encode_token(expected,external);
    pipe_text("FLITZ_CLEAN_NATIVE_SNAPSHOT_JOURNAL_PRODUCER_R1 PASS rows=3 prior_current_verified=1 "
        "prior_full_reads=10 prior_metadata_only=3 prior_closes=8 prior_named=8 prior_fragments=3 "
        "identities=7 writer_flush_close=3 cold_reads=6 cold_closes=3 initial_named=3 "
        "guard_opens=3 guard_reads=6 guard_closes=3 final_named=3 token_bytes=631 "
        "authored_digest=1 synthetic_projection=1 known_close=1 no_delete=1 no_overwrite=1 mark=0 "
        "physical_powerloss=0 provider=0 owner_data=0 product=0\n"+token);
    return 0;
}
} // namespace
int wmain(int argc,wchar_t** argv){
    try{
        hosted();check(argc==8&&argv&&argv[1]&&std::wstring_view(argv[1])==L"--produce-journal");
        return producer(argv);
    }catch(const ct::Failure& fault){
        std::fprintf(stderr,"FLITZ_CLEAN_NATIVE_SNAPSHOT_JOURNAL_PRODUCER_R1 HOLD phase=%s code=0x%08lx no_retry=1 no_delete=1 known_cleanup=0 successor=NO\n",
            fault.phase,static_cast<unsigned long>(fault.code));return 78;
    }catch(...){
        std::fputs("FLITZ_CLEAN_NATIVE_SNAPSHOT_JOURNAL_PRODUCER_R1 HOLD phase=UNEXPECTED no_retry=1 no_delete=1 known_cleanup=0 successor=NO\n",stderr);
        return 78;
    }
}
