#pragma once
// Original hosted H3 fixture only. Included in the private fixture namespace
// after the fixed-carrier admission, mount, retirement and cold helpers.
// No runtime guest name, host disk selection or shipping provider here.
constexpr std::uint64_t matrix_sparse_bytes=8ULL*1024*1024;
constexpr std::wstring_view matrix_unicode=L"\u0394\u03bf\u03ba\u03b9\u03bc\u03ae-\U0001f600.bin";
struct MatrixPaths {
  std::wstring top,sub;
  explicit MatrixPaths(const std::wstring& volume):
      top(volume+L"flitz-owned-matrix"),sub(top+L"\\sub"){}
  std::wstring alpha()const{return top+L"\\alpha.bin";}
  std::wstring alias()const{return top+L"\\alpha-link.bin";}
  std::wstring pattern()const{return top+L"\\pattern.bin";}
  std::wstring sparse()const{return top+L"\\sparse.bin";}
  std::wstring parallel()const{return top+L"\\parallel.bin";}
  std::wstring metadata()const{return top+L"\\metadata.bin";}
  std::wstring stream()const{return alpha()+L":flitzmeta";}
  std::wstring symlink()const{return top+L"\\alpha-relative.lnk";}
  std::wstring before()const{return sub+L"\\before.bin";}
  std::wstring removable()const{return top+L"\\remove.bin";}
  std::wstring renamed()const{return sub+L"\\"+std::wstring(matrix_unicode);}
};
struct MatrixId {
  DWORD serial=0,high=0,low=0;
  bool operator==(const MatrixId&)const=default;
};
enum class MatrixKind {regular,directory,reparse};
MatrixId matrix_id(HANDLE h,MatrixKind kind,const std::wstring& path,bool stream=false){
  BY_HANDLE_FILE_INFORMATION b{};
  std::array<wchar_t,256> final_name{};
  const auto n=GetFinalPathNameByHandleW(h,final_name.data(),static_cast<DWORD>(final_name.size()),
                                        FILE_NAME_OPENED|VOLUME_NAME_GUID);
  const auto final=std::wstring_view(final_name.data(),n<final_name.size()?n:0);
  need(n&&n<final_name.size()&&(equal_path(final,path)||(stream&&equal_path(final,path+L":$DATA")))&&
       GetFileType(h)==FILE_TYPE_DISK&&GetFileInformationByHandle(h,&b),"exact matrix held object");
  const auto type=b.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT);
  need(type==(kind==MatrixKind::directory?FILE_ATTRIBUTE_DIRECTORY:
       kind==MatrixKind::reparse?FILE_ATTRIBUTE_REPARSE_POINT:0U)&&b.nNumberOfLinks&&
       (b.nFileIndexHigh||b.nFileIndexLow),"matrix object kind and identity");
  return {b.dwVolumeSerialNumber,b.nFileIndexHigh,b.nFileIndexLow};
}
constexpr DWORD matrix_dir_share=FILE_SHARE_READ|FILE_SHARE_WRITE;
Handle matrix_open(const std::wstring& path,DWORD access,DWORD disposition,MatrixKind kind=MatrixKind::regular,
                   bool stream=false,DWORD share=FILE_SHARE_READ) {
  const auto flags=FILE_FLAG_OPEN_REPARSE_POINT|
      (kind==MatrixKind::directory?FILE_FLAG_BACKUP_SEMANTICS:0U)|
      (access&GENERIC_WRITE?FILE_FLAG_WRITE_THROUGH:0U);
  Handle h(CreateFileW(path.c_str(),access,share,nullptr,disposition,flags,nullptr));
  need(h.valid(),"open matrix object");
  (void)matrix_id(h.get(),kind,path,stream);
  return h;
}
Handle matrix_directory(const std::wstring& path){
  return matrix_open(path,FILE_READ_ATTRIBUTES,OPEN_EXISTING,MatrixKind::directory,false,matrix_dir_share);
}
void matrix_absent(const std::wstring& path){
  SetLastError(ERROR_SUCCESS);
  need(GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES&&
       GetLastError()==ERROR_FILE_NOT_FOUND,"exact matrix destination absent");
}
void matrix_size(HANDLE h,std::uint64_t length){
  need(length<=matrix_sparse_bytes,"matrix extent cap");
  LARGE_INTEGER pos{};pos.QuadPart=static_cast<LONGLONG>(length);
  need(SetFilePointerEx(h,pos,nullptr,FILE_BEGIN)&&SetEndOfFile(h),"matrix exact size");
}
Bytes matrix_random(std::size_t n,std::uint32_t seed){
  need(n<=piece&&seed,"matrix random cap");
  Bytes body(n);
  for(auto& b:body){
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    b=static_cast<std::byte>(seed&255U);
  }
  return body;
}
struct MatrixExpected {
  Bytes alpha=matrix_random(512*1024,0x27fac109U);
  Bytes pattern=Bytes(512*1024,std::byte{0x61});
  Bytes sparse=Bytes(static_cast<std::size_t>(matrix_sparse_bytes));
  Bytes parallel=matrix_random(512*1024,0x741d6a53U);
  Bytes metadata=matrix_random(4096,0x365a2d19U);
  Bytes renamed=matrix_random(69633,0xac819c71U);
  Bytes stream=matrix_random(8192,0x432ad9a1U);
  MatrixId top{},sub{},alpha_id{},pattern_id{},sparse_id{},parallel_id{},metadata_id{},renamed_id{},link_id{};
  Bytes owner;
  MatrixExpected(){
    const auto first=matrix_random(4096,0x29a4f76bU),last=matrix_random(4096,0x780dcab1U);
    std::ranges::copy(first,sparse.begin());
    std::ranges::copy(last,sparse.end()-static_cast<std::ptrdiff_t>(last.size()));
  }
};
void matrix_verify(HANDLE h,const Bytes& expected,Sha256* digest=nullptr){
  LARGE_INTEGER size{};
  need(GetFileSizeEx(h,&size)&&size.QuadPart==static_cast<LONGLONG>(expected.size())&&
       expected.size()<=matrix_sparse_bytes,"matrix exact logical bytes");
  Bytes chunk((std::min)(expected.size(),static_cast<std::size_t>(piece)));
  for(std::size_t at=0;at<expected.size();){
    const auto n=(std::min)(chunk.size(),expected.size()-at);
    auto out=std::span<std::byte>(chunk).first(n);
    read_exact(h,at,out);
    need(std::ranges::equal(out,std::span<const std::byte>(expected).subspan(at,n)),"matrix complete readback");
    if(digest)digest->add(out);
    at+=n;
  }
}
void matrix_id_equal(HANDLE h,const std::wstring& path,const MatrixId& expected,
                     MatrixKind kind=MatrixKind::regular,bool stream=false){
  need(matrix_id(h,kind,path,stream)==expected,"matrix exact cold file ID");
}
void matrix_flush(HANDLE h,Mount& mount,ObservedBacking& backing,unsigned index){
  const auto before=mount.counters();const auto lower_before=backing.successful();
  const auto ok=FlushFileBuffers(h)!=FALSE;const auto error=ok?ERROR_SUCCESS:GetLastError();
  const auto after=mount.counters();const auto lower_after=backing.successful();
  std::cout<<"H3_GUEST_FLUSH index="<<index<<" guest="<<(ok?1:0)<<" error="<<error
           <<" named_before="<<before.committed_flush<<" named_after="<<after.committed_flush
           <<" lower_before="<<lower_before<<" lower_after="<<lower_after<<std::endl;
  need(ok&&after.committed_flush>before.committed_flush&&lower_after>lower_before&&
       after.failed_flush==before.failed_flush,"H3 explicit guest flush reaches named lower barrier");
}
void matrix_sparse(HANDLE h,const Bytes& body,bool create){
  if(create){
    DWORD got=0;
    need(DeviceIoControl(h,FSCTL_SET_SPARSE,nullptr,0,nullptr,0,&got,nullptr)!=FALSE,"set owned sparse file");
    matrix_size(h,body.size());
    write_exact(h,0,std::span<const std::byte>(body).first(4096));
    write_exact(h,body.size()-4096,std::span<const std::byte>(body).last(4096));
  }
  BY_HANDLE_FILE_INFORMATION info{};
  need(GetFileInformationByHandle(h,&info)&&(info.dwFileAttributes&FILE_ATTRIBUTE_SPARSE_FILE),"sparse attribute");
  FILE_ALLOCATED_RANGE_BUFFER input{};
  input.Length.QuadPart=static_cast<LONGLONG>(body.size());
  std::array<FILE_ALLOCATED_RANGE_BUFFER,64> ranges{};
  DWORD got=0;
  need(DeviceIoControl(h,FSCTL_QUERY_ALLOCATED_RANGES,&input,static_cast<DWORD>(sizeof(input)),ranges.data(),
                       static_cast<DWORD>(sizeof(ranges)),&got,nullptr)&&got&&
       got<=sizeof(ranges)&&got%sizeof(ranges[0])==0,"bounded sparse allocated range result");
  std::uint64_t last=0,allocated=0;bool first=false,tail=false;
  for(std::size_t i=0;i<got/sizeof(ranges[0]);++i){
    const auto& row=ranges[i];
    need(row.FileOffset.QuadPart>=0&&row.Length.QuadPart>0,"positive sparse range");
    const auto at=static_cast<std::uint64_t>(row.FileOffset.QuadPart);
    const auto count=static_cast<std::uint64_t>(row.Length.QuadPart);
    need(at>=last&&at<=body.size()&&count<=body.size()-at,"ordered sparse allocation geometry");
    last=at+count;allocated+=count;
    std::cout<<"H3_SPARSE_RANGE index="<<i<<" offset="<<at<<" length="<<count<<"\n";
    first|=at==0&&last>=4096;tail|=at<=body.size()-4096&&last==body.size();
  }
  need(first&&tail&&allocated<body.size(),"nonzero allocated endpoints and actual hole");
  std::cout<<"H3_SPARSE ranges="<<got/sizeof(ranges[0])<<" allocated="<<allocated<<" logical="<<body.size()<<std::endl;
}
void matrix_streams(HANDLE h,const MatrixExpected& expect){
  // Variable-length FILE_STREAM_INFO is consumed only inside checked bounds.
  alignas(FILE_STREAM_INFO) std::array<std::byte,4096> raw{};
  need(GetFileInformationByHandleEx(h,FileStreamInfo,raw.data(),static_cast<DWORD>(raw.size())),
       "exact owned stream information");
  constexpr auto prefix=offsetof(FILE_STREAM_INFO,StreamName);
  std::size_t at=0;bool unnamed=false,named=false;
  for(unsigned i=0;i<2;++i){
    need(at<=raw.size()&&prefix<=raw.size()-at,"bounded stream header");
    FILE_STREAM_INFO row{};std::memcpy(&row,raw.data()+at,prefix);
    need(row.StreamNameLength&&row.StreamNameLength%sizeof(wchar_t)==0&&
         row.StreamNameLength<=raw.size()-at-prefix&&row.StreamNameLength<=128&&
         row.StreamSize.QuadPart>=0,"bounded stream name/size");
    std::wstring name(row.StreamNameLength/sizeof(wchar_t),L'\0');
    std::memcpy(name.data(),raw.data()+at+prefix,row.StreamNameLength);
    const auto len=static_cast<std::uint64_t>(row.StreamSize.QuadPart);
    if(name==L"::$DATA"){need(!unnamed&&len==expect.alpha.size(),"exact default stream");unnamed=true;}
    else if(name==L":flitzmeta:$DATA"){need(!named&&len==expect.stream.size(),"exact named stream");named=true;}
    else need(false,"unexpected owned stream");
    if(i==1){need(!row.NextEntryOffset,"exact terminal stream");break;}
    need(row.NextEntryOffset>=prefix+row.StreamNameLength&&row.NextEntryOffset<=raw.size()-at,
         "bounded next stream");
    at+=row.NextEntryOffset;
  }
  need(unnamed&&named,"both exact streams");
}
struct MatrixSids {
  Bytes user_storage;
  alignas(DWORD) std::array<std::byte,SECURITY_MAX_SID_SIZE> system_storage{};
  MatrixSids(){
    HANDLE raw=nullptr;need(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&raw),"query own ordinary token");
    Handle token(raw);DWORD required=0;
    need(!GetTokenInformation(token.get(),TokenUser,nullptr,0,&required)&&
         GetLastError()==ERROR_INSUFFICIENT_BUFFER&&required>=sizeof(TOKEN_USER)&&required<=4096,"bounded token role");
    user_storage.resize(required);DWORD got=0;
    need(GetTokenInformation(token.get(),TokenUser,user_storage.data(),required,&got)&&got==required&&IsValidSid(user()),
         "exact current token user");
    DWORD system_bytes=static_cast<DWORD>(system_storage.size());
    need(CreateWellKnownSid(WinLocalSystemSid,nullptr,system_storage.data(),&system_bytes)&&
         IsValidSid(system())&&!EqualSid(user(),system()),"distinct fixture principal roles");
  }
  PSID user(){return reinterpret_cast<TOKEN_USER*>(user_storage.data())->User.Sid;}
  PSID system(){return system_storage.data();}
};
struct MatrixLocalDescriptor {
  PSECURITY_DESCRIPTOR value=nullptr;
  MatrixLocalDescriptor()=default;
  MatrixLocalDescriptor(const MatrixLocalDescriptor&)=delete;
  MatrixLocalDescriptor& operator=(const MatrixLocalDescriptor&)=delete;
  ~MatrixLocalDescriptor(){if(value)LocalFree(value);}
};
Bytes matrix_security(HANDLE h,MatrixSids& sids,bool set){
  if(set){
    alignas(DWORD) std::array<std::byte,256> bytes{};
    auto acl=reinterpret_cast<PACL>(bytes.data());
    need(InitializeAcl(acl,static_cast<DWORD>(bytes.size()),ACL_REVISION)&&
         AddAccessAllowedAceEx(acl,ACL_REVISION,0,FILE_ALL_ACCESS,sids.user())&&
         AddAccessAllowedAceEx(acl,ACL_REVISION,0,FILE_ALL_ACCESS,sids.system())&&IsValidAcl(acl),"exact two private file ACEs");
    need(SetSecurityInfo(h,SE_FILE_OBJECT,DACL_SECURITY_INFORMATION|PROTECTED_DACL_SECURITY_INFORMATION,
                         nullptr,nullptr,acl,nullptr)==ERROR_SUCCESS,"set owned file DACL only");
  }
  PSID owner=nullptr;PACL dacl=nullptr;MatrixLocalDescriptor descriptor;
  need(GetSecurityInfo(h,SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
                       &owner,nullptr,&dacl,nullptr,&descriptor.value)==ERROR_SUCCESS&&
       descriptor.value&&IsValidSecurityDescriptor(descriptor.value)&&owner&&IsValidSid(owner)&&
       dacl&&IsValidAcl(dacl)&&dacl->AceCount==2,"exact owned cold DACL");
  SECURITY_DESCRIPTOR_CONTROL control{};DWORD revision=0;
  need(GetSecurityDescriptorControl(descriptor.value,&control,&revision)&&(control&SE_DACL_PROTECTED),
       "protected file DACL");
  bool user=false,system=false;
  for(DWORD i=0;i<2;++i){
    void* raw=nullptr;need(GetAce(dacl,i,&raw)&&raw,"exact ACE");
    const auto* ace=static_cast<const ACCESS_ALLOWED_ACE*>(raw);
    need(ace->Header.AceType==ACCESS_ALLOWED_ACE_TYPE&&ace->Header.AceFlags==0&&
         ace->Header.AceSize>=sizeof(ACCESS_ALLOWED_ACE)&&ace->Mask==FILE_ALL_ACCESS,"exact allow ACE semantics");
    auto sid=const_cast<DWORD*>(&ace->SidStart);
    need(IsValidSid(sid)&&ace->Header.AceSize==offsetof(ACCESS_ALLOWED_ACE,SidStart)+GetLengthSid(sid),
         "exact ACE SID extent");
    if(EqualSid(sid,sids.user())){need(!user,"distinct user ACE");user=true;}
    else if(EqualSid(sid,sids.system())){need(!system,"distinct SYSTEM ACE");system=true;}
    else need(false,"unexpected ACE role");
  }
  need(user&&system,"same two authorized fixture roles");
  const auto owner_bytes=GetLengthSid(owner);
  need(owner_bytes&&owner_bytes<=SECURITY_MAX_SID_SIZE,"bounded owner identity");
  const auto* begin=static_cast<const std::byte*>(owner);
  return Bytes(begin,begin+owner_bytes); // Private equality only, never emitted.
}
FILETIME matrix_time(std::uint64_t value){return {static_cast<DWORD>(value),static_cast<DWORD>(value>>32)};}
void matrix_times(HANDLE h,bool set){
  const auto creation=matrix_time(132223104000000000ULL),access=matrix_time(132223110000000000ULL),
             written=matrix_time(132223116000000000ULL);
  if(set){
    FILE_BASIC_INFO info{};info.FileAttributes=FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_ARCHIVE;
    need(SetFileInformationByHandle(h,FileBasicInfo,&info,static_cast<DWORD>(sizeof(info)))&&
         SetFileTime(h,&creation,&access,&written),"set three owned file times and basic attributes");
  }
  FILETIME c{},a{},w{};BY_HANDLE_FILE_INFORMATION info{};
  need(GetFileTime(h,&c,&a,&w)&&CompareFileTime(&c,&creation)==0&&CompareFileTime(&a,&access)==0&&
       CompareFileTime(&w,&written)==0&&GetFileInformationByHandle(h,&info)&&
       (info.dwFileAttributes&(FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_ARCHIVE))==
           (FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_ARCHIVE),"exact three times and basic attributes");
}
class MatrixFind final {
 public:
  explicit MatrixFind(HANDLE value):value_(value){}
  MatrixFind(const MatrixFind&)=delete;
  MatrixFind& operator=(const MatrixFind&)=delete;
  ~MatrixFind(){if(value_!=INVALID_HANDLE_VALUE)FindClose(value_);}
  HANDLE get()const{return value_;}
 private:HANDLE value_;
};
void matrix_names(const std::wstring& path,std::span<const std::wstring_view> expected){
  WIN32_FIND_DATAW data{};MatrixFind search(FindFirstFileW((path+L"\\*").c_str(),&data));
  need(search.get()!=INVALID_HANDLE_VALUE&&expected.size()<=16,"bounded owned directory listing");
  std::uint32_t seen=0;unsigned visited=0;
  for(;;){
    need(++visited<=18,"directory census cap");const std::wstring_view name(data.cFileName);
    if(name!=L"."&&name!=L".."){
      const auto it=std::ranges::find(expected,name);need(it!=expected.end(),"unexpected owned directory entry");
      const auto bit=1U<<static_cast<unsigned>(it-expected.begin());
      need(!(seen&bit),"duplicate owned directory entry");seen|=bit;
    }
    if(!FindNextFileW(search.get(),&data)){need(GetLastError()==ERROR_NO_MORE_FILES,"complete directory census");break;}
  }
  need(seen==(1U<<static_cast<unsigned>(expected.size()))-1,"exact directory children");
}
void matrix_link_counts(HANDLE h,DWORD count){
  BY_HANDLE_FILE_INFORMATION info{};
  need(GetFileInformationByHandle(h,&info)&&info.nNumberOfLinks==count,"exact hardlink count");
}
void matrix_symlink(HANDLE h){
  alignas(DWORD) std::array<std::byte,MAXIMUM_REPARSE_DATA_BUFFER_SIZE> bytes{};
  DWORD got=0;
  need(DeviceIoControl(h,FSCTL_GET_REPARSE_POINT,nullptr,0,bytes.data(),static_cast<DWORD>(bytes.size()),&got,nullptr)&&
       got>=20&&got<=bytes.size(),"bounded guest reparse record");
  const auto u16=[&](std::size_t at){std::uint16_t out=0;std::memcpy(&out,bytes.data()+at,sizeof(out));return out;};
  const auto u32=[&](std::size_t at){std::uint32_t out=0;std::memcpy(&out,bytes.data()+at,sizeof(out));return out;};
  constexpr std::wstring_view target=L"alpha.bin";
  need(u32(0)==IO_REPARSE_TAG_SYMLINK&&u16(4)==got-8&&u16(6)==0&&u32(16)==1,"exact relative guest symbolic link");
  for(const auto at:{8U,12U}){
    const auto start=static_cast<std::size_t>(u16(at)),len=static_cast<std::size_t>(u16(at+2));
    need(start%sizeof(wchar_t)==0&&len==target.size()*sizeof(wchar_t)&&start<=got-20&&len<=got-20-start,
         "bounded relative normalized link target");
    need(std::memcmp(bytes.data()+20+start,target.data(),len)==0,"exact internal symbolic link target");
  }
}
class MatrixView final {
 public:
  explicit MatrixView(void* value):value_(value){}
  MatrixView(const MatrixView&)=delete;
  MatrixView& operator=(const MatrixView&)=delete;
  ~MatrixView(){if(value_)UnmapViewOfFile(value_);}
  void* get()const{return value_;}
  void retire(){need(value_&&UnmapViewOfFile(value_),"exact mapped guest view retired");value_=nullptr;}
 private:void* value_;
};
void matrix_mapped_pattern(HANDLE h,Bytes& expected){
  need(expected.size()==512*1024,"exact bounded mapping extent");
  Handle mapping(CreateFileMappingW(h,nullptr,PAGE_READWRITE,0,0,nullptr));
  need(mapping.valid(),"ordinary anonymous mapping of owned guest file");
  MatrixView view(MapViewOfFile(mapping.get(),FILE_MAP_WRITE,0,0,expected.size()));
  need(view.get()!=nullptr,"mapped owned guest extent");
  const auto patch=matrix_random(4096,0x24cd713dU);constexpr std::size_t offset=65531;
  need(offset<=expected.size()&&patch.size()<=expected.size()-offset,"mapping exact patch range");
  std::memcpy(static_cast<std::byte*>(view.get())+offset,patch.data(),patch.size());
  need(FlushViewOfFile(view.get(),expected.size()),"guest mapped range flush");
  view.retire();mapping.reset();std::ranges::copy(patch,expected.begin()+offset);
}
void matrix_parallel(HANDLE a,HANDLE b,const Bytes& expected){
  need(expected.size()==512*1024,"exact bounded concurrent disjoint ranges");
  std::atomic<unsigned> ready{0};std::atomic<bool> go{false};
  std::array<std::exception_ptr,2> errors{};
  const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
  const auto worker=[&](unsigned index,HANDLE h){
    try{
      ++ready;
      while(!go.load()){
        need(std::chrono::steady_clock::now()<deadline,"concurrent start window");
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
      const auto at=static_cast<std::size_t>(index)*256*1024;
      write_exact(h,at,std::span<const std::byte>(expected).subspan(at,256*1024));
    }catch(...){errors[index]=std::current_exception();}
  };
  std::jthread left(worker,0U,a),right(worker,1U,b);
  while(ready.load()<2&&std::chrono::steady_clock::now()<deadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  const auto jointly_ready=ready.load()==2;go.store(true);left.join();right.join();
  need(jointly_ready&&!errors[0]&&!errors[1],"both independent concurrent write handles succeeded");
}
void matrix_create(const MatrixPaths& paths,MatrixExpected& ex,MatrixSids& sids,
                   Mount& mount,ObservedBacking& backing){
  phase="h3-fresh-directory";
  need(CreateDirectoryW(paths.top.c_str(),nullptr),"fresh owned guest directory");
  auto top=matrix_directory(paths.top);ex.top=matrix_id(top.get(),MatrixKind::directory,paths.top);
  need(CreateDirectoryW(paths.sub.c_str(),nullptr),"fresh owned guest subdirectory");
  auto sub=matrix_directory(paths.sub);ex.sub=matrix_id(sub.get(),MatrixKind::directory,paths.sub);
  need(ex.top.serial==ex.sub.serial&&!(ex.top==ex.sub),"distinct exact matrix directories");
  constexpr DWORD rw=GENERIC_READ|GENERIC_WRITE;
  unsigned index=0;
  auto regular=[&](const std::wstring& path,const Bytes& body,MatrixId& id){
    auto h=matrix_open(path,rw,CREATE_NEW);id=matrix_id(h.get(),MatrixKind::regular,path);
    need(id.serial==ex.top.serial,"same guest volume");
    write_exact(h.get(),0,body);matrix_verify(h.get(),body);matrix_flush(h.get(),mount,backing,++index);
  };
  phase="h3-multifile";
  {
    // The existing first real guest write and named flush now go through
    // the one exact admitted local drive letter, not a second file or
    // a synthetic read receipt. Its final held path remains the same GUID.
    need(mount.exact_letter(),"exact local drive before guest create");
    const auto letter=MatrixPaths(L"R:\\").alpha();
    {
      Handle alpha(CreateFileW(letter.c_str(),rw,FILE_SHARE_READ,nullptr,CREATE_NEW,
                              FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_WRITE_THROUGH,nullptr));
      need(alpha.valid(),"exact local drive guest create");
      ex.alpha_id=matrix_id(alpha.get(),MatrixKind::regular,paths.alpha());
      need(ex.alpha_id.serial==ex.top.serial&&mount.exact_letter(),"exact local drive file identity");
      write_exact(alpha.get(),0,ex.alpha);matrix_verify(alpha.get(),ex.alpha);
      matrix_flush(alpha.get(),mount,backing,++index);
    }
    {
      auto same=matrix_open(paths.alpha(),GENERIC_READ,OPEN_EXISTING);
      matrix_id_equal(same.get(),paths.alpha(),ex.alpha_id);
      matrix_verify(same.get(),ex.alpha);
    }
    need(mount.exact_letter(),"exact local drive after guest write and independent GUID read");
    std::cout<<"H9_LOCAL_DRIVE_FILE state=PASS letter=R bytes="<<ex.alpha.size()
             <<" actual_write=YES actual_flush=YES independent_guid_read=YES same_file=YES"<<std::endl;
  }
  phase="h3-mapped-pattern";
  {
    auto h=matrix_open(paths.pattern(),rw,CREATE_NEW);ex.pattern_id=matrix_id(h.get(),MatrixKind::regular,paths.pattern());
    write_exact(h.get(),0,ex.pattern);matrix_mapped_pattern(h.get(),ex.pattern);
    matrix_verify(h.get(),ex.pattern);matrix_flush(h.get(),mount,backing,++index);
  }
  phase="h3-sparse";
  {
    auto h=matrix_open(paths.sparse(),rw,CREATE_NEW);ex.sparse_id=matrix_id(h.get(),MatrixKind::regular,paths.sparse());
    matrix_sparse(h.get(),ex.sparse,true);matrix_verify(h.get(),ex.sparse);matrix_flush(h.get(),mount,backing,++index);
  }
  phase="h3-alternate-stream";
  {
    auto stream=matrix_open(paths.stream(),rw,CREATE_NEW,MatrixKind::regular,true);
    matrix_id_equal(stream.get(),paths.stream(),ex.alpha_id,MatrixKind::regular,true);
    write_exact(stream.get(),0,ex.stream);matrix_verify(stream.get(),ex.stream);
    matrix_flush(stream.get(),mount,backing,++index);
  }
  {
    auto alpha=matrix_open(paths.alpha(),GENERIC_READ,OPEN_EXISTING);
    matrix_id_equal(alpha.get(),paths.alpha(),ex.alpha_id);matrix_streams(alpha.get(),ex);
  }
  phase="h3-parallel";
  {
    constexpr DWORD share=FILE_SHARE_READ|FILE_SHARE_WRITE;
    auto a=matrix_open(paths.parallel(),rw,CREATE_NEW,MatrixKind::regular,false,share);
    ex.parallel_id=matrix_id(a.get(),MatrixKind::regular,paths.parallel());matrix_size(a.get(),ex.parallel.size());
    auto b=matrix_open(paths.parallel(),rw,OPEN_EXISTING,MatrixKind::regular,false,share);
    matrix_id_equal(b.get(),paths.parallel(),ex.parallel_id);matrix_parallel(a.get(),b.get(),ex.parallel);b.reset();
    matrix_verify(a.get(),ex.parallel);matrix_flush(a.get(),mount,backing,++index);
  }
  phase="h3-hardlink";matrix_absent(paths.alias());
  need(CreateHardLinkW(paths.alias().c_str(),paths.alpha().c_str(),nullptr),"exact owned hardlink");
  {
    auto a=matrix_open(paths.alpha(),GENERIC_READ,OPEN_EXISTING);
    auto b=matrix_open(paths.alias(),GENERIC_READ,OPEN_EXISTING);
    matrix_id_equal(a.get(),paths.alpha(),ex.alpha_id);matrix_id_equal(b.get(),paths.alias(),ex.alpha_id);
    matrix_link_counts(a.get(),2);matrix_link_counts(b.get(),2);matrix_verify(b.get(),ex.alpha);
  }
  phase="h3-rename";regular(paths.before(),ex.renamed,ex.renamed_id);
  matrix_absent(paths.renamed());
  need(MoveFileExW(paths.before().c_str(),paths.renamed().c_str(),MOVEFILE_WRITE_THROUGH),"owned Unicode rename");
  matrix_absent(paths.before());
  {
    auto file=matrix_open(paths.renamed(),GENERIC_READ,OPEN_EXISTING);
    matrix_id_equal(file.get(),paths.renamed(),ex.renamed_id);matrix_verify(file.get(),ex.renamed);
  }
  phase="h3-owned-delete";
  {
    auto h=matrix_open(paths.removable(),rw|DELETE,CREATE_NEW);
    const auto id=matrix_id(h.get(),MatrixKind::regular,paths.removable());
    need(id.serial==ex.top.serial,"owned delete on same bound volume");
    const auto body=matrix_random(4096,0x5f3d9b21U);
    write_exact(h.get(),0,body);matrix_verify(h.get(),body);
    FILE_DISPOSITION_INFO removal{TRUE};
    need(SetFileInformationByHandle(h.get(),FileDispositionInfo,&removal,static_cast<DWORD>(sizeof(removal))),
         "delete exact held disposable guest file");
  }
  matrix_absent(paths.removable());
  phase="h3-relative-symlink";matrix_absent(paths.symlink());
  const auto linked=CreateSymbolicLinkW(paths.symlink().c_str(),L"alpha.bin",0)!=FALSE;
  const auto link_error=linked?ERROR_SUCCESS:GetLastError();
  std::cout<<"H3_SYMLINK create="<<(linked?1:0)<<" error="<<link_error<<std::endl;
  need(linked,"ordinary relative symbolic link (no privilege or policy change)");
  {
    auto link=matrix_open(paths.symlink(),FILE_READ_ATTRIBUTES,OPEN_EXISTING,MatrixKind::reparse);
    ex.link_id=matrix_id(link.get(),MatrixKind::reparse,paths.symlink());matrix_symlink(link.get());
  }
  phase="h3-metadata-dacl";
  {
    auto h=matrix_open(paths.metadata(),rw|WRITE_DAC|READ_CONTROL,CREATE_NEW);
    ex.metadata_id=matrix_id(h.get(),MatrixKind::regular,paths.metadata());
    write_exact(h.get(),0,ex.metadata);matrix_verify(h.get(),ex.metadata);
    ex.owner=matrix_security(h.get(),sids,true);matrix_times(h.get(),true);
    matrix_flush(h.get(),mount,backing,++index);matrix_times(h.get(),false);
  }
  need(index==7,"all seven durable guest flush controls");
  const std::array ids{ex.top,ex.sub,ex.alpha_id,ex.pattern_id,ex.sparse_id,ex.parallel_id,ex.metadata_id,
                       ex.renamed_id,ex.link_id};
  for(std::size_t i=0;i<ids.size();++i){
    need(ids[i].serial==ex.top.serial,"same exact inner volume identities");
    for(std::size_t j=0;j<i;++j)need(!(ids[i]==ids[j]),"distinct inner directory/file IDs");
  }
}
std::string matrix_cold(const std::wstring& volume,const MatrixExpected& ex,MatrixSids& sids){
  const MatrixPaths paths(volume);
  auto top=matrix_directory(paths.top),sub=matrix_directory(paths.sub);
  matrix_id_equal(top.get(),paths.top,ex.top,MatrixKind::directory);
  matrix_id_equal(sub.get(),paths.sub,ex.sub,MatrixKind::directory);
  constexpr std::array<std::wstring_view,8> top_names{L"alpha.bin",L"alpha-link.bin",L"pattern.bin",L"sparse.bin",
      L"parallel.bin",L"metadata.bin",L"sub",L"alpha-relative.lnk"};
  constexpr std::array<std::wstring_view,1> sub_names{matrix_unicode};
  matrix_names(paths.top,top_names);matrix_names(paths.sub,sub_names);matrix_absent(paths.before());
  matrix_absent(paths.removable());
  Sha256 digest;
  const auto check=[&](const std::wstring& path,const MatrixId& id,const Bytes& body,bool stream=false){
    auto h=matrix_open(path,GENERIC_READ,OPEN_EXISTING,MatrixKind::regular,stream);
    matrix_id_equal(h.get(),path,id,MatrixKind::regular,stream);matrix_verify(h.get(),body,&digest);
  };
  {
    auto h=matrix_open(paths.alpha(),GENERIC_READ,OPEN_EXISTING);
    matrix_id_equal(h.get(),paths.alpha(),ex.alpha_id);matrix_link_counts(h.get(),2);
    matrix_streams(h.get(),ex);matrix_verify(h.get(),ex.alpha,&digest);
  }
  {
    auto h=matrix_open(paths.alias(),GENERIC_READ,OPEN_EXISTING);
    matrix_id_equal(h.get(),paths.alias(),ex.alpha_id);matrix_link_counts(h.get(),2);matrix_verify(h.get(),ex.alpha,&digest);
  }
  check(paths.pattern(),ex.pattern_id,ex.pattern);
  {
    auto h=matrix_open(paths.sparse(),GENERIC_READ,OPEN_EXISTING);
    matrix_id_equal(h.get(),paths.sparse(),ex.sparse_id);matrix_sparse(h.get(),ex.sparse,false);matrix_verify(h.get(),ex.sparse,&digest);
  }
  check(paths.parallel(),ex.parallel_id,ex.parallel);
  {
    // Metadata first, before any read of this file; no access-time policy change.
    auto h=matrix_open(paths.metadata(),FILE_READ_ATTRIBUTES|READ_CONTROL,OPEN_EXISTING);
    matrix_id_equal(h.get(),paths.metadata(),ex.metadata_id);matrix_times(h.get(),false);
    need(matrix_security(h.get(),sids,false)==ex.owner,"exact cold owner/DACL roles");
  }
  check(paths.metadata(),ex.metadata_id,ex.metadata);check(paths.renamed(),ex.renamed_id,ex.renamed);
  check(paths.stream(),ex.alpha_id,ex.stream,true);
  {
    auto link=matrix_open(paths.symlink(),FILE_READ_ATTRIBUTES,OPEN_EXISTING,MatrixKind::reparse);
    matrix_id_equal(link.get(),paths.symlink(),ex.link_id,MatrixKind::reparse);matrix_symlink(link.get());
    // Follow only the independently validated, still-held exact relative link.
    Handle file(CreateFileW(paths.symlink().c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
    need(file.valid(),"follow only owned relative link");
    BY_HANDLE_FILE_INFORMATION info{};std::array<wchar_t,256> final_name{};
    const auto n=GetFinalPathNameByHandleW(file.get(),final_name.data(),static_cast<DWORD>(final_name.size()),
        FILE_NAME_NORMALIZED|VOLUME_NAME_GUID);
    need(n&&n<final_name.size()&&(equal_path(std::wstring_view(final_name.data(),n),paths.alpha())||
         equal_path(std::wstring_view(final_name.data(),n),paths.alias()))&&GetFileType(file.get())==FILE_TYPE_DISK&&
         GetFileInformationByHandle(file.get(),&info)&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&
         (MatrixId{info.dwVolumeSerialNumber,info.nFileIndexHigh,info.nFileIndexLow})==ex.alpha_id,
         "exact followed owned link target");
    matrix_verify(file.get(),ex.alpha,&digest);
  }
  auto baseline=guest_open(volume,false);need(baseline.valid(),"untouched stock baseline");
  matrix_verify(baseline.get(),initial_payload(),&digest);
  return digest.final();
}
struct MatrixBackingInfo {const char* fs;FILE_ID_INFO id;};
// Observe the exact held synthetic backing file's volume, separately from
// inner NTFS and without enumerating drives or printing host path/identity.
MatrixBackingInfo matrix_backing_filesystem(const fs::path& backing,const char* role){
  Handle h(CreateFileW(backing.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                        FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  need(h.valid(),"held synthetic backing metadata");
  BY_HANDLE_FILE_INFORMATION info{};FILE_ID_INFO before{},after{};
  std::array<wchar_t,2048> name{};
  const auto n=GetFinalPathNameByHandleW(h.get(),name.data(),static_cast<DWORD>(name.size()),FILE_NAME_OPENED|VOLUME_NAME_DOS);
  const auto wanted=L"\\\\?\\"+backing.native();
  need(n&&n<name.size()&&equal_path(std::wstring_view(name.data(),n),wanted)&&
       GetFileType(h.get())==FILE_TYPE_DISK&&GetFileInformationByHandle(h.get(),&info)&&info.nNumberOfLinks==1&&
       !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
       GetFileInformationByHandleEx(h.get(),FileIdInfo,&before,static_cast<DWORD>(sizeof(before))),
       "exact ordinary backing file identity");
  std::array<wchar_t,128> filesystem{};LARGE_INTEGER extent{};
  need(GetVolumeInformationByHandleW(h.get(),nullptr,0,nullptr,nullptr,nullptr,filesystem.data(),
                                     static_cast<DWORD>(filesystem.size()))&&
       GetFileSizeEx(h.get(),&extent)&&extent.QuadPart>0&&static_cast<std::uint64_t>(extent.QuadPart)<=backing_limit&&
       GetFileInformationByHandleEx(h.get(),FileIdInfo,&after,static_cast<DWORD>(sizeof(after)))&&
       before.VolumeSerialNumber==after.VolumeSerialNumber&&
       std::memcmp(&before.FileId,&after.FileId,sizeof(before.FileId))==0,"stable held backing volume evidence");
  const char* type=equal_path(filesystem.data(),L"NTFS")?"NTFS":equal_path(filesystem.data(),L"ReFS")?"ReFS":"OTHER";
  std::cout<<"H3_BACKING_VOLUME role="<<role<<" fs="<<type<<" logical_backing_bytes="<<extent.QuadPart
           <<" guest_fs=NTFS physical_allocation=UNASSESSED"<<std::endl;
  need(std::string_view(type)!="OTHER","unassessed backing filesystem");
  return {type,before};
}
void matrix_capabilities(const std::wstring& volume){
  DWORD flags=0;
  constexpr DWORD required=FILE_UNICODE_ON_DISK|FILE_CASE_PRESERVED_NAMES|FILE_PERSISTENT_ACLS|
      FILE_SUPPORTS_SPARSE_FILES|FILE_NAMED_STREAMS|FILE_SUPPORTS_HARD_LINKS|FILE_SUPPORTS_REPARSE_POINTS;
  need(GetVolumeInformationW(volume.c_str(),nullptr,0,nullptr,nullptr,&flags,nullptr,0),"bound guest volume feature flags");
  std::cout<<"H3_GUEST_CAPABILITIES flags="<<flags<<" required="<<required<<std::endl;
  need((flags&required)==required,"required inner NTFS feature declarations");
}
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
// H5 and H7 only: actual ordinary-file compaction after the entire existing H3
// matrix, fault receipt, cold reopen and provider lifetime have retired.
// This is a bounded synthetic hosted fixture, not a physical allocation
// or power-loss claim and never an in-place replacement.
constexpr std::uint64_t h5_backing_cap=128ULL*1024*1024;
struct H5BackingStamp {
  FILE_ID_INFO id{};
  FILE_BASIC_INFO basic{};
  std::uint64_t extent=0;
};
FILE_ID_INFO h5_directory_stamp(HANDLE h,const fs::path& path){
  FILE_ID_INFO identity_info{};FILE_ATTRIBUTE_TAG_INFO attr{};
  std::array<wchar_t,2048> name{};
  const auto n=GetFinalPathNameByHandleW(h,name.data(),static_cast<DWORD>(name.size()),
      FILE_NAME_OPENED|VOLUME_NAME_DOS);
  const auto wanted=L"\\\\?\\"+path.native();
  need(n&&n<name.size()&&equal_path(std::wstring_view(name.data(),n),wanted)&&
       GetFileType(h)==FILE_TYPE_DISK&&
       GetFileInformationByHandleEx(h,FileAttributeTagInfo,&attr,static_cast<DWORD>(sizeof(attr)))&&
       (attr.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&!(attr.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
       GetFileInformationByHandleEx(h,FileIdInfo,&identity_info,static_cast<DWORD>(sizeof(identity_info))),
       "H5 exact held owned parent");
  return identity_info;
}
bool h5_same_id(const FILE_ID_INFO& a,const FILE_ID_INFO& b){
  return a.VolumeSerialNumber==b.VolumeSerialNumber&&
         std::memcmp(&a.FileId,&b.FileId,sizeof(a.FileId))==0;
}
H5BackingStamp h5_stamp(HANDLE h,const fs::path& path){
  H5BackingStamp out;FILE_STANDARD_INFO standard{};
  std::array<wchar_t,2048> name{};
  const auto n=GetFinalPathNameByHandleW(h,name.data(),static_cast<DWORD>(name.size()),
      FILE_NAME_OPENED|VOLUME_NAME_DOS);
  const auto wanted=L"\\\\?\\"+path.native();
  need(n&&n<name.size()&&equal_path(std::wstring_view(name.data(),n),wanted)&&
       GetFileType(h)==FILE_TYPE_DISK&&
       GetFileInformationByHandleEx(h,FileIdInfo,&out.id,static_cast<DWORD>(sizeof(out.id)))&&
       GetFileInformationByHandleEx(h,FileBasicInfo,&out.basic,static_cast<DWORD>(sizeof(out.basic)))&&
       GetFileInformationByHandleEx(h,FileStandardInfo,&standard,static_cast<DWORD>(sizeof(standard)))&&
       !standard.Directory&&!standard.DeletePending&&standard.NumberOfLinks==1&&
       !(out.basic.FileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
       standard.EndOfFile.QuadPart>0&&static_cast<std::uint64_t>(standard.EndOfFile.QuadPart)<=h5_backing_cap,
       "H5 exact held ordinary backing");
  out.extent=static_cast<std::uint64_t>(standard.EndOfFile.QuadPart);
  return out;
}
bool h5_same_stamp(const H5BackingStamp& a,const H5BackingStamp& b){
  return h5_same_id(a.id,b.id)&&a.extent==b.extent&&
         a.basic.CreationTime.QuadPart==b.basic.CreationTime.QuadPart&&
         a.basic.LastWriteTime.QuadPart==b.basic.LastWriteTime.QuadPart&&
         a.basic.ChangeTime.QuadPart==b.basic.ChangeTime.QuadPart&&
         a.basic.FileAttributes==b.basic.FileAttributes;
}
// H7 allocation is filesystem-reported FILE_STANDARD_INFO, not unique
// physical clusters, reclaimable bytes or the volume's free-space delta.
// The exact ordinary file handle and existing identity/EOF remain pinned.
std::uint64_t h7_file_allocation(HANDLE h,const fs::path& path,const H5BackingStamp& admitted){
  need(h5_same_stamp(admitted,h5_stamp(h,path)),"H7 exact held allocation precheck");
  FILE_STANDARD_INFO standard{};
  need(GetFileInformationByHandleEx(h,FileStandardInfo,&standard,static_cast<DWORD>(sizeof(standard)))&&
       !standard.Directory&&!standard.DeletePending&&standard.NumberOfLinks==1&&
       standard.EndOfFile.QuadPart>=0&&static_cast<std::uint64_t>(standard.EndOfFile.QuadPart)==admitted.extent&&
       standard.AllocationSize.QuadPart>=0&&static_cast<std::uint64_t>(standard.AllocationSize.QuadPart)<=backing_limit,
       "H7 exact file EOF and bounded filesystem allocation");
  need(h5_same_stamp(admitted,h5_stamp(h,path)),"H7 exact held allocation postcheck");
  return static_cast<std::uint64_t>(standard.AllocationSize.QuadPart);
}
std::uint64_t h7_target_allocation(const fs::path& path,const FILE_ID_INFO& expected,std::uint64_t extent){
  Handle h(CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
       FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  need(h.valid(),"H7 exact independent target metadata handle");
  const auto admitted=h5_stamp(h.get(),path);
  need(h5_same_id(expected,admitted.id)&&admitted.extent==extent,"H7 exact target identity and EOF");
  return h7_file_allocation(h.get(),path,admitted);
}
std::uint64_t h7_available(HANDLE parent,const fs::path& stage,const FILE_ID_INFO& expected){
  need(h5_same_id(expected,h5_directory_stamp(parent,stage)),"H7 held volume headroom precheck");
  ULARGE_INTEGER available{};
  need(GetDiskFreeSpaceExW(stage.c_str(),&available,nullptr,nullptr),"H7 exact parent volume caller headroom");
  need(h5_same_id(expected,h5_directory_stamp(parent,stage)),"H7 held volume headroom postcheck");
  return available.QuadPart;
}
std::string h5_handle_hash(HANDLE h,const fs::path& path,const H5BackingStamp& admitted){
  need(h5_same_stamp(admitted,h5_stamp(h,path)),"H5 unchanged held source before full read");
  Sha256 digest;
  for(std::uint64_t at=0;at<admitted.extent;){
    const auto amount=static_cast<std::uint32_t>((std::min)(std::uint64_t(piece),admitted.extent-at));
    Bytes bytes(amount);read_exact(h,at,bytes);digest.add(bytes);at+=amount;
  }
  need(h5_same_stamp(admitted,h5_stamp(h,path)),"H5 unchanged held source after full read");
  return digest.final();
}
std::string h5_io_hash(const StoreByteIo& io,std::uint64_t extent){
  need(extent>0&&extent<=h5_backing_cap&&io.extent()==extent,"H5 exact source IO extent");
  io.verify_backing();Sha256 digest;
  for(std::uint64_t at=0;at<extent;){
    const auto amount=static_cast<std::uint32_t>((std::min)(std::uint64_t(piece),extent-at));
    Bytes bytes(amount);io.read_exact(at,bytes);digest.add(bytes);at+=amount;
  }
  io.verify_backing();need(io.extent()==extent,"H5 unchanged source IO extent");
  return digest.final();
}
void h5_compact_retired(const fs::path& stage,const fs::path& backing,const MatrixBackingInfo& original,
                       const std::wstring& volume,const GUID& id,std::uint64_t offset,std::uint64_t length,
                       FixedCarrierBinding accepted,const MatrixExpected& ex,MatrixSids& sids,
                       H6Progress* progress){
  phase="h5-retired-source";
  if(h7_suite)h7_begin(progress,6);
  need(backing==stage/L"carrier.flfs","H5 exact owned source path");
  // Hold the exact ordinary stage directory without delete sharing for
  // the full operation; child creation and mount use the same parent.
  Handle parent(CreateFileW(stage.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
       nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  need(parent.valid(),"H5 held owned parent");
  const auto parent_id=h5_directory_stamp(parent.get(),stage);
  const auto destination=stage/L"compacted.flfs", mountpoint=stage/L"mount-compacted";
  need(!fs::exists(destination)&&!fs::exists(mountpoint),"H5 fresh distinct target names");
  // This guard remains open across the entire copy and target cold guest
  // arm. FILE_SHARE_READ denies ordinary writes/deletion/replacement while
  // the existing read_store_file acquires its own read-only shared pin.
  Handle held(CreateFileW(backing.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
       FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
  need(held.valid(),"H5 held retired source");
  const auto source_stamp=h5_stamp(held.get(),backing);
  need(h5_same_id(original.id,source_stamp.id),"H5 exact prior ordinary backing identity");
  const auto raw_source=h5_handle_hash(held.get(),backing,source_stamp);
  auto source=read_store_file(backing,h5_backing_cap);
  need(h5_io_hash(*source,source_stamp.extent)==raw_source,"H5 same full raw read-only source");
  std::string image_digest;
  {
    auto objects=PagedObjectStoreSnapshot::open(source,limits);objects.verify_all();
    const auto health=objects.info();
    need(health.mirrored_payloads&&!health.degraded_roots&&!health.degraded_metadata&&
         !health.degraded_payloads,"H5 exact healthy retired mirrored source");
    auto snapshot=NativeFilesystemSnapshot::open(std::move(objects));snapshot.verify_all();
    const auto actual=binding(snapshot,accepted.trailer);
    need(actual.image==accepted.image&&actual.inode==accepted.inode&&actual.sequence==accepted.sequence&&
         actual.generation==accepted.generation&&actual.data_bytes==accepted.data_bytes&&
         !snapshot.needs_session_recovery()&&std::ranges::equal(snapshot.read(internal_name,image_bytes,512),accepted.trailer),
         "H5 exact retired source checkpoint");
    image_digest=complete_hash(snapshot);
  }
  std::cout<<"H5_SOURCE_CHECKPOINT state=PASS logical_backing_bytes="<<source_stamp.extent
           <<" source_sha256="<<raw_source<<" carrier_sha256="<<image_digest
           <<" generation="<<accepted.generation<<" source_identity=EXACT"<<std::endl;

  phase="h5-explicit-target";
  std::uint64_t source_allocation_before=0,seed_allocation_before=0,available_before=0;
  if(h7_suite){
    h7_begin(progress,7);
    h7_distinct_seed(progress,source_stamp.id);
    source_allocation_before=h7_file_allocation(held.get(),backing,source_stamp);
    seed_allocation_before=h7_seed_allocation(progress);
    available_before=h7_available(parent.get(),stage,parent_id);
    // The existing source and stock seed already occupy this volume. Admit
    // the entire explicit target ceiling plus conservative staging reserve
    // on top of current free-to-caller space, never predicted savings.
    need(available_before>=backing_limit+1024ULL*1024*1024,"H7 conservative coexistence headroom");
    std::cout<<"H7_COMPACTION_HEADROOM role=pre-target available_to_caller="<<available_before
             <<" retained_seed_logical="<<seed_bytes<<" retained_source_logical="<<source_stamp.extent
             <<" seed_allocated="<<seed_allocation_before<<" source_allocated="<<source_allocation_before
             <<" target_ceiling="<<backing_limit<<" reserve=1073741824"
             <<" three_file_logical_ceiling="<<seed_bytes+source_stamp.extent+backing_limit
             <<" volume_free_attribution=NO"<<std::endl;
  }
  auto next=accepted;next.image=identity();
  need(next.image!=accepted.image&&next.generation<=(std::numeric_limits<std::uint64_t>::max)()-2,
       "H5 distinct target identity");
  next.generation+=2;
  // The existing ordinary exclusive factory creates only a new file.
  // Its native backing capacity admission is unchanged; no overwrite,
  // source repair, automatic deletion or external selection occurs.
  need(h5_same_id(parent_id,h5_directory_stamp(parent.get(),stage)),"H5 same held parent before target creation");
  std::shared_ptr<StoreByteIo> target;
  if(h7_suite){
    const auto admitted=volume_file_destination(destination);
    need(!h6_volume_root.empty()&&equal_path(h6_volume_root,admitted.volume_root)&&
         admitted.available_growth>=backing_limit&&admitted.geometry.maximum_extent>=backing_limit,
         "H7 same qualified explicit destination volume and capacity");
    target=new_volume_file(destination,fixture_contract,backing_limit,h6_volume_root);
    need(bool(target),"H7 exact qualified target");
    const auto profile=volume_file_profile(target.get());
    const auto* dense=dynamic_cast<const DenseFileTailIo*>(target.get());
    const auto empty_alloc=dense?dense->allocated_file_bytes(0):std::nullopt;
    need(profile&&profile->maximum_extent>=backing_limit&&
         profile->qualified_failure_unit_bytes==fixture_contract.write_failure_unit_bytes&&
         !profile->isolated_sparse_ranges&&empty_alloc&&*empty_alloc<=backing_limit,
         "H7 same ordinary persistent target profile");
    std::cout<<"H7_COMPACTION_TARGET_ADMISSION state=PASS empty_eof=0 allocated_bytes="<<*empty_alloc
             <<" cap="<<backing_limit<<" independent_target=YES"<<std::endl;
  }else target=new_store_file(destination,fixture_contract);
  need(target&&target->extent()==0,"H5 new empty ordinary target");
  if(h7_suite)h7_begin(progress,8);
  auto copy=FixedFileCarrier::compact_retired_healthy(source,target,internal_name,accepted,next.image,limits,encoding);
  const auto copied=copy->close();
  need(copied.inode==next.inode&&copied.sequence==next.sequence&&copied.generation==next.generation,
       "H5 exact compacted target retirement");
  copy.reset();
  const auto target_extent=target->extent();
  need(target_extent>0&&target_extent<source_stamp.extent&&target_extent<=h5_backing_cap,
       "H5 bounded strictly smaller logical backing");
  std::uint64_t target_allocation_live=0,target_allocation_cold=0,available_after_copy=0;
  if(h7_suite){
    const auto* dense=dynamic_cast<const DenseFileTailIo*>(target.get());
    const auto allocated=dense?dense->allocated_file_bytes(target_extent):std::nullopt;
    need(allocated&&*allocated<=backing_limit,"H7 exact held target allocation after copy");
    target_allocation_live=*allocated;
  }
  target.reset();

  phase="h5-target-independent-cold";
  if(h7_suite)h7_begin(progress,9);
  const auto made=matrix_backing_filesystem(destination,"h5-target-before-mount");
  need(std::string_view(made.fs)==original.fs&&made.id.VolumeSerialNumber==source_stamp.id.VolumeSerialNumber&&
       !h5_same_id(made.id,source_stamp.id),"H5 distinct ordinary target on same backing volume");
  if(h7_suite){
    h7_distinct_seed(progress,made.id);
    target_allocation_cold=h7_target_allocation(destination,made.id,target_extent);
    available_after_copy=h7_available(parent.get(),stage,parent_id);
    const auto source_allocation_cold=h7_file_allocation(held.get(),backing,source_stamp);
    const auto seed_allocation_cold=h7_seed_allocation(progress);
    std::cout<<"H7_COMPACTION_COEXISTENCE role=after-copy seed_eof="<<seed_bytes
             <<" source_eof="<<source_stamp.extent<<" target_eof="<<target_extent
             <<" two_file_logical="<<source_stamp.extent+target_extent
             <<" three_file_logical="<<seed_bytes+source_stamp.extent+target_extent
             <<" seed_allocated="<<seed_allocation_cold<<" source_allocated="<<source_allocation_cold
             <<" target_allocated_live="<<target_allocation_live<<" target_allocated_cold="<<target_allocation_cold
             <<" three_file_reported_allocation_sum="<<seed_allocation_cold+source_allocation_cold+target_allocation_cold
             <<" available_to_caller="<<available_after_copy
             <<" unique_physical_allocation=UNASSESSED free_space_reclaimed=UNASSESSED"<<std::endl;
  }
  auto cold=cold_binding(destination,next,&image_digest);
  need(cold.sequence==next.sequence&&cold.generation==next.generation,"H5 exact target cold checkpoint");
  std::cout<<"H5_TARGET_COLD state=PASS logical_backing_bytes="<<target_extent
           <<" carrier_sha256="<<image_digest<<" generation="<<cold.generation
           <<" independent=YES distinct_file=YES"<<std::endl;

  phase="h5-target-guest-cold";
  if(h7_suite)h7_begin(progress,10);
  std::string guest_digest;
  {
    auto r=resume(destination,cold);
    Mount mount(r.backing,r.accepted,mountpoint,true);
    mount.attach(id);mount.bind(volume,offset,length);
    matrix_capabilities(volume);
    guest_digest=matrix_cold(volume,ex,sids);
    need(guest_digest=="fca07c7f9ad11cc178d5b2558cc8aaa4940fd40834b34ecbce73b17bc6dad5dd",
         "H5 exact compacted cold guest matrix");
    std::cout<<"H5_GUEST_COLD verified_bytes=11161602 sha256="<<guest_digest<<std::endl;
    mount.detach();mount.retire("h5-target-cold");
    need(!mount.counters().writes&&!mount.counters().failed_flush,"H5 read-only guest did not mutate");
    const auto retired=mount.close_carrier();
    need(retired.inode==next.inode&&retired.sequence==next.sequence&&retired.generation==next.generation,
         "H5 exact target guest retirement");
  }
  phase="h5-source-target-final";
  if(h7_suite)h7_begin(progress,11);
  const auto final_target=matrix_backing_filesystem(destination,"h5-target-after-mount");
  need(std::string_view(made.fs)==final_target.fs&&h5_same_id(made.id,final_target.id),
       "H5 unchanged independent target identity");
  {
    auto done=read_store_file(destination,h5_backing_cap);
    need(done->extent()==target_extent,"H5 unchanged compacted logical target extent");
  }
  cold=cold_binding(destination,next,&image_digest);
  need(cold.sequence==next.sequence&&cold.generation==next.generation,
       "H5 target independent post-mount checkpoint");
  need(h5_same_id(parent_id,h5_directory_stamp(parent.get(),stage))&&
       h5_io_hash(*source,source_stamp.extent)==raw_source&&
       h5_handle_hash(held.get(),backing,source_stamp)==raw_source,
       "H5 complete unchanged retired source after target retirement");
  if(h7_suite){
    const auto final_source_allocation=h7_file_allocation(held.get(),backing,source_stamp);
    const auto final_seed_allocation=h7_seed_allocation(progress);
    const auto final_target_allocation=h7_target_allocation(destination,final_target.id,target_extent);
    const auto available_final=h7_available(parent.get(),stage,parent_id);
    // Three files were actually observed together. The explicit destination
    // cap is a conservative logical upper bound, not a physical peak sample.
    std::cout<<"H7_COMPACTION_COEXISTENCE role=final seed_eof="<<seed_bytes
             <<" source_eof="<<source_stamp.extent<<" target_eof="<<target_extent
             <<" observed_peak_logical_at_least="<<seed_bytes+source_stamp.extent+target_extent
             <<" logical_peak_ceiling="<<seed_bytes+source_stamp.extent+backing_limit
             <<" seed_allocated="<<final_seed_allocation<<" source_allocated="<<final_source_allocation
             <<" target_allocated="<<final_target_allocation
             <<" three_file_reported_allocation_sum="<<final_seed_allocation+final_source_allocation+final_target_allocation
             <<" available_to_caller="<<available_final
             <<" unique_physical_allocation=UNASSESSED free_space_reclaimed=UNASSESSED"
             <<" source_retained=YES target_retained=YES backing_delete=NO"<<std::endl;
  }
  std::cout<<(h7_suite?"H7_REAL_COMPACTION":"H5_REAL_COMPACTION")
           <<" state=PASS source_logical_bytes="<<source_stamp.extent
           <<" target_logical_bytes="<<target_extent<<" saved_logical_bytes="<<source_stamp.extent-target_extent
           <<" source_sha256="<<raw_source<<" carrier_sha256="<<image_digest<<" guest_sha256="<<guest_digest
           <<" source_unchanged=YES target_distinct=YES exact_retirement=YES auto_switch=NO";
  if(h7_suite)std::cout<<" stock_seed_retained=YES source_retained=YES target_retained=YES backing_delete=NO";
  std::cout<<" physical_allocation=UNASSESSED physical_power_loss=UNASSESSED retail=UNASSESSED"<<std::endl;
}
#endif
int run_matrix(const fs::path& stage,const fs::path& backing,const std::wstring& volume,const GUID& id,
               std::uint64_t offset,std::uint64_t length,FixedCarrierBinding bind
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
               ,H6Progress* progress
#endif
               ){
  MatrixExpected ex;MatrixSids sids;
  phase="h3-backing-volume";const auto before_fs=matrix_backing_filesystem(backing,"before");
  phase="h3-carrier-rw";
  {
    auto r=resume(backing,bind);
    Mount::verify_pre_admission(r.backing,r.accepted,stage);
    Mount mount(r.backing,r.accepted,stage/L"mount-rw");
    mount.attach(id);mount.bind(volume,offset,length);matrix_capabilities(volume);
    mount.assign_letter();
    matrix_create(MatrixPaths(volume),ex,sids,mount,*r.backing);
    mount.remove_letter();
    mount.detach();mount.retire("h3-rw");
    need(mount.counters().writes>0&&mount.counters().committed_flush>=7&&!mount.counters().failed_flush,
         "H3 actual named lower success");
    const auto closed=mount.close_carrier();bind.sequence=closed.sequence;bind.generation=closed.generation;
  }
  phase="h3-carrier-cold";std::string first_digest;
  {
    const auto cold=cold_binding(backing,bind);
    need(cold.sequence==bind.sequence&&cold.generation==bind.generation,"H3 exact accepted cold checkpoint");
    auto r=resume(backing,cold);
    Mount mount(r.backing,r.accepted,stage/L"mount-cold",true);
    mount.attach(id);mount.bind(volume,offset,length);
    first_digest=matrix_cold(volume,ex,sids);
    need(first_digest=="ea6d8d599cdf094c7469cb1167538174d53e3c847fa91b2281ee974b86c0ab83",
         "exact first complete cold matrix digest");
    std::cout<<"H3_COLD_COMPLETE arm=first verified_bytes=11161602 sha256="<<first_digest<<std::endl;
    mount.detach();mount.retire("h3-cold");
    need(!mount.counters().writes&&!mount.counters().failed_flush,"H3 read-only guest did not mutate");
    const auto closed=mount.close_carrier();bind.sequence=closed.sequence;bind.generation=closed.generation;
  }
  phase="h3-guest-visible-lower-refusal";auto accepted=bind;
  {
    auto r=resume(backing,bind);
    Mount mount(r.backing,r.accepted,stage/L"mount-fault");
    mount.attach(id);mount.bind(volume,offset,length);
    const MatrixPaths paths(volume);bool refused=false;DWORD error=ERROR_SUCCESS;
    {
      auto top=matrix_directory(paths.top);matrix_id_equal(top.get(),paths.top,ex.top,MatrixKind::directory);
      auto h=matrix_open(paths.parallel(),GENERIC_READ|GENERIC_WRITE,OPEN_EXISTING);
      matrix_id_equal(h.get(),paths.parallel(),ex.parallel_id);matrix_verify(h.get(),ex.parallel);
      const auto patch=matrix_random(4096,0xf43125a7U);
      write_exact(h.get(),131077,patch);std::ranges::copy(patch,ex.parallel.begin()+131077);
      matrix_verify(h.get(),ex.parallel);r.backing->arm_named_failure();
      refused=FlushFileBuffers(h.get())==FALSE;error=refused?GetLastError():ERROR_SUCCESS;
    }
    std::cout<<"H3_GUEST_FAULT refused="<<(refused?1:0)<<" error="<<error<<std::endl;
    need(refused&&r.backing->refused()==1&&!r.backing->fault_pending()&&mount.fenced()&&
         mount.counters().failed_flush==1,"H3 failed named lower flush reaches guest");
    mount.detach();mount.retire("h3-fault");accepted=mount.retired_fault_checkpoint();
  }
  phase="h3-cold-after-fault";std::string fault_digest;
  {
    const auto cold=cold_binding(backing,accepted);
    need(cold.image==accepted.image&&cold.inode==accepted.inode&&cold.sequence==accepted.sequence&&
         cold.generation==accepted.generation,"H3 exact post-fault previously acknowledged checkpoint");
    auto r=resume(backing,cold);
    Mount mount(r.backing,r.accepted,stage/L"mount-post-fault",true);
    mount.attach(id);mount.bind(volume,offset,length);
    fault_digest=matrix_cold(volume,ex,sids);
    need(fault_digest=="fca07c7f9ad11cc178d5b2558cc8aaa4940fd40834b34ecbce73b17bc6dad5dd",
         "exact post-fault complete cold matrix digest");
    std::cout<<"H3_COLD_COMPLETE arm=post-fault verified_bytes=11161602 sha256="<<fault_digest<<std::endl;
    mount.detach();mount.retire("h3-post-fault");
    need(!mount.counters().writes&&!mount.counters().failed_flush,"H3 post-fault read-only guest");
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
    const auto closed=mount.close_carrier();
    if(compaction_suite)
      need(closed.inode==accepted.inode&&closed.sequence==accepted.sequence&&closed.generation==accepted.generation,
           "H5 exact retired source after post-fault guest detach");
#else
    (void)mount.close_carrier();
#endif
  }
  // Two independent authored-byte aggregate calculations over ten complete
  // views: each cold read must match each full body as well as this digest.
  need(first_digest=="ea6d8d599cdf094c7469cb1167538174d53e3c847fa91b2281ee974b86c0ab83"&&
       fault_digest=="fca07c7f9ad11cc178d5b2558cc8aaa4940fd40834b34ecbce73b17bc6dad5dd",
       "exact complete independently pinned matrix digest");
  phase="h3-backing-volume-final";const auto after_fs=matrix_backing_filesystem(backing,"after");
  need(std::string_view(before_fs.fs)==after_fs.fs&&before_fs.id.VolumeSerialNumber==after_fs.id.VolumeSerialNumber&&
       std::memcmp(&before_fs.id.FileId,&after_fs.id.FileId,sizeof(before_fs.id.FileId))==0,
       "same exact backing file and filesystem before and after");
#if defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
  if(compaction_suite)h5_compact_retired(stage,backing,after_fs,volume,id,offset,length,accepted,ex,sids,progress);
#endif
  DokanShutdown();
  std::cout<<"FLITZ_P0_DOKAN_FIXED_VHD_"<<suite_tag()<<" state=PASS fixed_bytes="<<image_bytes
           <<" guest_regular=6 named_stream=1 hardlink=1 relative_symlink=1 owned_dirs=2"
           <<" concurrent_handles=2 mapped_patch=1 owned_delete=1 unicode_rename=1 sparse_logical="<<matrix_sparse_bytes
           <<" backing_fs="<<after_fs.fs<<" backing_identity=YES verified_guest_bytes=11161602"
           <<" metadata_times=3 private_dacl=YES guest_flush=7 cold_sha256="<<first_digest
           <<" post_fault_sha256="<<fault_digest<<" lower_refusal=YES post_fault_cold=YES"
           <<(h7_suite?" seed_retired=NO stock_seed_retained=YES":" seed_retired=YES")
           <<" codecs=ZSTD160_LZ41120 physical_power_loss=UNASSESSED retail=UNASSESSED\n";
  return 0;
}
