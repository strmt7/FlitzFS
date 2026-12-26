#include "volume_controller.hpp"
#include <stdexcept>
#include <algorithm>
#include <chrono>
#include <string_view>
namespace flitzfs {
namespace {
wchar_t fixed_ascii_upper(wchar_t ch) noexcept {
  return ch>=L'a' && ch<=L'z'?static_cast<wchar_t>(ch-L'a'+L'A'):ch;
}
bool fixed_device_component(std::wstring_view part) noexcept {
  auto stem=part.substr(0,part.find(L'.'));
  while(!stem.empty() && stem.back()==L' ')stem.remove_suffix(1);
  const auto same=[&](std::wstring_view name) {
    if(name.size()!=stem.size())return false;
    for(std::size_t i=0;i<name.size();++i)
      if(fixed_ascii_upper(stem[i])!=name[i])return false;
    return true;
  };
  if(same(L"CON") || same(L"PRN") || same(L"AUX") || same(L"NUL") ||
      same(L"CONIN$") || same(L"CONOUT$") || same(L"CLOCK$"))return true;
  if(stem.size()!=4)return false;
  const auto first=fixed_ascii_upper(stem[0]),second=fixed_ascii_upper(stem[1]),
      third=fixed_ascii_upper(stem[2]),last=stem[3];
  return ((first==L'C' && second==L'O' && third==L'M') ||
          (first==L'L' && second==L'P' && third==L'T')) &&
      ((last>=L'0' && last<=L'9') || last==L'\u00B9' || last==L'\u00B2' || last==L'\u00B3');
}
// Syntax is not backing-file authority: the future resident supervisor must
// independently hold the ordinary local path and exact image/checkpoint.
// This distinct research suffix is not a public extension/format commitment.
bool fixed_file_syntax(const std::filesystem::path& path) noexcept {
  const std::wstring_view name=path.native();
  if(name.size()<8 || name.size()>=32768 || !name.ends_with(L".flfc") ||
      !((name[0]>=L'A' && name[0]<=L'Z') || (name[0]>=L'a' && name[0]<=L'z')) ||
      name[1]!=L':' || name[2]!=L'\\')return false;
  std::size_t at=3;
  while(at<name.size()) {
    const auto slash=name.find(L'\\',at);
    const auto end=slash==name.npos?name.size():slash;
    const auto part=name.substr(at,end-at);
    if(part.empty() || part==L"." || part==L".." ||
        part.back()==L'.' || part.back()==L' ' || fixed_device_component(part))return false;
    for(const auto ch:part)
      if(ch<L' ' || ch==L':' || ch==L'/' || ch==L'?' || ch==L'*' ||
          ch==L'"' || ch==L'<' || ch==L'>' || ch==L'|')return false;
    if(slash==name.npos)return true;
    at=end+1;
  }
  return false;
}
bool fixed_volume_syntax(std::wstring_view path) noexcept {
  // The GUID is an identity field, not a local-drive path. A separately held
  // supervisor proves the actual mapping and its exact native volume.
  if(path.size()!=49 || !path.starts_with(L"\\\\?\\Volume{") ||
      path[47]!=L'}' || path[48]!=L'\\')return false;
  bool nonzero=false;
  for(std::size_t i=0;i<36;++i) {
    const auto ch=path[11+i];
    if(i==8 || i==13 || i==18 || i==23) {
      if(ch!=L'-')return false;
    } else {
      if(!((ch>=L'0' && ch<=L'9') || (ch>=L'a' && ch<=L'f') ||
          (ch>=L'A' && ch<=L'F')))return false;
      nonzero=nonzero || ch!=L'0';
    }
  }
  return nonzero;
}
bool fixed_local_root_syntax(std::wstring_view root,std::wstring_view backing) noexcept {
  // Fixed, canonical D:..Z: root only; never the backing volume's own root.
  return root.size()==3 && root[0]>=L'D' && root[0]<=L'Z' &&
      root[1]==L':' && root[2]==L'\\' && !backing.empty() &&
      root[0]!=fixed_ascii_upper(backing[0]);
}
std::string attachment_message(const VolumeAttachmentView& attachment) {
  const std::string volume=attachment.fixed_carrier?"Fixed carrier":
      attachment.persistent?"Volume file":"Memory volume";
  switch(attachment.state) {
    case VolumeAttachmentState::unavailable:
    case VolumeAttachmentState::empty:return attachment.persistent?"Volume file closed.":
        "No attachment. Create or attach a memory volume.";
    case VolumeAttachmentState::starting:return volume+" is attaching.";
    case VolumeAttachmentState::attached:return volume+" attached.";
    case VolumeAttachmentState::detached:
      if(attachment.status<0)return volume+" retained after attachment failure. Windows status "+
          std::to_string(attachment.status)+".";
      return volume+" detached and retained.";
    case VolumeAttachmentState::blocked:
      if(attachment.fixed_carrier)
        return "Fixed carrier worker retirement is not confirmed. No new attachment or backing release is permitted.";
      if(attachment.mount_path_check_available)
        return volume+" retained while Windows releases the mount directory. Close its open handles and select Check detach.";
      return volume+" retained because attachment retirement is unconfirmed.";
  }
  return {};
}
}
VolumeController::WakeEvent::WakeEvent():value(CreateEventW(nullptr,FALSE,FALSE,nullptr)) {
  if(!value)throw std::runtime_error("Volume controller event creation failed");
}
VolumeController::WakeEvent::~WakeEvent(){CloseHandle(value);}
VolumeController::VolumeController(HWND window,std::unique_ptr<VolumeAttachment> attachment,
    FileAttachmentFactory make_file,FixedObserverFactory make_fixed):
    window_(window),attachment_(std::move(attachment)),make_file_attachment_(std::move(make_file)),
    make_fixed_observer_(std::move(make_fixed)) {
  if(!window)throw std::runtime_error("Controller requires an owned window");
  if(make_file_attachment_ && !attachment_)throw std::invalid_argument("File selection requires an attachment controller");
  if(attachment_)view_.attachment.state=VolumeAttachmentState::empty;
  view_.file_selection_available=bool(make_file_attachment_);
  view_.fixed_file_selection_available=bool(make_fixed_observer_);
  worker_=std::thread([this]{run();});
}
VolumeController::~VolumeController() {
  // Normal GUI teardown first obtains an explicit stop and observes retirement.
  // Exceptional owner teardown still must join the local controller; never
  // detach a stale thread. A fixed observer owns no native backing or worker:
  // its teardown disconnects only, even when remote retirement is unknown.
  {
    std::lock_guard lock(mutex_);stop_requested_=true;discard_on_stop_=true;foreground_pending_=true;SetEvent(wake_.value);
  }
  if(worker_.joinable())worker_.join();
}
bool VolumeController::submit(VolumeCommand command) {
  if(command.kind==VolumeCommandKind::stop || command.name.size()>127 ||
      command.text.size()>VolumeModel::text_limit)return false;
  if((command.kind==VolumeCommandKind::attach_file)!=command.file.has_value())return false;
  if(command.file) {
    const auto& file=*command.file;
    if(file.path.empty() || file.path.native().size()>=32768 ||
        (file.action!=VolumeFileAction::create_new && file.action!=VolumeFileAction::open_existing))return false;
    switch(file.kind) {
      case VolumeFileKind::legacy_volume:break;
      case VolumeFileKind::fixed_carrier:if(!fixed_file_syntax(file.path))return false;break;
      default:return false;
    }
  }
  std::lock_guard lock(mutex_);
  if(view_.busy || stop_requested_ || view_.stopped || command_)return false;
  const auto state=view_.attachment.state;
  if(command.kind==VolumeCommandKind::attach_file) {
    if(command.file->kind==VolumeFileKind::legacy_volume) {
      if(!view_.can_select_file())return false;
    } else if(!view_.can_select_fixed_file())return false;
  }
  // A retired fixed carrier is never implicitly reattached via the legacy
  // memory/volume action. Only a distinct fresh file request can start again.
  if(command.kind==VolumeCommandKind::attach &&
      (view_.attachment.fixed_carrier || view_.volume.ready ||
       (state!=VolumeAttachmentState::empty && state!=VolumeAttachmentState::detached)))return false;
  if(command.kind==VolumeCommandKind::detach && !view_.attachment.can_request_detach())return false;
  if(view_.attachment.retained() && command.kind!=VolumeCommandKind::attach &&
      command.kind!=VolumeCommandKind::detach &&
      (command.kind!=VolumeCommandKind::discard || state!=VolumeAttachmentState::detached))return false;
  if(!SetEvent(wake_.value))return false;
  command_=std::move(command);view_.busy=true;view_.text.reset();foreground_pending_=true;return true;
}
VolumeAttachment* VolumeController::active_attachment() const noexcept {
  return selected_file_?selected_file_.get():attachment_.get();
}
void VolumeController::reset_fixed_observer() noexcept {
  // No native stop, detach or discard call exists on this observer interface.
  fixed_observer_.reset();fixed_backing_path_.clear();fixed_volume_location_.clear();
  fixed_local_root_.clear();
  fixed_unknown_=false;fixed_retire_requested_=false;fixed_retired_=false;
}
void VolumeController::begin_fixed_observer(const VolumeFileRequest& request) {
  if(fixed_observer_ || selected_file_ || (attachment_ && attachment_->retains_volume()) ||
      !make_fixed_observer_ || request.kind!=VolumeFileKind::fixed_carrier ||
      !fixed_file_syntax(request.path))throw std::runtime_error("Fixed carrier observer admission failed");
  // The explicitly separate factory may only prepare a local observer. No
  // worker operation is permitted until an observer has been retained here.
  auto path=request.path.native();
  auto observer=make_fixed_observer_(request);
  if(!observer)throw std::runtime_error("Fixed carrier resident observer unavailable");
  fixed_backing_path_=std::move(path);fixed_observer_=std::move(observer);
  if(!fixed_observer_->begin(wake_.value))fixed_unknown_=true;
}
void VolumeController::request_fixed_retirement() noexcept {
  if(!fixed_observer_ || fixed_unknown_ || fixed_retired_ || fixed_retire_requested_ ||
      (fixed_volume_location_.empty() || fixed_local_root_.empty())) {
    // No implicit retry, no successor, no unproved release.
    fixed_unknown_=true;return;
  }
  // Do not dispatch on a stale GUI view: refresh the same observer before
  // sending the one cooperative retirement request.
  try {
    if(fixed_attachment_view().state!=VolumeAttachmentState::attached) {
      fixed_unknown_=true;return;
    }
  } catch(...) {fixed_unknown_=true;return;}
  fixed_retire_requested_=true;
  if(!fixed_observer_->request_retirement())fixed_unknown_=true;
}
VolumeAttachmentView VolumeController::fixed_attachment_view() {
  VolumeAttachmentView out;
  out.persistent=true;out.fixed_carrier=true;out.backing_path=fixed_backing_path_;
  const auto unknown=[&]() {
    fixed_unknown_=true;out.state=VolumeAttachmentState::blocked;out.status=-1;
    out.location.clear();out.fixed_volume_guid.clear();
  };
  if(!fixed_observer_ || fixed_unknown_) {unknown();return out;}
  try {
    const auto next=fixed_observer_->observe();
    out.status=next.status;
    if(fixed_retired_ && next.state!=FixedCarrierObserverState::retired) {
      unknown();return out;
    }
    switch(next.state) {
      case FixedCarrierObserverState::starting:
        if(next.status || !next.volume_location.empty() || !next.local_root.empty() ||
            !fixed_volume_location_.empty() || !fixed_local_root_.empty() || fixed_retire_requested_)unknown();
        else out.state=VolumeAttachmentState::starting;
        break;
      case FixedCarrierObserverState::attached:
        if(next.status || !fixed_volume_syntax(next.volume_location) ||
            !fixed_local_root_syntax(next.local_root,fixed_backing_path_) ||
            (!fixed_volume_location_.empty() && fixed_volume_location_!=next.volume_location) ||
            (!fixed_local_root_.empty() && fixed_local_root_!=next.local_root)) {
          unknown();break;
        }
        fixed_volume_location_=next.volume_location;fixed_local_root_=next.local_root;
        if(fixed_retire_requested_)out.state=VolumeAttachmentState::blocked;
        else {
          out.state=VolumeAttachmentState::attached;out.location=fixed_local_root_;
          out.fixed_volume_guid=fixed_volume_location_;
        }
        break;
      case FixedCarrierObserverState::retiring:
        if(!fixed_retire_requested_ || next.status || !next.volume_location.empty() ||
            !next.local_root.empty())unknown();
        else out.state=VolumeAttachmentState::blocked;
        break;
      case FixedCarrierObserverState::retired:
        // No release on an unexpected early "retired" row. The real observer
        // is separately responsible for exact resident worker and cold verification.
        if(!fixed_retire_requested_ || next.status || !next.volume_location.empty() ||
            !next.local_root.empty())unknown();
        else {fixed_retired_=true;out.state=VolumeAttachmentState::detached;}
        break;
      case FixedCarrierObserverState::unknown:default:unknown();break;
    }
  } catch(...) {unknown();}
  return out;
}
bool VolumeController::stop(bool discard) {
  std::lock_guard lock(mutex_);
  if(view_.busy || command_ || stop_requested_)return false;
  if(!discard && !view_.can_exit_without_discard())return false;
  if(view_.attachment.retained() && view_.attachment.state!=VolumeAttachmentState::detached)return false;
  if(!SetEvent(wake_.value))return false;
  // A public fixed-observer exit is never an exceptional discard teardown,
  // even when the caller supplied true. Reobserve its retired authority
  // on the local worker before disconnecting. Legacy temporary-volume
  // discard and the destructor's separate owner teardown are unchanged.
  stop_requested_=true;discard_on_stop_=discard && !view_.attachment.fixed_carrier;
  view_.stopping=true;foreground_pending_=true;return true;
}
VolumeControllerView VolumeController::view() const {
  std::lock_guard lock(mutex_);return view_;
}
void VolumeController::acknowledge_notification() noexcept {
  std::lock_guard lock(mutex_);notified_=false;
}
void VolumeController::notify() noexcept {
  // Caller holds mutex_. Repeated completion messages collapse to one.
  if(!notified_) {
    notified_=PostMessageW(window_,completion_message,0,0)!=FALSE;
    if(!notified_)view_.notification_failed=true;
  }
}
void VolumeController::refresh_attachment() {
  const auto backend=active_attachment();
  if(!fixed_observer_ && !backend)return;
  auto attachment=fixed_observer_?fixed_attachment_view():backend->refresh();
  std::lock_guard lock(mutex_);
  if(attachment!=view_.attachment) {
    auto message=attachment_message(attachment);
    view_.attachment=std::move(attachment);
    view_.message=std::move(message);
    ++view_.generation;
    notify();
  }
}
void VolumeController::run() noexcept {
  try {
    bool fixed_normal_stop=false;
    {
      VolumeModel model;WindowsMaintenanceHost host;
      bool maintenance_disabled=false;std::uint64_t next_opportunity=0;
      for(;;) {
        std::optional<VolumeCommand> command;
        {
          std::unique_lock lock(mutex_);
          if(stop_requested_) {
            if(!discard_on_stop_ && (model.ready() || !view_.can_exit_without_discard()))
              throw std::runtime_error("Volume ownership prevents unattended exit");
            fixed_normal_stop=!discard_on_stop_ && bool(fixed_observer_);
            break;
          }
          if(command_){command=std::move(command_);command_.reset();foreground_pending_=false;}
        }
        if(!command) {
          refresh_attachment();
          const auto now=GetTickCount64();
          const bool pending=!maintenance_disabled && model.maintenance_pending();
          if(!pending || next_opportunity>now) {
            const auto delay=pending?static_cast<DWORD>((std::min)(next_opportunity-now,std::uint64_t(INFINITE-1))):INFINITE;
            const auto result=WaitForSingleObject(wake_.value,delay);
            if(result!=WAIT_OBJECT_0 && result!=WAIT_TIMEOUT)throw std::runtime_error("Volume controller wait failed");
            continue;
          }
          const auto started=std::chrono::steady_clock::now();
          const auto old=model.maintenance_progress();auto progress=old;
          std::uint64_t continued=0;
          // No shared queue/UI lock is held while this thread has reduced
          // resource priorities. A queued command preempts the next quantum.
          MaintenanceThreadScope priority;
          if(!priority.active())maintenance_disabled=true;
          else try {
            auto observed=host.observe(foreground_pending_.load());
            if(host.status()!=MaintenanceHostStatus::waiting) {
              while(!foreground_pending_.load()) {
                progress=model.maintain_groups(observed,GetTickCount64());
                if(observed.continued && progress.deferral==NativeMaintenanceDeferral::none)++continued;
                if(!can_continue_preparation(progress) || !model.maintenance_pending() || foreground_pending_.load())break;
                const auto refreshed=host.continue_preparation(NativeMaintenancePolicy{}.maximum_age_ms);
                if(!refreshed)break;
                observed=*refreshed;
              }
            }
            if(host.status()==MaintenanceHostStatus::unavailable)maintenance_disabled=true;
          }catch(...){maintenance_disabled=true;}
          if(!priority.finish())maintenance_disabled=true;
          if(maintenance_disabled){model.stop_maintenance();progress=model.maintenance_progress();}
          const auto delay=(std::max)(host.next_delay_ms(),progress.next_opportunity_delay_ms);
          const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-started).count();
          const auto used=elapsed>0?static_cast<std::uint64_t>(elapsed):1;
          // Include collector, residency and priority overhead in the helper's
          // 1% elapsed-work pacing, beyond the core's separately charged work.
          const auto full_delay=maintenance_delay_ms(used);
          next_opportunity=GetTickCount64()+(std::max)(delay,full_delay);
          std::lock_guard lock(mutex_);
          ++view_.maintenance_quanta;view_.maintenance_elapsed_ns+=used;
          view_.continued_preparation_steps+=continued;
          view_.maintenance_maximum_quantum_ns=(std::max)(view_.maintenance_maximum_quantum_ns,used);
          const bool changed=view_.maintenance_host!=host.status() || view_.maintenance_disabled!=maintenance_disabled ||
              view_.volume.maintenance.phase!=progress.phase || view_.volume.maintenance.deferral!=progress.deferral ||
              progress.published_groups!=old.published_groups;
          view_.maintenance_host=host.status();view_.maintenance_disabled=maintenance_disabled;
          view_.volume.maintenance=progress;view_.volume.maintenance_pending=model.maintenance_pending();
          view_.volume.fenced=model.fenced();
          if(progress.retained_history_bytes_added>=old.retained_history_bytes_added)
            view_.volume.physical_bytes+=progress.retained_history_bytes_added-old.retained_history_bytes_added;
          if(changed){++view_.generation;notify();}
          continue;
        }
        std::string message;std::optional<std::string> text;VolumeView volume;
        VolumeAttachmentView attachment;
        try {
          switch(command->kind) {
            case VolumeCommandKind::create:model.create();message="Memory volume created. Not mounted.";break;
            case VolumeCommandKind::create_text:
              model.create_text(command->name,command->text);
              message="New file saved and byte-verified.";break;
            case VolumeCommandKind::read_text:text=model.read_text(command->name);message="File read and integrity-checked.";break;
            case VolumeCommandKind::optimize:
              message=model.optimize()?"Verified image maintenance completed.":"Current image retained; no new maintenance selected.";
              if(model.optimization_info().phase!=NativeOptimizationPhase::ready)
                message="Optimization deferred; optional state unavailable. File access remains available.";
              break;
            case VolumeCommandKind::attach:
              if(model.ready())throw std::runtime_error("Close the preview volume before attaching");
              active_attachment()->attach(wake_.value);
              break;
            case VolumeCommandKind::attach_file:
              if(command->file->kind==VolumeFileKind::fixed_carrier) {
                if(model.ready())throw std::runtime_error("Close the preview volume before selecting a fixed carrier");
                begin_fixed_observer(*command->file);break;
              }
              selected_file_=make_file_attachment_(*command->file);
              if(!selected_file_)throw std::runtime_error("Cannot prepare the selected volume file");
              try {
                selected_file_->attach(wake_.value);
              } catch(...) {
                if(!selected_file_->retains_volume())selected_file_.reset();
                throw;
              }
              break;
            case VolumeCommandKind::detach:
              if(fixed_observer_)request_fixed_retirement();
              else active_attachment()->detach();
              break;
            case VolumeCommandKind::discard: {
              if(fixed_observer_) {
                if(fixed_unknown_ || !fixed_retired_ ||
                    fixed_attachment_view().state!=VolumeAttachmentState::detached)
                  throw std::runtime_error("Fixed carrier retained; retirement unconfirmed");
                reset_fixed_observer();
                message="Fixed carrier observer closed. Backing file retained.";
                break;
              }
              const auto backend=active_attachment();
              if(backend && backend->retains_volume()) {
                const bool persistent=backend->refresh().persistent;
                backend->discard();
                selected_file_.reset();
                message=persistent?"Volume file closed.":"Temporary volume explicitly discarded.";
              } else {
                model.discard();
                message="Temporary volume explicitly discarded.";
              }
              break;
            }
            case VolumeCommandKind::stop:throw std::runtime_error("Invalid queued stop");
          }
        } catch(const std::exception& e){message=std::string("Operation failed: ")+e.what();}
        if(fixed_observer_) {
          attachment=fixed_attachment_view();
          if(message.empty())message=attachment_message(attachment);
        } else if(const auto backend=active_attachment()) {
          attachment=backend->refresh();
          if(message.empty())message=attachment_message(attachment);
        }
        try{volume=model.view();}
        catch(const std::exception& e){
          volume.ready=model.ready();volume.fenced=true;
          message=std::string("Volume retained; status query failed: ")+e.what();
        }
        {
          std::lock_guard lock(mutex_);view_.volume=std::move(volume);
          view_.attachment=std::move(attachment);
          view_.message=std::move(message);view_.text=std::move(text);
          view_.busy=false;++view_.generation;++view_.content_generation;notify();
        }
      }
    } // All engine owners and allocations retire before stopped is exposed.
    if(fixed_observer_) {
      if(fixed_normal_stop && fixed_attachment_view().state!=VolumeAttachmentState::detached)
        throw std::runtime_error("Fixed carrier retained; retirement unconfirmed");
      reset_fixed_observer(); // Observer-only disconnect, never native retirement.
    } else if(const auto backend=active_attachment();backend && backend->refresh().state==VolumeAttachmentState::detached)
      backend->discard();
    selected_file_.reset();
    attachment_.reset();
    std::lock_guard lock(mutex_);
    view_.volume={};view_.attachment={};view_.stopped=true;view_.busy=false;++view_.generation;++view_.content_generation;
    view_.message=fixed_normal_stop?"Local fixed carrier observer retired. Backing retained.":
        MemoryVolumeDomain::cleanup_healthy()?"Controller retired.":"Controller retired; memory cleanup failed.";
    notify();
  } catch(...) {
    std::lock_guard lock(mutex_);view_.volume={};view_.stopped=true;view_.busy=false;
    if(fixed_observer_) {
      fixed_unknown_=true;view_.attachment.state=VolumeAttachmentState::blocked;
      view_.attachment.persistent=true;view_.attachment.fixed_carrier=true;
      view_.attachment.location.clear();view_.attachment.fixed_volume_guid.clear();
      view_.attachment.mount_path_check_available=false;
    } else if(const auto backend=active_attachment();backend && backend->retains_volume())
      view_.attachment.state=VolumeAttachmentState::blocked;
    view_.message="Controller terminated after an internal failure.";notify();
  }
}
} // namespace flitzfs
