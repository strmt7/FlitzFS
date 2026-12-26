#pragma once
// License scope: only copyrightable newly authored original expression owned
// by Efstratios Mitridis in this file is designated under
// LICENSES/Flitz-Noncommercial-1.0.txt. Existing or derived material, standard
// interfaces, dependencies, data, historical grants and combined products
// remain under their independently applicable terms. No title, distribution
// or commercial release approval is asserted.
// Local controller relay only. The independently held supervisor transport,
// not this channel, proves image/birth/session, mapping and cold retirement.
// No backing, provider, process handle, native detach or remote command here.
#include "volume_attachment.hpp"
#include <atomic>
#include <memory>
#include <mutex>
#include <string_view>
#include <utility>
namespace flitzfs::detail {
class FixedCarrierControllerChannel final:public std::enable_shared_from_this<FixedCarrierControllerChannel> {
 public:
  enum class Stage : unsigned char {
    starting, attached, patch_complete, retiring, retired, unknown
  };
  FixedCarrierControllerChannel(const FixedCarrierControllerChannel&)=delete;
  FixedCarrierControllerChannel& operator=(const FixedCarrierControllerChannel&)=delete;
  // C1's one fixed synthetic root. This is not a dynamic product mapping API.
  static std::shared_ptr<FixedCarrierControllerChannel> create_fixture(std::wstring guid) {
    if(guid.size()!=49 || !guid.starts_with(L"\\\\?\\Volume{") || !guid.ends_with(L"}\\"))return {};
    auto value=std::shared_ptr<FixedCarrierControllerChannel>(
        new FixedCarrierControllerChannel(std::move(guid)));
    if(!value->begin_.open()||!value->patch_.open()||!value->stop_.open()||
        !value->retire_ack_.open())return {};
    return value;
  }
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  // Separate engineering-only selected local root. Never choose a drive
  // or perform a namespace operation here; the held supervisor validates
  // actual mapping before the relay can publish the attached snapshot.
  static std::shared_ptr<FixedCarrierControllerChannel> create_selected_fixture(std::wstring guid,std::wstring root) {
#if defined(_M_ARM64) && !defined(_M_X64) && !defined(_M_ARM64EC)
    constexpr std::wstring_view selected=L"U:\\";
#elif defined(_M_X64) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
    constexpr std::wstring_view selected=L"R:\\";
#else
#error C4c requires exact native Windows x64 or ARM64
#endif
    if(root!=selected||guid.size()!=49||!guid.starts_with(L"\\\\?\\Volume{")||!guid.ends_with(L"}\\"))return {};
    auto value=std::shared_ptr<FixedCarrierControllerChannel>(
        new FixedCarrierControllerChannel(std::move(guid),std::move(root)));
    if(!value->begin_.open()||!value->patch_.open()||!value->stop_.open()||
        !value->retire_ack_.open())return {};
    return value;
  }
#endif
  ~FixedCarrierControllerChannel(){
    // Only local event objects. A relay retains a strong channel reference
    // while it can signal/wait; unknown native ownership lives elsewhere.
    disconnect();
  }
  bool begin(HANDLE borrowed) noexcept {
    if(stage()!=Stage::starting||begun_.exchange(true)||!borrowed||borrowed==INVALID_HANDLE_VALUE)return false;
    try {
      std::lock_guard lock(notify_lock_);
      if(disconnected_||notification_.valid())return false;
      HANDLE duplicate=nullptr;
      if(!DuplicateHandle(GetCurrentProcess(),borrowed,GetCurrentProcess(),&duplicate,
                          EVENT_MODIFY_STATE,FALSE,0))return false;
      if(!notification_.take(duplicate))return false;
      if(!begin_.signal())return false;
      return true;
    } catch(...) {return false;}
  }
  // Controlled fixture operation, invoked only after the actual controller
  // has exposed the attached R: view. Never a general application write API.
  bool request_fixture_patch() noexcept {
    return stage()==Stage::attached&&!patch_requested_.exchange(true)&&patch_.signal();
  }
  bool request_retirement() noexcept {
    return stage()==Stage::patch_complete&&!stop_requested_.exchange(true)&&stop_.signal();
  }
  // The controlled C1 outer harness proves that the maintained controller
  // has exposed the location-free retiring view before remote STOP.
  bool acknowledge_fixture_retiring() noexcept {
    return stage()==Stage::retiring&&!retire_acknowledged_.exchange(true)&&retire_ack_.signal();
  }
  FixedCarrierObserverSnapshot observe() const {
    FixedCarrierObserverSnapshot row{};
    switch(stage()) {
      case Stage::starting:row.state=FixedCarrierObserverState::starting;break;
      case Stage::attached:case Stage::patch_complete:
        row.state=FixedCarrierObserverState::attached;
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
        row.volume_location=guid_;row.local_root=root_;break;
#else
        row.volume_location=guid_;row.local_root=L"R:\\";break;
#endif
      case Stage::retiring:row.state=FixedCarrierObserverState::retiring;break;
      case Stage::retired:row.state=FixedCarrierObserverState::retired;break;
      default:row.state=FixedCarrierObserverState::unknown;row.status=-1;break;
    }
    return row;
  }
  // Observer destruction is local disconnect only. Serialize with the relay's
  // SetEvent, invalidate before one CloseHandle, never signal STOP or retry.
  void disconnect() noexcept {
    try {
      std::lock_guard lock(notify_lock_);
      if(disconnected_)return;
      disconnected_=true;
      notification_closed_=notification_.valid()&&notification_.close();
    } catch(...) {} // no native action or successful close inference
  }
  Stage stage() const noexcept {return stage_.load(std::memory_order_acquire);}
  // The separately owned relay receives a one-shot port. Observer/test UI
  // methods cannot publish a stage or access the relay's wait handles.
  class RelayPort final {
   public:
    RelayPort(const RelayPort&)=delete;
    RelayPort& operator=(const RelayPort&)=delete;
    ~RelayPort(){channel_->relay_released_.store(true,std::memory_order_release);}
    bool advance(Stage from,Stage to)noexcept{return channel_->advance(from,to);}
    void hold()noexcept{channel_->hold();}
    HANDLE begin_event()const noexcept{return channel_->begin_.get();}
    HANDLE patch_event()const noexcept{return channel_->patch_.get();}
    HANDLE stop_event()const noexcept{return channel_->stop_.get();}
    HANDLE retire_ack_event()const noexcept{return channel_->retire_ack_.get();}
   private:
    friend class FixedCarrierControllerChannel;
    explicit RelayPort(std::shared_ptr<FixedCarrierControllerChannel> channel):channel_(std::move(channel)){}
    const std::shared_ptr<FixedCarrierControllerChannel> channel_;
  };
  std::unique_ptr<RelayPort> take_relay(){
    if(relay_taken_.exchange(true))return {};
    return std::unique_ptr<RelayPort>(new RelayPort(shared_from_this()));
  }
 private:
  // The trusted relay is the sole publisher. No state regression, no
  // publication before the matching held process/IPC/operation observation.
  bool advance(Stage from,Stage to) noexcept {
    const bool legal=(from==Stage::starting&&to==Stage::attached)||
      (from==Stage::attached&&to==Stage::patch_complete)||
      (from==Stage::patch_complete&&to==Stage::retiring)||
      (from==Stage::retiring&&to==Stage::retired);
    if(!legal||!stage_.compare_exchange_strong(from,to,std::memory_order_acq_rel))return false;
    if(!notify()) {stage_.store(Stage::unknown,std::memory_order_release);return false;}
    return true;
  }
  void hold() noexcept {
    // The local observer cannot infer native rollback or decide a successor.
    stage_.store(Stage::unknown,std::memory_order_release);(void)notify();
  }
 public:
  // Only after the relay has joined and the normal controller stop has
  // destroyed its observer. These are local-only events, not native custody.
  bool retire_local() noexcept {
    try {
      std::lock_guard lock(notify_lock_);
      if(stage()!=Stage::retired||!disconnected_||!notification_closed_||notification_.valid()||
          !begun_.load()||!patch_requested_.load()||!stop_requested_.load()||
          !retire_acknowledged_.load()||!relay_released_.load(std::memory_order_acquire))return false;
      return begin_.close()&&patch_.close()&&stop_.close()&&retire_ack_.close();
    } catch(...) {return false;}
  }
 private:
  class LocalEvent final {
   public:
    LocalEvent()=default;
    LocalEvent(const LocalEvent&)=delete;
    LocalEvent& operator=(const LocalEvent&)=delete;
    ~LocalEvent(){if(valid())(void)close();}
    bool valid()const noexcept{return handle_&&handle_!=INVALID_HANDLE_VALUE;}
    bool take(HANDLE h) noexcept {
      if(valid()||!h||h==INVALID_HANDLE_VALUE)return false;
      handle_=h;
      DWORD flags=0;
      if(!GetHandleInformation(handle_,&flags)||flags!=0){(void)close();return false;}
      return true;
    }
    bool open() noexcept {return !valid()&&take(CreateEventW(nullptr,TRUE,FALSE,nullptr));}
    bool signal() const noexcept {return valid()&&SetEvent(handle_)!=FALSE;}
    bool close() noexcept {
      if(!valid())return false;
      const auto owned=std::exchange(handle_,nullptr);
      return CloseHandle(owned)!=FALSE;
    }
    HANDLE get()const noexcept{return handle_;}
   private:HANDLE handle_=nullptr;
  };
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  explicit FixedCarrierControllerChannel(std::wstring guid):guid_(std::move(guid)),root_(L"R:\\"){}
  FixedCarrierControllerChannel(std::wstring guid,std::wstring root):guid_(std::move(guid)),root_(std::move(root)){}
#else
  explicit FixedCarrierControllerChannel(std::wstring guid):guid_(std::move(guid)){}
#endif
  bool notify() noexcept {
    try {
      std::lock_guard lock(notify_lock_);
      if(disconnected_)return true; // no callback after disconnect
      return notification_.valid()&&notification_.signal();
    } catch(...) {return false;}
  }
  const std::wstring guid_;
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  const std::wstring root_;
#endif
  LocalEvent begin_,patch_,stop_,retire_ack_,notification_;
  std::atomic<Stage> stage_{Stage::starting};
  std::atomic<bool> begun_{},patch_requested_{},stop_requested_{},retire_acknowledged_{},relay_taken_{},relay_released_{};
  std::mutex notify_lock_;
  bool disconnected_=false,notification_closed_=false;
};
class FixedCarrierResidentObserver final:public FixedCarrierObserver {
 public:
  explicit FixedCarrierResidentObserver(std::shared_ptr<FixedCarrierControllerChannel> channel):
      channel_(std::move(channel)){}
  FixedCarrierResidentObserver(const FixedCarrierResidentObserver&)=delete;
  FixedCarrierResidentObserver& operator=(const FixedCarrierResidentObserver&)=delete;
  ~FixedCarrierResidentObserver() override {if(channel_)channel_->disconnect();}
  bool begin(HANDLE state_changed) noexcept override {return channel_&&channel_->begin(state_changed);}
  bool request_retirement() noexcept override {return channel_&&channel_->request_retirement();}
  FixedCarrierObserverSnapshot observe() override {
    return channel_?channel_->observe():FixedCarrierObserverSnapshot{};
  }
 private:
  const std::shared_ptr<FixedCarrierControllerChannel> channel_;
};
} // namespace flitzfs::detail
