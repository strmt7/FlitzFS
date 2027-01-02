// Original synthetic Windows held-body fixtures for the standalone transport.
// No source/user path, mount, registration, driver install or deletion.
#include "../src/cfapi_standalone_transport.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <limits>
#include <vector>

namespace {
using namespace flitz::standalone_cfapi;
constexpr std::array<DWORD,5> extents{0,1,65536,65537,body_extent_cap};
constexpr std::array<const wchar_t*,5> leaves{L"body0",L"body1",L"body2",L"body3",L"body4"};
constexpr std::array<const char*,5> digests{
    "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    "ab897fbdedfa502b2d839b6a56100887dccdc507555c282e59589e06300a62e2",
    "cb45aa248ac9d49ea78d8ae87ffbbde16b3e8efc437a198803f4934d31fbbd5b",
    "662aca800376fd3bfe3cb4f71265572f697cce369f4049213ff5b392db41b6dd",
    "f552cf60c48ac5b234aef6c6b4c4f0789847305267f7c348a992d0dc38e65830"
};

template<class Action>
void exact_refusal(const char* phase, Action&& action) {
    bool refused=false;
    try{action();}catch(const Failure& failure){
        if(failure.code!=ERROR_INVALID_DATA||std::strcmp(failure.phase,phase)!=0)throw;
        refused=true;
    }
    need(refused,"CONTROL_ACCEPTED");
}


// Pure invented metadata and lexical/custody sequencing controls. No file,
// directory, placeholder, reparse point or device is created or opened.
void path_custody_controls() {
    constexpr DWORD dir=FILE_ATTRIBUTE_DIRECTORY;
    constexpr DWORD reparse=dir|FILE_ATTRIBUTE_REPARSE_POINT;
    constexpr DWORD root=required_cloud_root_state;
    need(classify_directory_metadata(dir,0xA000000Cu,0xffffffffu,false)==DirectoryKind::ordinary&&
         classify_directory_metadata(dir,0x9000001Au,root,true)==DirectoryKind::ordinary,
         "PATH_ORDINARY_UNDEFINED_TAG");
    for(DWORD ordinal=0;ordinal<16;++ordinal){
        const DWORD tag=0x9000001Au|(ordinal<<12u);
        need(classify_directory_metadata(reparse,tag,root,true)==DirectoryKind::cloud_root_candidate&&
             classify_directory_metadata(reparse,tag,permitted_cloud_root_state,true)==DirectoryKind::cloud_root_candidate&&
             classify_directory_metadata(reparse,tag,root,false)==DirectoryKind::refused,
             "PATH_CLOUD_TAG_CONTROL");
    }
    constexpr std::array<DWORD,7> foreign{0xA0000003u,0xA000000Cu,0x80000015u,0x80000017u,
                                          0x9000001Cu,0x9001001Au,0x9000001Bu};
    for(auto tag:foreign)
        need(classify_directory_metadata(reparse,tag,root,true)==DirectoryKind::refused,"PATH_FOREIGN_TAG");
    constexpr std::array<DWORD,7> bad_state{0u,static_cast<DWORD>(CF_PLACEHOLDER_STATE_PLACEHOLDER),
        static_cast<DWORD>(CF_PLACEHOLDER_STATE_SYNC_ROOT),root|static_cast<DWORD>(CF_PLACEHOLDER_STATE_PARTIAL),
        root|static_cast<DWORD>(CF_PLACEHOLDER_STATE_PARTIALLY_ON_DISK),0xffffffffu,root|0x40u};
    for(auto state:bad_state)
        need(classify_directory_metadata(reparse,0x9000001Au,state,true)==DirectoryKind::refused,"PATH_CLOUD_STATE");
    constexpr std::array<DWORD,5> bad_directory{FILE_ATTRIBUTE_OFFLINE,FILE_ATTRIBUTE_DEVICE,
        FILE_ATTRIBUTE_ENCRYPTED,0x00040000u,0x00400000u};
    for(auto bit:bad_directory)
        need(classify_directory_metadata(dir|bit,0,0,false)==DirectoryKind::refused&&
             classify_directory_metadata(reparse|bit,0x9000001Au,root,true)==DirectoryKind::refused,
             "PATH_DIRECTORY_ATTR");
    need(classify_directory_metadata(0,0,0,false)==DirectoryKind::refused&&
         classify_directory_metadata(FILE_ATTRIBUTE_REPARSE_POINT,0x9000001Au,root,true)==DirectoryKind::refused,
         "PATH_DIRECTORY_TYPE");
    for(const wchar_t* name:{L"C:\\normal",L"D:\\COM10\\Program Files",L"C:\\abc\\NULx.txt",L"E:\\.hidden\\LPT10"})
        need(local_name(name),"PATH_LEXICAL_POSITIVE");
    constexpr std::array<const wchar_t*,13> refused{L"C:\\CON",L"C:\\safe\\AUX",L"C:\\nUl.tar.gz",
        L"C:\\PRN",L"C:\\coM9.ext",L"C:\\LPT1.txt",L"C:\\COM1 .txt",L"C:\\ CON.txt",
        L"C:\\safe\\..\\leaf",L"\\\\server\\share",L"C:\\a:stream",L"C:\\a\\\\b",L"C:\\a.\\b"};
    for(const auto* name:refused){
        need(!local_name(name),"PATH_LEXICAL_REFUSED");
        unsigned contact=0;
        auto rejoin=[&](){++contact;};
        auto append=[&](const std::wstring&){++contact;};
        exact_refusal("ROOT_LEXICAL",[&](){walk_local_directory_prefixes(name,rejoin,append);});
        need(contact==0,"PATH_LEXICAL_NO_CONTACT");
    }
    std::wstring too_deep=L"C:\\";
    for(unsigned i=0;i<32;++i){if(i)too_deep+=L'\\';too_deep+=L'a';}
    {
        unsigned contact=0;
        auto rejoin=[&](){++contact;};
        auto append=[&](const std::wstring&){++contact;};
        exact_refusal("ROOT_LEXICAL",[&](){walk_local_directory_prefixes(too_deep,rejoin,append);});
        need(contact==0,"PATH_DEPTH_NO_CONTACT");
    }
    const std::wstring path=L"C:\\one\\two\\three";
    const std::vector<std::wstring> expected{L"C:\\one",L"C:\\one\\two",L"C:\\one\\two\\three"};
    {
        unsigned joins=0;
        std::vector<std::wstring> opened;
        auto rejoin=[&](){++joins;};
        auto append=[&](const std::wstring& name){opened.push_back(name);};
        walk_local_directory_prefixes(path,rejoin,append);
        need(joins==6&&opened==expected,"PATH_PREFIX_ROSTER");
    }
    for(unsigned fail_at=1;fail_at<=6;++fail_at){
        unsigned joins=0;
        std::vector<std::wstring> opened;
        auto rejoin=[&](){if(++joins==fail_at)stop("INVENTED_PARENT_DRIFT");};
        auto append=[&](const std::wstring& name){opened.push_back(name);};
        exact_refusal("INVENTED_PARENT_DRIFT",[&](){walk_local_directory_prefixes(path,rejoin,append);});
        need(joins==fail_at&&opened.size()==fail_at/2u&&
             std::equal(opened.begin(),opened.end(),expected.begin()),"PATH_PREFIX_NO_SUCCESSOR");
    }
}

void outer_roster(const Dir& outer) {
    WIN32_FIND_DATAW entry{};
    HANDLE search=FindFirstFileW((outer.name+L"\\*").c_str(),&entry);
    need(search!=INVALID_HANDLE_VALUE,"OUTER_ROSTER_OPEN");
    std::array<bool,leaves.size()> seen{};
    unsigned count=0;
    bool valid=true;
    for(;;){
        if(std::wcscmp(entry.cFileName,L".")!=0&&std::wcscmp(entry.cFileName,L"..")!=0){
            ++count;
            bool matched=false;
            for(std::size_t i=0;i<leaves.size();++i){
                if(std::wcscmp(entry.cFileName,leaves[i])==0){
                    matched=true;
                    if(seen[i]||!(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||
                        (entry.dwFileAttributes&bad_attrs)!=0)valid=false;
                    seen[i]=true;
                }
            }
            if(!matched||count>leaves.size())valid=false;
            if(count>leaves.size())break;
        }
        if(!FindNextFileW(search,&entry)){
            if(GetLastError()!=ERROR_NO_MORE_FILES)valid=false;
            break;
        }
    }
    win(FindClose(search),"OUTER_ROSTER_CLOSE");
    need(valid&&count==leaves.size()&&std::all_of(seen.begin(),seen.end(),[](bool b){return b;}),"OUTER_ROSTER");
}

int run(){
    need(env(L"GITHUB_ACTIONS")==L"true"&&env(L"RUNNER_ENVIRONMENT")==L"github-hosted"&&
        env(L"GITHUB_REPOSITORY")==L"strmt7/FlitzFS"&&env(L"RUNNER_OS")==L"Windows"&&env(L"RUNNER_ARCH")==L"X64","HOSTED_SCOPE");
    path_custody_controls();
    Token t=token();
    const auto temp=env(L"RUNNER_TEMP");
    auto chain=hold_chain(temp);
    Dir outer=create_dir(temp+L"\\flitz-cfapi-standalone-held-body-r1",t);
    need(outer.key.VolumeSerialNumber==chain.back().key.VolumeSerialNumber,"OUTER_VOLUME");
    for(const auto& ancestor:chain)need(!same(ancestor.key,outer.key),"OUTER_ANCESTRY");
    members(outer.name,nullptr);
    // Exact oversize controls stop before accessing either invalid native handle.
    {
        std::vector<unsigned char> excess(static_cast<std::size_t>(body_extent_cap)+1u,0);
        const Mark empty{};
        const Digest digest{};
        exact_refusal("GENERATION_EXTENT_CAP",[&]{
            (void)persist_new_held(INVALID_HANDLE_VALUE,t,empty,excess);
        });
        exact_refusal("GENERATION_EXTENT_CAP",[&]{
            read_verified_held(INVALID_HANDLE_VALUE,t,empty,excess,digest);
        });
    }
    std::array<FILE_ID_INFO,10> identities{};
    std::size_t identity_count=0;
    auto unique=[&](const FILE_ID_INFO& key){
        need(key.VolumeSerialNumber==outer.key.VolumeSerialNumber&&!same(key,outer.key),"FIXTURE_VOLUME");
        for(const auto& ancestor:chain)need(!same(ancestor.key,key),"FIXTURE_ANCESTRY");
        for(std::size_t i=0;i<identity_count;++i)need(!same(identities[i],key),"FIXTURE_ALIAS");
        need(identity_count<identities.size(),"FIXTURE_ID_CAP");
        identities[identity_count++]=key;
    };
    unsigned refusals=2;
    // These controls are refused before native hash/transfer invocation. The
    // exact empty SHA-256 also exercises a null caller pointer with zero extent.
    need(hex(sha(nullptr,0))==digests[0],"HASH_EMPTY_CONTROL");
    const unsigned char one=1;
    exact_refusal("HASH_INPUT_CAP",[&]{(void)sha(&one,body_extent_cap+1u);});
    exact_refusal("HASH_INPUT_POINTER",[&]{(void)sha(nullptr,1);});
    refusals+=2;
    const CF_CALLBACK_INFO callback{};
    const Body transfer_body{};
    constexpr std::array<Range,8> invalid_ranges{{{-1,4096},{65536,4096},{0,0},{0,-1},
        {61440,8192},{1,4096},{0,1},{0,(std::numeric_limits<LONGLONG>::max)()}}};
    for(const auto& range:invalid_ranges){
        need(transfer(callback,&transfer_body,range)==E_INVALIDARG&&
            transfer(callback,nullptr,range)==E_INVALIDARG,"TRANSFER_RANGE_CONTROL");
        refusals+=2;
    }
    for(std::size_t ordinal=0;ordinal<extents.size();++ordinal){
        const DWORD extent=extents[ordinal];
        Dir dir=create_dir(outer.name+L"\\"+leaves[ordinal],t);
        unique(dir.key);
        members(dir.name,nullptr);
        const auto path=dir.name+L"\\payload.bin";
        std::vector<unsigned char> input(extent),cold(extent,0xa5);
        for(DWORD i=0;i<extent;++i)input[i]=static_cast<unsigned char>((37ull*i+19ull*ordinal+11ull*(i/4096u))&255ull);
        const unsigned char zero=0;
        const auto digest=sha(extent?input.data():&zero,extent);
        need(hex(digest)==digests[ordinal],"BODY_KAT");
        auto s=descriptor(t,false);
        SECURITY_ATTRIBUTES sa{sizeof(sa),s,FALSE};
        HANDLE writer=opened(path,GENERIC_READ|GENERIC_WRITE|READ_CONTROL,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,&sa);
        need(LocalFree(s)==nullptr,"FIXTURE_DESCRIPTOR_FREE");
        own_acl(writer,t,false);
        const auto birth=ordinary(writer,false,0);
        unique(birth.key);
        const auto written=persist_new_held(writer,t,birth,input);
        need(same(birth.key,written.key),"FIXTURE_WRITTEN_ID");
        close(writer);
        // An independent file object (not DuplicateHandle); close before next role.
        HANDLE reader=opened(path,GENERIC_READ|READ_CONTROL,FILE_SHARE_READ,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT);
        own_acl(reader,t,false);
        const auto mark=ordinary(reader,false,extent);
        need(same(mark.key,written.key),"FIXTURE_REOPEN_ID");
        read_verified_held(reader,t,mark,cold,digest);
        need(cold==input,"FIXTURE_COLD_BYTES");
        if(ordinal==1){
            auto wrong_mark=mark;wrong_mark.key.FileId.Identifier[0]^=1;
            std::fill(cold.begin(),cold.end(),static_cast<unsigned char>(0xa5));
            const auto prior=cold;
            exact_refusal("GENERATION_READ_MARK",[&]{read_verified_held(reader,t,wrong_mark,cold,digest);});
            need(cold==prior,"MARK_CONTROL_BUFFER");
            ++refusals;
            auto wrong_digest=digest;wrong_digest[0]^=1;
            // Deliberate read-only fixture control. The returned bytes are not
            // published on this rejected relation; no production HOLD retry.
            exact_refusal("GENERATION_READ_DIGEST",[&]{read_verified_held(reader,t,mark,cold,wrong_digest);});
            ++refusals;
            need(cold==input&&stable(mark,ordinary(reader,false,extent)),"DIGEST_CONTROL_PRIVATE");
        }
        own_acl(reader,t,false);
        need(stable(mark,ordinary(reader,false,extent)),"FIXTURE_COLD_REPEAT");
        close(reader);
        members(dir.name,L"payload.bin");
        repeat_owned_dir(dir,t);
        close(dir.h);
        std::printf("CFAPI_STANDALONE_BODY ordinal=%u extent=%lu sha256=%s same_held_flush_repeat=1 independent_read_close=1\n",
            static_cast<unsigned>(ordinal),static_cast<unsigned long>(extent),hex(digest).c_str());
    }
    need(identity_count==identities.size()&&refusals==22,"CONTROL_TOTAL");
    repeat_owned_dir(outer,t);
    outer_roster(outer);
    close(outer.h);
    for(auto at=chain.rbegin();at!=chain.rend();++at){repeat_dir(*at);close(at->h);}
    std::puts("FLITZ_CFAPI_STANDALONE_HELD_BODY_R1 PASS bodies=5 refusals=22 identities=10 max_extent=16777216 io_chunk=65536 close=known physical_powerloss=0 owner_data=0 store_eligible=0");
    return 0;
}
}
int wmain(int argc,wchar_t**){
    try{need(argc==1,"ARGC");return run();}
    catch(const Failure& e){
        std::printf("FLITZ_CFAPI_STANDALONE_HELD_BODY_R1 HOLD phase=%s code=0x%08lx no_retry=1 no_delete=1 known_cleanup=0\n",
            e.phase,static_cast<unsigned long>(e.code));return 78;
    }catch(...){
        std::puts("FLITZ_CFAPI_STANDALONE_HELD_BODY_R1 HOLD phase=UNEXPECTED known_cleanup=0");
        return 78;
    }
}
