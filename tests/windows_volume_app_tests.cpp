#include "volume_controller.hpp"
#include "fixed_carrier_worker_transport.hpp"
#include "volume_app_file_list.hpp"
#include "volume_app_tray.hpp"
#include "volume_app_credits.hpp"
#include "bounded_process.hpp"
#include "memory_volume_factory.hpp"
#include "windows_app_budget.hpp"
#include "native_corpus_fixture.hpp"
#include "../src/indexed_names.hpp"
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
#include "volume_app_winfsp.hpp"
#include "volume_directory_pin.hpp"
#include "winfsp_controller.hpp"
#include "winfsp_memory_volume.hpp"
#include "winfsp_native.hpp"
#include "../src/native_indexed_volume.hpp"
#endif
#include "flitzfs/native_volume_file.hpp"
#include "flitzfs/read_only_file.hpp"
#include "../src/record_digest.hpp"
#include <windows.h>
#include <winioctl.h>
#include <bcrypt.h>
#include <pdh.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <barrier>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <new>
#include <set>
#include <string>
#include <exception>
#include <iostream>
#include <thread>
// Test executable only: fail one selected 64-KiB allocation on the calling
// thread, then disarm before exception unwinding. No global memory pressure,
// product fault switch, changed provider or failure in the GUI child is used.
namespace advice_allocation_fixture {
thread_local bool armed=false,hit=false,capturing=false;
thread_local std::size_t allocation_bytes=0,observed_bytes=0;
thread_local unsigned remaining=0,admitted_binding=0;
thread_local const flitzfs::VolumeModel* admitted_model=nullptr;
bool refuse(std::size_t size) noexcept {
  if(capturing)observed_bytes=(std::max)(observed_bytes,size);
  if(!armed||size!=allocation_bytes||!admitted_model||
      admitted_model->optimization_info().binding_attempts!=admitted_binding)return false;
  if(remaining){--remaining;return false;}
  armed=false;hit=true;return true;
}
struct Failure {
  Failure(unsigned skip,const flitzfs::VolumeModel& model,unsigned binding) noexcept {
    remaining=skip;hit=false;admitted_model=&model;admitted_binding=binding;armed=true;
  }
  ~Failure(){armed=false;admitted_model=nullptr;}
  Failure(const Failure&)=delete;
  Failure& operator=(const Failure&)=delete;
  bool reached() const noexcept{return hit;}
};
}
void* operator new(std::size_t size) {
  if(advice_allocation_fixture::refuse(size))throw std::bad_alloc();
  // Preserve ordinary zero-size and new-handler behavior outside the one-shot
  // test fault. Aligned allocations retain their CRT allocation/deletion pair.
  for(;;) {
    if(void* p=std::malloc(size?size:1))return p;
    const auto handler=std::get_new_handler();
    if(!handler)throw std::bad_alloc();
    handler();
  }
}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete[](void* p) noexcept {::operator delete(p);}
void operator delete(void* p,std::size_t) noexcept {::operator delete(p);}
void operator delete[](void* p,std::size_t) noexcept {::operator delete(p);}

