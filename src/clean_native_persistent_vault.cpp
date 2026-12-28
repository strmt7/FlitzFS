// Original native private persistent external-vault engineering fixture.
// CLOSED synthetic two-generation scope under the hosted runner temp only.
// No owner data, provider registration, delete, overwrite, repair or retry.
#include "clean_native_committed_snapshot.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace flitz::clean_native_persistent {
namespace {
constexpr std::array<const wchar_t*,2> root_names{L"vault",L"index"};
constexpr std::array<const wchar_t*,9> data_names{
    L"g0000000000000001.payload",L"g0000000000000001.manifest",L"g0000000000000001.commit",
    L"g0000000000000002.payload",L"g0000000000000002.manifest",L"g0000000000000002.commit",
    L"g0000000000000003.payload",L"g0000000000000003.manifest",L"g0000000000000003.commit"};
constexpr std::array<const wchar_t*,3> index_names{L"a0000000000000001.auth",
    L"a0000000000000002.auth",L"a0000000000000003.auth"};
constexpr std::array<std::string_view,6> data_ascii{
    "g0000000000000001.payload","g0000000000000001.manifest","g0000000000000001.commit",
    "g0000000000000002.payload","g0000000000000002.manifest","g0000000000000002.commit"};
constexpr std::array<std::string_view,2> index_ascii{"a0000000000000001.auth","a0000000000000002.auth"};
constexpr pv::Correlation correlation{0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,
                                      0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff};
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
class Scope final {
public:
    explicit Scope(bool enable_journal=false):principal(ct::token()),parents(ct::hold_chain(ct::env(L"RUNNER_TEMP"))),
        journal_enabled(enable_journal){
        check(!parents.empty()&&parents.size()+2<=16,"PVA_DEPTH");
        outer.name=child(parents.back(),L"flitz-clean-persistent-native-r1");
    }
    Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
    void ancestors()const{for(const auto& d:parents)ct::repeat_dir(d);}
    void outer_repeat(){ancestors();ct::repeat_owned_dir(outer,principal);}
    void roots_repeat(){
        outer_repeat();roster(outer,root_names,2,true);
        ct::repeat_owned_dir(vault,principal);outer_repeat();ct::repeat_owned_dir(index,principal);
        outer_repeat();ct::repeat_owned_dir(vault,principal);roster(vault,data_names,data_count,false);
        outer_repeat();ct::repeat_owned_dir(index,principal);roster(index,index_names,index_count,false);
        outer_repeat();
    }
    void admit(const FILE_ID_INFO& info){
        const auto value=identity(info);
        check(value.volume==identity(parents.front().key).volume&&ids_used<(journal_enabled?ids.size():11U),"PVA_ID_SCOPE");
        for(const auto& a:parents)check(!ct::same(a.key,info),"PVA_ID_ANCESTOR");
        for(std::size_t i=0;i<ids_used;++i)check(ids[i]!=value,"PVA_ID_ALIAS");
        ids[ids_used++]=value;
    }
    void fresh(){
        ancestors();absent(outer.name,true);ancestors();outer=ct::create_dir(outer.name,principal);
        admit(outer.key);outer_repeat();roster(outer,root_names,0,true);
        auto p=child(outer,root_names[0]);absent(p,true);outer_repeat();vault=ct::create_dir(p,principal);
        admit(vault.key);outer_repeat();roster(outer,root_names,1,true);
        p=child(outer,root_names[1]);absent(p,true);outer_repeat();index=ct::create_dir(p,principal);
        admit(index.key);roots_repeat();
    }
    void existing(const pv::Identity& e_outer,const pv::External& e){
        ancestors();outer=ct::hold_dir(outer.name);admit(outer.key);
        check(identity(outer.key)==e_outer,"PVA_OUTER_ID");outer_repeat();roster(outer,root_names,2,true);
        outer_repeat();vault=ct::hold_dir(child(outer,root_names[0]));admit(vault.key);
        outer_repeat();index=ct::hold_dir(child(outer,root_names[1]));admit(index.key);
        check(identity(vault.key)==e.vault&&identity(index.key)==e.index,"PVA_ROOT_IDS");
        data_count=6;index_count=2;roots_repeat();
    }
    void next_absence(){
        roots_repeat();absent(child(index,index_names[2]));
        for(std::size_t i=6;i<9;++i){roots_repeat();absent(child(vault,data_names[i]));}
        roots_repeat();
    }
    void close_all(){
        roots_repeat();ct::close(index.h);ct::close(vault.h);ct::close(outer.h);
        for(std::size_t at=parents.size();at>0;--at)ct::close(parents[at-1].h);
    }
    ct::Token principal;
    std::vector<ct::Dir> parents;
    ct::Dir outer{INVALID_HANDLE_VALUE,{},{}},vault{INVALID_HANDLE_VALUE,{},{}},index{INVALID_HANDLE_VALUE,{},{}};
    std::array<pv::Identity,15> ids{};std::size_t ids_used{},data_count{},index_count{};
    bool journal_enabled{};
};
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
// A fixed role ordinal interleaves each generation's payload, manifest,
// commit and authority. The authority's native identity is embedded only
// after its sole CREATE_NEW has succeeded. No observed on-disk digest is
// used to mint the externally retained producer anchor.
[[nodiscard]] std::wstring role_path(const Scope& s,std::size_t role){
    check(role<8,"PVA_ROLE");
    if(role%4==3)return child(s.index,index_names[role/4]);
    return child(s.vault,data_names[3*(role/4)+role%4]);
}
void named_repeat(Scope& s,std::size_t role,const Proof& p,Counts& counts){
    s.roots_repeat();
    HANDLE h=ct::opened(role_path(s,role),GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,
                        OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
    repeat_file(h,s.principal,p.mark,p.extent);
    ct::close(h);++counts.final_named;s.roots_repeat();
}
template<class Make>
[[nodiscard]] Proof persist(Scope& s,std::size_t role,Make&& make,Counts& counts){
    check(role==s.data_count+s.index_count&&role<8,"PVA_WRITE_ORDER");
    const auto path=role_path(s,role);
    s.roots_repeat();absent(path);s.roots_repeat();
    auto descriptor=ct::descriptor(s.principal,false);
    SECURITY_ATTRIBUTES security{sizeof(security),descriptor,FALSE};
    HANDLE writer=ct::opened(path,GENERIC_READ|GENERIC_WRITE|READ_CONTROL,0,
        CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,&security);
    auto d=std::exchange(descriptor,nullptr);check(LocalFree(d)==nullptr,"PVA_DESCRIPTOR_FREE");
    const auto birth=ct::ordinary(writer,false,0);repeat_file(writer,s.principal,birth,0);
    s.admit(birth.key);
    const auto body=make(identity(birth.key));const auto sha=digest(cg::View(body));
    const auto written=ct::persist_new_held(writer,s.principal,birth,cg::View(body));
    check(ct::same(written.key,birth.key),"PVA_WRITTEN_ID");
    repeat_file(writer,s.principal,written,body.size());
    ct::close(writer);++counts.writes;
    if(role%4==3)++s.index_count;else ++s.data_count;
    s.roots_repeat();
    HANDLE cold=ct::opened(path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT);
    const auto mark=ct::ordinary(cold,false,extent(body.size()));
    check(ct::same(mark.key,birth.key),"PVA_COLD_ID");
    cg::Bytes observed(body.size());
    check(read_twice(cold,s.principal,mark,observed)==sha&&observed==body,"PVA_COLD_BODY");
    counts.cold_reads+=2;s.roots_repeat();repeat_file(cold,s.principal,mark,body.size());
    ct::close(cold);++counts.cold_closes;
    const Proof p{mark,body.size(),sha};named_repeat(s,role,p,counts);return p;
}
constexpr std::array<const wchar_t*,3> journal_names{
    L"j0000000000000001.wbj",L"j0000000000000002.wbj",L"j0000000000000003.wbj"};
// This owner is present only for the fixed sibling snapshot fixture. It
// shares the original held ancestor chain and all-identity admission, but
// has an independently supplied directory/row roster and full row digests.
class JournalCapture final {
public:
    JournalCapture(const sj::JournalExpected& expected,SnapshotCounts& totals):
        expected_(expected),totals_(totals){held_.fill(INVALID_HANDLE_VALUE);}
    JournalCapture(const JournalCapture&)=delete;
    JournalCapture& operator=(const JournalCapture&)=delete;
    void open_root(Scope& s){
        s.ancestors();
        root_=ct::hold_dir(child(s.parents.back(),L"flitz-clean-committed-snapshot-journal-r0"));
        s.admit(root_.key);check(identity(root_.key)==expected_.root,"SNAP_JOURNAL_ROOT_ID");
        roots_repeat(s);
    }
    void roots_repeat(Scope& s){
        s.ancestors();ct::repeat_owned_dir(root_,s.principal);
        roster(root_,journal_names,journal_names.size(),false);
        s.ancestors();ct::repeat_owned_dir(root_,s.principal);
    }
    void open_rows(Scope& s){
        for(std::size_t i=0;i<held_.size();++i){
            s.roots_repeat();roots_repeat(s);
            held_[i]=ct::opened(child(root_,journal_names[i]),GENERIC_READ|READ_CONTROL,
                FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
            const auto mark=ct::ordinary(held_[i],false,extent(dj::record_bytes));
            repeat_file(held_[i],s.principal,mark,dj::record_bytes);s.admit(mark.key);
            check(identity(mark.key)==expected_.rows[i],"SNAP_JOURNAL_ROW_ID");
            proof_[i]={mark,dj::record_bytes,{}};++totals_.journal_opens;
        }
    }
    void read_rows(Scope& s){
        for(std::size_t i=0;i<held_.size();++i){
            s.roots_repeat();roots_repeat(s);
            bodies_[i].resize(dj::record_bytes);
            proof_[i].sha=read_twice(held_[i],s.principal,proof_[i].mark,bodies_[i]);
            check(proof_[i].sha==expected_.row_sha[i],"SNAP_JOURNAL_EXTERNAL_BODY");
            totals_.journal_reads+=2;
        }
    }
    void repeat_rows(Scope& s){
        s.roots_repeat();roots_repeat(s);
        for(std::size_t i=0;i<held_.size();++i)
            repeat_file(held_[i],s.principal,proof_[i].mark,proof_[i].extent);
        s.roots_repeat();roots_repeat(s);
    }
    void close_rows_known(){
        for(std::size_t i=held_.size();i>0;--i){ct::close(held_[i-1]);++totals_.journal_closes;}
    }
    void final_named(Scope& s){
        for(std::size_t i=0;i<held_.size();++i){
            s.roots_repeat();roots_repeat(s);
            HANDLE named=ct::opened(child(root_,journal_names[i]),GENERIC_READ|READ_CONTROL,
                FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
            repeat_file(named,s.principal,proof_[i].mark,proof_[i].extent);
            ct::close(named);++totals_.journal_named;
            roots_repeat(s);s.roots_repeat();
        }
    }
    void close_root_known(Scope& s){
        roots_repeat(s);ct::close(root_.h);
    }
    // Called only after all native owners are known closed. The views borrow
    // this nonmovable local owner through the single portable facade call.
    [[nodiscard]] std::array<dj::Witness,3> witnesses()const{
        constexpr std::array<dj::Stage,3> stages{dj::Stage::dirty_capture,
            dj::Stage::immutable_prepared,dj::Stage::externally_retained};
        std::array<dj::Witness,3> rows{};
        for(std::size_t i=0;i<rows.size();++i){
            rows[i]={cg::View(bodies_[i]),expected_.row_sha[i]};
            const auto decoded=dj::decode_record(rows[i].wire,rows[i].expected_whole);
            check(decoded.has_value()&&decoded->fields.stage==stages[i]&&
                decoded->fields.prior_generation==1,"SNAP_FIXED_JOURNAL_STAGE");
        }
        return rows;
    }
private:
    const sj::JournalExpected& expected_;SnapshotCounts& totals_;
    ct::Dir root_{INVALID_HANDLE_VALUE,{},{}};
    std::array<HANDLE,3> held_{};
    std::array<Proof,3> proof_{};
    std::array<cg::Bytes,3> bodies_{};
};
// The capture is never moved: observed spans point into these private bytes
// and remain valid only through the portable selector call. The original
// PERSIST caller and the new snapshot caller use the same observation path.
struct CapturedVault final {
    CapturedVault()=default;
    CapturedVault(const CapturedVault&)=delete;
    CapturedVault& operator=(const CapturedVault&)=delete;
    std::array<cg::Bytes,8> bodies{};
    std::array<pv::ObservedGeneration,2> history{};
    pv::Scope facts{};
};
using Proofs=std::array<Proof,8>;
class Guards final {
public:
    Guards(Scope& s,const Proofs& proofs,std::size_t n,Counts& counts):
        scope(s),proof(proofs),number(n),totals(counts){
        check(n<=held.size(),"PVA_GUARD_CAP");held.fill(INVALID_HANDLE_VALUE);
        for(std::size_t i=0;i<n;++i){
            scope.roots_repeat();
            held[i]=ct::opened(role_path(scope,i),GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,
                OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
            repeat_file(held[i],scope.principal,proof[i].mark,proof[i].extent);
            ++totals.guard_opens;
        }
        repeat();
    }
    Guards(const Guards&)=delete;Guards& operator=(const Guards&)=delete;
    // Explicit, not destructor retirement. Any exception means terminal
    // uncertainty, no successor, no duplicate CloseHandle.
    void repeat(){
        scope.roots_repeat();
        for(std::size_t i=0;i<number;++i){
            repeat_file(held[i],scope.principal,proof[i].mark,proof[i].extent);
            cg::Bytes bytes(proof[i].extent);
            ct::read_verified_held(held[i],scope.principal,proof[i].mark,bytes,proof[i].sha);
            check(digest(cg::View(bytes))==proof[i].sha,"PVA_GUARD_BODY");++totals.guard_reads;
        }
        scope.roots_repeat();
    }
    void close_known(){
        repeat();
        for(std::size_t i=number;i>0;--i){ct::close(held[i-1]);++totals.guard_closes;}
        for(std::size_t i=0;i<number;++i)named_repeat(scope,i,proof[i],totals);
    }
private:
    Scope& scope;const Proofs& proof;std::size_t number;Counts& totals;
    std::array<HANDLE,7> held{};
};
[[nodiscard]] rc::Witness witness(const Proof& p){
    return {p.extent,p.sha,true,true,true,true,true,true};
}
void validate_anchors(const std::array<cc::Anchor,2>& anchors){
    constexpr std::array<std::array<std::string_view,4>,2> expected{{
        {"9e26f5c978ed863bc8bfe9ee2153b47348ec8420d10702a2878dbe0c8c61f6c0",
         "ee349bd4d7ebab87476c3b2585eb58d6df502be0590e5849abd05635bfd93501",
         "a1d56b508d1ef109a4efa2556b7c8b9638fd095581e64bc35f12ad38f4c672fe",
         "1496670258663f73b0c1c0d2c83b59607cf680fbd5f7cd333b18ad5852f75026"},
        {"d9467d23538b7f5dfa6491692b12965edea4d0ff76414929e744cf402284aea1",
         "5cf624790cbae5f36efcdf2209f4cd68772021fd4991c2710f2c12b5b540ad41",
         "af0338179fdcbd6dc189c7e1489912519f818724fed2291e53d03da4941c7c98",
         "219c0df6b6cde45201919a52c9697927fe3bcf5c74025464feddd10dc4bd0239"}}};
    for(std::size_t i=0;i<2;++i){
        const auto& a=anchors[i];const auto& e=expected[i];
        check(a.generation==i+1&&a.logical==135173&&a.manifest_extent==416&&
            a.payload_extent==(i==0?65829U:66073U)&&ct::hex(a.logical_sha)==e[0]&&
            ct::hex(a.manifest_sha)==e[1]&&ct::hex(a.payload_sha)==e[2]&&ct::hex(a.commit_sha)==e[3],
            "PVA_FIXED_ANCHOR");
    }
    check(anchors[0].previous_manifest==cg::Digest{}&&anchors[0].previous_commit==cg::Digest{}&&
        anchors[1].previous_manifest==anchors[0].manifest_sha&&
        anchors[1].previous_commit==anchors[0].commit_sha,"PVA_FIXED_CHAIN");
}
void external_shape(const External& e);
void validate_generations(const std::array<cg::Generation,2>& generation,
                          const std::array<cc::Anchor,2>& anchors){
    validate_anchors(anchors);
    // Both complete synthetic inputs are admitted before any CREATE_NEW or
    // opening of the fixture root. No caller-chosen data can reach disk.
    for(std::size_t i=0;i<2;++i){
        const auto& g=generation[i];const auto& a=anchors[i];
        check(g.payload.size()==a.payload_extent&&g.manifest.size()==a.manifest_extent&&
              g.manifest_sha==a.manifest_sha&&digest(cg::View(g.manifest))==a.manifest_sha&&
              digest(cg::View(g.payload))==a.payload_sha,"PVA_INPUT");
        auto reader=cg::Reader::open(cg::View(g.manifest),cg::View(g.payload),a.generation,
                                     a.manifest_sha,a.previous_manifest);
        cg::verify_logical_digest(reader,a.logical,a.logical_sha);
    }
}
} // namespace
External produce(const std::array<cg::Generation,2>& generation,
    const std::array<cc::Anchor,2>& anchors,Counts& counts){
    check(counts==Counts{},"PVA_FRESH_COUNTS");validate_generations(generation,anchors);
    Scope s;s.fresh();Proofs p{};
    cg::Digest previous_authority{};
    for(std::size_t i=0;i<2;++i){
        const auto& g=generation[i];const auto& a=anchors[i];const auto base=i*4;
        p[base]=persist(s,base,[&](const pv::Identity&){return g.payload;},counts);
        p[base+1]=persist(s,base+1,[&](const pv::Identity&){return g.manifest;},counts);
        {
            Guards guards(s,p,base+2,counts);
            const auto c=rc::issue(g,a.generation,a.previous_commit,a.previous_manifest,
                                   witness(p[base+1]),witness(p[base]));
            check(c.sha==a.commit_sha&&digest(cg::View(c.body))==a.commit_sha,"PVA_COMMIT");
            p[base+2]=persist(s,base+2,[&](const pv::Identity&){
                return cg::Bytes(c.body.begin(),c.body.end());},counts);
            guards.close_known();
        }
        {
            Guards guards(s,p,base+3,counts);
            p[base+3]=persist(s,base+3,[&](const pv::Identity& auth_id){
                const pv::Record r{a.generation,a.logical,a.manifest_extent,a.payload_extent,
                    a.logical_sha,a.manifest_sha,a.payload_sha,a.commit_sha,
                    a.previous_manifest,a.previous_commit,previous_authority,
                    identity(s.vault.key),identity(s.index.key),auth_id,
                    identity(p[base].mark.key),identity(p[base+1].mark.key),identity(p[base+2].mark.key),correlation};
                const auto bytes=pv::encode_record(r);
                return cg::Bytes(bytes.begin(),bytes.end());},counts);
            guards.close_known();
        }
        previous_authority=p[base+3].sha;
    }
    s.next_absence();check(s.ids_used==11,"PVA_PRODUCER_IDS");
    const External external{identity(s.outer.key),identity(s.vault.key),identity(s.index.key),p[3].sha,p[7].sha};
    s.close_all();return external;
}
namespace {
// All native observations and owner retirement precede either portable
// selection. The old entry passes null and retains its exact fixed path.
void capture_vault(Scope& s,const External& external,
    const std::array<cc::Anchor,2>& anchors,std::size_t selected,
    const pv::External& e,Counts& counts,CapturedVault& captured,JournalCapture* journal){
    s.existing(external.outer,e);s.next_absence();
    if(journal)journal->open_root(s);
    auto roots_repeat=[&]{s.roots_repeat();if(journal)journal->roots_repeat(s);};
    auto next_absence=[&]{s.next_absence();if(journal)journal->roots_repeat(s);};
    std::array<HANDLE,8> held{};held.fill(INVALID_HANDLE_VALUE);
    Proofs proof{};auto& bodies=captured.bodies;auto& history=captured.history;
    // Every ordinary file is opened before any file body is read. Each
    // unselected data file holds a read-sharing data handle to exclude
    // conflicting ordinary data opens but no ReadFile/body hash is issued.
    for(std::size_t i=0;i<8;++i){
        const auto& a=anchors[i/4];const auto role=i%4;
        const auto n=role==0?a.payload_extent:role==1?a.manifest_extent:
            role==2?rc::commit_bytes:pv::record_bytes;
        roots_repeat();
        held[i]=ct::opened(role_path(s,i),GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,
                            OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
        const auto mark=ct::ordinary(held[i],false,extent(n));
        repeat_file(held[i],s.principal,mark,n);s.admit(mark.key);
        proof[i]={mark,n,{}};
    }
    if(journal)journal->open_rows(s);
    check(s.ids_used==(journal?15U:11U),"PVA_CONSUMER_IDS");next_absence();
    for(std::size_t i=0;i<8;++i){
        const auto role=i%4;const auto& a=anchors[i/4];
        const bool full=role==3||i/4+1==selected;
        roots_repeat();repeat_file(held[i],s.principal,proof[i].mark,proof[i].extent);
        if(full){
            bodies[i].resize(proof[i].extent);
            proof[i].sha=read_twice(held[i],s.principal,proof[i].mark,bodies[i]);
            const auto& expected=role==0?a.payload_sha:role==1?a.manifest_sha:role==2?a.commit_sha:
                i/4==0?external.first:external.tail;
            check(proof[i].sha==expected,"PVA_EXTERNAL_BODY");counts.body_reads+=2;
        }else ++counts.metadata_only;
    }
    if(journal)journal->read_rows(s);
    // Join all current identities, authored expected extents, exact selected
    // body bytes and observed authority wire bytes while every file guard is held.
    // The portable selector is not allowed to publish a Reader until all
    // known closes and independent final named repeats have subsequently run.
    next_absence();
    for(std::size_t i=0;i<8;++i){
        const auto role=i%4;const auto gen=i/4;const bool full=role==3||gen+1==selected;
        roots_repeat();repeat_file(held[i],s.principal,proof[i].mark,proof[i].extent);
        pv::File observed{};
        observed.name=role==3?index_ascii[gen]:data_ascii[gen*3+role];
        observed.identity=identity(proof[i].mark.key);observed.extent=proof[i].extent;
        observed.private_scope=observed.ordinary_single_link=observed.no_alternate_streams=true;
        observed.own_acl=observed.read_share_only=observed.repeated_mark=true;
        if(full){observed.repeated_body=true;observed.body=cg::View(bodies[i]);}
        if(role==3)history[gen].authority=observed;else history[gen].data[role]=observed;
    }
    if(journal){journal->repeat_rows(s);journal->close_rows_known();}
    for(std::size_t i=8;i>0;--i){ct::close(held[i-1]);++counts.guard_closes;}
    for(std::size_t i=0;i<8;++i){
        if(journal)journal->roots_repeat(s);
        named_repeat(s,i,proof[i],counts);
        auto& f=i%4==3?history[i/4].authority:history[i/4].data[i%4];
        f.known_close=f.final_named_repeat=true;
    }
    if(journal)journal->final_named(s);
    next_absence();auto& facts=captured.facts;
    facts.vault=identity(s.vault.key);facts.index=identity(s.index.key);
    facts.index_roles=s.index_count;facts.data_roles=s.data_count;
    facts.vault_depth=facts.index_depth=s.parents.size()+2;
    facts.private_scope=facts.ordinary_local_ntfs=facts.known_root_chains=facts.root_disjoint=true;
    // The fixture only admits the two fixed separate private children under
    // the hosted runner scratch root; no sync registration or package exists.
    // These are synthetic user-selection facts, not actual user consent.
    facts.outside_projection_and_package=facts.roots_user_selected=facts.own_acl=true;
    facts.exact_rosters=facts.repeated_rosters=facts.all_guards_held_through_join=true;
    facts.next_authority_absent=facts.next_commit_absent=facts.next_payload_absent=facts.next_manifest_absent=true;
    if(journal)journal->close_root_known(s);
    s.close_all();facts.all_known_close=facts.final_named_repeat=true;
}
} // namespace
pv::Selection observe(const External& external,
    const std::array<cc::Anchor,2>& anchors,std::size_t selected,bool negative,Counts& counts){
    check(counts==Counts{},"PVA_FRESH_COUNTS");validate_anchors(anchors);external_shape(external);
    check(selected>=1&&selected<=2&&(!negative||selected==2),"PVA_SELECTION");
    pv::External e{selected==2?pv::Mode::retained_current:pv::Mode::explicit_read_only,
        selected==2?pv::Provenance::independently_retained:pv::Provenance::explicitly_reviewed,
        external.vault,external.index,correlation,static_cast<std::uint64_t>(selected),2,
        selected==2?external.tail:external.first,external.tail};
    Scope s;CapturedVault captured;
    capture_vault(s,external,anchors,selected,e,counts,captured,nullptr);
    if(negative)e.selected_authority_sha[0]=static_cast<cg::Byte>(e.selected_authority_sha[0]^1U);
    return pv::reopen(e,captured.facts,captured.history,{});
}
cs::Snapshot observe_snapshot(const External& external,std::string_view journal_token,
    const std::array<cc::Anchor,2>& anchors,SnapshotMode mode,SnapshotCounts& counts){
    check(counts==SnapshotCounts{},"SNAP_FRESH_COUNTS");validate_anchors(anchors);external_shape(external);
    check(mode==SnapshotMode::retained_current||mode==SnapshotMode::reviewed_prior||
          mode==SnapshotMode::reviewed_tail,"SNAP_MODE");
    const auto parsed=sj::parse(journal_token,{external.outer,external.vault,external.index,external.first,external.tail});
    check(parsed.reason==sj::Reason::none&&parsed.expected.has_value(),"SNAP_JOURNAL_TOKEN");
    const std::size_t selected=mode==SnapshotMode::reviewed_prior?1U:2U;
    const bool retained=mode==SnapshotMode::retained_current;
    const pv::External e{retained?pv::Mode::retained_current:pv::Mode::explicit_read_only,
        retained?pv::Provenance::independently_retained:pv::Provenance::explicitly_reviewed,
        external.vault,external.index,correlation,static_cast<std::uint64_t>(selected),2,
        selected==2?external.tail:external.first,external.tail};
    Scope s(true);CapturedVault captured;JournalCapture journal(*parsed.expected,counts);
    capture_vault(s,external,anchors,selected,e,counts.vault,captured,&journal);
    check(s.ids_used==15&&counts.vault.body_reads==10&&counts.vault.metadata_only==3&&
        counts.vault.guard_closes==8&&counts.vault.final_named==8&&counts.journal_opens==3&&
        counts.journal_reads==6&&counts.journal_closes==3&&counts.journal_named==3,
        "SNAP_CAPTURE_COUNTS");
    counts.joined_identities=s.ids_used;
    const auto rows=journal.witnesses();
    return cs::reopen_read_only({e,parsed.expected->anchor},captured.facts,captured.history,{},rows);
}
namespace {
void external_shape(const External& e){
    check(pv::valid_identity(e.outer)&&pv::valid_identity(e.vault)&&pv::valid_identity(e.index)&&
        e.outer.volume==e.vault.volume&&e.outer.volume==e.index.volume&&e.outer!=e.vault&&
        e.outer!=e.index&&e.vault!=e.index&&pv::valid_digest(e.first)&&pv::valid_digest(e.tail)&&
        e.first!=e.tail,"PVA_EXTERNAL_SHAPE");
}
unsigned nibble(char ch){
    check((ch>='0'&&ch<='9')||(ch>='a'&&ch<='f'),"PVA_HEX");
    return static_cast<unsigned>(ch<='9'?ch-'0':ch-'a'+10);
}
template<std::size_t N> [[nodiscard]] std::array<cg::Byte,N> hex_array(std::string_view text){
    check(text.size()==2*N,"PVA_HEX_EXTENT");std::array<cg::Byte,N> bytes{};
    for(std::size_t i=0;i<N;++i)bytes[i]=static_cast<cg::Byte>(16U*nibble(text[i*2])+nibble(text[i*2+1]));
    return bytes;
}
void append_hex(std::string& out,cg::View body){
    constexpr std::string_view hex="0123456789abcdef";
    for(auto byte:body){out.push_back(hex[byte>>4U]);out.push_back(hex[byte&15U]);}
}
} // namespace
std::string encode_external(const External& e){
    external_shape(e);std::string text(auth_tag);text.push_back(' ');
    constexpr std::string_view hex="0123456789abcdef";
    for(std::size_t i=16;i>0;--i)text.push_back(hex[static_cast<std::size_t>((e.outer.volume>>((i-1)*4U))&15U)]);
    for(const auto& id:std::array{e.outer,e.vault,e.index}){text.push_back(' ');append_hex(text,id.key);}
    for(const auto& d:std::array{e.first,e.tail}){text.push_back(' ');append_hex(text,d);}
    text.push_back('\n');check(text.size()==authority_bytes,"PVA_EXTERNAL_EXTENT");return text;
}
External decode_external(std::string_view text){
    check(text.size()==authority_bytes&&text.substr(0,auth_tag.size())==auth_tag&&text.back()=='\n',
          "PVA_EXTERNAL_TEXT");
    std::size_t at=auth_tag.size();
    auto field=[&](std::size_t n){check(text[at]==' ',"PVA_EXTERNAL_SEPARATOR");++at;
        const auto token=text.substr(at,n);at+=n;return token;};
    std::uint64_t volume=0;for(auto ch:field(16))volume=(volume<<4U)|static_cast<std::uint64_t>(nibble(ch));
    const External e{{volume,hex_array<16>(field(32))},{volume,hex_array<16>(field(32))},
        {volume,hex_array<16>(field(32))},hex_array<32>(field(64)),hex_array<32>(field(64))};
    check(at+1==text.size()&&encode_external(e)==text,"PVA_EXTERNAL_CANONICAL");return e;
}
} // namespace flitz::clean_native_persistent
