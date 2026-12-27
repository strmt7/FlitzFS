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