namespace flitzfs {
// Qualification binary only. Faults touch its freshly allocated private RAM;
// no production command, flag, provider override or arbitrary path exists.
struct VolumeModelQualification {
  static std::shared_ptr<StoreByteIo> current(VolumeModel& m) {
    const auto n=m.session_->optimization_info().binding_attempts;
    if(!n||n>m.advice_.size()||!m.advice_[n-1])throw std::runtime_error("Qualification mapping");
    return m.advice_[n-1];
  }
  static std::vector<std::byte> bytes(const std::shared_ptr<StoreByteIo>& io) {
    if(io->extent()!=kOptimizationAreaBytes)throw std::runtime_error("Qualification area extent");
    std::vector<std::byte> out(kOptimizationAreaBytes);io->read_exact(0,out);return out;
  }
  static void damage(VolumeModel& m,unsigned copies=2) {
    auto area=current(m);
    for(unsigned slot=0;slot<copies;++slot) {
      std::array<std::byte,1> byte{};
      const auto at=slot*kStoreCommitUnit+96;
      area->read_exact(at,byte);byte[0]^=std::byte{1};area->write_exact(at,byte);
    }
    area->flush();
  }
  static std::shared_ptr<StoreByteIo> fill_remaining(VolumeModel& m) {
    const auto use=m.domain_->usage();return m.domain_->create_store(use.capacity-use.reserved);
  }
  static NativeFileHandle open_cleaned(VolumeModel& m) {
    auto file=m.session_->open("keep.txt",{true,false,false},NativeOpenKind::file);
    m.session_->cleanup(file,false);return file;
  }
  static std::vector<std::byte> read(VolumeModel& m,const NativeFileHandle& f) {
    return m.session_->read(f,0,32);
  }
  static void close(VolumeModel& m,const NativeFileHandle& f){m.session_->close(f);}
  // Exercise the normal mounted-session-sized write on the same helper
  // backing without requiring a larger limit in the experimental text editor.
  static void create_extent(VolumeModel& model,std::string_view name,std::string_view contents) {
    model.create_text(name,{});
    const auto handle=model.session_->open(name,{true,true,false},NativeOpenKind::file);
    model.session_->write(handle,0,std::as_bytes(std::span(contents.data(),contents.size())));
    model.session_->flush(handle);
    model.session_->cleanup(handle,false);model.session_->close(handle);
  }
  static std::string read_extent(VolumeModel& model,std::string_view name) {
    const auto data=model.session_->snapshot().read(name,0,kNativeExtentBytes);
    if(data.empty())return {};
    return {reinterpret_cast<const char*>(data.data()),data.size()};
  }
  static NativeSessionStats stats(const VolumeModel& m){return m.session_->stats();}
  static OptimizationSnapshot read_advice(const VolumeModel& m,const StoreByteIo& area) {
    return read_optimization_state(area,m.session_->volume_info().selection.volume_identity);
  }
  static NativeWorkloadInfo workload(const VolumeModel& m){return m.session_->workload_info();}
  // Actual accepted engine writes, never a forged counter or product bypass.
  // The helper editor remains bounded; qualification also exercises the shared
  // engine's larger synthetic files through its existing private test friend.
  static void earn(VolumeModel& m,std::size_t n) {
    const auto before=workload(m);
    if(!before.enabled||!n||n>2*kOptimizationAreaBytes||n>UINT64_MAX-before.committed_input_bytes)throw std::runtime_error("Funding input limit");
    const auto name="qualification-funding-"+std::to_string(before.committed_input_bytes)+".bin";
    std::vector<std::byte> payload(n,std::byte{0x41});
    m.session_->create_entry(name);
    const auto file=m.session_->open(name,{true,true,false},NativeOpenKind::file);
    try {
      m.session_->write(file,0,payload);m.session_->flush(file);
      if(m.session_->read(file,0,static_cast<std::uint32_t>(n))!=payload||
          workload(m)!=NativeWorkloadInfo{true,before.committed_input_bytes+n})
        throw std::runtime_error("Actual funding bytes/provenance mismatch");
      m.session_->cleanup(file,false);m.session_->close(file);
    }catch(...) {
      if(!m.session_->poisoned())try{m.session_->cleanup(file,false);m.session_->close(file);}catch(...){m.session_->fence();}
      throw;
    }
  }
};
}
using namespace flitzfs;
namespace {
unsigned checks=0;
void require(bool value,const char* why){++checks;if(!value)throw std::runtime_error(why);}
void winfsp_credits_menu_tests() {
  struct Menu {
    HMENU handle;
    ~Menu(){if(handle)DestroyMenu(handle);}
  } menu{detail::make_winfsp_credits_menu()};
  require(GetMenuItemCount(menu.handle)==1,"WinFsp credits menu count differs");
  const auto credits=GetSubMenu(menu.handle,0);
  require(credits && GetMenuItemCount(credits)==2,"WinFsp credits entries differ");
  const auto label=[&](UINT position) {
    std::array<wchar_t,256> text{};
    const auto count=GetMenuStringW(credits,position,text.data(),static_cast<int>(text.size()),MF_BYPOSITION);
    require(count>0 && static_cast<std::size_t>(count)<text.size(),"WinFsp credits label unavailable");
    return std::wstring(text.data(),static_cast<std::size_t>(count));
  };
  require(label(0)==L"WinFsp - Windows File System Proxy, Copyright (C) Bill Zissimopoulos" &&
      label(1)==L"https://github.com/winfsp/winfsp","WinFsp credits text differs");
  require((GetMenuState(credits,0,MF_BYPOSITION)&MF_GRAYED)!=0 &&
      !(GetMenuState(credits,1,MF_BYPOSITION)&(MF_GRAYED|MF_DISABLED)) &&
      GetMenuItemID(credits,1)==detail::kWinFspRepositoryCommand,"WinFsp repository menu action differs");
}

void tray_registration_tests() {
  detail::TrayRegistration tray;
  unsigned adds=0,versions=0,deletes=0;
  bool add_ok=false,version_ok=false,delete_ok=false;
  bool usable_during_delete=false;
  const auto add=[&]{++adds;return add_ok;};
  const auto version=[&]{++versions;return version_ok;};
  const auto erase=[&]{++deletes;usable_during_delete|=tray.usable();return delete_ok;};
  require(!tray.establish(add,version,erase) && !tray.registered() && adds==1 && !versions && !deletes,
      "failed tray addition tried to configure or remove an icon");

  add_ok=true;
  require(!tray.establish(add,version,erase) && tray.registered() && !tray.usable() &&
      adds==2 && versions==1 && deletes==1,"failed tray version setup left an icon usable");
  delete_ok=true;
  tray.remove(erase);
  require(!tray.registered() && deletes==2,"failed tray setup lost the pending icon removal");

  version_ok=true;
  require(tray.establish(add,version,erase) && tray.registered() && tray.usable() &&
      adds==3 && versions==2 && deletes==2,"ready tray did not accept the configured callback version");
  tray.shell_restarted();
  require(!tray.registered() && !tray.usable() && deletes==2,"shell restart retained old callbacks");
  require(tray.establish(add,version,erase) && versions==3,"replacement icon did not set its own callback version");

  delete_ok=false;
  tray.remove(erase);
  require(tray.registered() && !tray.usable() && deletes==3 && !usable_during_delete,
      "failed retirement left a callback usable");
}
template<class F>void rejects(F&& f,const char* why) {
  ++checks;try{f();}catch(const std::exception&){return;}throw std::runtime_error(why);
}
void file_list_binding_tests() {
  detail::VolumeAppFileList list;
  const auto entries=[] {
    std::vector<NativeFileInfo> files(3);
    files[0].path="first.txt";
    files[1].path="second.txt";
    files[2].path="third.txt";
    return files;
  };
  std::vector<std::string> visible;
  const auto reset=[&]{visible.clear();};
  const auto append=[&](const NativeFileInfo& file) {
    const auto index=static_cast<std::ptrdiff_t>(visible.size());
    visible.push_back(file.path);
    return index;
  };
  require(list.replace(1,entries(),reset,append) && list.current(1) && list.path_at(2) &&
      *list.path_at(2)==visible[2] && !list.path_at(3),"file rows did not bind to their displayed paths");

  const auto fail_second=[&](const NativeFileInfo& file) {
    require(!list.path_at(0),"partial file list exposed a selectable path");
    return file.path=="second.txt"?std::ptrdiff_t{-2}:append(file);
  };
  require(!list.replace(2,entries(),reset,fail_second) && visible.empty() &&
      !list.current(1) && !list.current(2) && !list.path_at(0),"failed addition left a stale file binding");
  require(list.replace(2,entries(),reset,append) && list.current(2) && list.path_at(0) &&
      *list.path_at(0)==visible[0],"failed rendering prevented retrying the same generation");

  const auto wrong_index=[&](const NativeFileInfo& file){return append(file)+1;};
  require(!list.replace(3,entries(),reset,wrong_index) && visible.empty() && !list.current(3) &&
      !list.path_at(0),"unexpected row index left a selectable file");

  const auto fail_label=[&](const NativeFileInfo& file) {
    if(!visible.empty())throw std::runtime_error("Failed to prepare a display label");
    return append(file);
  };
  rejects([&]{list.replace(3,entries(),reset,fail_label);},"file label error was lost");
  require(visible.empty() && !list.current(3) && !list.path_at(0),"label error left a partial file list");
  require(list.replace(3,{},reset,append) && list.current(3) && !list.path_at(0),
      "empty list did not replace the failed generation");
}
template<class F>void until(F&& predicate,std::uint64_t deadline,
    const char* timeout_message="Application qualification deadline exceeded") {
  while(!predicate()) {
    if(GetTickCount64()>=deadline)throw std::runtime_error(timeout_message);
    MSG message{};
    // Recheck progress and the deadline even while the queue stays busy.
    for(unsigned dispatched=0;dispatched<32 && PeekMessageW(&message,nullptr,0,0,PM_REMOVE);++dispatched) {
      TranslateMessage(&message);
      DispatchMessageW(&message);
    }
    Sleep(5);
  }
}
void handles(const char* phase) {
  DWORD count=0;require(GetProcessHandleCount(GetCurrentProcess(),&count)!=FALSE,"Handle observation");
  std::cout<<"Application handle phase: "<<phase<<" handles="<<count<<"\n";
}
DWORD handle_count() {
  DWORD value=0;require(GetProcessHandleCount(GetCurrentProcess(),&value)!=FALSE,"Native handle observation");
  return value;
}
void native_initialization() {
  // Reproduce cold platform initialization without our provider/model/controller.
  // Every repeated primitive and every later full model cycle must balance.
  handles("native-cold");
  std::array<unsigned char,16> random{};
  DWORD rng_baseline=0;
  for(unsigned i=0;i<32;++i) {
    require(BCryptGenRandom(nullptr,random.data(),static_cast<ULONG>(random.size()),
        BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0,"Native RNG qualification");
    const auto current=handle_count();
    std::cout<<"Native RNG repetition "<<i<<" handles="<<current<<"\n";
    if(i>=16)require(current==rng_baseline,"Measured native RNG handle growth");
    rng_baseline=current;
  }
  handles("native-rng-stable");
  DWORD window_baseline=0;
  for(unsigned i=0;i<32;++i) {
    auto window=CreateWindowExW(0,L"STATIC",L"FlitzFS native initialization qualification",0,
        0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
    require(window!=nullptr,"Native initialization window");
    bool posted=false;
    std::thread sender([&]{posted=PostMessageW(window,WM_APP+40,0,0)!=FALSE;});
    sender.join();require(posted,"Native initialization notification");
    MSG message{};while(PeekMessageW(&message,window,0,0,PM_REMOVE)) {
      TranslateMessage(&message);DispatchMessageW(&message);
    }
    require(DestroyWindow(window)!=FALSE,"Native initialization window cleanup");
    const auto current=handle_count();
    std::cout<<"Native window/thread repetition "<<i<<" handles="<<current<<"\n";
    if(i>=16)require(current==window_baseline,"Measured native window/thread handle growth");
    window_baseline=current;
  }
  handles("native-window-thread-stable");
  // Separate native PDH cold initialization from product ownership. Every query
  // must close, and repeated native-only cycles must stabilize before full
  // controller cycles are required to return to their exact handle baseline.
  DWORD counter_baseline=0;
  for(unsigned i=0;i<32;++i) {
    PDH_HQUERY query=nullptr;PDH_HCOUNTER counter=nullptr;
    require(PdhOpenQueryW(nullptr,0,&query)==ERROR_SUCCESS,"Native PDH query creation");
    const auto added=PdhAddEnglishCounterW(query,L"\\Processor Information(_Total)\\% Processor Time",0,&counter);
    const auto collected=added==ERROR_SUCCESS?PdhCollectQueryData(query):added;
    const auto closed=PdhCloseQuery(query);
    require(added==ERROR_SUCCESS && collected==ERROR_SUCCESS && closed==ERROR_SUCCESS,"Native PDH query lifecycle");
    const auto current=handle_count();std::cout<<"Native PDH repetition "<<i<<" handles="<<current<<"\n";
    if(i>=16)require(current==counter_baseline,"Measured native PDH handle growth");counter_baseline=current;
  }
  handles("native-pdh-stable");
}

void advice_application_tests() {
  using Q=VolumeModelQualification;
  using Result=VolumeModel::AdviceMaintenance;
  const std::string text="retained bytes";
  const auto expected=std::vector<std::byte>(reinterpret_cast<const std::byte*>(text.data()),
      reinterpret_cast<const std::byte*>(text.data()+text.size()));
  {
    VolumeModel model;rejects([&]{model.maintain_optimization_state();},"uncreated advice maintenance accepted");
    model.create();
    require(Q::workload(model)==NativeWorkloadInfo{true,0},"helper did not activate before exposure");
    model.create_text("keep.txt",text);
    require(Q::workload(model)==NativeWorkloadInfo{true,text.size()},"helper did not count actual saved bytes");
    const auto baseline=model.view();const auto handle=Q::open_cleaned(model);
    {
      const auto area=Q::current(model);const auto bytes=Q::bytes(area);
      require(model.maintain_optimization_state()==Result::ready&&
          model.maintain_optimization_state()==Result::ready&&Q::bytes(area)==bytes&&
          model.optimization_info().binding_attempts==1&&
          !model.optimization_info().remaining_publications&&model.optimization_info().budgeted&&
          model.optimization_info().settled_input_bytes==0&&model.view().reserved==baseline.reserved,
          "healthy audit rewrote/rebound exhausted advice");
    }
    for(unsigned rebuilt=1;rebuilt<NativeFileSession::max_optimization_bindings;++rebuilt) {
      const auto old=Q::current(model);Q::damage(model);
      const auto damaged=Q::bytes(old);
      const auto unfunded=model.view();
      for(unsigned repeat=0;repeat<8;++repeat)
        require(model.maintain_optimization_state()==Result::unavailable&&
            model.view().reserved==unfunded.reserved&&model.view().physical_bytes==unfunded.physical_bytes&&
            model.optimization_info().binding_attempts==rebuilt&&Q::current(model)==old,
            "unfunded helper allocated/admitted advice or retried historical input");
      Q::earn(model,2*kOptimizationAreaBytes);const auto funded=model.view();
      require(model.maintain_optimization_state()==Result::rebuilt,"helper did not rebuild failed advice");
      const auto view=model.view();const auto info=view.optimization;
      require(info.phase==NativeOptimizationPhase::ready&&info.sequence==1&&
          info.binding_attempts==rebuilt+1&&info.owned_area_bytes==(rebuilt+1)*kOptimizationAreaBytes&&
          !info.remaining_publications&&info.budgeted&&
          info.settled_input_bytes==Q::workload(model).committed_input_bytes&&!view.fenced&&
          view.reserved==baseline.reserved+rebuilt*kOptimizationAreaBytes&&
          view.physical_bytes==funded.physical_bytes+kOptimizationAreaBytes,
          "helper replacement mapping/accounting");
      require(Q::current(model)!=old&&Q::bytes(old)==damaged&&model.read_text("keep.txt")==text&&
          Q::read(model,handle)==expected&&Q::stats(model).contexts==1&&Q::stats(model).cleaned==1,
          "helper replaced source bytes, lost a live cleaned handle or reused an area");
    }
    Q::damage(model);
    const auto allocated=model.view().reserved;
    for(unsigned repeat=0;repeat<8;++repeat)
      require(model.maintain_optimization_state()==Result::unavailable&&
          model.view().reserved==allocated&&model.optimization_info().binding_attempts==
            NativeFileSession::max_optimization_bindings,"exhausted helper retried/leaked a new area");
    const auto funded_input=text.size()+(NativeFileSession::max_optimization_bindings-1)*2*kOptimizationAreaBytes;
    require(Q::workload(model)==NativeWorkloadInfo{true,funded_input},"advice loss or maintenance minted input");
    require(!model.optimize()&&model.view().reserved==allocated&&!model.view().fenced,
        "unavailable advice started image work or fenced data");
    model.create_text("after.txt","still writable");
    require(Q::workload(model)==NativeWorkloadInfo{true,funded_input+std::string_view("still writable").size()},
        "helper advice exhaustion lost actual input");
    require(model.read_text("after.txt")=="still writable"&&model.read_text("keep.txt")==text&&
        Q::read(model,handle)==expected,"advice exhaustion stopped real file access");
    Q::close(model,handle);model.discard();
  }
  {
    VolumeModel model;model.create();model.create_text("keep.txt",text);
    const auto handle=Q::open_cleaned(model);Q::damage(model);
    require(model.maintain_optimization_state()==Result::unavailable,"pressure seed reused historical input");
    Q::earn(model,2*kOptimizationAreaBytes);
    const auto before=model.optimization_info().binding_attempts;
    {
      auto filler=Q::fill_remaining(model);
      const auto use=model.view();
      require(use.reserved==use.capacity,"bounded pressure fixture did not fill its own domain");
      for(unsigned repeat=0;repeat<3;++repeat)
        rejects([&]{model.maintain_optimization_state();},"provider capacity refusal hidden");
      require(model.optimization_info().binding_attempts==before&&!model.view().fenced&&
          model.view().reserved==use.reserved&&model.read_text("keep.txt")==text&&
          Q::read(model,handle)==expected,"pressure changed mapping, leaked or blocked file access");
    }
    // New independently available capacity permits a distinct attempt, without
    // waiting, polling hardware, a timeout retry or resetting failed bytes.
    require(model.maintain_optimization_state()==Result::rebuilt&&
        model.optimization_info().binding_attempts==before+1&&Q::read(model,handle)==expected,
        "released provider capacity did not admit checked rebuilding");
    Q::close(model,handle);model.discard();
  }
  // Calibrate this exact STL/toolchain's ordinary vector allocation request.
  // MSVC may add alignment bookkeeping; never assume payload size is heap size.
  advice_allocation_fixture::observed_bytes=0;
  advice_allocation_fixture::capturing=true;
  try {
    std::vector<std::byte> probe(kStoreCommitUnit);
    probe.back()=std::byte{1};
    advice_allocation_fixture::capturing=false;
    require(probe.size()==kStoreCommitUnit&&probe.back()==std::byte{1},"allocator calibration bytes");
  }catch(...){advice_allocation_fixture::capturing=false;throw;}
  advice_allocation_fixture::allocation_bytes=advice_allocation_fixture::observed_bytes;
  require(advice_allocation_fixture::allocation_bytes>=kStoreCommitUnit&&
      advice_allocation_fixture::allocation_bytes<=kStoreCommitUnit+512,
      "allocator calibration outside bounded overhead");
  std::cout<<"Helper record heap request: "<<advice_allocation_fixture::allocation_bytes<<" bytes\n";
  using ReadCode=OptimizationReadCode;
  struct AllocationCut {const char* description;ReadCode observable;};
  constexpr std::array cuts{
    AllocationCut{"empty record preparation",ReadCode::absent},
    AllocationCut{"paired record preparation",ReadCode::invalid},
    AllocationCut{"paired record readback",ReadCode::available}
  };
  for(unsigned cut=0;cut<cuts.size();++cut) {
    const auto& expected_cut=cuts[cut];
    VolumeModel model;model.create();model.create_text("keep.txt",text);
    const auto handle=Q::open_cleaned(model);const auto old=Q::current(model);
    Q::damage(model);const auto damaged=Q::bytes(old);
    require(model.maintain_optimization_state()==Result::unavailable,"allocator seed reused historical input");
    Q::earn(model,2*kOptimizationAreaBytes);
    {
      auto filler=Q::fill_remaining(model);
      rejects([&]{model.maintain_optimization_state();},"failure preparation did not refuse capacity");
      require(model.optimization_info().phase==NativeOptimizationPhase::terminal&&
          model.optimization_info().binding_attempts==1,"fault preparation changed binding");
    }
    const auto baseline=model.view();
    bool failed=false,reached=false;
    {
      advice_allocation_fixture::Failure fault(cut,model,2);
      try{(void)model.maintain_optimization_state();}
      catch(const std::bad_alloc&){failed=true;}
      reached=fault.reached();
    }
    if(!failed||!reached)
      throw std::runtime_error(std::string("post-admission allocator cut not reached/propagated: ")+expected_cut.description);
    const auto area=Q::current(model);const auto info=model.optimization_info();
    const auto written=expected_cut.observable==ReadCode::absent?0:kOptimizationAreaBytes;
    const auto failed_view=model.view();
    require(area!=old&&area->extent()==written&&info.binding_attempts==2&&
        info.owned_area_bytes==2*kOptimizationAreaBytes&&info.sequence==0&&
        info.phase==NativeOptimizationPhase::unavailable&&info.session_ready&&
        !failed_view.fenced&&failed_view.reserved==baseline.reserved+kOptimizationAreaBytes&&
        failed_view.physical_bytes==baseline.physical_bytes+written,
        "throwing admitted area lost helper ownership/accounting or exposed authority");
    const auto partial=written?Q::bytes(area):std::vector<std::byte>{};
    const auto observed=Q::read_advice(model,*area);
    const bool paired=expected_cut.observable==ReadCode::available;
    require(observed.code==expected_cut.observable && observed.sequence==(paired?1U:0U) &&
        !observed.degraded && (!paired || observed.state.settled_input_bytes==Q::workload(model).committed_input_bytes),
        "allocator fault reached different record bytes than expected");
    require(Q::bytes(old)==damaged&&model.read_text("keep.txt")==text&&
        Q::read(model,handle)==expected&&Q::stats(model).contexts==1&&Q::stats(model).cleaned==1,
        "allocator failure changed old bytes or a cleaned live context");
    model.create_text("after.txt","write after failed advice");
    require(model.read_text("after.txt")=="write after failed advice"&&
        Q::read(model,handle)==expected,"allocator failure stopped acknowledged file access");
    const auto insufficient=model.view();
    for(unsigned repeat=0;repeat<4;++repeat)
      require(model.maintain_optimization_state()==Result::unavailable&&
          model.view().reserved==insufficient.reserved&&model.optimization_info().binding_attempts==2,
          "failed creation reused already admitted input or leaked a replacement");
    Q::earn(model,2*kOptimizationAreaBytes);
    const auto recovery=model.view();
    require(model.maintain_optimization_state()==Result::rebuilt&&
        model.optimization_info().binding_attempts==3&&
        model.optimization_info().owned_area_bytes==3*kOptimizationAreaBytes&&
        Q::current(model)!=area&&area->extent()==written&&Q::bytes(old)==damaged&&
        (!written||Q::bytes(area)==partial)&&
        model.view().reserved==baseline.reserved+2*kOptimizationAreaBytes&&
        model.view().physical_bytes==recovery.physical_bytes+kOptimizationAreaBytes,
        "later repair reused/mutated a failed area or lost retained reservations");
    Q::close(model,handle);model.discard();
    require(!model.ready()&&MemoryVolumeDomain::cleanup_healthy(),"allocator-fault cleanup");
    std::cout<<"Helper post-admission allocator cut: "<<cut<<" "<<expected_cut.description
        <<" retained and retired\n";
  }
  {
    VolumeModel model;model.create();model.create_text("keep.txt",text);
    Q::damage(model,1);
    require(model.maintain_optimization_state()==Result::unavailable&&
        model.read_text("keep.txt")==text&&!model.view().fenced,"degraded unfunded advice blocked data");
    Q::earn(model,2*kOptimizationAreaBytes);
    require(model.maintain_optimization_state()==Result::rebuilt&&
        model.read_text("keep.txt")==text&&!model.view().fenced,
        "degraded advice did not remain isolated from data");
    model.discard();
  }
}

// Real maintained application controller/thread, authored observer only.
// No selected path is opened, no separate resident process, driver/native
// API, transport or backing authority is exercised by these route controls.
struct FixedObserverControl {
  std::atomic<FixedCarrierObserverState> state{FixedCarrierObserverState::starting};
  std::atomic<HANDLE> wake{nullptr};
  std::atomic<unsigned> factory{},begun{},retire{},disconnect{};
  std::atomic<bool> begin_unknown{},retire_unknown{},bad_location{},early_retired{};
  std::atomic<unsigned> root_variant{};
  std::atomic<bool> changed_guid{},initial_starting{},stray_root{},stray_guid{};
  std::atomic<VolumeFileAction> last_action{VolumeFileAction::open_existing};
  void change(FixedCarrierObserverState value) {
    state=value;
    const auto notification=wake.load();
    require(notification && SetEvent(notification)!=FALSE,"Fixed observer fixture notification");
  }
};
class FixtureFixedObserver final:public FixedCarrierObserver {
 public:
  explicit FixtureFixedObserver(FixedObserverControl& value):value_(value){}
  ~FixtureFixedObserver() override {value_.wake=nullptr;++value_.disconnect;}
  bool begin(HANDLE notify) noexcept override {
    value_.wake=notify;++value_.begun;
    value_.state=value_.early_retired.load()?FixedCarrierObserverState::retired:
        value_.initial_starting.load()?FixedCarrierObserverState::starting:FixedCarrierObserverState::attached;
    return !value_.begin_unknown.load();
  }
  bool request_retirement() noexcept override {
    ++value_.retire;value_.state=FixedCarrierObserverState::retiring;
    return !value_.retire_unknown.load();
  }
  FixedCarrierObserverSnapshot observe() override {
    FixedCarrierObserverSnapshot row;row.state=value_.state.load();
    constexpr std::array roots{L"R:\\",L"",L"r:\\",L"R:/",L"R:\\directory",L"\\\\server\\share\\",
        L"C:\\",L"A:\\",L"R:",L"S:\\"};
    constexpr auto good_guid=L"\\\\?\\Volume{12345678-9abc-def0-1234-56789abcdef0}\\";
    constexpr auto other_guid=L"\\\\?\\Volume{22345678-9abc-def0-1234-56789abcdef0}\\";
    if(row.state==FixedCarrierObserverState::attached) {
      row.volume_location=value_.bad_location.load()?L"C:\\not-a-volume":
          value_.changed_guid.load()?other_guid:good_guid;
      const auto root=value_.root_variant.load();
      row.local_root=root<roots.size()?roots[root]:L"";
    } else {
      if(value_.stray_root.load())row.local_root=roots[0];
      if(value_.stray_guid.load())row.volume_location=good_guid;
    }
    return row;
  }
 private:
  FixedObserverControl& value_;
};
struct LegacyRouteControl {std::atomic<unsigned> factory{},attach{},detach{},discard{};};
class FixtureLegacyAttachment final:public VolumeAttachment {
 public:
  FixtureLegacyAttachment(LegacyRouteControl& value,bool persistent):value_(value),persistent_(persistent){}
  bool retains_volume() const noexcept override {return state_!=VolumeAttachmentState::empty;}
  VolumeAttachmentView refresh() override {
    VolumeAttachmentView row;row.state=state_;row.persistent=persistent_;
    if(state_==VolumeAttachmentState::attached)row.location=L"legacy fixture";
    return row;
  }
  void attach(HANDLE) override {++value_.attach;state_=VolumeAttachmentState::attached;}
  void detach() override {++value_.detach;state_=VolumeAttachmentState::detached;}
  void discard() override {++value_.discard;state_=VolumeAttachmentState::empty;}
 private:
  LegacyRouteControl& value_;
  bool persistent_;
  VolumeAttachmentState state_=VolumeAttachmentState::empty;
};

void fixed_worker_transport_tests() {
  using namespace flitzfs::detail::worker_transport;
  const auto digest_text=[](const flitzfs::detail::Digest& digest){
    std::string hex;hex.reserve(64);
    constexpr std::string_view digits="0123456789abcdef";
    for(const auto value:digest){const auto x=std::to_integer<unsigned>(value);
      hex.push_back(digits[x>>4U]);hex.push_back(digits[x&15U]);}
    return hex;
  };
  // Exact stock SHA-256 wrapper known answers, including separate updates.
  // CNG is not an authentication claim and no provider failure is injected.
  {
    Sha256 empty;flitzfs::detail::Digest observed{};
    require(empty.start()&&empty.finish(observed)&&digest_text(observed)==
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"&&
        !empty.start()&&!empty.finish(observed),"Worker image empty SHA256 known answer");
  }
  {
    Sha256 segmented;flitzfs::detail::Digest observed{};
    std::array<unsigned char,1> first{0x61U};
    std::array<unsigned char,2> last{0x62U,0x63U};
    require(segmented.start()&&segmented.add(first)&&segmented.add(last)&&segmented.finish(observed)&&
        digest_text(observed)=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"&&
        !segmented.start()&&!segmented.add(first)&&!segmented.finish(observed),
        "Worker image segmented SHA256 known answer");
  }
  Attempt a{};a[0]=std::byte{1};a[15]=std::byte{0xE7};
  const Birth b{123U,0x0102030405060708ULL};
  const auto p=fixture_payload(Trial::ordinary,Kind::ready);
  const auto canonical=frame(Kind::ready,a,b,p);
  require(exact(canonical,Kind::ready,a,b,p),"Worker wire exact fixture");
  for(std::size_t i=0;i<canonical.size();++i){
    auto bad=canonical;bad[i]^=std::byte{1};
    require(!exact(bad,Kind::ready,a,b,p),"Worker wire single-byte corruption admitted");
  }
  constexpr std::array<std::size_t,11> fields{0,8,12,16,24,40,44,48,56,60,64};
  for(auto i:fields){
    auto bad=canonical;bad[i]^=std::byte{1};seal(bad);
    require(!exact(bad,Kind::ready,a,b,p),"Worker wire resealed wrong field admitted");
  }
  auto other=a;other[3]=std::byte{1};
  auto wrong_payload=p;wrong_payload[5]^=std::byte{1};
  require(!exact(canonical,Kind::ready,other,b,p)&&
      !exact(canonical,Kind::ready,a,Birth{b.pid+1U,b.creation},p)&&
      !exact(canonical,Kind::ready,a,Birth{b.pid,b.creation+1U},p)&&
      !exact(canonical,Kind::terminal,a,b,p)&&
      !exact(frame(Kind::ready,Attempt{},b,p),Kind::ready,Attempt{},b,p)&&
      !exact(frame(Kind::ready,a,Birth{},p),Kind::ready,a,Birth{},p)&&
      !exact(canonical,Kind::ready,a,b,wrong_payload),"Worker frame identity refusals");
  const auto final=frame(Kind::terminal,a,b,fixture_payload(Trial::ordinary,Kind::terminal));
  Page page{};
  std::ranges::copy(canonical,page.begin());
  std::ranges::copy(final,page.begin()+frame_bytes);
  require(page_exact(page,canonical,final),"Worker page exact fixture");
  page[64]^=std::byte{1};
  require(!page_exact(page,canonical,final),"Worker page stale ready admitted");
  page[64]^=std::byte{1};page.back()=std::byte{1};
  require(!page_exact(page,canonical,final),"Worker page unexpected tail admitted");
  constexpr std::array malformed{L"",L"0",L"01",L"-1",L"+17",L"17x",
      L"18446744073709551615",L"18446744073709551616"};
  for(auto value:malformed)require(!parse_handle(value),"Worker handle lexical refusal");
  require(parse_handle(L"4096")==std::optional<HANDLE>{reinterpret_cast<HANDLE>(std::uintptr_t{4096})},
      "Worker handle exact lexical fixture");

  // Actual separate synthetic child processes. Each case must naturally
  // retire before this isolated fixture constructs the next independent
  // case. This is not a successor or recovery permission for a failed
  // product-storage attempt. No parent TerminateProcess or exit inference.
  const auto awaited=[](Supervisor& owner,State pending) {
    const auto start=GetTickCount64();
    while(owner.poll()==pending&&GetTickCount64()-start<6000U)Sleep(5U);
    require(owner.state()!=pending,"Worker transport observation deadline");
  };
  std::array<Attempt,trial_roles.size()> attempts{};
  std::size_t cases=0,passed=0,holds=0,stops=0,exited=0;
  std::uint64_t image_bytes=0;flitzfs::detail::Digest image_sha{};
  for(const auto role:trial_roles){
    Supervisor owner;
    require(owner.start(role)&&owner.state()==State::waiting_ready&&owner.refusal()==Refusal::none,
        "Worker transport exact launch/admission");
    require(nonzero(owner.attempt())&&
        std::find(attempts.begin(),attempts.begin()+static_cast<std::ptrdiff_t>(cases),owner.attempt())==
          attempts.begin()+static_cast<std::ptrdiff_t>(cases),"Worker attempt not fresh");
    attempts[cases++]=owner.attempt();
    if(!image_bytes){image_bytes=owner.image_extent();image_sha=owner.image_digest();}
    require(image_bytes>0&&image_bytes<=max_image_bytes&&nonzero(image_sha)&&
        owner.image_extent()==image_bytes&&owner.image_digest()==image_sha,
        "Worker held image changed across independent attempts");
    awaited(owner,State::waiting_ready);
    const bool ready_invalid=(role==Trial::bad_ready_attempt||role==Trial::bad_ready_birth||
                              role==Trial::bad_ready_digest);
    if(ready_invalid||role==Trial::early_terminal){
      require(owner.state()==State::unknown&&owner.refusal()==
          (ready_invalid?Refusal::ready_frame:Refusal::early_terminal)&&!owner.request_stop(),
          "Worker invalid READY/early terminal admission");
    }else{
      require(owner.state()==State::ready&&owner.request_stop()&&owner.state()==State::waiting_terminal,
          "Worker single cooperative stop admission");
      ++stops;
      require(!owner.request_stop()&&owner.state()==State::waiting_terminal,
          "Worker duplicate stop changed transport");
      awaited(owner,State::waiting_terminal);
    }
    const bool success=role==Trial::ordinary||role==Trial::late_exit;
    if(success){
      require(owner.state()==State::retired&&owner.refusal()==Refusal::none,
          "Worker complete terminal snapshot refused");
      if(role==Trial::late_exit)
        require(owner.terminal_pending_seen(),"Worker terminal event falsely equated with process exit");
      const auto terminal=owner.take_terminal();
      require(terminal&&terminal->attempt==owner.attempt()&&terminal->worker.pid&&
          terminal->worker.pid!=GetCurrentProcessId()&&terminal->worker.creation&&
          nonzero(terminal->final_page)&&terminal->exit_code==0&&!owner.take_terminal(),
          "Worker exact one-shot terminal receipt");
      ++passed;
    }else{
      Refusal expected=Refusal::terminal_frame;
      if(ready_invalid)expected=Refusal::ready_frame;
      else if(role==Trial::early_terminal)expected=Refusal::early_terminal;
      else if(role==Trial::missing_terminal)expected=Refusal::terminal_event;
      else if(role==Trial::nonzero_exit)expected=Refusal::exit_code;
      else if(role==Trial::deadline)expected=Refusal::deadline;
      require(owner.state()==State::unknown&&owner.refusal()==expected&&!owner.take_terminal()&&
          !owner.request_stop()&&!owner.start(role),"Worker unknown was not sticky");
      if(role==Trial::deadline)
        require(owner.fixture_running(),"Worker deadline did not precede actual process exit");
      ++holds;
    }
    const auto code=owner.fixture_exit();
    const auto expected_code=ready_invalid?static_cast<DWORD>(FixtureWorker::bad):
        role==Trial::nonzero_exit?static_cast<DWORD>(FixtureWorker::nonzero_code):0U;
    require(code&&*code==expected_code,"Worker separate same-held natural process outcome");
    ++exited;
    require(owner.poll()==(success?State::retired:State::unknown)&&!owner.start(role)&&
        !owner.request_stop()&&!owner.take_terminal(),"Worker terminal/unknown authorized a successor");
  }
  require(cases==14U&&passed==2U&&holds==12U&&stops==10U&&exited==cases,
      "Worker transport cohort census");
  const auto hex=digest_text(image_sha);
  std::cout<<"FLITZ_FS_H9B_WORKER_TRANSPORT state=PASS synthetic_workers="<<cases
      <<" terminal="<<passed<<" transport_holds="<<holds<<" held_exit="<<exited
      <<" stop_once="<<stops<<" duplicate_stop="<<stops
      <<" rights_refusals="<<cases*5U<<" inherited_handles=7 direction_pages=2 page_bytes=4096"
      <<" one_shot_events=4 frame_bytes=128 wire_corruptions=128 resealed_fields=11"
      <<" identity_refusals=7 page_refusals=2 handle_refusals=8 image_sha256_kat=2"
      <<" image_bytes="<<image_bytes<<" image_sha256="<<hex
      <<" named_ipc=NO forced_by_supervisor=NO stream_eof=NOT_APPLICABLE"
      <<" native_provider=NO backing=NO native_mount=NO cold=NO retail=UNASSESSED\n";
}

void fixed_observer_route_tests() {
  struct Window {
    HWND h=CreateWindowExW(0,L"STATIC",L"FlitzFS fixed observer route qualification",0,
        0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
    ~Window(){if(h)(void)DestroyWindow(h);}
  } window;
  require(window.h!=nullptr,"Fixed observer fixture window");
  const auto good=std::filesystem::path(L"C:\\flitz-authored\\candidate.flfc");
  const auto selected=[&](VolumeFileAction action=VolumeFileAction::open_existing) {
    return VolumeCommand{VolumeCommandKind::attach_file,{},{},
        VolumeFileRequest{action,good,VolumeFileKind::fixed_carrier}};
  };
  const auto legacy=[&] {
    return VolumeCommand{VolumeCommandKind::attach_file,{},{},
        VolumeFileRequest{VolumeFileAction::open_existing,L"C:\\flitz-authored\\old.flfs"}};
  };
  const auto factory=[&](FixedObserverControl& value) {
    return [&value,&good](const VolumeFileRequest& request)->std::unique_ptr<FixedCarrierObserver> {
      if(request.kind!=VolumeFileKind::fixed_carrier || request.path!=good)
        throw std::runtime_error("Fixed observer received wrong explicit request");
      ++value.factory;value.last_action=request.action;
      return std::make_unique<FixtureFixedObserver>(value);
    };
  };
  const auto wait_idle=[](VolumeController& controller) {
    until([&]{return !controller.view().busy;},GetTickCount64()+10000);
  };
  const auto wait_state=[](VolumeController& controller,VolumeAttachmentState state) {
    until([&]{const auto view=controller.view();return !view.busy && view.attachment.state==state;},
        GetTickCount64()+10000);
  };
  constexpr std::array invalid_paths{
    L"candidate.flfc",L"C:\\flitz-authored\\old.flfs",L"\\\\server\\share\\candidate.flfc",
    L"\\\\?\\C:\\candidate.flfc",L"C:\\flitz-authored\\..\\candidate.flfc",
    L"C:\\flitz-authored\\file:stream.flfc",L"C:/flitz-authored/candidate.flfc",
    L"C:\\flitz-authored.\\candidate.flfc",L"C:\\\\candidate.flfc",
    L"C:\\flitz-authored\\NUL.flfc",L"C:\\COM1\\candidate.flfc",L"C:\\flitz-authored\\aUx .flfc"};
  {
    LegacyRouteControl value;
    VolumeController controller(window.h,std::make_unique<FixtureLegacyAttachment>(value,false),
        [&](const VolumeFileRequest& request)->std::unique_ptr<VolumeAttachment> {
          if(request.kind!=VolumeFileKind::legacy_volume)throw std::runtime_error("Legacy received a fixed request");
          ++value.factory;return std::make_unique<FixtureLegacyAttachment>(value,true);
        });
    require(controller.view().can_select_file() && !controller.view().can_select_fixed_file(),
        "Legacy capability changed");
    require(!controller.submit(selected()) && value.factory.load()==0,"Fixed request fell through to legacy");
    require(controller.submit(legacy()),"Legacy default request refused");
    wait_state(controller,VolumeAttachmentState::attached);
    require(!controller.view().attachment.fixed_carrier && value.factory.load()==1 && value.attach.load()==1,
        "Legacy default request did not reach sole legacy route");
    require(controller.submit({VolumeCommandKind::detach,{},{}}),"Legacy detach refused");
    wait_state(controller,VolumeAttachmentState::detached);
    require(controller.submit({VolumeCommandKind::discard,{},{}}),"Legacy close refused");
    wait_state(controller,VolumeAttachmentState::empty);
    require(value.detach.load()==1 && value.discard.load()==1,"Legacy route lifecycle changed");
    require(controller.stop(false),"Legacy controller stop refused");
    until([&]{return controller.view().stopped;},GetTickCount64()+10000);
  }
  {
    FixedObserverControl value;
    VolumeController controller(window.h,{},{},factory(value));
    require(!controller.view().can_select_file() && controller.view().can_select_fixed_file(),
        "Fixed file-only controller requires a legacy or memory attachment");
    require(!controller.submit(legacy()),"Legacy request fell through to fixed observer");
    for(const auto path:invalid_paths) {
      auto bad=selected();bad.file->path=path;
      require(!controller.submit(std::move(bad)),"Invalid fixed carrier syntax admitted");
    }
    auto bad_kind=selected();bad_kind.file->kind=static_cast<VolumeFileKind>(99);
    require(!controller.submit(std::move(bad_kind)),"Invalid fixed carrier kind admitted");
    auto bad_action=selected();bad_action.file->action=static_cast<VolumeFileAction>(99);
    require(!controller.submit(std::move(bad_action)) && value.factory.load()==0,
        "Invalid action reached fixed observer");
    for(const auto action:{VolumeFileAction::open_existing,VolumeFileAction::create_new}) {
      require(controller.submit(selected(action)),"Exact fixed file-only request refused");
      wait_state(controller,VolumeAttachmentState::attached);
      const auto view=controller.view();require(view.attachment.fixed_carrier && view.attachment.persistent &&
          view.attachment.location==L"R:\\" &&
          view.attachment.fixed_volume_guid==L"\\\\?\\Volume{12345678-9abc-def0-1234-56789abcdef0}\\" &&
          view.attachment.backing_path==good.native() && !view.can_select_fixed_file() &&
          value.last_action.load()==action,"Fixed attached observer projection mismatch");
      require(!controller.submit(selected()) && !controller.submit({VolumeCommandKind::attach,{},{}}) &&
          !controller.submit({VolumeCommandKind::discard,{},{}}) && !controller.stop(false),
          "Active fixed carrier admitted implicit successor or release");
      require(controller.submit({VolumeCommandKind::detach,{},{}}),"Fixed cooperative retirement request refused");
      wait_state(controller,VolumeAttachmentState::blocked);
      require(!controller.submit({VolumeCommandKind::detach,{},{}}) && !controller.stop(false) &&
          !controller.submit(selected()),"Fixed retirement in flight admitted retry or successor");
      value.change(FixedCarrierObserverState::retired);
      wait_state(controller,VolumeAttachmentState::detached);
      require(!controller.submit({VolumeCommandKind::attach,{},{}}) &&
          controller.view().can_exit_without_discard(),"Fixed retired observer implicit remount");
      if(action==VolumeFileAction::open_existing) {
        require(controller.submit({VolumeCommandKind::discard,{},{}}),"Known retired observer close refused");
        wait_state(controller,VolumeAttachmentState::unavailable);
        require(value.disconnect.load()==1 && value.retire.load()==1 && controller.view().can_select_fixed_file(),
            "Known retired observer close did not disconnect only");
      } else {
        require(controller.stop(true),"Known retired fixed observer exit refused");
        until([&]{return controller.view().stopped;},GetTickCount64()+10000);
        require(controller.view().message=="Local fixed carrier observer retired. Backing retained.",
            "Public fixed stop(true) bypassed the normal observer retirement path");
      }
    }
    require(value.factory.load()==2 && value.begun.load()==2 && value.retire.load()==2 &&
        value.disconnect.load()==2,"Fixed positive route count mismatch");
  }
  // Three acquisition/retirement authority failures and one malformed
  // location. Authored later "retired" input must not clear sticky UNKNOWN.
  for(unsigned arm=0;arm<4;++arm) {
    FixedObserverControl value;
    value.begin_unknown=arm==0;value.retire_unknown=arm==1;
    value.bad_location=arm==2;value.early_retired=arm==3;
    {
      VolumeController controller(window.h,{},{},factory(value));
      require(controller.submit(selected()),"Fixed uncertain fixture request refused");
      wait_idle(controller);
      if(arm==1) {
        require(controller.view().attachment.state==VolumeAttachmentState::attached &&
            controller.submit({VolumeCommandKind::detach,{},{}}),"Fixed uncertain retirement request refused");
      }
      wait_state(controller,VolumeAttachmentState::blocked);
      value.change(FixedCarrierObserverState::retired);
      require(!controller.submit({VolumeCommandKind::detach,{},{}}) &&
          !controller.submit({VolumeCommandKind::discard,{},{}}) &&
          !controller.submit({VolumeCommandKind::attach,{},{}}) &&
          !controller.submit(selected()) && !controller.stop(false),
          "Sticky fixed unknown admitted retry, release or successor");
      const auto view=controller.view();
      require(view.attachment.fixed_carrier && view.attachment.retained() &&
          view.attachment.state==VolumeAttachmentState::blocked && view.attachment.location.empty() &&
          view.attachment.fixed_volume_guid.empty() && !view.attachment.mount_path_check_available && value.disconnect.load()==0,
          "Fixed unknown did not retain observer with no usable mount location");
      // Exceptional destruction joins only this local controller. The fake
      // observer's destructor represents no worker stop or backing release.
    }
    require(value.factory.load()==1 && value.begun.load()==1 && value.retire.load()==(arm==1?1u:0u) &&
        value.disconnect.load()==1,"Fixed unknown caused an extra retirement action");
  }
  {
    FixedObserverControl value;
    {
      VolumeController controller(window.h,{},{},factory(value));
      require(controller.submit(selected()),"Fixed stale-stop fixture request refused");
      wait_state(controller,VolumeAttachmentState::attached);
      require(controller.submit({VolumeCommandKind::detach,{},{}}),"Fixed stale-stop retirement request refused");
      wait_state(controller,VolumeAttachmentState::blocked);
      value.change(FixedCarrierObserverState::retired);
      wait_state(controller,VolumeAttachmentState::detached);
      // Change the authored observer without sending a wake. The public stop
      // must either see that state already, or reobserve the stale GUI view
      // on its local worker before disconnecting. No remote action is inferred.
      value.state=FixedCarrierObserverState::unknown;
      if(controller.stop(true))
        until([&]{return controller.view().stopped;},GetTickCount64()+10000);
      else {
        value.change(FixedCarrierObserverState::unknown);
        wait_state(controller,VolumeAttachmentState::blocked);
      }
      const auto view=controller.view();
      require(view.attachment.fixed_carrier && view.attachment.state==VolumeAttachmentState::blocked &&
          !view.can_exit_without_discard() && value.disconnect.load()==0 && value.retire.load()==1,
          "Public fixed stop(true) cleared stale retirement authority");
    }
    require(value.disconnect.load()==1 && value.retire.load()==1,"Stale fixed stop caused a native action");
  }
  // Syntax is not OS mapping proof. The authored observer exercises the
  // controller's local-root/GUID projection and sticky state guards only.
  const auto require_root_hold=[&](VolumeController& controller,FixedObserverControl& value) {
    // A cooperative retiring row is blocked with status zero. Require the
    // actual sticky status before the adversarial row may be changed again.
    until([&]{const auto view=controller.view();return !view.busy &&
        view.attachment.state==VolumeAttachmentState::blocked && view.attachment.status==-1;},
        GetTickCount64()+10000);
    const auto view=controller.view();
    require(view.attachment.fixed_carrier && view.attachment.retained() &&
        view.attachment.location.empty() && view.attachment.fixed_volume_guid.empty() &&
        !view.attachment.mount_path_check_available && !controller.stop(false) &&
        !controller.submit({VolumeCommandKind::detach,{},{}}) &&
        !controller.submit({VolumeCommandKind::discard,{},{}}) && !controller.submit(selected()) &&
        value.disconnect.load()==0,"Fixed local identity HOLD released or exposed a mount");
  };
  for(unsigned root=1;root<=8;++root) {
    FixedObserverControl value;value.root_variant=root;
    {
      VolumeController controller(window.h,{},{},factory(value));
      require(controller.submit(selected()),"Fixed malformed-root fixture admission");
      require_root_hold(controller,value);
      value.root_variant=0;value.change(FixedCarrierObserverState::attached);
      require_root_hold(controller,value);
    }
    require(value.retire.load()==0 && value.disconnect.load()==1,"Malformed root caused remote action");
  }
  {
    FixedObserverControl value;
    const auto same_backing=std::filesystem::path(L"R:\\flitz-authored\\candidate.flfc");
    {
      VolumeController controller(window.h,{},{},[&](const VolumeFileRequest& request) {
        if(request.kind!=VolumeFileKind::fixed_carrier || request.path!=same_backing)
          throw std::runtime_error("Fixed same-root fixture request changed");
        ++value.factory;
        return std::make_unique<FixtureFixedObserver>(value);
      });
      auto command=selected();command.file->path=same_backing;
      require(controller.submit(std::move(command)),"Fixed same-root fixture admission");
      require_root_hold(controller,value);
    }
    require(value.retire.load()==0 && value.disconnect.load()==1,"Backing root caused remote action");
  }
  for(unsigned change=0;change<2;++change) {
    FixedObserverControl value;
    {
      VolumeController controller(window.h,{},{},factory(value));
      require(controller.submit(selected()),"Fixed changed identity fixture admission");
      wait_state(controller,VolumeAttachmentState::attached);
      if(change==0)value.root_variant=9;
      else value.changed_guid=true;
      value.change(FixedCarrierObserverState::attached);
      require_root_hold(controller,value);
      value.root_variant=0;value.changed_guid=false;
      value.change(FixedCarrierObserverState::attached);
      require_root_hold(controller,value);
    }
    require(value.retire.load()==0 && value.disconnect.load()==1,"Changed identity caused remote action");
  }
  for(unsigned stray=0;stray<3;++stray) {
    FixedObserverControl value;
    value.initial_starting=stray==0;
    value.stray_root=stray<=1;
    {
      VolumeController controller(window.h,{},{},factory(value));
      require(controller.submit(selected()),"Fixed nonattached identity fixture admission");
      if(stray!=0) {
        wait_state(controller,VolumeAttachmentState::attached);
        require(controller.submit({VolumeCommandKind::detach,{},{}}),"Fixed nonattached retirement fixture");
        wait_state(controller,VolumeAttachmentState::blocked);
        if(stray==2) {
          value.stray_guid=true;
          value.change(FixedCarrierObserverState::retired);
        }
      }
      require_root_hold(controller,value);
      value.stray_root=false;value.stray_guid=false;
      value.change(FixedCarrierObserverState::retired);
      require_root_hold(controller,value);
    }
    require(value.retire.load()==(stray==0?0u:1u) && value.disconnect.load()==1,
        "Nonattached identity caused retry or remote release");
  }
  std::cout<<"FLITZ_FS_H10_C1_LOCAL_ROOT_MODEL state=PASS malformed_root=8 backing_root=1 changed_identity=2 stray_nonattached=3 "
      <<"root_and_guid_distinct=YES sticky_unknown=YES native_mount=NO\n";
  std::cout<<"FLITZ_FS_H9A_FILE_OBSERVER_ROUTE state=PASS legacy=1 fixed=2 invalid_syntax=12 invalid_enums=2 "
      <<"sticky_unknown=4 stale_stop=1 no_fallback=YES no_implicit_remount=YES observer_disconnect_only=YES "
      <<"resident_worker=NO transport=NO native_mount=NO file_io=NO\n";
}

void model_tests() {
  DWORD before=0,after=0;
  require(GetProcessHandleCount(GetCurrentProcess(),&before)!=FALSE,"Handle baseline");
  handles("baseline");
  SIZE_T ws_min=0,ws_max=0;DWORD ws_flags=0;
  require(GetProcessWorkingSetSizeEx(GetCurrentProcess(),&ws_min,&ws_max,&ws_flags)!=FALSE,"Working-set baseline");
  {
    auto domain=MemoryVolumeDomain::create(4*1024*1024);
    rejects([]{(void)MemoryVolumeDomain::create(1024*1024);},"Duplicate domain accepted");
    rejects([&]{(void)domain.create_store(1);},"Unaligned memory store accepted");
    rejects([&]{(void)domain.create_store(5*1024*1024);},"Oversized store accepted");
    auto store=domain.create_store(65536);
    require(store->extent()==0 && domain.usage().reserved==65536 && domain.usage().resident==0,
        "New store accounting and lazy memory");
    std::array<std::byte,3> bytes{std::byte{1},std::byte{2},std::byte{3}},out{};
    store->write_exact(7,bytes);store->flush();store->read_exact(7,out);domain.verify_resident();
    require(out==bytes && store->extent()==10 && domain.usage().resident>0 &&
        domain.usage().resident<=65536,"Exact memory I/O and resident page accounting");
    store->write_exact(65536,{});require(store->extent()==10,"Empty write extended image");
    rejects([&]{store->write_exact(UINT64_MAX,bytes);},"Overflow write accepted");
    rejects([&]{store->read_exact(UINT64_MAX,out);},"Overflow read accepted");
    rejects([&]{store->admit_write(65537);},"Capacity preflight accepted");
    {
      std::array<std::shared_ptr<StoreByteIo>,63> peers;
      for(auto& peer:peers)peer=domain.create_store(4096);
      require(domain.usage().stores==64,"Bounded store registry accounting");
      rejects([&]{(void)domain.create_store(4096);},"Store registry cap accepted");
      domain.verify_resident();
    }
    require(domain.usage().stores==1,"Peer allocation retirement");
    // Domain wrapper retirement must not restore its lease while a store lives.
    auto survivor=store;
    store.reset();require(domain.usage().reserved==65536,"Shared store accounting");
    survivor.reset();domain.verify_resident();require(domain.usage().reserved==0 && domain.usage().resident==0 &&
        domain.usage().stores==0,"Store cleanup");
  }
  handles("provider-retired");
  {
    std::shared_ptr<StoreByteIo> survivor;
    {auto domain=MemoryVolumeDomain::create(1024*1024);survivor=domain.create_store(65536);}
    rejects([]{(void)MemoryVolumeDomain::create(1024*1024);},"Live backing lost domain lease");
    survivor.reset();
  }
  {
    VolumeModel model;require(!model.ready(),"Unexpected initial volume");
    model.create();const auto initial=model.view();
    const auto image_capacity=initial.reserved-262144;
    require(initial.ready && image_capacity>=4*1024*1024 && image_capacity%65536==0 &&
        initial.resident>0 && initial.resident<initial.reserved &&
        2*image_capacity+(NativeFileSession::max_optimization_bindings+1)*131072<=initial.capacity &&
        initial.files.empty(),"Initial admitted paged volume and maintenance reserve");
    rejects([&]{model.create();},"Duplicate create replaced volume");
    std::string data(8192,'A');for(std::size_t i=0;i<data.size();i+=37)data[i]='B';
    model.create_text("first.txt",data);
    require(model.read_text("first.txt")==data,"Real volume text readback");
    const auto written=VolumeModelQualification::workload(model);
    require(written==NativeWorkloadInfo{true,data.size()},"helper foreground input provenance");
    rejects([&]{model.create_text("first.txt","replacement");},"Existing file overwritten");
    require(model.read_text("first.txt")==data,"Duplicate create changed bytes");
    require(VolumeModelQualification::workload(model)==written,"rejected helper save minted input");
    rejects([&]{model.create_text("../outside","x");},"Traversal accepted");
    rejects([&]{model.create_text("large",std::string(VolumeModel::text_limit+1,'x'));},"Editor cap accepted");
    (void)model.optimize();
    require(model.read_text("first.txt")==data && !model.view().fenced,"Optimization changed file");
    const auto allocated=model.view().reserved;
    require(!model.optimize() && model.view().reserved==allocated,"Unchanged optimization repeated or leaked");
    require(VolumeModelQualification::workload(model)==written,"helper optimization minted/reset input");
    model.create_text("empty.txt","");require(model.read_text("empty.txt").empty(),"Empty file readback");
    require(VolumeModelQualification::workload(model)==written,"helper empty file minted input");
    const std::string unicode="UTF-8: \xCE\xB1\xCE\xB2 \xF0\x9F\x9A\x80";
    model.create_text("utf8.txt",unicode);
    require(model.read_text("utf8.txt")==unicode,"UTF-8 byte preservation");
    require(VolumeModelQualification::workload(model)==NativeWorkloadInfo{true,data.size()+unicode.size()},
        "helper UTF-8 byte count mismatch");
    model.discard();require(!model.ready(),"Discard retained engine");
  }
  advice_application_tests();
  handles("volume-retired");
  {
    auto window=CreateWindowExW(0,L"STATIC",L"FlitzFS controller qualification",0,
        0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
    require(window!=nullptr,"Message-only controller window");
    {
      VolumeController controller(window);
      require(!controller.submit({VolumeCommandKind::stop,{},{}}),"Queued stop accepted");
      require(!controller.submit({VolumeCommandKind::create_text,{},std::string(16385,'x')}),"Oversized command accepted");
      require(controller.submit({VolumeCommandKind::create,{},{}}),"Create command refused");
      const auto deadline=GetTickCount64()+10000;
      until([&]{return !controller.view().busy;},deadline);
      require(controller.view().volume.ready,"Controller did not create real volume");
      require(!controller.stop(false),"Implicit temporary volume discard accepted");
      require(controller.submit({VolumeCommandKind::create_text,"owned.txt","controller bytes"}),"Write command refused");
      until([&]{return !controller.view().busy;},deadline);
      require(controller.submit({VolumeCommandKind::read_text,"owned.txt",{}}),"Read command refused");
      until([&]{return !controller.view().busy;},deadline);
      require(controller.view().text=="controller bytes","Controller readback");
      require(controller.stop(true),"Explicit stop refused");
      until([&]{return controller.view().stopped;},deadline);
      require(!controller.view().volume.ready && !controller.view().notification_failed,"Stop/notification retirement");
    }
    require(DestroyWindow(window)!=FALSE,"Controller window cleanup");
  }
  handles("controller-retired");
  SIZE_T final_min=0,final_max=0;DWORD final_flags=0;
  require(GetProcessWorkingSetSizeEx(GetCurrentProcess(),&final_min,&final_max,&final_flags)!=FALSE &&
      final_min==ws_min && final_max==ws_max && final_flags==ws_flags,"Working-set lease not restored");
  require(MemoryVolumeDomain::cleanup_healthy(),"Memory cleanup health");
  require(GetProcessHandleCount(GetCurrentProcess(),&after)!=FALSE,"Final handle observation");
  std::cout<<"Application handle balance: "<<before<<" -> "<<after<<"\n";
  require(after==before,"Controller handle leak");
}
std::array<std::string,3> related_extent_family() {
  // Large enough to cross an isolation-bank boundary even after Zstandard.
  // Keep the input valid text and each member distinct, with a shared block.
  std::string base(kNativeExtentBytes,'!');
  std::uint32_t state=0x8934cb57;
  for(auto& c:base) {
    state^=state<<13;state^=state>>17;state^=state<<5;
    c=static_cast<char>('!'+state%94);
  }
  std::array<std::string,3> files{base,base,base};
  for(std::size_t i=1;i<files.size();++i) {
    auto& c=files[i][i*911];
    c=c=='!'?'"':'!';
  }
  return files;
}
std::string family_name(std::size_t index) {return "family-"+std::to_string(index);}
void drive_quiet_maintenance(VolumeModel& model,NativeMaintenanceObservation& observation) {
  for(unsigned i=0;i<500 && model.maintenance_pending();++i) {
    ++observation.sequence;observation.captured_ms+=1000;
    model.maintain_groups(observation,observation.captured_ms);
  }
}
void maintenance_tests() {
  // Real OS collector and current-thread priority, without a provider, file,
  // process worker or remote counter. Failed collection is a test failure.
  {
    const auto priority=GetThreadPriority(GetCurrentThread());require(priority!=THREAD_PRIORITY_ERROR_RETURN,"Priority query");
    {MaintenanceThreadScope scope;require(scope.active(),"Background resource mode unavailable");
      require(scope.finish(),"Background resource priority restoration failed");}
    require(GetThreadPriority(GetCurrentThread())==priority,"Priority changed after background scope");
    WindowsMaintenanceHost host;auto observation=host.observe(false);
    require(!observation.valid,"Cold CPU rate observation admitted");
    const auto deadline=GetTickCount64()+6000;
    until([&]{
      if(host.status()==MaintenanceHostStatus::unavailable)throw std::runtime_error("Built-in CPU telemetry unavailable");
      if(host.next_delay_ms())return false;
      observation=host.observe(false);return observation.valid;
    },deadline);
    require(observation.cpu_total_ticks && observation.cpu_busy_ticks<=observation.cpu_total_ticks &&
        observation.cpu_window_ms>=1000 && observation.cpu_window_ms<=2000 &&
        observation.physical_total && observation.physical_available<=observation.physical_total &&
        observation.commit_limit && observation.commit_available<=observation.commit_limit,"Invalid live resource ratios");
    const auto busy_ppm=1'000'000.0*static_cast<double>(observation.cpu_busy_ticks)/
        static_cast<double>(observation.cpu_total_ticks);
    std::cout<<"Live maintenance telemetry: busy_ppm="<<busy_ppm<<" window_ms="<<observation.cpu_window_ms
        <<" physical_available="<<observation.physical_available<<" commit_available="<<observation.commit_available<<"\n";
  }
  auto observation=NativeMaintenanceObservation{};observation.valid=true;
  observation.physical_total=16ULL<<30;observation.physical_available=12ULL<<30;
  observation.commit_limit=32ULL<<30;observation.commit_available=24ULL<<30;
  observation.cpu_total_ticks=1000;observation.cpu_window_ms=1000;
  // Even a strong similarity match can be unprofitable after foreground Zstd.
  if(store_zstd_available()) {
    VolumeModel model;model.create();std::string a(8192,'K'),b=a,c=a;b[1]='L';c[5]='M';
    model.create_text("a",a);model.create_text("b",b);model.create_text("c",c);
    const auto before=model.view().physical_bytes;
    drive_quiet_maintenance(model,observation);
    const auto progress=model.maintenance_progress();
    require(!model.maintenance_pending() && progress.phase==NativeMaintenancePhase::idle &&
        progress.declined_groups>0 && progress.published_groups==0,"Already compact files should decline grouping");
    require(model.view().physical_bytes==before,"Declined group wrote to backing");
    require(model.read_text("a")==a && model.read_text("b")==b && model.read_text("c")==c,"Declined group changed file bytes");
    model.discard();require(MemoryVolumeDomain::cleanup_healthy(),"Declined group model did not retire");
    std::cout<<"Already compact groups declined="<<progress.declined_groups<<"\n";
  }
  const auto family=related_extent_family();
  // The real locked provider uses modeled quiet observations for this case.
  {
    VolumeModel model;model.create();
    for(std::size_t i=0;i<family.size();++i)
      VolumeModelQualification::create_extent(model,family_name(i),family[i]);
    drive_quiet_maintenance(model,observation);
    const auto progress=model.maintenance_progress();
    require(!model.maintenance_pending() && progress.phase==NativeMaintenancePhase::idle &&
        progress.published_groups==1 && progress.minimum_compacted_bytes_saved>0,
        "Windows provider did not automatically group a profitable file family");
    for(std::size_t i=0;i<family.size();++i)
      require(VolumeModelQualification::read_extent(model,family_name(i))==family[i],"Windows background grouping changed file bytes");
    require(model.optimize(),"Paged application maintenance failed");
    for(std::size_t i=0;i<family.size();++i)
      require(VolumeModelQualification::read_extent(model,family_name(i))==family[i],"Paged application maintenance changed grouped bytes");
    VolumeModelQualification::create_extent(model,"later",family.front());
    for(unsigned i=0;i<500 && model.maintenance_progress().owned_payload_bytes==0;++i) {
      ++observation.sequence;observation.captured_ms+=1000;
      model.maintain_groups(observation,observation.captured_ms);
    }
    require(model.maintenance_progress().owned_payload_bytes>0,"No helper private work to retire");
    model.stop_maintenance();
    require(!model.maintenance_pending() && model.maintenance_progress().owned_payload_bytes==0 &&
        VolumeModelQualification::read_extent(model,family_name(0))==family.front() &&
        VolumeModelQualification::read_extent(model,"later")==family.front(),
        "Stopping optional work retained buffers or changed data");
    model.discard();require(MemoryVolumeDomain::cleanup_healthy(),"Grouped model did not retire");
    std::cout<<"Profitable family groups="<<progress.published_groups
        <<" compacted_savings_lower_bound="<<progress.minimum_compacted_bytes_saved<<"\n";
  }
  // Real telemetry can admit or defer maintenance while foreground work proceeds.
  // Small text files may already be compact enough to decline grouping.
  {
    auto window=CreateWindowExW(0,L"STATIC",L"FlitzFS idle integration qualification",0,
        0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
    require(window!=nullptr,"Maintenance controller window");
    {
      VolumeController controller(window);const auto deadline=GetTickCount64()+60000;
      auto command=[&](VolumeCommand c){require(controller.submit(std::move(c)),"Foreground refused during background maintenance");
        until([&]{return !controller.view().busy;},deadline);require(!controller.view().volume.fenced,"Maintenance fenced volume");};
      command({VolumeCommandKind::create,{},{}});
      std::array<std::string,3> texts;
      texts.fill(std::string(8192,'K'));texts[1][1]='L';texts[2][5]='M';
      for(std::size_t i=0;i<texts.size();++i)command({VolumeCommandKind::create_text,family_name(i),texts[i]});
      const auto resource_deferred=[](const VolumeControllerView& v) {
        const auto& p=v.volume.maintenance;
        return v.maintenance_host==MaintenanceHostStatus::ready && v.volume.maintenance_pending &&
            p.phase==NativeMaintenancePhase::deferred &&
            (p.deferral==NativeMaintenanceDeferral::cpu || p.deferral==NativeMaintenanceDeferral::memory);
      };
      until([&]{const auto v=controller.view();require(!v.maintenance_disabled,"Native background scheduling disabled");
        const auto& p=v.volume.maintenance;
        return !v.volume.maintenance_pending ||
            (p.phase==NativeMaintenancePhase::preparing && p.owned_payload_bytes>0) || resource_deferred(v);},deadline);
      const auto selected=controller.view();
      const bool interleaved=selected.volume.maintenance.phase==NativeMaintenancePhase::preparing &&
          selected.volume.maintenance.owned_payload_bytes>0;
      command({VolumeCommandKind::read_text,family_name(0),{}});
      require(controller.view().text==texts.front(),"Foreground read during maintenance");
      const auto content_generation=controller.view().content_generation;
      until([&]{const auto v=controller.view();require(!v.maintenance_disabled,"Native background scheduling disabled");
        return !v.volume.maintenance_pending || resource_deferred(v);},deadline);
      const auto completed=controller.view();
      const bool settled=!completed.volume.maintenance_pending;
      const bool published=completed.volume.maintenance.published_groups>0;
      if(settled) {
        if(store_zstd_available())
          require(!published && completed.volume.maintenance.declined_groups>0,"Live compact files should decline grouping");
        else require(published,"Live idle grouping did not publish");
      } else require(resource_deferred(completed),"Pending live maintenance lacks a qualified resource deferral");
      require(completed.content_generation==content_generation,"Background work changed foreground content generation");
      for(std::size_t i=0;i<texts.size();++i) {
        command({VolumeCommandKind::read_text,family_name(i),{}});
        require(controller.view().text==texts[i],"Live family readback");
      }
      require(controller.stop(true),"Maintenance controller stop refused");until([&]{return controller.view().stopped;},deadline);
      std::cout<<"Live idle groups="<<completed.volume.maintenance.published_groups<<" samples="<<completed.volume.maintenance.sampled_extents
          <<" control_generation="<<completed.content_generation<<" notifications="<<completed.generation
          <<" quanta="<<completed.maintenance_quanta<<" continued_steps="<<completed.continued_preparation_steps
          <<" elapsed_ns="<<completed.maintenance_elapsed_ns
          <<" maximum_quantum_ns="<<completed.maintenance_maximum_quantum_ns<<"\n";
      std::cout<<"Live maintenance outcome="<<(settled?"settled":"resource-deferred")
          <<" preparation_interleave="<<interleaved<<" publication_exercised="<<published
          <<" deferral="<<static_cast<unsigned>(completed.volume.maintenance.deferral)<<"\n";
    }
    require(DestroyWindow(window)!=FALSE && MemoryVolumeDomain::cleanup_healthy(),"Live maintenance controller retirement");
  }
}
HWND find_window(DWORD pid) {
  struct Context{DWORD pid;HWND window=nullptr;}context{pid};
  EnumWindows([](HWND window,LPARAM param)->BOOL {
    auto& c=*reinterpret_cast<Context*>(param);DWORD owner=0;GetWindowThreadProcessId(window,&owner);
    wchar_t kind[96]{};
    if(owner==c.pid && GetClassNameW(window,kind,96)>0 &&
        std::wstring_view(kind)==L"FlitzFS.VolumeApp.Experimental"){c.window=window;return FALSE;}
    return TRUE;
  },reinterpret_cast<LPARAM>(&context));
  return context.window;
}
LRESULT send(HWND window,UINT message,WPARAM w=0,LPARAM l=0,DWORD wait_ms=1000,
    const char* phase=nullptr) {
  DWORD_PTR result=0;
  const auto control=GetDlgCtrlID(window);
  SetLastError(ERROR_SUCCESS);const auto started=GetTickCount64();
  const UINT flags=SMTO_ABORTIFHUNG|SMTO_BLOCK|(phase?SMTO_ERRORONEXIT:0U);
  const auto dispatched=SendMessageTimeoutW(window,message,w,l,flags,wait_ms,&result);
  if(!dispatched) {
    const auto error=GetLastError();
    const auto prefix=phase?std::string{"GUI initial-editor phase="}+phase+
        (error==ERROR_TIMEOUT?" timeout, outcome unobserved: ":" dispatch failed, outcome unobserved: "):
        std::string{"GUI message failed: "};
    throw std::runtime_error(prefix+"control="+std::to_string(control)+
        " message="+std::to_string(message)+" Win32="+std::to_string(error)+
        " elapsed_ms="+std::to_string(GetTickCount64()-started));
  }
  return static_cast<LRESULT>(result);
}
constexpr DWORD initial_editor_wait(ULONGLONG now,ULONGLONG deadline,DWORD cap) noexcept {
  if(now>=deadline)return 0;
  const auto remaining=deadline-now;
  return remaining>cap?cap:static_cast<DWORD>(remaining);
}
static_assert(initial_editor_wait(0,10000,3000)==3000);
static_assert(initial_editor_wait(9999,10000,3000)==1);
static_assert(initial_editor_wait(10000,10000,3000)==0);
static_assert(initial_editor_wait(10001,10000,3000)==0);
static_assert(initial_editor_wait(0,0xffffffffffffffffULL,3000)==3000);
LRESULT initial_editor_send(HWND editor,UINT message,WPARAM w,LPARAM l,ULONGLONG deadline,
    DWORD cap,const char* phase) {
  const auto budget=initial_editor_wait(GetTickCount64(),deadline,cap);
  if(!budget)
    throw std::runtime_error(std::string{"GUI initial-editor phase="}+phase+" deadline before dispatch");
  return send(editor,message,w,l,budget,phase);
}
void set_initial_editor(HWND window,DWORD expected_pid,ULONGLONG deadline,const std::wstring& payload) {
  constexpr int editor_id=112;
  const auto editor=GetDlgItem(window,editor_id);
  require(editor!=nullptr,"GUI initial editor control missing");
  const auto verify=[&]{
    DWORD owner=0,editor_owner=0;
    const auto window_thread=GetWindowThreadProcessId(window,&owner);
    const auto editor_thread=GetWindowThreadProcessId(editor,&editor_owner);
    wchar_t kind[16]{};
    require(expected_pid && window_thread && window_thread==editor_thread &&
        owner==expected_pid && editor_owner==expected_pid && GetDlgItem(window,editor_id)==editor &&
        GetParent(editor)==window && IsWindowVisible(editor) && IsWindowEnabled(editor) &&
        GetClassNameW(editor,kind,16)>0 && CompareStringOrdinal(kind,-1,L"Edit",-1,TRUE)==CSTR_EQUAL,
        "GUI initial editor owner, class or enabled role unavailable");
  };
  verify();
  (void)initial_editor_send(editor,WM_NULL,0,0,deadline,1000,"ready");
  verify();
  require(initial_editor_send(editor,WM_SETTEXT,0,reinterpret_cast<LPARAM>(payload.c_str()),
      deadline,3000,"set")==TRUE,"GUI initial editor rejected text");
  verify();
  // One spare data slot distinguishes an exact match from truncated extra content.
  std::wstring actual(payload.size()+2,L'\0');
  const auto copied=initial_editor_send(editor,WM_GETTEXT,actual.size(),
      reinterpret_cast<LPARAM>(actual.data()),deadline,1000,"readback");
  require(copied==static_cast<LRESULT>(payload.size()) &&
      std::equal(payload.begin(),payload.end(),actual.begin()),"GUI initial editor text readback differs");
}
std::wstring text(HWND window) {
  const auto count=send(window,WM_GETTEXTLENGTH);
  require(count>=0 && count<=32768,"GUI text cap");
  std::wstring result(static_cast<std::size_t>(count)+1,L'\0');
  const auto actual=send(window,WM_GETTEXT,result.size(),reinterpret_cast<LPARAM>(result.data()));
  require(actual>=0 && actual<=count,"GUI text read");
  result.resize(static_cast<std::size_t>(actual));return result;
}
std::wstring disposable_mount_parent() {
  wchar_t nonce[64]{};
  const auto size=GetEnvironmentVariableW(L"FLITZFS_DISPOSABLE_GUEST_MOUNT",nonce,64);
  require(size==32 && std::all_of(nonce,nonce+size,[](wchar_t c) {
    return (c>=L'0' && c<=L'9') || (c>=L'a' && c<=L'f');
  }),"Mounted GUI trial requires disposable guest admission");
  wchar_t model[128]{};
  DWORD model_size=sizeof(model);
  require(RegGetValueW(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\BIOS",L"SystemProductName",
      RRF_RT_REG_SZ,nullptr,model,&model_size)==ERROR_SUCCESS && std::wstring_view(model)==L"Virtual Machine",
      "Mounted GUI trial requires a virtual guest");
  DWORD container=0,container_size=sizeof(container);
  require(RegGetValueW(HKEY_LOCAL_MACHINE,L"SYSTEM\\CurrentControlSet\\Control",L"ContainerType",RRF_RT_REG_DWORD,
      nullptr,&container,&container_size)==ERROR_SUCCESS && container==4,
      "Mounted GUI trial requires the disposable Windows Sandbox guest");
  const auto parent=L"C:\\FlitzFS-guest-"+std::wstring(nonce,size)+L"\\mount-parent";
  wchar_t temporary[MAX_PATH]{};
  const auto length=GetTempPath2W(static_cast<DWORD>(std::size(temporary)),temporary);
  require(length<std::size(temporary) && std::wstring_view(temporary,length)==parent+L"\\",
      "Mounted GUI trial requires a private temporary mount parent");
  return parent;
}

struct MountedTrialFile {
  HANDLE file;
  MountedTrialFile(const std::filesystem::path& name,DWORD access,DWORD disposition,DWORD share=FILE_SHARE_READ,
      DWORD flags=FILE_ATTRIBUTE_NORMAL):
      file(CreateFileW(name.c_str(),access,share,nullptr,disposition,flags,nullptr)) {
    if(file==INVALID_HANDLE_VALUE)
      throw std::runtime_error("Mounted test file open failed with Windows status "+std::to_string(GetLastError()));
  }
  ~MountedTrialFile(){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
  bool close() noexcept {
    if(!CloseHandle(file))return false;
    file=INVALID_HANDLE_VALUE;
    return true;
  }
  MountedTrialFile(const MountedTrialFile&)=delete;
  MountedTrialFile& operator=(const MountedTrialFile&)=delete;
};

std::filesystem::path named_corpus_path(const std::filesystem::path& root,std::string_view path) {
  auto relative=std::filesystem::path(std::u8string(path.begin(),path.end()));
  relative.make_preferred();
  return root/relative;
}

// Shared named-file population and exact readback for mounted or ordinary paths.
void write_named_corpus(const std::filesystem::path& root,const native_fixture::NamedCorpusFixture& corpus) {
  for(const auto& directory:corpus.directories())
    require(CreateDirectoryW(named_corpus_path(root,directory).c_str(),nullptr),"Named directory creation failed");
  for(const auto& file:corpus.files()) {
    MountedTrialFile out(named_corpus_path(root,file.path),GENERIC_WRITE,CREATE_NEW);
    const auto bytes=corpus.read(file);
    DWORD written=0;
    require(WriteFile(out.file,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr) &&
        written==bytes.size() && FlushFileBuffers(out.file),"Named file write or flush failed");
  }
}

void verify_named_corpus(const std::filesystem::path& root,const native_fixture::NamedCorpusFixture& corpus,
    std::string_view replaced={},std::string_view replacement={}) {
  std::set<std::filesystem::path> expected;
  for(const auto& file:corpus.files()) {
    const auto name=named_corpus_path(root,file.path==replaced?replacement:std::string_view(file.path));
    expected.insert(name.lexically_relative(root));
    MountedTrialFile in(name,GENERIC_READ,OPEN_EXISTING);
    LARGE_INTEGER size;
    std::vector<std::byte> actual(static_cast<std::size_t>(file.bytes));
    DWORD transferred=0;
    require(GetFileSizeEx(in.file,&size) && size.QuadPart==static_cast<LONGLONG>(file.bytes) &&
        ReadFile(in.file,actual.data(),static_cast<DWORD>(actual.size()),&transferred,nullptr) &&
        transferred==actual.size() && actual==corpus.read(file),"Named file differs");
  }
  for(const auto& entry:std::filesystem::recursive_directory_iterator(root))
    if(entry.is_regular_file())require(expected.erase(entry.path().lexically_relative(root))==1,
        "Named enumeration returned an unexpected file");
  require(expected.empty(),"Named enumeration omitted files");
}

#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
constexpr auto named_mount_leaf=L"named-inline-fixture";
constexpr std::string_view named_rename="inline-rename-proof";

const native_fixture::NamedCorpusFixture::File& named_edit_file(const native_fixture::NamedCorpusFixture& corpus) {
  const auto selected=std::ranges::find_if(corpus.files(),[](const auto& file) {
    return file.bytes && file.bytes<=detail::kIndexedInlineFileBytes;
  });
  require(selected!=corpus.files().end(),"Named inline workload requires a nonempty short file");
  return *selected;
}

void named_mounted_client(const std::filesystem::path& fixture,bool reopened) {
  const auto root=std::filesystem::path(disposable_mount_parent())/named_mount_leaf;
  const native_fixture::NamedCorpusFixture corpus(fixture);
  const auto& edited=named_edit_file(corpus);
  const auto original=named_corpus_path(root,edited.path);
  const auto renamed=named_corpus_path(root,named_rename);
  if(!reopened) {
    write_named_corpus(root,corpus);
    {
      MountedTrialFile out(original,GENERIC_READ|GENERIC_WRITE,OPEN_EXISTING);
      LARGE_INTEGER end;
      end.QuadPart=kNativeExtentBytes+17;
      const std::byte tail{0x4b};
      DWORD transferred=0;
      require(SetFilePointerEx(out.file,end,nullptr,FILE_BEGIN) &&
          WriteFile(out.file,&tail,1,&transferred,nullptr) && transferred==1 &&
          FlushFileBuffers(out.file),"Named inline sparse extension failed");
      auto expected=corpus.read(edited);
      expected.resize(static_cast<std::size_t>(end.QuadPart));
      expected.push_back(tail);
      std::vector<std::byte> actual(expected.size());
      require(SetFilePointerEx(out.file,{},nullptr,FILE_BEGIN) &&
          ReadFile(out.file,actual.data(),static_cast<DWORD>(actual.size()),&transferred,nullptr) &&
          transferred==actual.size() && actual==expected,"Named inline sparse extension changed bytes");
      end.QuadPart=static_cast<LONGLONG>(edited.bytes);
      require(SetFilePointerEx(out.file,end,nullptr,FILE_BEGIN) && SetEndOfFile(out.file) &&
          FlushFileBuffers(out.file),"Named inline shrink failed");
    }
    require(MoveFileW(original.c_str(),renamed.c_str()),"Named inline rename failed");
  }
  require(GetFileAttributesW(original.c_str())==INVALID_FILE_ATTRIBUTES &&
      GetLastError()==ERROR_FILE_NOT_FOUND,"Named inline rename retained its original path");
  verify_named_corpus(root,corpus,edited.path,named_rename);
}

void named_mounted_inline(const std::filesystem::path& fixture,const app_fixture::Budget& budget) {
  const auto parent=disposable_mount_parent();
  const auto root=std::filesystem::path(parent)/named_mount_leaf;
  require(GetFileAttributesW(root.c_str())==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND,
      "Named inline mount requires a fresh leaf");
  std::wstring executable(32768,L'\0');
  const auto length=GetModuleFileNameW(nullptr,executable.data(),static_cast<DWORD>(executable.size()));
  require(length && length<executable.size(),"Named client executable identity unavailable");
  executable.resize(length);
  const native_fixture::NamedCorpusFixture corpus(fixture);
  require(corpus.files().size()<=512 && corpus.logical_bytes()<=4ULL*1024*1024,"Named mounted fixture exceeds its budget");
  const auto& edited=named_edit_file(corpus);
  std::uint64_t extent_bound=0;
  for(const auto& file:corpus.files())
    if(file.bytes>detail::kIndexedInlineFileBytes)
      extent_bound+=(file.bytes+kNativeExtentBytes-1)/kNativeExtentBytes;
  const NativeWriteMountPlan plan{root.wstring(),true,true};
  const auto api=load_volume_app_winfsp();
  {
    WinFspMemoryVolume volume(api,plan,NativeImageKind::indexed_paged);
    for(const bool reopened:{false,true}) {
      until([&] {
        const auto status=volume.view();
        if(status.state==SessionState::failed || status.retired || status.offline)
          throw std::runtime_error("Named inline mount status "+std::to_string(status.start_status));
        return status.state==SessionState::running;
      },GetTickCount64()+25000,"Named inline mount did not start");
      const auto result=run_bounded_process(executable,
          {L"--named-inline-client-sandbox",fixture.wstring(),reopened?L"reopen":L"populate"},
          {static_cast<std::size_t>(budget.child_memory_mib(64)),2000,40000,16});
      if(!result.exit_confirmed || result.timed_out || result.exit_code)
        throw std::runtime_error("Named mounted client failed with process status "+std::to_string(result.exit_code));
      volume.stop_and_join();
      require(volume.view().retired && volume.view().write_restart_ready &&
          GetFileAttributesW(root.c_str())==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND,
          "Named mounted owner did not retire");
      {
        const auto view=volume.inspect_retired();
        const auto& selected=view.filesystem();
        selected.verify_all();
        const auto usage=selected.allocation_usage();
        require(usage.live_extents && usage.live_extents<=extent_bound,"Fresh Windows memory volume missed inline placement");
        for(const auto& file:corpus.files()) {
          const auto path=file.path==edited.path?named_rename:std::string_view(file.path);
          require(selected.read(path,0,static_cast<std::uint32_t>(file.bytes))==corpus.read(file),
              "Independent named CPU reopen changed bytes");
        }
        std::cout<<"named_inline_mounted reopened="<<reopened<<" files="<<corpus.files().size()
            <<" directories="<<corpus.directories().size()<<" live_extents="<<usage.live_extents
            <<" independent_cpu=1 client_retired=1 dispatcher_retired=1"
            <<" client_peak_commit="<<result.peak_committed_bytes<<'\n';
      }
      if(!reopened)volume.remount(api,plan);
    }
  }
  require(MemoryVolumeDomain::cleanup_healthy(),"Named inline memory backing did not retire");
}
#endif

struct MountedWritableView {
  explicit MountedWritableView(HANDLE file) {
    section=CreateFileMappingW(file,nullptr,PAGE_READWRITE,0,0,nullptr);
    require(section!=nullptr,"Mounted writable section creation failed");
    view=static_cast<std::byte*>(MapViewOfFile(section,FILE_MAP_WRITE,0,0,0));
    if(!view){
      CloseHandle(section);
      throw std::runtime_error("Mounted writable view mapping failed");
    }
  }
  ~MountedWritableView(){UnmapViewOfFile(view);CloseHandle(section);}
  MountedWritableView(const MountedWritableView&)=delete;
  MountedWritableView& operator=(const MountedWritableView&)=delete;
  HANDLE section=nullptr;
  std::byte* view=nullptr;
};

// The client owns this transcript outside the mounted namespace. IDs describe
// observations, including conflicting requests, independently of helper state.
class MountedClientTrace {
 public:
  explicit MountedClientTrace(const std::filesystem::path& path):output_(path,GENERIC_WRITE,CREATE_NEW) {}

  void start_cycle(unsigned cycle) noexcept {cycle_=cycle;}
  void record(std::string_view operation,std::string_view path,DWORD status,
      std::uint64_t offset=0,std::uint64_t requested=0,std::uint64_t transferred=0,
      std::string_view digest={},std::string_view target={}) {
    // The transcript only receives fixed/generated ASCII fixture names.
    const auto safe=[](std::string_view value) {
      return std::all_of(value.begin(),value.end(),[](char c) {
        return c>=0x20 && c<=0x7e && c!='"' && c!='\\';
      });
    };
    require(safe(operation) && safe(path) && safe(digest) && safe(target),"Invalid trace field");
    auto line="{\"id\":"+std::to_string(++records_)+",\"cycle\":"+std::to_string(cycle_)+
        ",\"operation\":\""+std::string(operation)+"\",\"path\":\""+std::string(path)+
        "\",\"status\":"+std::to_string(status)+",\"offset\":"+std::to_string(offset)+
        ",\"requested\":"+std::to_string(requested)+",\"transferred\":"+std::to_string(transferred);
    if(!digest.empty())line+=",\"blake3\":\""+std::string(digest)+"\"";
    if(!target.empty())line+=",\"target\":\""+std::string(target)+"\"";
    line+="}\n";
    require(line.size()<=2*1024*1024-bytes_,"Mounted client transcript exceeded its fixture budget");
    DWORD written=0;
    require(WriteFile(output_.file,line.data(),static_cast<DWORD>(line.size()),&written,nullptr) &&
        written==line.size(),"Mounted client transcript write failed");
    bytes_+=written;
  }

  void checkpoint() {require(FlushFileBuffers(output_.file),"Mounted client transcript flush failed");}
  std::uint64_t records() const noexcept {return records_;}

 private:
  MountedTrialFile output_;
  unsigned cycle_=0;
  std::uint64_t records_=0,bytes_=0;
};

bool observe_mounted_call(MountedClientTrace* trace,std::string_view operation,std::string_view path,
    BOOL result,std::string_view target={}) {
  const auto status=result?ERROR_SUCCESS:GetLastError();
  if(trace)trace->record(operation,path,status,0,0,0,{},target);
  return result!=FALSE;
}

void write_mounted_bytes(HANDLE,const std::vector<std::byte>&,bool truncate=false,
    MountedClientTrace* trace=nullptr,std::string_view path={});

enum class MountedRecoveryPhase {none,interrupt,resume};
enum class MountedRecoveryOperation {create_file,overwrite_and_rename};
enum class MountedReclaimBacking {packed,sparse};
struct MountedReclaimCycle {
  MountedReclaimBacking backing;
  unsigned cycle=0;
  std::uint64_t baseline_ceiling=0;
  std::uint64_t peak_allocated=0;
  bool mixed_flush=false;
  bool observe_controller=false;
  std::vector<std::byte> cached_payload;
  MountedClientTrace* client_trace=nullptr;
};
struct MountedFileActivation {
  std::filesystem::path path;
  VolumeFileAction action=VolumeFileAction::create_new;
  std::optional<DWORD> serial;
  bool expect_create_conflict=false;
  bool populated=false;
  MountedRecoveryPhase recovery=MountedRecoveryPhase::none;
  MountedRecoveryOperation interruption=MountedRecoveryOperation::create_file;
  std::uint64_t original_inode=0,original_creation_time=0;
  std::wstring interrupted_mount;
  std::shared_ptr<ProcessObserver> interrupted_owner;
  std::vector<std::byte> packed_witness;
  std::vector<std::byte> packed_payload;
  bool compare_packed_reclaimer=false;
  bool packed_release_pending=false;
  std::optional<MountedReclaimCycle> reclamation;
};

constexpr std::size_t mounted_trace_files=1024;
constexpr std::size_t mapped_trace_file=0,overwritten_trace_file=64,renamed_trace_file=13;
constexpr auto mounted_trace_directory=L"Population";
constexpr auto mounted_trace_seed=0x19e5ce9bU;

std::string mounted_trace_name(std::size_t i,bool edited) {
  if(edited && i==renamed_trace_file)return "retained-rename.bin";
  return "entry-"+std::to_string(i)+".bin";
}

std::wstring mounted_trace_path(const std::wstring& directory,std::size_t i,bool edited=false) {
  const auto name=mounted_trace_name(i,edited);
  return directory+L"\\"+std::wstring(name.begin(),name.end());
}

std::size_t mounted_trace_size(std::size_t i,bool edited) noexcept {
  if(edited && i==overwritten_trace_file)return 93;
  return i%64==0?kNativeExtentBytes+79:271+i%389;
}

std::vector<std::byte> mounted_trace_bytes(std::size_t i,bool edited) {
  std::vector<std::byte> bytes(mounted_trace_size(i,edited));
  auto state=mounted_trace_seed^static_cast<std::uint32_t>(i);
  for(auto& value:bytes) {
    state=state*1664525U+1013904223U;
    value=static_cast<std::byte>(state>>24);
  }
  if(edited && i==overwritten_trace_file)bytes.front()^=std::byte{0xc3};
  if(edited && i==mapped_trace_file)
    std::fill_n(bytes.begin()+kNativeExtentBytes-23,64,std::byte{0x6d});
  return bytes;
}

template<class Reader>
detail::Digest verify_mounted_trace(Reader read) {
  std::array<detail::Digest,mounted_trace_files> digests{};
  for(std::size_t i=0;i<digests.size();++i) {
    const auto expected=mounted_trace_bytes(i,true);
    const auto actual=read(i,static_cast<DWORD>(expected.size()));
    require(actual==expected,"Populated mount file payload differs");
    digests[i]=detail::record_digest(actual);
  }
  return detail::record_digest(std::as_bytes(std::span(digests)));
}

std::string hex_mounted_digest(const detail::Digest& digest) {
  constexpr char hex[]="0123456789abcdef";
  std::string text;
  text.reserve(2*digest.size());
  for(const auto b:digest) {
    const auto value=std::to_integer<unsigned>(b);
    text.push_back(hex[value>>4]);text.push_back(hex[value&15U]);
  }
  return text;
}

void print_mounted_trace_digest(const char* phase,const detail::Digest& digest) {
  std::cout<<"mounted_population phase="<<phase<<" seed="<<mounted_trace_seed
      <<" files="<<mounted_trace_files<<" blake3="<<hex_mounted_digest(digest)<<'\n';
}

void write_mounted_trace(const std::wstring& directory,MountedClientTrace* trace=nullptr) {
  require(observe_mounted_call(trace,"mkdir","Population",CreateDirectoryW(directory.c_str(),nullptr)),
      "Populated directory creation failed");
  for(std::size_t i=0;i<mounted_trace_files;++i) {
    const auto bytes=mounted_trace_bytes(i,false);
    MountedTrialFile file(mounted_trace_path(directory,i),GENERIC_WRITE,CREATE_NEW);
    const auto name="Population/"+mounted_trace_name(i,false);
    if(trace)trace->record("create",name,ERROR_SUCCESS);
    write_mounted_bytes(file.file,bytes,false,trace,name);
  }
  std::cout<<"mounted_population phase=seed_flushed files="<<mounted_trace_files<<std::endl;
  {
    const auto path=mounted_trace_path(directory,overwritten_trace_file);
    const auto name="Population/"+mounted_trace_name(overwritten_trace_file,false);
    {
      MountedTrialFile reader(path,GENERIC_READ,OPEN_EXISTING,FILE_SHARE_READ);
      const auto conflict=CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
      const auto error=GetLastError();
      if(conflict!=INVALID_HANDLE_VALUE)CloseHandle(conflict);
      if(trace)trace->record("conflicting_open",name,conflict==INVALID_HANDLE_VALUE?error:ERROR_SUCCESS);
      require(conflict==INVALID_HANDLE_VALUE && error==ERROR_SHARING_VIOLATION,
          "Populated conflicting write returned the wrong sharing status");
    }
    MountedTrialFile replacement(path,GENERIC_WRITE,CREATE_ALWAYS);
    const auto bytes=mounted_trace_bytes(overwritten_trace_file,true);
    if(trace)trace->record("overwrite_open",name,ERROR_SUCCESS);
    write_mounted_bytes(replacement.file,bytes,false,trace,name);
  }
  {
    MountedTrialFile file(mounted_trace_path(directory,mapped_trace_file),
        GENERIC_READ|GENERIC_WRITE,OPEN_EXISTING);
    MountedWritableView mapping(file.file);
    constexpr auto offset=kNativeExtentBytes-23;
    const auto name="Population/"+mounted_trace_name(mapped_trace_file,false);
    std::fill_n(mapping.view+offset,64,std::byte{0x6d});
    require(observe_mounted_call(trace,"flush_view",name,FlushViewOfFile(mapping.view+offset,64)),
        "Mounted dirty view flush failed");
    require(observe_mounted_call(trace,"flush_mapped",name,FlushFileBuffers(file.file)),
        "Mounted file flush after dirty view failed");
  }
  const auto old_path=mounted_trace_path(directory,renamed_trace_file);
  const auto new_path=mounted_trace_path(directory,renamed_trace_file,true);
  constexpr DWORD share=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
  MountedTrialFile retained(old_path,GENERIC_READ,OPEN_EXISTING,share);
  const auto old_name="Population/"+mounted_trace_name(renamed_trace_file,false);
  const auto new_name="Population/"+mounted_trace_name(renamed_trace_file,true);
  if(trace) {
    MountedTrialFile destination(new_path,GENERIC_WRITE,CREATE_NEW);
    trace->record("create",new_name,ERROR_SUCCESS);
    write_mounted_bytes(destination.file,{std::byte{0xf9}},false,trace,new_name);
  }
  require(observe_mounted_call(trace,"rename_replace",old_name,
      MoveFileExW(old_path.c_str(),new_path.c_str(),trace?MOVEFILE_REPLACE_EXISTING:0),new_name),
      "Populated rename with retained handle failed");
  MountedTrialFile renamed(new_path,GENERIC_READ|GENERIC_WRITE,OPEN_EXISTING,share);
  BY_HANDLE_FILE_INFORMATION prior{},after{};
  require(GetFileInformationByHandle(retained.file,&prior) && GetFileInformationByHandle(renamed.file,&after) &&
      (prior.nFileIndexHigh || prior.nFileIndexLow) &&
      prior.dwVolumeSerialNumber==after.dwVolumeSerialNumber &&
      prior.nFileIndexHigh==after.nFileIndexHigh && prior.nFileIndexLow==after.nFileIndexLow,
      "Populated rename changed the retained file identity");
  require(observe_mounted_call(trace,"flush",new_name,FlushFileBuffers(renamed.file)),
      "Populated renamed file flush failed");
  std::cout<<"mounted_population phase=mutations_flushed denied_share_status="<<ERROR_SHARING_VIOLATION
      <<" overwrite=1 mapped_extents=2 retained_identity=1\n";
}

detail::Digest verify_mounted_population(const std::wstring& directory,const char* phase,MountedClientTrace* trace=nullptr) {
  std::set<std::wstring> remaining;
  for(std::size_t i=0;i<mounted_trace_files;++i) {
    const auto name=mounted_trace_name(i,true);
    remaining.emplace(name.begin(),name.end());
  }
  WIN32_FIND_DATAW entry{};
  struct Search {
    HANDLE handle;
    ~Search(){if(handle!=INVALID_HANDLE_VALUE)FindClose(handle);}
  } search{FindFirstFileW((directory+L"\\*").c_str(),&entry)};
  require(search.handle!=INVALID_HANDLE_VALUE,"Populated enumeration did not start");
  do {
    const std::wstring_view name(entry.cFileName);
    if(name!=L"." && name!=L"..")
      require(remaining.erase(entry.cFileName)==1,"Populated enumeration returned an unexpected or duplicate name");
  } while(FindNextFileW(search.handle,&entry));
  const auto ending=GetLastError();
  if(trace)trace->record("enumerate","Population",ending,0,mounted_trace_files,mounted_trace_files-remaining.size());
  require(ending==ERROR_NO_MORE_FILES && remaining.empty(),"Populated enumeration missed file names");
  const auto digest=verify_mounted_trace([&](std::size_t i,DWORD length) {
    MountedTrialFile file(mounted_trace_path(directory,i,true),GENERIC_READ,OPEN_EXISTING);
    LARGE_INTEGER size{};
    require(GetFileSizeEx(file.file,&size) && size.QuadPart==length,"Populated file length differs");
    std::vector<std::byte> bytes(length);
    DWORD read=0;
    const auto result=ReadFile(file.file,bytes.data(),length,&read,nullptr);
    const auto error=result?ERROR_SUCCESS:GetLastError();
    if(trace)trace->record("read","Population/"+mounted_trace_name(i,true),error,0,length,read,
        result && read==length?hex_mounted_digest(detail::record_digest(bytes)):std::string{});
    require(result && read==length,"Populated file read failed");
    return bytes;
  });
  print_mounted_trace_digest(phase,digest);
  return digest;
}

// Observe compression through the ordinary NTFS file/directory control, not
// CompactOS. FILE_STANDARD_INFO and GetCompressedFileSizeW describe different
// storage quantities; neither is an enclosing-volume occupancy measurement.
struct PopulationCompression {
  DWORD attributes;
  USHORT format;
  std::uint64_t logical,allocation,stored;
};

PopulationCompression population_compression(const std::filesystem::path& path,bool directory,USHORT expected) {
  MountedTrialFile file(path,GENERIC_READ,OPEN_EXISTING,FILE_SHARE_READ,
      directory?FILE_FLAG_BACKUP_SEMANTICS:FILE_ATTRIBUTE_NORMAL);
  BY_HANDLE_FILE_INFORMATION info{};
  USHORT format=0;DWORD bytes=0;
  require(GetFileInformationByHandle(file.file,&info) &&
      DeviceIoControl(file.file,FSCTL_GET_COMPRESSION,nullptr,0,&format,sizeof(format),&bytes,nullptr) &&
      bytes==sizeof(format) && format==expected &&
      bool(info.dwFileAttributes&FILE_ATTRIBUTE_COMPRESSED)==(expected==COMPRESSION_FORMAT_LZNT1),
      "NTFS population compression format or attribute differs");
  require(bool(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)==directory,"NTFS population node type differs");
  if(directory)return {info.dwFileAttributes,format,0,0,0};
  FILE_STANDARD_INFO size{};
  require(GetFileInformationByHandleEx(file.file,FileStandardInfo,&size,sizeof(size)) &&
      size.EndOfFile.QuadPart>=0 && size.AllocationSize.QuadPart>=0,
      "NTFS population file lengths unavailable");
  DWORD high=0;
  SetLastError(ERROR_SUCCESS);
  const auto low=GetCompressedFileSizeW(path.c_str(),&high);
  require(low!=INVALID_FILE_SIZE || GetLastError()==ERROR_SUCCESS,"NTFS population storage size unavailable");
  return {info.dwFileAttributes,format,static_cast<std::uint64_t>(size.EndOfFile.QuadPart),
      static_cast<std::uint64_t>(size.AllocationSize.QuadPart),(static_cast<std::uint64_t>(high)<<32)|low};
}

// Create only the named arm in an exclusively owned empty trial directory.
std::filesystem::path create_ntfs_arm(const std::filesystem::path& root,const wchar_t* leaf,USHORT format) {
  const auto arm=root/leaf;
  require(CreateDirectoryW(arm.c_str(),nullptr),"NTFS population trial directory already exists or could not be created");
  {
    MountedTrialFile file(arm,GENERIC_READ|GENERIC_WRITE,OPEN_EXISTING,FILE_SHARE_READ,FILE_FLAG_BACKUP_SEMANTICS);
    USHORT requested=format==COMPRESSION_FORMAT_LZNT1?COMPRESSION_FORMAT_DEFAULT:COMPRESSION_FORMAT_NONE;
    DWORD bytes=0;
    require(DeviceIoControl(file.file,FSCTL_SET_COMPRESSION,&requested,sizeof(requested),nullptr,0,&bytes,nullptr),
        "NTFS population directory compression configuration failed");
  }
  (void)population_compression(arm,true,format);
  return arm;
}

bool ntfs_receipt_path(std::string_view name) {
  return !name.empty() && std::ranges::all_of(name,[](char c) {
    return (c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9') ||
        c=='_' || c=='.' || c=='-' || c=='/';
  });
}

void write_ntfs_allocation_row(HANDLE receipt,std::string_view name,const PopulationCompression& file) {
  // Frozen named fixtures use ordinary ASCII relative paths.
  require(ntfs_receipt_path(name),"NTFS allocation receipt path differs from the named fixture profile");
  const auto line="{\"path\":\""+std::string(name)+"\",\"attributes\":"+std::to_string(file.attributes)+
      ",\"format\":"+std::to_string(file.format)+",\"logical\":"+std::to_string(file.logical)+
      ",\"allocation\":"+std::to_string(file.allocation)+",\"stored\":"+std::to_string(file.stored)+"}\n";
  DWORD written=0;
  require(WriteFile(receipt,line.data(),static_cast<DWORD>(line.size()),&written,nullptr) &&
      written==line.size(),"NTFS allocation receipt write failed");
}

// The same client code and transcript as the mounted fixture run unchanged.
void ntfs_population_arm(const std::filesystem::path& root,const wchar_t* leaf,const char* label,USHORT format) {
  const auto arm=create_ntfs_arm(root,leaf,format);
  MountedClientTrace trace(root/(std::wstring(leaf)+L"-client.jsonl"));
  trace.start_cycle(1);
  const auto directory=(arm/mounted_trace_directory).wstring();
  write_mounted_trace(directory,&trace);
  const auto digest=verify_mounted_population(directory,label,&trace);
  trace.checkpoint();
  (void)population_compression(arm,true,format);
  const auto directory_state=population_compression(directory,true,format);
  MountedTrialFile receipt(root/(std::wstring(leaf)+L"-allocation.jsonl"),GENERIC_WRITE,CREATE_NEW);
  write_ntfs_allocation_row(receipt.file,"Population",directory_state);
  for(std::size_t i=0;i<mounted_trace_files;++i) {
    const auto file_state=population_compression(mounted_trace_path(directory,i,true),false,format);
    require(file_state.logical==mounted_trace_size(i,true),"NTFS population allocation observation changed EOF");
    write_ntfs_allocation_row(receipt.file,"Population/"+mounted_trace_name(i,true),file_state);
  }
  require(FlushFileBuffers(receipt.file),"NTFS population allocation receipt flush failed");
  std::cout<<"ntfs_population_reference mode="<<label<<" files="<<mounted_trace_files
      <<" records="<<trace.records()<<" blake3="<<hex_mounted_digest(digest)<<'\n';
}

template<class Arm>
void ntfs_reference_pair(Arm run) {
  const auto root=std::filesystem::current_path();
  require(std::filesystem::is_empty(root),"NTFS population requires a new empty trial directory");
  MountedTrialFile directory(root,GENERIC_READ,OPEN_EXISTING,FILE_SHARE_READ|FILE_SHARE_WRITE,FILE_FLAG_BACKUP_SEMANTICS);
  DWORD flags=0,serial=0;
  wchar_t filesystem[32]{};
  require(GetVolumeInformationByHandleW(directory.file,nullptr,0,&serial,nullptr,&flags,filesystem,32),
      "NTFS population volume type unavailable");
  const bool ntfs=std::wstring_view(filesystem)==L"NTFS",compression=bool(flags&FILE_FILE_COMPRESSION);
  if(!ntfs || !compression) {
    std::cout<<"ntfs_population_reference unavailable=1 ntfs="<<ntfs<<" native_compression="<<compression<<'\n';
    return;
  }
  ULARGE_INTEGER available{};
  require(GetDiskFreeSpaceExW(root.c_str(),&available,nullptr,nullptr) && available.QuadPart>=64ULL*1024*1024,
      "NTFS population trial requires 64 MiB of available space");
  wchar_t volume[MAX_PATH]{};
  DWORD sectors=0,sector_bytes=0,free_clusters=0,total_clusters=0;
  require(GetVolumePathNameW(root.c_str(),volume,MAX_PATH) &&
      GetDiskFreeSpaceW(volume,&sectors,&sector_bytes,&free_clusters,&total_clusters) && sectors && sector_bytes,
      "NTFS population allocation geometry unavailable");
  std::cout<<"ntfs_population_reference volume_serial="<<serial<<" allocation_unit="
      <<static_cast<std::uint64_t>(sectors)*sector_bytes<<" native_compression=1\n";
  run(root,L"plain","plain",COMPRESSION_FORMAT_NONE);
  run(root,L"compressed","compressed",COMPRESSION_FORMAT_LZNT1);
}

void ntfs_population_pair() {ntfs_reference_pair(ntfs_population_arm);}

// Copy the complete frozen namespace and verify every file independently of
// its compression mode. This measures file accounting, not volume occupancy.
void ntfs_named_pair(const std::filesystem::path& fixture) {
  const native_fixture::NamedCorpusFixture corpus(fixture);
  require(corpus.files().size()<=32 && corpus.logical_bytes()<=2ULL*1024*1024,
      "Named NTFS fixture exceeds its budget");
  std::set<std::string> keys;
  const auto validate=[&](std::string_view path) {
    require(ntfs_receipt_path(path) && keys.insert(detail::indexed_path_name(path).key).second,
        "Named NTFS fixture path differs from its receipt profile");
  };
  for(const auto& directory:corpus.directories())validate(directory);
  for(const auto& file:corpus.files())validate(file.path);
  ntfs_reference_pair([&](const std::filesystem::path& root,const wchar_t* leaf,const char* label,USHORT format) {
    const auto arm=create_ntfs_arm(root,leaf,format);
    write_named_corpus(arm,corpus);
    verify_named_corpus(arm,corpus);
    (void)population_compression(arm,true,format);
    MountedTrialFile receipt(root/(std::wstring(leaf)+L"-allocation.jsonl"),GENERIC_WRITE,CREATE_NEW);
    for(const auto& directory:corpus.directories())
      write_ntfs_allocation_row(receipt.file,directory,population_compression(named_corpus_path(arm,directory),true,format));
    for(const auto& file:corpus.files()) {
      const auto state=population_compression(named_corpus_path(arm,file.path),false,format);
      require(state.logical==file.bytes,"Named NTFS allocation observation changed EOF");
      write_ntfs_allocation_row(receipt.file,file.path,state);
    }
    require(FlushFileBuffers(receipt.file),"Named NTFS allocation receipt flush failed");
    std::cout<<"ntfs_named_reference mode="<<label<<" files="<<corpus.files().size()
        <<" directories="<<corpus.directories().size()<<" logical_bytes="<<corpus.logical_bytes()<<'\n';
  });
}

const std::wstring mounted_moved_directory=L"Archives-"+std::wstring(178,L'y');
constexpr auto mounted_renamed_file=L"R\u00e9vis\u00e9-\U0001f680.bin";
constexpr auto mounted_recovered_file=L"recovered-overwrite.bin";

std::vector<std::byte> mounted_client_bytes() {
  std::vector<std::byte> bytes(2*kNativeExtentBytes+137);
  for(std::size_t i=0;i<bytes.size();++i)bytes[i]=static_cast<std::byte>((i/64+i%29)&255U);
  return bytes;
}

constexpr std::string_view interrupted_file_name="acknowledged-before-exit.bin";
constexpr std::string_view resumed_file_name="written-after-recovery.bin";

std::vector<std::byte> mounted_recovery_bytes(bool continuation) {
  auto bytes=mounted_client_bytes();
  bytes.front()^=std::byte{0xd4};
  bytes[kNativeExtentBytes+53]^=std::byte{0x8b};
  if(continuation) {
    bytes.resize(kNativeExtentBytes+173);
    bytes.back()^=std::byte{0x6c};
  }
  return bytes;
}

std::vector<std::byte> mounted_overwrite_bytes() {
  auto bytes=mounted_recovery_bytes(false);
  bytes.resize(kNativeExtentBytes+997);
  bytes.back()^=std::byte{0xfb};
  return bytes;
}

void write_mounted_bytes(HANDLE file,const std::vector<std::byte>& bytes,bool truncate,
    MountedClientTrace* trace,std::string_view path) {
  DWORD written=0;
  const auto result=WriteFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr);
  const auto status=result?ERROR_SUCCESS:GetLastError();
  if(trace)trace->record("write",path,status,0,bytes.size(),written,
      result && written==bytes.size()?hex_mounted_digest(detail::record_digest(bytes)):std::string{});
  require(result && written==bytes.size(),"Mounted write failed");
  if(truncate)require(observe_mounted_call(trace,"truncate",path,SetEndOfFile(file)),
      "Mounted overwrite could not set the new EOF");
  require(observe_mounted_call(trace,"flush",path,FlushFileBuffers(file)),"Mounted file flush failed");
}

void verify_mounted_bytes(HANDLE file,const std::vector<std::byte>& expected,
    MountedClientTrace* trace=nullptr,std::string_view path={},std::string_view operation="read") {
  LARGE_INTEGER size{};
  require(GetFileSizeEx(file,&size) && size.QuadPart==static_cast<LONGLONG>(expected.size()),
      "Mounted readback length differs");
  std::vector<std::byte> bytes(expected.size());
  DWORD read=0;
  const auto result=ReadFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&read,nullptr);
  const auto status=result?ERROR_SUCCESS:GetLastError();
  if(trace)trace->record(operation,path,status,0,bytes.size(),read,
      result && read==bytes.size()?hex_mounted_digest(detail::record_digest(bytes)):std::string{});
  require(result && read==bytes.size() && bytes==expected,"Mounted file bytes differ");
}

struct MountedBackingSpace {
  std::uint64_t eof,allocated;
};

MountedBackingSpace mounted_backing_space(const std::filesystem::path& path,MountedReclaimBacking profile) {
  MountedTrialFile file(path,FILE_READ_ATTRIBUTES,OPEN_EXISTING,FILE_SHARE_READ|FILE_SHARE_WRITE);
  FILE_STANDARD_INFO info{};
  FILE_ATTRIBUTE_TAG_INFO attributes{};
  const bool sparse=profile==MountedReclaimBacking::sparse;
  require(GetFileInformationByHandleEx(file.file,FileStandardInfo,&info,sizeof(info)) &&
      GetFileInformationByHandleEx(file.file,FileAttributeTagInfo,&attributes,sizeof(attributes)) &&
      !info.Directory && !info.DeletePending && info.NumberOfLinks==1 && info.EndOfFile.QuadPart>0 &&
      !(attributes.FileAttributes&(FILE_ATTRIBUTE_COMPRESSED|FILE_ATTRIBUTE_REPARSE_POINT)) &&
      ((attributes.FileAttributes&FILE_ATTRIBUTE_SPARSE_FILE)!=0)==sparse,
      "Cannot confirm the expected ordinary Explorer backing");
  const auto eof=static_cast<std::uint64_t>(info.EndOfFile.QuadPart);
  if(!sparse) {
    require(info.AllocationSize.QuadPart>=info.EndOfFile.QuadPart,"Invalid packed backing allocation");
    return {eof,static_cast<std::uint64_t>(info.AllocationSize.QuadPart)};
  }
  DWORD high=0;
  SetLastError(ERROR_SUCCESS);
  const auto low=GetCompressedFileSizeW(path.c_str(),&high);
  require(low!=INVALID_FILE_SIZE || GetLastError()==ERROR_SUCCESS,"Cannot confirm sparse backing allocation");
  const auto allocated=(static_cast<std::uint64_t>(high)<<32)|low;
  require(allocated>0 && allocated<=eof,"Invalid sparse backing allocation");
  return {eof,allocated};
}

std::uint64_t packed_file_allocation(const std::filesystem::path& path) {
  return mounted_backing_space(path,MountedReclaimBacking::packed).allocated;
}

const char* reclaim_backing_name(MountedReclaimBacking profile) noexcept {
  return profile==MountedReclaimBacking::packed?"packed":"sparse";
}

void mounted_mixed_flush(const std::wstring& root,MountedFileActivation& activation) {
  auto& trial=activation.reclamation.value();
  MountedTrialFile cached(root+L"cached.bin",GENERIC_WRITE,OPEN_EXISTING);
  MountedTrialFile mapped(root+L"payload.bin",GENERIC_READ|GENERIC_WRITE,OPEN_EXISTING);
  MountedWritableView mapping(mapped.file);
  constexpr auto mapped_offset=kNativeExtentBytes-23;
  constexpr DWORD mapped_count=64;
  constexpr auto cached_offset=kNativeExtentBytes+31;
  constexpr DWORD cached_count=41;
  require(activation.packed_payload.size()>=mapped_offset+mapped_count &&
      trial.cached_payload.size()>=cached_offset+cached_count,"Mixed flush extent exceeds the seeded file");
  const auto mapped_value=static_cast<std::byte>(0x70+trial.cycle);
  std::fill_n(mapping.view+mapped_offset,mapped_count,mapped_value);
  std::fill_n(activation.packed_payload.begin()+mapped_offset,mapped_count,mapped_value);
  auto cached_patch=std::span(trial.cached_payload).subspan(cached_offset,cached_count);
  std::fill(cached_patch.begin(),cached_patch.end(),static_cast<std::byte>(0xa0+trial.cycle));
  LARGE_INTEGER position{};
  position.QuadPart=static_cast<LONGLONG>(cached_offset);
  DWORD written=0;
  require(SetFilePointerEx(cached.file,position,nullptr,FILE_BEGIN),"Mixed cached write seek failed");
  const auto staged=WriteFile(cached.file,cached_patch.data(),cached_count,&written,nullptr);
  const auto staged_status=staged?ERROR_SUCCESS:GetLastError();
  if(trial.client_trace)trial.client_trace->record("write","cached.bin",staged_status,cached_offset,
      cached_count,written,staged && written==cached_count?hex_mounted_digest(detail::record_digest(cached_patch)):
      std::string{});
  require(staged && written==cached_count,"Mixed cached write did not stage its bytes");

  // Publish the dirty view first. Release the two file-handle flushes at the
  // same barrier and check their actual client call intervals for overlap.
  struct FlushObservation {
    std::chrono::steady_clock::time_point begin,end;
    DWORD error=ERROR_SUCCESS;
    bool acknowledged=false;
  } view,buffer;
  DWORD mapped_view_status=ERROR_SUCCESS;
  std::barrier start(2);
  std::jthread view_client([&] {
    const bool view_flushed=FlushViewOfFile(mapping.view+mapped_offset,mapped_count)!=FALSE;
    if(!view_flushed)view.error=mapped_view_status=GetLastError();
    start.arrive_and_wait();
    view.begin=std::chrono::steady_clock::now();
    if(view_flushed){
      view.acknowledged=FlushFileBuffers(mapped.file)!=FALSE;
      if(!view.acknowledged)view.error=GetLastError();
    }
    view.end=std::chrono::steady_clock::now();
  });
  start.arrive_and_wait();
  buffer.begin=std::chrono::steady_clock::now();
  buffer.acknowledged=FlushFileBuffers(cached.file)!=FALSE;
  if(!buffer.acknowledged)buffer.error=GetLastError();
  buffer.end=std::chrono::steady_clock::now();
  view_client.join();
  if(trial.client_trace) {
    const auto patch=std::span(activation.packed_payload).subspan(mapped_offset,mapped_count);
    trial.client_trace->record("flush_view","payload.bin",mapped_view_status,mapped_offset,mapped_count,
        mapped_view_status==ERROR_SUCCESS?mapped_count:0,hex_mounted_digest(detail::record_digest(patch)));
    trial.client_trace->record("flush_mapped","payload.bin",view.error);
    trial.client_trace->record("flush_cached","cached.bin",buffer.error);
  }
  if(!view.acknowledged || !buffer.acknowledged)
    throw std::runtime_error("Concurrent mapped/cached flush failed with Windows statuses "+
        std::to_string(view.error)+"/"+std::to_string(buffer.error));
  const bool overlap=view.begin<buffer.end && buffer.begin<view.end;
  require(overlap,"Mounted cached and mapped flush calls did not overlap");
  std::cout<<"mounted_mixed_flush cycle="<<trial.cycle+1<<" handle_flush_overlap=1 cached_ack=1 mapped_ack=1"
      <<" cached_blake3="<<hex_mounted_digest(detail::record_digest(trial.cached_payload))
      <<" mapped_blake3="<<hex_mounted_digest(detail::record_digest(activation.packed_payload))<<std::endl;
}

void mounted_reclamation_cycle(const std::wstring& root,MountedFileActivation& activation,std::uint64_t deadline) {
  auto& trial=activation.reclamation.value();
  const auto observation_end=(std::min)(deadline-9000,GetTickCount64()+85000);
  const auto witness=root+L"witness.bin";
  const auto payload=root+L"payload.bin";
  const auto cached=root+L"cached.bin";
  auto* trace=trial.client_trace;
  if(trace) {
    const auto directory=root+mounted_trace_directory;
    if(!trial.cycle)write_mounted_trace(directory,trace);
    verify_mounted_population(directory,"mixed_client",trace);
  }
  if(!trial.cycle){
    MountedTrialFile file(witness,GENERIC_WRITE,CREATE_NEW);
    if(trace)trace->record("create","witness.bin",ERROR_SUCCESS);
    write_mounted_bytes(file.file,activation.packed_witness,false,trace,"witness.bin");
    if(trial.mixed_flush){
      trial.cached_payload=mounted_client_bytes();
      MountedTrialFile buffer(cached,GENERIC_WRITE,CREATE_NEW);
      if(trace)trace->record("create","cached.bin",ERROR_SUCCESS);
      write_mounted_bytes(buffer.file,trial.cached_payload,false,trace,"cached.bin");
    }
  } else {
    if(trial.mixed_flush){
      MountedTrialFile buffer(cached,GENERIC_READ,OPEN_EXISTING);
      verify_mounted_bytes(buffer.file,trial.cached_payload,trace,"cached.bin");
    }
    {
      MountedTrialFile existing(payload,GENERIC_READ,OPEN_EXISTING);
      verify_mounted_bytes(existing.file,activation.packed_payload,trace,"payload.bin");
    }
    require(observe_mounted_call(trace,"unlink","payload.bin",DeleteFileW(payload.c_str())),
        "Mounted reclamation unlink failed");
    const auto attributes=GetFileAttributesW(payload.c_str());
    const auto status=attributes==INVALID_FILE_ATTRIBUTES?GetLastError():ERROR_SUCCESS;
    if(trace)trace->record("lookup_deleted","payload.bin",status);
    require(attributes==INVALID_FILE_ATTRIBUTES && status==ERROR_FILE_NOT_FOUND,
        "Unlinked mounted payload remains visible");
  }
  MountedTrialFile retained(witness,GENERIC_READ,OPEN_EXISTING,FILE_SHARE_READ|FILE_SHARE_DELETE);
  constexpr std::size_t payload_bytes=8*kNativeExtentBytes;
  constexpr unsigned revisions=16;
  activation.packed_payload.resize(payload_bytes);
  std::uint32_t generator=0x9d37a695U+trial.cycle;
  trial.peak_allocated=0;
  {
    MountedTrialFile file(payload,GENERIC_WRITE,CREATE_NEW);
    if(trace)trace->record("create","payload.bin",ERROR_SUCCESS);
    for(unsigned revision=0;revision<revisions;++revision){
      for(auto& byte:activation.packed_payload){
        generator=generator*1664525U+1013904223U;
        byte=static_cast<std::byte>(generator>>24);
      }
      require(SetFilePointerEx(file.file,{},nullptr,FILE_BEGIN),"Cannot rewind the mounted churn payload");
      write_mounted_bytes(file.file,activation.packed_payload,false,trace,"payload.bin");
      const auto space=mounted_backing_space(activation.path,trial.backing);
      trial.peak_allocated=(std::max)(trial.peak_allocated,space.allocated);
      if(!trial.cycle && !revision){
        // Permit fixed auxiliary growth beyond the original two-file image.
        // The detached check still requires the actual retirement queue to drain.
        trial.baseline_ceiling=space.allocated+4*kStoreCommitUnit;
      }
    }
  }
  if(trial.mixed_flush)mounted_mixed_flush(root,activation);
  if(trace) {
    constexpr auto offset=kNativeExtentBytes-7;
    std::array<std::byte,32> bytes{};
    MountedTrialFile file(payload,GENERIC_READ,OPEN_EXISTING);
    LARGE_INTEGER at{};
    at.QuadPart=offset;
    require(SetFilePointerEx(file.file,at,nullptr,FILE_BEGIN),"Mounted range seek failed");
    DWORD read=0;
    const auto result=ReadFile(file.file,bytes.data(),static_cast<DWORD>(bytes.size()),&read,nullptr);
    const auto status=result?ERROR_SUCCESS:GetLastError();
    trace->record("range_read","payload.bin",status,offset,bytes.size(),read,
        result && read==bytes.size()?hex_mounted_digest(detail::record_digest(bytes)):std::string{});
    require(result && read==bytes.size() &&
        std::equal(bytes.begin(),bytes.end(),activation.packed_payload.begin()+offset),
        "Mounted range read differs");
  }
  auto live_bytes=payload_bytes+activation.packed_witness.size()+trial.cached_payload.size();
  if(trace)for(std::size_t i=0;i<mounted_trace_files;++i)live_bytes+=mounted_trace_size(i,true);
  std::cout<<"mounted_reclaim_burst backing="<<reclaim_backing_name(trial.backing)
      <<" cycle="<<trial.cycle+1<<" live_bytes="<<live_bytes
      <<" revisions="<<revisions<<" delete_regrow="<<(trial.cycle!=0)
      <<" peak="<<trial.peak_allocated<<" ceiling="<<trial.baseline_ceiling<<std::endl;
  require(trial.peak_allocated>trial.baseline_ceiling,"Mounted churn did not construct reclaimable history");
  if(activation.recovery==MountedRecoveryPhase::interrupt || trial.observe_controller){
    verify_mounted_bytes(retained.file,activation.packed_witness,trace,"witness.bin","held_read");
    if(trace)trace->checkpoint();
    return;
  }
  auto settled=mounted_backing_space(activation.path,trial.backing);
  auto last_change=GetTickCount64();
  std::uint64_t next_sample=0;
  until([&]{
    const auto now=GetTickCount64();
    if(now<next_sample)return false;
    next_sample=now+200;
    const auto observed=mounted_backing_space(activation.path,trial.backing);
    if(observed.allocated!=settled.allocated || observed.eof!=settled.eof)last_change=now;
    settled=observed;
    // Keep observing after the target size is crossed. A persisted debt
    // check after detach is the actual settlement assertion.
    return now>=observation_end || (settled.allocated<=trial.baseline_ceiling && now-last_change>=5000);
  },deadline-4000,"Cannot observe mounted backing allocation before detach");
  verify_mounted_bytes(retained.file,activation.packed_witness,trace,"witness.bin","held_read");
  if(trace)trace->checkpoint();
  std::cout<<"mounted_reclaim_observation backing="<<reclaim_backing_name(trial.backing)
      <<" cycle="<<trial.cycle+1<<" allocated="<<settled.allocated<<" eof="<<settled.eof
      <<" held_reader=exact"<<std::endl;
}

void mounted_packed_workload(const std::wstring& root,MountedFileActivation& activation,
    std::uint64_t deadline) {
  const auto witness=root+L"witness.bin";
  const auto payload=root+L"payload.bin";
  if(activation.action==VolumeFileAction::open_existing) {
    MountedTrialFile file(witness,GENERIC_READ,OPEN_EXISTING);
    verify_mounted_bytes(file.file,activation.packed_witness);
    MountedTrialFile data(payload,GENERIC_READ,OPEN_EXISTING);
    verify_mounted_bytes(data.file,activation.packed_payload);
    MountedTrialFile continued(root+L"continued.bin",GENERIC_WRITE,CREATE_NEW);
    write_mounted_bytes(continued.file,activation.packed_witness);
    return;
  }
  const auto attributes=GetFileAttributesW(activation.path.c_str());
  require(attributes!=INVALID_FILE_ATTRIBUTES && !(attributes&(FILE_ATTRIBUTE_SPARSE_FILE|
      FILE_ATTRIBUTE_COMPRESSED|FILE_ATTRIBUTE_REPARSE_POINT)),"Explorer did not create an ordinary packed file");
  constexpr auto first_group_end=(2ULL+4093)*kStoreCommitUnit;
  unsigned writes=0;
  {
    MountedTrialFile file(payload,GENERIC_WRITE,CREATE_NEW);
    activation.packed_payload.resize(2*1024*1024);
    std::uint32_t generator=0x9d37a695U;
    // A small live set builds obsolete records through normal flushed
    // overwrites. Large unlinks have a separate retired-inode workload.
    do {
      require(++writes<=96,"Mounted write history did not reach another allocation group");
      for(auto& byte:activation.packed_payload) {
        generator=generator*1664525U+1013904223U;
        byte=static_cast<std::byte>(generator>>24);
      }
      require(SetFilePointerEx(file.file,{},nullptr,FILE_BEGIN),"Cannot rewind the mounted payload");
      write_mounted_bytes(file.file,activation.packed_payload);
    } while(packed_file_allocation(activation.path)<=first_group_end);
  }
  {
    MountedTrialFile file(witness,GENERIC_WRITE,CREATE_NEW);
    write_mounted_bytes(file.file,activation.packed_witness);
  }
  MountedTrialFile retained(witness,GENERIC_READ,OPEN_EXISTING,FILE_SHARE_READ|FILE_SHARE_DELETE);
  const auto before=packed_file_allocation(activation.path);
  require(before>first_group_end,"Retained mounted witness missed its allocation group");
  std::cout<<"mounted_packed_population allocated="<<before<<" revisions="<<writes<<std::endl;
  std::uint64_t settled=before;
  if(activation.compare_packed_reclaimer) {
    const auto stop=(std::min)(deadline-4000,GetTickCount64()+12000);
    while(GetTickCount64()<stop && settled>=first_group_end) {
      Sleep(100);
      settled=packed_file_allocation(activation.path);
    }
    verify_mounted_bytes(retained.file,activation.packed_witness);
    std::cout<<"mounted_packed_comparison after_allocation="<<settled<<'\n';
    return;
  }
  std::uint64_t next_sample=0;
  const auto settle_deadline=deadline-9000; // Keep time for the held read and orderly detach.
  until([&] {
    const auto now=GetTickCount64();
    if(now>=settle_deadline)return true;
    if(now<next_sample)return false;
    next_sample=now+100;
    settled=packed_file_allocation(activation.path);
    return settled<first_group_end;
  },deadline-4000,"Mounted packed allocation did not release the tail group within this trial");
  activation.packed_release_pending=settled>=first_group_end;
  verify_mounted_bytes(retained.file,activation.packed_witness);
  std::cout<<(activation.packed_release_pending?"mounted_packed_observed":"mounted_packed_relocation")
      <<" before_allocation="<<before<<" after_allocation="<<settled
      <<" held_reader=1 witness_bytes="<<activation.packed_witness.size()<<" revisions="<<writes<<'\n';
}

void print_mounted_recovery(const char* phase,std::string_view name,const std::vector<std::byte>& bytes) {
  std::cout<<"mounted_flush_recovery phase="<<phase<<" file="<<name<<" bytes="<<bytes.size()
      <<" blake3="<<hex_mounted_digest(detail::record_digest(bytes))<<'\n';
}

std::uint64_t mounted_file_index(HANDLE file) {
  BY_HANDLE_FILE_INFORMATION info{};
  require(GetFileInformationByHandle(file,&info),"Mounted file index query failed");
  return (static_cast<std::uint64_t>(info.nFileIndexHigh)<<32)|info.nFileIndexLow;
}

void overwrite_and_rename_mounted(const std::wstring& directory,std::uint64_t inode,
    std::optional<MountedTrialFile>& writer) {
  const auto source=directory+mounted_renamed_file;
  const auto destination=directory+mounted_recovered_file;
  constexpr auto share=FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE;
  writer.emplace(source,GENERIC_WRITE|FILE_READ_ATTRIBUTES,OPEN_EXISTING,share);
  require(inode && mounted_file_index(writer->file)==inode,"Mounted overwrite selected a different inode");
  const auto bytes=mounted_overwrite_bytes();
  write_mounted_bytes(writer->file,bytes,true);
  print_mounted_recovery("overwrite_flushed","existing-file",bytes);
  require(MoveFileExW(source.c_str(),destination.c_str(),0),"Mounted overwrite rename failed");
  require(FlushFileBuffers(writer->file),"Mounted rename flush failed");
  require(GetFileAttributesW(source.c_str())==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND,
      "Mounted overwrite rename retained its old pathname");
  MountedTrialFile renamed(destination,GENERIC_READ,OPEN_EXISTING,share);
  require(mounted_file_index(renamed.file)==inode && mounted_file_index(writer->file)==inode,
      "Mounted overwrite rename changed file identity");
  verify_mounted_bytes(renamed.file,bytes);
  print_mounted_recovery("rename_flushed",std::filesystem::path(mounted_recovered_file).string(),bytes);
  std::cout<<"mounted_overwrite_rename phase=acknowledged inode="<<inode<<" old_name_absent=1\n";
}

template<class Button,class Status>
void mounted_gui_workflow(HWND window,std::wstring_view parent,ProcessObserver& observer,
    Button button,Status wait_status,std::uint64_t deadline,MountedFileActivation* activation,
    std::optional<MountedTrialFile>& interruption_client) {
  const std::wstring volume=activation?L"Volume file":L"Memory volume";
  const auto closed=activation?L"Volume file closed.":L"Temporary volume explicitly discarded.";
  const auto location=[&] {
    const auto display=text(GetDlgItem(window,121));
    const std::wstring_view heading=activation?L"Attached volume file\r\n":L"Attached temporary volume\r\n";
    require(display.starts_with(heading),"Attached GUI did not publish a mount location");
    auto target=display.substr(heading.size());
    if(activation) {
      const std::wstring expected=L"\r\nBacking file: "+activation->path.native();
      require(target.ends_with(expected),"Attached GUI did not identify its selected backing");
      target.resize(target.size()-expected.size());
    }
    const auto prefix=std::wstring(parent)+L"\\FlitzFS-";
    require(target.starts_with(prefix) && target.size()==prefix.size()+32 &&
        std::all_of(target.begin()+static_cast<std::ptrdiff_t>(prefix.size()),target.end(),[](wchar_t c) {
          return (c>=L'0' && c<=L'9') || (c>=L'a' && c<=L'f');
        }),"Mounted location is outside the private guest fixture");
    const auto attributes=GetFileAttributesW(target.c_str());
    require(attributes!=INVALID_FILE_ATTRIBUTES && (attributes&FILE_ATTRIBUTE_REPARSE_POINT),
        "Attached path lacks its mount junction");
    return target;
  };
  const auto serial=[](const std::wstring& mount) {
    wchar_t label[64]{};
    DWORD serial_number=0,flags=0;
    const auto root=mount+L"\\";
    require(GetVolumeInformationW(root.c_str(),label,64,&serial_number,nullptr,&flags,nullptr,0) &&
        std::wstring_view(label)==L"FlitzFS" && !(flags&FILE_READ_ONLY_VOLUME),"Mounted volume identity or access differs");
    return serial_number;
  };
  const auto await_detach=[&](const std::wstring& mount) {
    wait_status(volume+L" detached and retained.");
    until([&]{return GetFileAttributesW(mount.c_str())==INVALID_FILE_ATTRIBUTES &&
        GetLastError()==ERROR_FILE_NOT_FOUND;},deadline);
    require((IsWindowEnabled(GetDlgItem(window,106))!=FALSE)==(activation!=nullptr),
        "Detached volume exit protection differs");
  };
  const auto folder=L"Donn\u00e9es-"+std::wstring(174,L'x');
  const auto& moved=mounted_moved_directory;
  constexpr auto original=L"R\u00e9sum\u00e9-\U0001f680.bin";
  constexpr auto alias=L"R\u00c9SUM\u00c9-\U0001f680.BIN";
  constexpr auto renamed=mounted_renamed_file;
  const auto root=[](const std::wstring& mount){return L"\\\\?\\"+mount+L"\\";};
  const auto expected=mounted_client_bytes();
  const auto verify_moved=[&](const std::wstring& mount,bool recovered=false) {
    const auto directory=root(mount)+moved+L"\\";
    const auto leaf=recovered?mounted_recovered_file:renamed;
    const auto path=directory+leaf;
    WIN32_FIND_DATAW entry{};
    const auto search=FindFirstFileW(path.c_str(),&entry);
    require(search!=INVALID_HANDLE_VALUE,"Mounted enumeration failed after the parent move");
    FindClose(search);
    require(std::wstring_view(entry.cFileName)==leaf,"Mounted enumeration changed the filename spelling");
    MountedTrialFile file(path,GENERIC_READ,OPEN_EXISTING);
    if(recovered) {
      require(activation && mounted_file_index(file.file)==activation->original_inode,
          "Recovered mounted file index differs");
      const auto source=directory+renamed;
      require(GetFileAttributesW(source.c_str())==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND,
          "Recovered mount exposed the old pathname");
      const auto bytes=mounted_overwrite_bytes();
      verify_mounted_bytes(file.file,bytes);
      print_mounted_recovery("remounted_ack",std::filesystem::path(leaf).string(),bytes);
    } else verify_mounted_bytes(file.file,expected);
  };

  if(!activation)button(107);
  wait_status(volume+L" attached.");
  const auto first=location();
  const auto initial_serial=serial(first);
  if(activation && !activation->packed_witness.empty()) {
    if(activation->serial)
      require(activation->serial==initial_serial,"Fresh mounted file changed volume identity");
    else activation->serial=initial_serial;
    if(activation->reclamation){
      if(activation->recovery==MountedRecoveryPhase::resume) {
        const auto& prior=activation->interrupted_owner;
        require(prior && prior->wait_for_exit()==ProcessObservation::exited &&
            prior->process_id()!=observer.process_id() && first!=activation->interrupted_mount,
            "Mixed flush did not resume on a fresh mounted owner");
      }
      const auto interrupt=activation->recovery==MountedRecoveryPhase::interrupt;
      if(interrupt){
        activation->interrupted_mount=first;
        interruption_client.emplace(root(first)+L"witness.bin",GENERIC_READ,OPEN_EXISTING,
            FILE_SHARE_READ|FILE_SHARE_DELETE);
      }
      mounted_reclamation_cycle(root(first),*activation,deadline);
      if(interrupt) {
        require(observer.wait_for_exit()==ProcessObservation::running && observer.request_stop(),
            "Mounted owner did not accept interruption after both flushes");
        return;
      }
    } else mounted_packed_workload(root(first),*activation,deadline);
    button(108);await_detach(first);
    button(105);wait_status(closed);
    return;
  }
  if(activation && activation->action==VolumeFileAction::open_existing) {
    require(activation->serial==initial_serial,"A fresh process opened a different volume");
    const bool overwrite=activation->interruption==MountedRecoveryOperation::overwrite_and_rename;
    verify_moved(first,overwrite && activation->recovery==MountedRecoveryPhase::resume);
    const auto recovery_path=[&](std::string_view name) {
      return root(first)+std::wstring(name.begin(),name.end());
    };
    if(activation->recovery==MountedRecoveryPhase::interrupt) {
      require(activation->populated && !activation->interrupted_owner &&
          observer.process_id()!=GetCurrentProcessId(),"Invalid interruption actors");
      activation->interrupted_mount=first;
      if(overwrite) {
        overwrite_and_rename_mounted(root(first)+moved+L"\\",activation->original_inode,interruption_client);
      } else {
        interruption_client.emplace(recovery_path(interrupted_file_name),GENERIC_WRITE,CREATE_NEW);
        const auto bytes=mounted_recovery_bytes(false);
        write_mounted_bytes(interruption_client->file,bytes);
        print_mounted_recovery("acknowledged_flush",interrupted_file_name,bytes);
      }
      require(observer.wait_for_exit()==ProcessObservation::running && observer.request_stop(),
          "Mounted writer could not be interrupted after acknowledged flush");
      return;
    }
    if(activation->populated)
      verify_mounted_population(root(first)+mounted_trace_directory,
          activation->recovery==MountedRecoveryPhase::resume?"recovered_process":"fresh_process");
    if(activation->recovery==MountedRecoveryPhase::resume) {
      const auto& owner=activation->interrupted_owner;
      require(owner && owner->wait_for_exit()==ProcessObservation::exited &&
          observer.process_id()!=owner->process_id() && first!=activation->interrupted_mount,
          "Recovered attachment does not have a fresh process and mount");
      if(!overwrite) {
        MountedTrialFile file(recovery_path(interrupted_file_name),GENERIC_READ,OPEN_EXISTING);
        const auto bytes=mounted_recovery_bytes(false);
        verify_mounted_bytes(file.file,bytes);
        print_mounted_recovery("remounted_ack",interrupted_file_name,bytes);
      }
      MountedTrialFile file(recovery_path(resumed_file_name),GENERIC_WRITE,CREATE_NEW);
      const auto bytes=mounted_recovery_bytes(true);
      write_mounted_bytes(file.file,bytes);
      print_mounted_recovery("continuation_flush",resumed_file_name,bytes);
    }
    button(108);await_detach(first);
    button(105);wait_status(closed);
    return;
  }
  if(activation)activation->serial=initial_serial;
  const auto directory=root(first)+folder;
  const auto path=directory+L"\\"+original;
  require(path.size()>MAX_PATH && CreateDirectoryW(directory.c_str(),nullptr),
      "Mounted Unicode directory or extended path setup failed");
  {
    MountedTrialFile file(path,GENERIC_WRITE,CREATE_NEW);
    write_mounted_bytes(file.file,expected);
  }
  const auto alias_path=directory+L"\\"+alias;
  const auto collision=CreateFileW(alias_path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
  const auto collision_error=GetLastError();
  if(collision!=INVALID_HANDLE_VALUE)CloseHandle(collision);
  require(collision==INVALID_HANDLE_VALUE && collision_error==ERROR_FILE_EXISTS,
      "Mounted case-insensitive name admitted a second file");
  {
    MountedTrialFile file(alias_path,GENERIC_READ,OPEN_EXISTING,FILE_SHARE_READ|FILE_SHARE_DELETE);
    require(MoveFileExW(path.c_str(),(directory+L"\\"+renamed).c_str(),0),
        "Mounted rename with an open share-delete handle failed");
    verify_mounted_bytes(file.file,expected);
  }
  require(MoveFileExW(directory.c_str(),(root(first)+moved).c_str(),0),
      "Mounted directory move failed");
  const auto old_attributes=GetFileAttributesW(path.c_str());
  const auto old_error=GetLastError();
  if(old_attributes!=INVALID_FILE_ATTRIBUTES || old_error!=ERROR_PATH_NOT_FOUND)
    throw std::runtime_error("Mounted old path returned Windows status "+std::to_string(old_error));
  const auto missing=root(first)+moved+L"\\missing.bin";
  require(GetFileAttributesW(missing.c_str())==INVALID_FILE_ATTRIBUTES &&
      GetLastError()==ERROR_FILE_NOT_FOUND,"Mounted missing name under an existing parent reported the wrong status");
  verify_moved(first);
  if(activation && activation->populated) {
    const auto population=root(first)+mounted_trace_directory;
    write_mounted_trace(population);
    verify_mounted_population(population,"before_detach");
  }
  send(window,WM_CLOSE);
  require(IsWindow(window) && observer.wait_for_exit()==ProcessObservation::running,
      "Window close ended ownership of the mounted volume");
  verify_moved(first);
  ShowWindow(window,SW_RESTORE);
  button(108);await_detach(first);

  button(107);
  wait_status(volume+L" attached.");
  const auto second=location();
  require(second!=first && serial(second)==initial_serial,"Reattachment changed the volume identity or reused its path");
  verify_moved(second);
  if(activation && activation->populated)
    verify_mounted_population(root(second)+mounted_trace_directory,"reattached");
  button(108);await_detach(second);
  button(105);wait_status(closed);
  std::cout<<"mounted_gui_roundtrip reattached=1 junction_cleanup_verified=1 "
      <<"serial_preserved=1 window_close_retained=1 external_cpu_readback=1 "
      <<"unicode_names=1 extended_path=1 alias_collision=1 live_handle_rename=1 directory_move=1\n";
}

enum class GuiRuntime { ordinary,missing,altered,mounted,qualified_file_controls };
void gui_tests(const std::filesystem::path& app,const app_fixture::Budget& budget,GuiRuntime runtime,
    MountedFileActivation* activation=nullptr) {
  const bool mounted=runtime==GuiRuntime::mounted;
  const auto mount_parent=mounted?disposable_mount_parent():std::wstring{};
  auto sdk=app.parent_path()/L"winfsp-x64.dll";
  std::optional<ReadOnlyFile> fixture_pin;
  if(runtime==GuiRuntime::missing) {
    require(GetFileAttributesW(sdk.c_str())==INVALID_FILE_ATTRIBUTES &&
        GetLastError()==ERROR_FILE_NOT_FOUND,"Missing-runtime test requires its own relocated fixture");
  } else if(runtime==GuiRuntime::altered) {
    constexpr std::string_view marker="FlitzFS deliberately invalid WinFsp fixture\n";
    fixture_pin.emplace(ReadOnlyFile::open(sdk));
    require(fixture_pin->size()>=marker.size(),"Altered-runtime fixture size differs");
    std::string bytes(marker.size(),'\0');
    fixture_pin->read_exact_at(0,bytes.data(),bytes.size());
    require(bytes==marker,"Altered-runtime fixture identity differs");
  }
  auto observer=std::make_shared<ProcessObserver>();ProcessResult result;
  std::exception_ptr failure;
  std::atomic<bool> supervisor_failed{false};
  const bool packed=activation && !activation->packed_witness.empty();
  const auto child_memory_mib=budget.child_memory_mib(mounted && !packed?64:128);
  const ProcessBudget child_budget{child_memory_mib,2000,mounted?39000U:25000U,16};
  auto timeout_ms=child_budget.timeout_ms;
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
  if(packed)timeout_ms=kMountedAppProbeTimeoutMs;
#else
  require(!packed,"Packed application qualification requires the writable publication probe build");
#endif
  std::vector<std::wstring> arguments;
  if(activation)arguments={activation->action==VolumeFileAction::create_new?
      L"--create-volume-file":L"--open-volume-file",activation->path.native()};
  std::thread supervisor([&]{try{
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
      if(packed)result=run_bounded_publication_probe(app,arguments,child_budget,observer);
      else
#endif
        result=run_bounded_process(app,arguments,child_budget,observer);
      }
      catch(...){failure=std::current_exception();supervisor_failed.store(true,std::memory_order_release);}});
  std::exception_ptr test_failure;
  std::optional<MountedTrialFile> interruption_client;
  try {
    const auto deadline=GetTickCount64()+timeout_ms-5000;
    HWND window=nullptr;
    until([&]{
      if(supervisor_failed.load(std::memory_order_acquire))throw std::runtime_error("GUI child launch failed");
      const auto observation=observer->wait_for_exit();
      if(observation==ProcessObservation::exited || observation==ProcessObservation::wait_failed)
        throw std::runtime_error("GUI exited or became unobservable before its window was found");
      window=find_window(observer->process_id());return window!=nullptr;
    },deadline,"Application window was not found on the test desktop");
    auto button=[&](int id){std::cout<<"GUI command: "<<id<<"\n";auto h=GetDlgItem(window,id);require(h!=nullptr,"Missing native button");send(h,BM_CLICK);};
    HWND status=nullptr;
    auto wait_status=[&](std::wstring_view expected){
      until([&]{
        const auto current=text(status);
        if(current.find(expected)!=std::wstring::npos)return true;
        if(mounted && (current.starts_with(L"Operation failed:") || current.starts_with(L"Attachment failed.") ||
            current.starts_with(L"Could not submit the volume file action.") ||
            current.find(L"retained after attachment failure.")!=std::wstring::npos ||
            current.starts_with(L"Attachment retirement could not be confirmed."))){
          std::wcerr<<current<<L'\n';
          throw std::runtime_error("Mounted application reported a lifecycle failure");
        }
        return false;
      },deadline);
    };
    until([&]{
      const auto observation=observer->wait_for_exit();
      require(observation!=ProcessObservation::exited && observation!=ProcessObservation::wait_failed,
          "GUI exited or became unobservable before readiness");
      const bool visible=IsWindowVisible(window)!=FALSE;
      const bool editors=GetDlgItem(window,111) && GetDlgItem(window,112);
      const bool status_control=GetDlgItem(window,113)!=nullptr;
      const auto action=GetDlgItem(window,mounted?107:101);
      const bool enabled=action && IsWindowEnabled(action)!=FALSE;
      // The disposable guest exercises the controls on a headless desktop.
      const bool ready=(mounted || visible) && editors && status_control && (activation || enabled);
      if(!ready && GetTickCount64()>=deadline)
        std::cerr<<"GUI readiness visible="<<visible<<" editors="<<editors<<" status="<<status_control
            <<" action="<<(action!=nullptr)<<" enabled="<<enabled<<'\n';
      return ready;
    },deadline,"Application window did not expose enabled controls");
    status=GetDlgItem(window,113);require(status!=nullptr,"Ready status control missing");
    if(activation && activation->expect_create_conflict) {
      wait_status(L"Operation failed: FlitzFS store file: exclusive creation failed");
      require(!IsWindowEnabled(GetDlgItem(window,108)) && IsWindowEnabled(GetDlgItem(window,116)),
          "Refused creation retained an attachment or disabled file selection");
    } else if(mounted) {
      mounted_gui_workflow(window,mount_parent,*observer,button,wait_status,deadline,activation,interruption_client);
    } else {
      const bool qualified_file_controls=runtime==GuiRuntime::qualified_file_controls;
      const auto new_file=GetDlgItem(window,115),open_file=GetDlgItem(window,116);
      if(qualified_file_controls)
        require(new_file && open_file && IsWindowEnabled(new_file) && IsWindowEnabled(open_file),
            "Qualified file controls are unavailable in the empty app");
      if(runtime==GuiRuntime::missing || runtime==GuiRuntime::altered) {
        require(IsWindowEnabled(GetDlgItem(window,107))!=FALSE,"Attach control unavailable");
        button(107);
        wait_status(runtime==GuiRuntime::missing?L"WinFsp runtime is unavailable beside FlitzFS":
            L"WinFsp runtime differs from this FlitzFS build");
        require(observer->wait_for_exit()==ProcessObservation::running &&
            IsWindowEnabled(GetDlgItem(window,101))!=FALSE &&
            IsWindowEnabled(GetDlgItem(window,108))==FALSE,"Rejected SDK stranded the application");
        std::cout<<"gui_runtime_refusal kind="<<(runtime==GuiRuntime::missing?"missing":"altered")
            <<" preview_available=1\n";
      }
      button(101);wait_status(L"Memory volume created");
      if(qualified_file_controls)
        require(!IsWindowEnabled(new_file) && !IsWindowEnabled(open_file),
            "An existing preview allowed another backing selection");
      const auto summary=GetDlgItem(window,121);
      require(summary&&text(summary).find(L"Optimization state: ready")!=std::wstring::npos,
          "GUI optimization-state diagnostic missing");
      send(GetDlgItem(window,111),WM_SETTEXT,0,reinterpret_cast<LPARAM>(L"qualification.txt"));
      const std::wstring payload=L"FlitzFS native GUI byte verification. 1234567890 \u03B1\u03B2 \U0001F680";
      set_initial_editor(window,observer->process_id(),deadline,payload);
      button(102);wait_status(L"New file saved and byte-verified.");
      require(send(GetDlgItem(window,110),LB_GETCOUNT)==1,"GUI file list");
      send(GetDlgItem(window,110),LB_SETCURSEL,0);
      send(GetDlgItem(window,112),WM_SETTEXT,0,reinterpret_cast<LPARAM>(L""));
      button(103);wait_status(L"File read and integrity-checked.");
      require(text(GetDlgItem(window,112))==payload,"GUI content readback");
      const auto list=GetDlgItem(window,110),file_name=GetDlgItem(window,111),editor=GetDlgItem(window,112);
      const auto second_name=L"second.txt",second_payload=L"The second file has different bytes.";
      send(file_name,WM_SETTEXT,0,reinterpret_cast<LPARAM>(second_name));
      send(editor,WM_SETTEXT,0,reinterpret_cast<LPARAM>(second_payload));
      button(102);wait_status(L"New file saved and byte-verified.");
      require(send(list,LB_GETCOUNT)==2 && send(list,LB_SETCURSEL,1)==1,"GUI second row unavailable");
      send(editor,WM_SETTEXT,0,reinterpret_cast<LPARAM>(L""));
      button(103);wait_status(L"File read and integrity-checked.");
      require(text(file_name)==second_name && text(editor)==second_payload,"GUI second row selected the wrong file");
      const std::wstring draft=L"Unsaved editor changes must survive background notifications.";
      send(GetDlgItem(window,112),WM_SETTEXT,0,reinterpret_cast<LPARAM>(draft.c_str()));
      const auto edit_deadline=GetTickCount64()+3000;
      until([&]{send(window,VolumeController::completion_message);return GetTickCount64()>=edit_deadline;},deadline);
      require(text(GetDlgItem(window,112))==draft,"Background status replaced unsaved editor contents");
      send(window,WM_CLOSE);
      // Shell presence is not guaranteed on a hosted runner. Either a live tray
      // hides the window, or the application keeps the owner visible.
      require(IsWindow(window)!=FALSE && observer->wait_for_exit()==ProcessObservation::running,
          "Close destroyed a live temporary volume");
      ShowWindow(window,SW_RESTORE);
      button(104);
      until([&]{return IsWindowEnabled(GetDlgItem(window,105))!=FALSE;},deadline);
      require(text(status).find(L"Operation failed:")==std::wstring::npos,"GUI optimization failure");
      button(105);wait_status(L"Temporary volume explicitly discarded.");
      if(qualified_file_controls) {
        require(IsWindowEnabled(new_file) && IsWindowEnabled(open_file),
            "Closing the preview did not restore file selection");
        std::cout<<"gui_file_controls selectable_when_empty=1 refused_while_owned=1 restored_on_close=1\n";
      }
    }
    if(!interruption_client) {
      // Exit can destroy the button before a synchronous BM_CLICK reply.
      std::cout<<"GUI command: 106 (asynchronous exit)\n";
      const auto exit_button=GetDlgItem(window,106);
      require(exit_button && IsWindowEnabled(exit_button) &&
          PostMessageW(exit_button,BM_CLICK,0,0)!=FALSE,"GUI exit command admission");
      until([&]{return observer->wait_for_exit()==ProcessObservation::exited;},deadline);
    }
  } catch(...) {test_failure=std::current_exception();observer->request_stop();}
  supervisor.join();
  if(failure)std::rethrow_exception(failure);
  require(result.exit_confirmed,"GUI child exit unconfirmed");
  if(test_failure) {
    std::cerr<<"Bounded GUI child exit="<<result.exit_code<<" cancelled="<<result.cancelled
        <<" timed_out="<<result.timed_out<<'\n';
    std::rethrow_exception(test_failure);
  }
  if(interruption_client) {
    require(activation && activation->recovery==MountedRecoveryPhase::interrupt &&
        result.process_id==observer->process_id() && observer->wait_for_exit()==ProcessObservation::exited &&
        result.cancelled && !result.timed_out && result.exit_code==ERROR_CANCELLED,
        "Acknowledged writer did not retire through the requested job termination");
    require(interruption_client->close(),"External mounted handle retirement failed");
    interruption_client.reset();
    until([&] {
      return GetFileAttributesW(activation->interrupted_mount.c_str())==INVALID_FILE_ATTRIBUTES &&
          GetLastError()==ERROR_FILE_NOT_FOUND;
    },GetTickCount64()+2000,"Interrupted helper left its owned mount location");
    activation->interrupted_owner=observer;
    std::cout<<"mounted_flush_recovery phase=interrupted_exit pid="<<result.process_id
        <<" exit_code="<<result.exit_code<<" client_held_through_exit=1 old_mount_removed=1\n";
    return;
  }
  require(!result.timed_out && !result.cancelled && result.exit_code==0,"GUI child did not retire cleanly");
  if(!mounted)std::cout<<"GUI child peak commit: "<<result.peak_committed_bytes<<" bytes\n";
}

void mounted_file_gui_tests(const std::filesystem::path& app,const app_fixture::Budget& budget,
    bool populated,std::optional<MountedRecoveryOperation> interruption) {
  const auto parent=std::filesystem::path(disposable_mount_parent()).parent_path();
  MountedFileActivation activation{parent/L"Volume \u00e9preuve.flfs"};
  activation.populated=populated;
  if(interruption)activation.interruption=*interruption;
  require(GetFileAttributesW(activation.path.c_str())==INVALID_FILE_ATTRIBUTES &&
      GetLastError()==ERROR_FILE_NOT_FOUND,"Mounted volume-file fixture already exists");
  const auto native_path=[](const wchar_t* leaf) {
    const auto bytes=(std::filesystem::path(mounted_moved_directory)/leaf).generic_u8string();
    return std::string(reinterpret_cast<const char*>(bytes.data()),bytes.size());
  };
  const auto original_name=native_path(mounted_renamed_file);
  const auto recovered_name=native_path(mounted_recovered_file);
  const bool overwrite=activation.interruption==MountedRecoveryOperation::overwrite_and_rename;
  const auto expected=mounted_client_bytes();
  const auto overwritten=overwrite?mounted_overwrite_bytes():std::vector<std::byte>{};
  std::uint64_t last_epoch=0,last_checkpoint=0,last_namespace=0;
  std::array<std::uint64_t,mounted_trace_files> last_access{};
  const auto verify=[&](std::optional<StoreIdentity> identity,bool read_only_pass=false) {
    const auto view=NativeVolumeFile::inspect(activation.path,identity);
    const bool recovered=overwrite && activation.recovery!=MountedRecoveryPhase::none;
    const auto& name=recovered?recovered_name:original_name;
    const auto& content=recovered?overwritten:expected;
    const auto observed_bytes=view.filesystem().read(name,0,static_cast<std::uint32_t>(content.size()+1));
    require(observed_bytes==content,"Independent CPU inspection recovered different file bytes");
    if(overwrite) {
      const auto info=view.filesystem().stat(name);
      const auto basic=view.filesystem().basic_metadata(info.inode);
      require(info.inode && info.logical_bytes==content.size() && basic,"Independent overwrite metadata differs");
      if(!activation.original_inode) {
        require(!recovered,"Independent overwrite verification lacks the original inode");
        activation.original_inode=info.inode;
        activation.original_creation_time=basic->creation_time;
        print_mounted_recovery("independent_before_overwrite","existing-file",observed_bytes);
        std::cout<<"mounted_overwrite_rename phase=original inode="<<info.inode
            <<" creation_time="<<basic->creation_time<<'\n';
      }
      require(info.inode==activation.original_inode && basic->creation_time==activation.original_creation_time,
          "Independent overwrite verification found a different inode or creation time");
      if(recovered) {
        bool absent=false;
        try{(void)view.filesystem().stat(original_name);}
        catch(const NativeFsError& error){
          if(error.code()!=NativeFsErrorCode::not_found || error.missing_parent())throw;
          absent=true;
        }
        require(absent,"Independent CPU inspection found the old pathname after rename");
        std::cout<<"mounted_overwrite_rename phase=independent_cpu inode="<<info.inode
            <<" creation_time="<<basic->creation_time<<" old_name_absent=1 creation_time_preserved=1\n";
      }
    }
    if(populated) {
      const auto epoch=view.info().selection.epoch;
      const auto checkpoint=view.filesystem().storage_info().generation;
      const auto sequence=view.filesystem().sequence();
      require(sequence>=last_namespace &&
          (epoch>last_epoch || (epoch==last_epoch && checkpoint>=last_checkpoint)),
          "Recovered populated checkpoint went backwards");
      const auto sequence_delta=last_namespace?sequence-last_namespace:0;
      const auto retain_access=last_epoch!=0;
      last_epoch=epoch;last_checkpoint=checkpoint;last_namespace=sequence;
      std::size_t access_updates=0;
      const auto digest=verify_mounted_trace([&](std::size_t i,DWORD length) {
        const auto path="Population/"+mounted_trace_name(i,true);
        const auto info=view.filesystem().stat(path);
        const auto basic=view.filesystem().basic_metadata(info.inode);
        require(info.logical_bytes==length && basic.has_value(),"Independent CPU file metadata differs");
        const auto observed=basic->last_access_time;
        if(retain_access && observed!=last_access[i])++access_updates;
        last_access[i]=observed;
        return view.filesystem().read(path,0,length);
      });
      std::cout<<"mounted_population checkpoint="<<checkpoint<<" epoch="<<epoch
          <<" namespace_sequence="<<sequence<<" namespace_delta="<<sequence_delta
          <<" access_times_changed="<<access_updates<<'\n';
      print_mounted_trace_digest("independent_cpu",digest);
      if(read_only_pass)
        require(access_updates==0,"Recently recorded access times changed on a read-only pass");
      if(activation.recovery!=MountedRecoveryPhase::none) {
        require(sequence_delta>0,"Mounted recovery did not advance its acknowledged checkpoint");
        const auto resumed=activation.recovery==MountedRecoveryPhase::resume;
        const auto phase=resumed?"independent_after_continuation":"independent_after_exit";
        if(overwrite) {
          print_mounted_recovery(phase,std::filesystem::path(mounted_recovered_file).string(),observed_bytes);
        } else {
          const auto acknowledged=mounted_recovery_bytes(false);
          const auto bytes=view.filesystem().read(interrupted_file_name,0,static_cast<std::uint32_t>(acknowledged.size()+1));
          require(bytes==acknowledged,"Independent recovery lost the acknowledged write");
          print_mounted_recovery(phase,interrupted_file_name,bytes);
        }
        if(resumed) {
          const auto continuation=mounted_recovery_bytes(true);
          const auto written=view.filesystem().read(resumed_file_name,0,static_cast<std::uint32_t>(continuation.size()+1));
          require(written==continuation,"Independent recovery lost the continuation write");
          print_mounted_recovery("independent_after_continuation",resumed_file_name,written);
        }
      }
    }
    return view.info().selection.volume_identity;
  };
  gui_tests(app,budget,GuiRuntime::mounted,&activation);
  const auto identity=verify(std::nullopt);
  activation.expect_create_conflict=true;
  gui_tests(app,budget,GuiRuntime::mounted,&activation);
  verify(identity);
  activation.expect_create_conflict=false;
  activation.action=VolumeFileAction::open_existing;
  gui_tests(app,budget,GuiRuntime::mounted,&activation);
  verify(identity,true);
  if(interruption) {
    activation.recovery=MountedRecoveryPhase::interrupt;
    gui_tests(app,budget,GuiRuntime::mounted,&activation);
    verify(identity);
    activation.recovery=MountedRecoveryPhase::resume;
    gui_tests(app,budget,GuiRuntime::mounted,&activation);
    verify(identity);
    std::cout<<"mounted_flush_recovery populated=1024 confirmed_exit=1 "
        <<"fresh_writable_mount=1 independent_continuation=1\n";
    if(overwrite)std::cout<<"mounted_overwrite_rename recovered=1 same_inode=1 old_name_absent=1\n";
  }
  std::cout<<"mounted_file_activation exclusive_create=1 identity_preserved=1 "
      <<"fresh_process_reopen=1 independent_cpu_readback=1\n";
}

std::vector<std::byte> mounted_reclamation_witness(const std::filesystem::path& app) {
  const auto input=ReadOnlyFile::open(app.parent_path()/L"winfsp-x64.dll");
  require(input.size()>0 && input.size()<=kStoreMaxObjectBytes,"Mounted witness exceeds its budget");
  std::vector<std::byte> bytes(static_cast<std::size_t>(input.size()));
  input.read_exact_at(0,bytes.data(),bytes.size());
  return bytes;
}

void observe_detached_reclamation(const MountedFileActivation& activation,StoreIoContract contract,
    StoreIdentity volume,StoreCompressionOptions foreground,bool publish_only=false) {
  const auto& trial=activation.reclamation.value();
  const auto before=mounted_backing_space(activation.path,trial.backing);
  using Step=NativeVolumeReclaimProgress;
  std::array<unsigned,static_cast<std::size_t>(Step::failed)+1> counts{};
  std::uint64_t old_epoch=0;
  bool pending=false;
  {
    auto session=NativeVolumeFile::resume(activation.path,contract,volume,foreground);
    old_epoch=session.volume_info().selection.epoch;
    const auto limit=GetTickCount64()+40000;
    auto step=Step::copying;
    for(unsigned i=0;i<65536 && GetTickCount64()<limit &&
        session.persistent_reclamation_pending(NativeVolumeReclaimMode::release_backing);++i) {
      step=session.advance_persistent_reclamation(fresh_volume_identity,NativeVolumeReclaimMode::release_backing);
      ++counts[static_cast<std::size_t>(step)];
      if(publish_only && step==Step::published)break;
      if(step==Step::idle || step==Step::pinned || step==Step::failed)break;
    }
    pending=session.persistent_reclamation_pending(NativeVolumeReclaimMode::release_backing);
  }
  const auto after=mounted_backing_space(activation.path,trial.backing);
  const auto independent=NativeVolumeFile::inspect(activation.path,volume);
  const auto& reader=independent.filesystem();
  reader.verify_all();
  require(reader.list().size()==4 && reader.list("Population").size()==mounted_trace_files,
      "Detached reclamation changed the client namespace");
  const auto population=verify_mounted_trace([&](std::size_t i,DWORD size) {
    return reader.read("Population/"+mounted_trace_name(i,true),0,size);
  });
  const auto verify=[&](std::string_view name,const std::vector<std::byte>& bytes) {
    require(reader.stat(name).logical_bytes==bytes.size() &&
        reader.read(name,0,static_cast<std::uint32_t>(bytes.size()))==bytes,
        "Detached reclamation changed client data");
  };
  verify("witness.bin",activation.packed_witness);
  verify("payload.bin",activation.packed_payload);
  verify("cached.bin",trial.cached_payload);
  if(publish_only)
    require(counts[static_cast<std::size_t>(Step::published)]==1 && pending &&
        independent.info().selection.epoch==old_epoch+1,"The retirement comparison needs a published image and an inactive range");
  std::cout<<(publish_only?"prepared_reclamation_retirement":"detached_reclamation")
      <<" backing="<<reclaim_backing_name(trial.backing)
      <<" before="<<before.allocated<<" after="<<after.allocated
      <<" old_epoch="<<old_epoch<<" epoch="<<independent.info().selection.epoch
      <<" pending="<<pending;
  constexpr std::array names{"idle","copying","ready","published","retiring","pinned","failed"};
  static_assert(names.size()==counts.size());
  for(std::size_t i=0;i<counts.size();++i)std::cout<<' '<<names[i]<<'='<<counts[i];
  std::cout<<" independent_cpu=exact blake3="<<hex_mounted_digest(population)<<std::endl;
}

void observe_mounted_reclamation(const MountedFileActivation& activation,StoreIoContract contract,StoreIdentity volume,
    bool preselected) {
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
  const auto profile=activation.reclamation.value().backing;
  const auto before=mounted_backing_space(activation.path,profile);
  const auto mount=disposable_mount_parent()+L"\\FlitzFS-reclamation-observer";
  const auto parents=pin_volume_path_parents(mount);
  const auto absent=[&] {
    return GetFileAttributesW(mount.c_str())==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND;
  };
  require(absent(),"The owned reclamation observation path is already in use");
  auto adapter=WinFspNativeWritable::resume_file_volume(activation.path,contract,volume,kWinFspFileForegroundCompression);
  WinFspVolumeController controller(std::move(adapter),load_volume_app_winfsp(),{mount,true,true});
  until([&] {
    const auto status=controller.view();
    return status.state==SessionState::running || status.retired;
  },GetTickCount64()+15000,"The reclamation observer could not start");
  require(controller.view().state==SessionState::running,"The reclamation observer failed to mount");

  using Phase=NativeMaintenancePhase;
  using Deferral=NativeMaintenanceDeferral;
  std::array<unsigned,static_cast<std::size_t>(Phase::failed)+1> phases{};
  std::array<unsigned,static_cast<std::size_t>(Deferral::capacity)+1> deferrals{};
  WinFspControllerView view;
  // The ordinary witness can publish, release the old range and run the next
  // eligible cold cycle before the same controller becomes quiescent.
  const auto limit=GetTickCount64()+(preselected?20000:480000);
  std::uint64_t previous=0;
  // The serving process only observes its controller. The preceding Win32
  // clients run outside the helper and cover the retained-reader workload.
  do {
    view=controller.view();
    if(view.maintenance_quanta!=previous) {
      ++phases[static_cast<std::size_t>(view.maintenance.phase)];
      ++deferrals[static_cast<std::size_t>(view.maintenance.deferral)];
      previous=view.maintenance_quanta;
    }
    if(view.retired || view.offline || view.maintenance_disabled ||
        (!preselected && view.compactions && view.maintenance_quiescent))break;
    Sleep(200);
  }while(GetTickCount64()<limit);
  std::optional<MountedBackingSpace> attached;
  if(view.state==SessionState::running && !view.retired && !view.offline) {
    const auto sampled=mounted_backing_space(activation.path,profile);
    const auto still=controller.view();
    if(still.state==SessionState::running && !still.retired && !still.offline)attached=sampled;
  }
  controller.stop_and_join();
  const auto stopped=controller.view();
  require(stopped.retired && stopped.write_restart_ready && absent(),"Reclamation observer did not retire its mount");
  const auto after=mounted_backing_space(activation.path,profile);
  using Io=detail::MaintenanceBackingOperation;
  const auto& reads=view.maintenance_backing[Io::read];
  const auto& writes=view.maintenance_backing[Io::write];
  const auto& flushes=view.maintenance_backing[Io::flush];
  constexpr std::array phase_names{"idle","scanning","candidates","preparing","publishing","deferred","failed"};
  constexpr std::array refusal_names{"none","observation","foreground","cpu","memory","duty","other_maintenance","capacity"};
  static_assert(phase_names.size()==phases.size() && refusal_names.size()==deferrals.size());
  std::cout<<"mounted_controller_reclamation allocated_before="<<before.allocated
      <<" allocated_after="<<after.allocated<<" allocated_while_attached="<<(attached?attached->allocated:0)
      <<" eof_while_attached="<<(attached?attached->eof:0)<<" quiescent="<<view.maintenance_quiescent
      <<" preselected="<<preselected<<" quanta="<<view.maintenance_quanta
      <<" continued_compaction="<<view.continued_compaction_steps<<" publications="<<view.compactions
      <<" continued_range_retirement="<<view.continued_range_retirement_steps
      <<" continued_packed_tail="<<view.continued_packed_tail_steps
      <<" compaction_failures="<<view.compaction_failures<<" disabled="<<view.maintenance_disabled
      <<" host_state="<<static_cast<unsigned>(view.host)<<" backing_limited="<<view.backing_limited_continuations
      <<" reference_refresh_attempts="<<view.maintenance_reference_refresh_attempts
      <<" read_calls="<<reads.completed<<" read_bytes="<<reads.completed_bytes
      <<" write_calls="<<writes.completed<<" write_bytes="<<writes.completed_bytes
      <<" flush_calls="<<flushes.completed
      <<" retirement_flush_calls="<<view.file_retirement_backing[Io::flush].completed
      <<" retirement_write_bytes="<<view.file_retirement_backing[Io::write].completed_bytes
      <<" final_phase="<<phase_names[static_cast<std::size_t>(view.maintenance.phase)]
      <<" final_deferral="<<refusal_names[static_cast<std::size_t>(view.maintenance.deferral)]
      <<" requested_delay_ms="<<view.maintenance.next_opportunity_delay_ms
      <<" sampled_extents="<<view.maintenance.sampled_extents
      <<" advisory_checkpoints="<<view.maintenance.checkpoints_published
      <<" sealed_publications="<<view.sealed_compactions;
  for(std::size_t i=0;i<phases.size();++i)std::cout<<" phase_"<<phase_names[i]<<'='<<phases[i];
  for(std::size_t i=0;i<deferrals.size();++i)std::cout<<" deferral_"<<refusal_names[i]<<'='<<deferrals[i];
  constexpr std::array steps{"idle","copying","ready","published","retiring","pinned","failed"};
  static_assert(steps.size()==view.file_reclamation_steps.size());
  for(std::size_t i=1;i<steps.size();++i)
    std::cout<<" step_"<<steps[i]<<'='<<view.file_reclamation_steps[i];
  // The phase at entry to an existing candidate's reclaimer step.
  constexpr std::array rebuild_phases{"verifying_source","copying","verifying_target","publishing",
      "verifying_publication","ready","failed","building_index","awaiting_charge","reconciling",
      "verifying_reconciliation","screening_compression","declined"};
  static_assert(rebuild_phases.size()==view.file_rebuild_phases.size());
  for(std::size_t i=0;i<rebuild_phases.size();++i) {
    const auto& phase=view.file_rebuild_phases[i];
    const auto name=rebuild_phases[i];
    std::cout<<" rebuild_"<<name<<'='<<phase.steps;
    if(!phase.steps)continue;
    std::cout<<" rebuild_"<<name<<"_reads="<<phase.backing[Io::read].completed
        <<" rebuild_"<<name<<"_read_bytes="<<phase.backing[Io::read].completed_bytes
        <<" rebuild_"<<name<<"_writes="<<phase.backing[Io::write].completed
        <<" rebuild_"<<name<<"_write_bytes="<<phase.backing[Io::write].completed_bytes
        <<" rebuild_"<<name<<"_flushes="<<phase.backing[Io::flush].completed;
  }
  if(view.last_file_rebuild_entry) {
    const auto& entry=*view.last_file_rebuild_entry;
    std::cout<<" rebuild_last_phase="<<rebuild_phases[static_cast<std::size_t>(entry.phase)]
        <<" rebuild_last_cursor="<<entry.completed_in_phase<<" rebuild_last_objects="<<entry.objects
        <<" rebuild_last_image=";
    constexpr std::string_view hex="0123456789abcdef";
    for(const auto byte:entry.candidate_identity) {
      const auto value=std::to_integer<unsigned>(byte);
      std::cout<<hex[value>>4]<<hex[value&15U];
    }
  }
  std::cout<<" retired=1"<<std::endl;
#else
  (void)activation;(void)contract;(void)volume;(void)preselected;
  throw std::runtime_error("Reclamation observation requires the writable WinFsp fixture build");
#endif
}

void mounted_reclamation_gui_tests(const std::filesystem::path& app,const app_fixture::Budget& budget,
    MountedReclaimBacking profile,bool mixed_flush=false,bool record_operations=false,bool observe_controller=false,
    bool observe_retirement=false) {
  const auto parent=std::filesystem::path(disposable_mount_parent()).parent_path();
  const bool sparse=profile==MountedReclaimBacking::sparse;
  MountedFileActivation activation{parent/(sparse?L"SparseChurn.flfs":L"PackedChurn.flfs")};
  activation.reclamation=MountedReclaimCycle{profile};
  activation.reclamation->mixed_flush=mixed_flush;
  activation.reclamation->observe_controller=observe_controller || observe_retirement;
  activation.packed_witness=mounted_reclamation_witness(app);
  std::optional<MountedClientTrace> client_trace;
  if(record_operations) {
    client_trace.emplace(parent/L"client-trace.jsonl");
    activation.reclamation->client_trace=&*client_trace;
  }
  constexpr StoreCompressionOptions foreground{StoreCompressionMode::automatic,3,false};
  const StoreIoContract contract{static_cast<std::uint32_t>(kStoreCommitUnit),true,sparse,!sparse};
  std::optional<StoreIdentity> volume;
  if(sparse){
    // Seed the alternate provider inside this admitted guest. The ordinary
    // helper creates packed backing when its live geometry supports it.
    volume=fresh_volume_identity();
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
    PagedStoreLimits fixture_capacity{64*1024*1024};
    if(record_operations) {
      // Bound the two sparse image ranges inside the disposable guest's
      // available space. Leave room for the observed populated COW history.
      constexpr std::uint64_t fixture_backing=3ULL*1024*1024*1024;
      constexpr std::uint64_t minimum_image=1024ULL*1024*1024;
      const auto available=std::filesystem::space(parent).available;
      const auto limits=NativeVolumeFile::paired_image_limits(
          (std::min<std::uint64_t>)(fixture_backing,available/4),false);
      require(limits && limits->maximum_physical_bytes>=minimum_image,
          "Guest cannot fund the populated sparse workload and its retained history");
      fixture_capacity=*limits;
    }
    WinFspNativeWritable::create_file_volume(activation.path,contract,*volume,fresh_volume_identity(),
        fixture_capacity,foreground).reset();
    activation.action=VolumeFileAction::open_existing;
#else
    throw std::runtime_error("Sparse churn requires the native WinFsp fixture build");
#endif
  }
  constexpr unsigned cycles=3;
  auto& trial=*activation.reclamation;
  std::uint64_t last_epoch=0,last_generation=0,last_namespace=0;
  unsigned settled_checkpoints=0;
  for(trial.cycle=0;trial.cycle<cycles;++trial.cycle){
    if(client_trace)client_trace->start_cycle(trial.cycle+1);
    if(mixed_flush && trial.cycle!=0)
      activation.recovery=trial.cycle==1?MountedRecoveryPhase::interrupt:MountedRecoveryPhase::resume;
    gui_tests(app,budget,GuiRuntime::mounted,&activation);
    std::uint64_t epoch=0;
    {
      const auto independent=NativeVolumeFile::inspect(activation.path,volume);
      volume=independent.info().selection.volume_identity;
      epoch=independent.info().selection.epoch;
      const auto& reader=independent.filesystem();
      reader.verify_all();
      const unsigned root_entries=(mixed_flush?3U:2U)+(client_trace?1U:0U);
      require(reader.list().size()==root_entries,"Independent reclamation namespace differs");
      const auto verify=[&](std::string_view name,const std::vector<std::byte>& bytes){
        require(reader.stat(name).logical_bytes==bytes.size() &&
            reader.read(name,0,static_cast<std::uint32_t>(bytes.size()))==bytes,
            "Independent reclamation readback differs");
      };
      verify("witness.bin",activation.packed_witness);
      verify("payload.bin",activation.packed_payload);
      if(mixed_flush)verify("cached.bin",trial.cached_payload);
      if(client_trace) {
        const auto storage=reader.storage_info();
        const auto name_sequence=reader.sequence();
        require(name_sequence>=last_namespace &&
            (epoch>last_epoch || (epoch==last_epoch && storage.generation>=last_generation)),
            "Independent mounted checkpoint went backwards");
        last_namespace=name_sequence;
        last_epoch=epoch;
        last_generation=storage.generation;
        require(reader.list("Population").size()==mounted_trace_files,"Independent population names differ");
        const auto digest=verify_mounted_trace([&](std::size_t i,DWORD size) {
          const auto path="Population/"+mounted_trace_name(i,true);
          const auto file=reader.stat(path);
          const auto metadata=reader.basic_metadata(file.inode);
          require(!file.directory && file.logical_bytes==size && metadata && metadata->creation_time,
              "Independent population metadata differs");
          return reader.read(path,0,size);
        });
        const auto space=mounted_backing_space(activation.path,profile);
        client_trace->record("cpu_verified","Population",ERROR_SUCCESS,0,mounted_trace_files,
            mounted_trace_files,hex_mounted_digest(digest));
        client_trace->checkpoint();
        std::cout<<"mounted_trace_checkpoint cycle="<<trial.cycle+1<<" epoch="<<epoch
            <<" generation="<<storage.generation<<" namespace_sequence="<<name_sequence
            <<" inner_end="<<storage.physical_end<<" active_payload="<<storage.stored_payload_bytes
            <<" allocated="<<space.allocated<<" eof="<<space.eof
            <<" files="<<mounted_trace_files+root_entries-1<<" helper_retired=1 blake3="
            <<hex_mounted_digest(digest)<<std::endl;
      }
    }
    if(activation.recovery==MountedRecoveryPhase::interrupt){
      std::cout<<"mounted_mixed_recovery phase=independent_after_exit epoch="<<epoch
          <<" files=3 independent_cpu=exact cached_blake3="
          <<hex_mounted_digest(detail::record_digest(trial.cached_payload))
          <<" mapped_blake3="<<hex_mounted_digest(detail::record_digest(activation.packed_payload))<<std::endl;
      continue;
    }
    // Inspect the persisted scheduler debt without advancing maintenance.
    const auto settled=mounted_backing_space(activation.path,profile);
    const auto diagnostic=NativeVolumeFile::resume(activation.path,contract,volume,foreground);
    const auto space=diagnostic.indexed_volume_space();
    const auto dense=diagnostic.dense_file_space();
    const auto provider_space=client_trace && dense?diagnostic.observe_dense_provider_space():std::nullopt;
    const auto pending=diagnostic.persistent_reclamation_pending(NativeVolumeReclaimMode::release_backing);
    const auto retired_inode_pending=diagnostic.retirement_pending();
    const bool settled_in_window=!pending && !retired_inode_pending &&
        settled.allocated<=trial.baseline_ceiling && settled.allocated<trial.peak_allocated &&
        (!dense || !dense->retired_tail_bytes);
    if(settled_in_window)++settled_checkpoints;
    std::cout<<"mounted_reclaim_checkpoint backing="<<reclaim_backing_name(profile)
        <<" cycle="<<trial.cycle+1<<" epoch="<<epoch<<" allocated="<<settled.allocated<<" eof="<<settled.eof
        <<" image_occupied="<<space.total_bytes-space.free_bytes<<" image_obsolete="<<space.obsolete_bytes
        <<" dense_owned="<<(dense?dense->owned_payload_bytes:0)
        <<" dense_reusable="<<(dense?dense->interior_reusable_bytes:0)
        <<" dense_tail="<<(dense?dense->retired_tail_bytes:0)
        <<" eligible_retirement="<<pending<<" retired_inode_pending="<<retired_inode_pending
        <<" settled_in_window="<<settled_in_window
        <<" independent_cpu=exact";
    if(client_trace) {
      std::cout<<" provider_sampled="<<provider_space.has_value();
      if(provider_space) {
        require(provider_space->file_end==settled.eof,"Provider sample disagrees with the detached file EOF");
        std::cout<<" provider_eof="<<provider_space->file_end
            <<" provider_file_end="<<provider_space->provider_file_end;
      }
    }
    std::cout<<std::endl;
    require(diagnostic.volume_info().selection.epoch==epoch,"Detached checkpoint changed during accounting");
    // The comparative trace retains observed settlement debt across recovery.
    // The dedicated reclamation workflow still requires settlement in its window.
    if(!client_trace)require(settled_in_window,"Automatic mounted reclamation left actionable history or excess allocation");
    require(sparse?!dense.has_value():dense && dense->allocated_file_bytes==settled.allocated &&
        dense->file_end==settled.eof,
        "Packed allocation ledger did not agree with the detached file");
    activation.action=VolumeFileAction::open_existing;
  }
  if(client_trace) {
    require(volume.has_value(),"Missing detached observation identity");
    if(observe_retirement)observe_detached_reclamation(activation,contract,*volume,foreground,true);
    if(observe_controller || observe_retirement)
      observe_mounted_reclamation(activation,contract,*volume,observe_retirement);
    observe_detached_reclamation(activation,contract,*volume,foreground);
    std::cout<<"mounted_trace_complete schema=1 records="<<client_trace->records()
        <<" cycles="<<cycles<<" populated="<<mounted_trace_files<<std::endl;
  }
  std::cout<<"mounted_reclaim_complete backing="<<reclaim_backing_name(profile)
      <<" cycles="<<cycles<<" delete_regrow="<<cycles-1<<" continued_writes=1 both_leases_retired=1\n";
  if(mixed_flush)
    std::cout<<"mounted_mixed_recovery phase=complete overlap_cycles=3 interrupted_after_both_flushes=1"
        <<" continued_after_reopen=1 settled_checkpoints="<<settled_checkpoints<<'\n';
}

void mounted_packed_file_gui_tests(const std::filesystem::path& app,const app_fixture::Budget& budget,bool compare) {
  const auto parent=std::filesystem::path(disposable_mount_parent()).parent_path();
  MountedFileActivation activation{parent/L"Packed.flfs"};
  activation.compare_packed_reclaimer=compare;
  activation.packed_witness=mounted_reclamation_witness(app);
  const auto inspect=[&](std::optional<StoreIdentity> expected,bool continued) {
    const auto anchor=ReadOnlyFile::open(activation.path);
    std::array<std::byte,4> first{},second{};
    anchor.read_exact_at(8,first.data(),first.size());
    anchor.read_exact_at(kStoreCommitUnit+8,second.data(),second.size());
    const std::array<std::byte,4> relocated{std::byte{2}};
    if(!activation.packed_release_pending)
      require(first==relocated && second==relocated,"Mounted volume did not settle both cross-group anchors");
    const auto cpu=NativeVolumeFile::inspect(activation.path,expected);
    cpu.filesystem().verify_all();
    const auto verify=[&](std::string_view name,const std::vector<std::byte>& bytes) {
      require(cpu.filesystem().stat(name).logical_bytes==bytes.size() &&
          cpu.filesystem().read(name,0,static_cast<std::uint32_t>(bytes.size()))==bytes,
          "Independent packed-volume CPU readback differs");
    };
    verify("witness.bin",activation.packed_witness);
    verify("payload.bin",activation.packed_payload);
    if(continued)verify("continued.bin",activation.packed_witness);
    if(activation.packed_release_pending)
      std::cout<<"mounted_packed_pending epoch="<<cpu.info().selection.epoch<<" file_bytes="<<anchor.size()
          <<" anchor_a="<<std::to_integer<unsigned>(first.front())<<" anchor_b="<<std::to_integer<unsigned>(second.front())
          <<" independent_cpu=1 files=2 orderly_detach=1"<<std::endl;
    return cpu.info().selection.volume_identity;
  };
  try{gui_tests(app,budget,GuiRuntime::mounted,&activation);}
  catch(...) {
    try {
      const auto anchor=ReadOnlyFile::open(activation.path);
      std::byte first{},second{};
      anchor.read_exact_at(8,&first,1);
      anchor.read_exact_at(kStoreCommitUnit+8,&second,1);
      const auto cpu=NativeVolumeFile::inspect(activation.path);
      std::cout<<"mounted_packed_pending epoch="<<cpu.info().selection.epoch
          <<" file_bytes="<<anchor.size()<<" anchor_a="<<std::to_integer<unsigned>(first)
          <<" anchor_b="<<std::to_integer<unsigned>(second)<<'\n';
    }catch(const std::exception& e){std::cerr<<"Pending packed fixture: "<<e.what()<<'\n';}
    throw;
  }
  if(compare) {
    using Progress=NativeVolumeReclaimProgress;
    const auto identity=NativeVolumeFile::inspect(activation.path).info().selection.volume_identity;
    constexpr StoreIoContract contract{static_cast<std::uint32_t>(kStoreCommitUnit),true,false,true};
    std::array<unsigned,7> steps{};
    std::uint64_t epoch=0;
    {
      auto writer=NativeVolumeFile::resume(activation.path,contract,identity,
          {StoreCompressionMode::automatic,3,false});
      const auto space=writer.indexed_volume_space();
      const auto before=writer.dense_file_space().value();
      std::cout<<"native_packed_comparison epoch="<<writer.volume_info().selection.epoch
          <<" occupied="<<(space.total_bytes-space.free_bytes)<<" obsolete="<<space.obsolete_bytes
          <<" owned="<<before.owned_payload_bytes<<" allocated="<<before.allocated_file_bytes.value_or(0)
          <<" worthwhile="<<space.reclamation_worthwhile()
          <<" context_ready="<<writer.idle_compaction_context_ready()
          <<" pending="<<writer.persistent_reclamation_pending()
          <<" cold_pending="<<writer.persistent_reclamation_pending(true)<<std::endl;
      const auto stop=GetTickCount64()+25000;
      for(unsigned i=0;i<384 && GetTickCount64()<stop && writer.persistent_reclamation_pending(true);++i) {
        const auto result=writer.advance_persistent_reclamation(fresh_volume_identity,true);
        ++steps.at(static_cast<std::size_t>(result));
        if(result==Progress::idle || result==Progress::pinned || result==Progress::failed)break;
      }
      epoch=writer.volume_info().selection.epoch;
      std::cout<<"native_packed_steps epoch="<<epoch<<" idle="<<steps[0]
          <<" copying="<<steps[1]<<" ready="<<steps[2]<<" published="<<steps[3]
          <<" retiring="<<steps[4]<<" pinned="<<steps[5]<<" failed="<<steps[6]
          <<" pending="<<writer.persistent_reclamation_pending(true)<<std::endl;
    }
    const auto cpu=NativeVolumeFile::inspect(activation.path,identity);
    const auto& final=cpu.filesystem();
    final.verify_all();
    require(cpu.info().selection.epoch==epoch,"CPU recovery chose a different volume generation");
    require(final.read("witness.bin",0,static_cast<std::uint32_t>(activation.packed_witness.size()))==
        activation.packed_witness && final.read("payload.bin",0,
        static_cast<std::uint32_t>(activation.packed_payload.size()))==activation.packed_payload,
        "Packed comparison changed mounted data");
    std::cout<<"native_packed_readback allocated="<<packed_file_allocation(activation.path)
        <<" independent_cpu=1 files=2"<<std::endl;
    require(!steps[static_cast<std::size_t>(Progress::failed)],"Native packed comparison failed a reclamation step");
    return;
  }
  const auto identity=inspect({},false);
  require(!activation.packed_release_pending,"Mounted packed allocation did not release the tail group within this trial");
  activation.action=VolumeFileAction::open_existing;
  gui_tests(app,budget,GuiRuntime::mounted,&activation);
  inspect(identity,true);
  std::cout<<"mounted_packed_confirmation upgraded_anchors=2 independent_cpu=1 "
      <<"fresh_writable_mount=1 continued_write=1 both_dispatchers_retired=1\n";
}
}
int wmain(int argc,wchar_t** argv) {
  try {
    const auto mode=argc>1?std::wstring_view(argv[1]):std::wstring_view{};
    if(mode==L"--fixed-worker-transport-child")
      return flitzfs::detail::worker_transport::FixtureWorker::run(argc,argv);
    if(argc==2 && mode==L"--population-ntfs-pair-sandbox") {
      ntfs_population_pair();
      return 0;
    }
    if(argc==3 && mode==L"--named-ntfs-pair-sandbox") {
      ntfs_named_pair(argv[2]);
      return 0;
    }
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
    if(argc==4 && mode==L"--named-inline-client-sandbox") {
      const std::wstring_view phase=argv[3];
      require(phase==L"reopen" || phase==L"populate","Unexpected named client phase");
      named_mounted_client(argv[2],phase==L"reopen");
      return 0;
    }
#endif
    const bool named_inline=argc==3 && mode==L"--named-inline-mounted-sandbox";
    std::optional<MountedRecoveryOperation> interruption;
    if(mode==L"--gui-mounted-flush-recovery-sandbox")interruption=MountedRecoveryOperation::create_file;
    if(mode==L"--gui-mounted-overwrite-recovery-sandbox")interruption=MountedRecoveryOperation::overwrite_and_rename;
    const bool populated=mode==L"--gui-mounted-populated-file-sandbox" || interruption.has_value();
    const bool packed_compare=mode==L"--gui-mounted-packed-compare-sandbox";
    const bool packed=mode==L"--gui-mounted-packed-file-sandbox" || packed_compare;
    const bool packed_observer=mode==L"--gui-mounted-packed-reclamation-observer-sandbox";
    const bool sparse_observer=mode==L"--gui-mounted-sparse-reclamation-observer-sandbox";
    const bool packed_retirement=mode==L"--gui-mounted-packed-retirement-observer-sandbox";
    const bool sparse_retirement=mode==L"--gui-mounted-sparse-retirement-observer-sandbox";
    const bool packed_trace=mode==L"--gui-mounted-packed-operation-trace-sandbox" || packed_observer || packed_retirement;
    const bool sparse_trace=mode==L"--gui-mounted-sparse-operation-trace-sandbox" || sparse_observer || sparse_retirement;
    const bool packed_mixed=mode==L"--gui-mounted-mixed-churn-recovery-sandbox" || packed_trace;
    const bool sparse_mixed=mode==L"--gui-mounted-sparse-mixed-churn-recovery-sandbox" || sparse_trace;
    const bool packed_churn=mode==L"--gui-mounted-packed-churn-sandbox" || packed_mixed;
    const bool sparse_churn=mode==L"--gui-mounted-sparse-churn-sandbox" || sparse_mixed;
    const bool mounted=argc==3 && (mode==L"--gui-mounted-sandbox" ||
        mode==L"--gui-mounted-file-sandbox" || populated || packed || packed_churn || sparse_churn || named_inline);
    app_fixture::Budget budget(!mounted);
    if(argc==2 && std::wstring_view(argv[1])==L"--model") {
      tray_registration_tests();
      winfsp_credits_menu_tests();
      file_list_binding_tests();
      native_initialization();
      fixed_observer_route_tests();
      fixed_worker_transport_tests();
      for(unsigned cycle=0;cycle<3;++cycle)model_tests();
    }
    else if(argc==2 && std::wstring_view(argv[1])==L"--maintenance")maintenance_tests();
    else if(argc==3) {
      const auto app=std::filesystem::path(argv[2]);
#ifdef FLITZFS_OBSERVE_VOLUME_PUBLICATION
      if(named_inline)named_mounted_inline(app,budget);
      else
#endif
      if(mode==L"--gui")gui_tests(app,budget,GuiRuntime::ordinary);
      else if(mode==L"--gui-qualified-file-controls")gui_tests(app,budget,GuiRuntime::qualified_file_controls);
      else if(mode==L"--gui-missing-winfsp")gui_tests(app,budget,GuiRuntime::missing);
      else if(mode==L"--gui-altered-winfsp")gui_tests(app,budget,GuiRuntime::altered);
      else if(mode==L"--gui-mounted-sandbox")gui_tests(app,budget,GuiRuntime::mounted);
      else if(packed)mounted_packed_file_gui_tests(app,budget,packed_compare);
      else if(packed_churn || sparse_churn)
        mounted_reclamation_gui_tests(app,budget,packed_churn?MountedReclaimBacking::packed:MountedReclaimBacking::sparse,
            packed_mixed || sparse_mixed,packed_trace || sparse_trace,packed_observer || sparse_observer,
            packed_retirement || sparse_retirement);
      else if(mode==L"--gui-mounted-file-sandbox" || populated)mounted_file_gui_tests(app,budget,populated,interruption);
      else throw std::runtime_error("Unknown GUI qualification mode");
    } else throw std::runtime_error("Explicit model, maintenance or GUI qualification mode required");
    std::cout<<"Windows volume application checks: "<<checks
        <<(mounted?". Disposable mounted workflow.\n":". Real CPU engine and bounded process-lifetime memory.\n");
    return 0;
  }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
