#include "volume_controller.hpp"
#include "volume_app_file_list.hpp"
#include "volume_app_tray.hpp"
#ifdef FLITZFS_BUILD_EXPLORER_APP
#include "volume_app_credits.hpp"
#include "volume_app_winfsp.hpp"
#endif
#include <shellapi.h>
#ifdef FLITZFS_EXPLORER_FILE_BACKING
#include <shobjidl.h>
#include <wrl/client.h>
#endif
#include <algorithm>
#include <array>
#include <cwchar>
#include <filesystem>
#include <string>
#include <string_view>
#include <stdexcept>

#if defined(FLITZFS_H10_C4C_DURABLE_APP)
#if defined(FLITZFS_H10_C3_EXISTING_ROOT) || defined(FLITZFS_H10_C1_CONTROLLER) || defined(FLITZFS_H10_C2_APP_PROBE) || defined(FLITZFS_BUILD_EXPLORER_APP) || defined(FLITZFS_EXPLORER_FILE_BACKING)
#error H10 C4c requires only the distinct durable synthetic app variant
#endif
static_assert(FLITZFS_H10_C4C_DURABLE_APP==1);
namespace flitzfs::detail {
  bool h10_c4c_app_role(std::wstring_view role)noexcept;
  int h10_c4c_app_dispatch(int argc,wchar_t** argv);
}
#elif defined(FLITZFS_H10_C2_APP_PROBE)
#if !defined(FLITZFS_H10_C1_CONTROLLER) || defined(FLITZFS_BUILD_EXPLORER_APP) || defined(FLITZFS_EXPLORER_FILE_BACKING)
#error H10 C2 app probe requires only the synthetic C1 controller
#endif
static_assert(FLITZFS_H10_C2_APP_PROBE==1);
namespace flitzfs::detail {
  bool h10_c2_app_role(std::wstring_view role)noexcept;
  int h10_c2_app_dispatch(int argc,wchar_t** argv);
}
#endif
namespace {
using namespace flitzfs;
constexpr UINT tray_message=WM_APP+42;
constexpr int create_id=101,save_id=102,read_id=103,optimize_id=104,discard_id=105,exit_id=106;
constexpr int attach_id=107,detach_id=108,explorer_id=109;
constexpr int files_id=110,name_id=111,text_id=112,status_id=113,show_id=114;
constexpr int new_volume_file_id=115,open_volume_file_id=116;
#ifdef FLITZFS_EXPLORER_FILE_BACKING
VolumeFileRequest startup_volume_file() {
  int count=0;
  std::unique_ptr<wchar_t*,decltype(&LocalFree)> arguments(
      CommandLineToArgvW(GetCommandLineW(),&count),&LocalFree);
  if(!arguments || count!=3 || !*arguments.get()[2])
    throw std::invalid_argument("Expected a volume-file action and one path");
  const auto action=std::wstring_view(arguments.get()[1]);
  if(action==L"--create-volume-file")
    return {VolumeFileAction::create_new,arguments.get()[2]};
  if(action==L"--open-volume-file")
    return {VolumeFileAction::open_existing,arguments.get()[2]};
  throw std::invalid_argument("Unknown volume-file action");
}

std::optional<VolumeFileRequest> pick_volume_file(HWND window,VolumeFileAction action) {
  const bool create=action==VolumeFileAction::create_new;
  if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE)))
    throw std::runtime_error("The Windows file chooser could not initialize");
  struct Apartment {
    ~Apartment(){CoUninitialize();}
  } apartment;
  Microsoft::WRL::ComPtr<IFileDialog> dialog;
  const auto& chooser=create?__uuidof(FileSaveDialog):__uuidof(FileOpenDialog);
  if(FAILED(CoCreateInstance(chooser,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(dialog.GetAddressOf()))))
    throw std::runtime_error("The Windows file chooser is unavailable");
  FILEOPENDIALOGOPTIONS options{};
  const COMDLG_FILTERSPEC types[]={{L"FlitzFS volume files",L"*.flfs"},{L"All files",L"*.*"}};
  if(FAILED(dialog->GetOptions(&options)))throw std::runtime_error("Cannot read file chooser options");
  options|=FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR|FOS_NODEREFERENCELINKS|FOS_DONTADDTORECENT;
  if(create)options=(options|FOS_NOREADONLYRETURN)&~FOS_OVERWRITEPROMPT;
  else options|=FOS_FILEMUSTEXIST;
  if(FAILED(dialog->SetOptions(options)) ||
      FAILED(dialog->SetTitle(create?L"Create a new FlitzFS volume file":L"Open a FlitzFS volume file")) ||
      FAILED(dialog->SetFileTypes(static_cast<UINT>(std::size(types)),types)) ||
      (create && FAILED(dialog->SetDefaultExtension(L"flfs"))))
    throw std::runtime_error("Cannot prepare the volume file chooser");
  const auto result=dialog->Show(window);
  if(result==HRESULT_FROM_WIN32(ERROR_CANCELLED))return std::nullopt;
  if(FAILED(result))throw std::runtime_error("The Windows file chooser failed");
  Microsoft::WRL::ComPtr<IShellItem> item;
  if(FAILED(dialog->GetResult(item.GetAddressOf())) || !item)
    throw std::runtime_error("Select a local filesystem path");
  PWSTR name=nullptr;
  const auto name_result=item->GetDisplayName(SIGDN_FILESYSPATH,&name);
  const std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> selected(name,&CoTaskMemFree);
  if(FAILED(name_result) || !selected || !*selected)throw std::runtime_error("Select a local filesystem path");
  return VolumeFileRequest{action,std::filesystem::path(selected.get())};
}
#endif
std::wstring wide(std::string_view text) {
  if(text.empty())return {};
  const auto n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),
      static_cast<int>(text.size()),nullptr,0);
  if(n<=0)throw std::runtime_error("Invalid UTF-8 display text");
  std::wstring result(static_cast<std::size_t>(n),L'\0');
  if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),static_cast<int>(text.size()),
      result.data(),n)!=n)throw std::runtime_error("UTF-8 conversion failed");
  return result;
}
std::string utf8(HWND control,std::size_t limit) {
  const auto n=GetWindowTextLengthW(control);
  if(n<0 || static_cast<std::size_t>(n)>limit)throw std::runtime_error("Editor character limit");
  std::wstring text(static_cast<std::size_t>(n)+1,L'\0');
  const auto actual=GetWindowTextW(control,text.data(),static_cast<int>(text.size()));
  if(actual!=n)throw std::runtime_error("Editor read failed");
  if(!n)return {};
  const auto bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),n,nullptr,0,nullptr,nullptr);
  if(bytes<=0 || static_cast<std::size_t>(bytes)>limit)throw std::runtime_error("Editor UTF-8 byte limit");
  std::string result(static_cast<std::size_t>(bytes),'\0');
  if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),n,result.data(),bytes,nullptr,nullptr)!=bytes)
    throw std::runtime_error("Editor encoding failed");
  return result;
}
struct App {
  HWND window=nullptr,heading=nullptr,summary=nullptr,status=nullptr,files=nullptr,name=nullptr,text=nullptr;
  std::array<HWND,11> buttons{};
  std::unique_ptr<VolumeController> controller;
  NOTIFYICONDATAW tray{};
  detail::TrayRegistration tray_registration;
  bool quitting=false;
  UINT taskbar_created=0;
  detail::VolumeAppFileList file_list;
  HWND control(const wchar_t* kind,const wchar_t* label,DWORD style,int id) {
    auto h=CreateWindowExW(0,kind,label,WS_CHILD|WS_VISIBLE|style,0,0,1,1,window,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    if(!h)throw std::runtime_error("Native control creation failed");
    SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
    return h;
  }
  void add_tray() {
    tray={};tray.cbSize=sizeof(tray);tray.hWnd=window;tray.uID=1;
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.uCallbackMessage=tray_message;
    tray.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    wcscpy_s(tray.szTip,L"FlitzFS experimental volume manager");
    const auto ready=tray_registration.establish(
        [&]{return Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;},
        [&]{tray.uVersion=NOTIFYICON_VERSION_4;return Shell_NotifyIconW(NIM_SETVERSION,&tray)!=FALSE;},
        [&]{return Shell_NotifyIconW(NIM_DELETE,&tray)!=FALSE;});
    if(!ready)ShowWindow(window,SW_SHOW);
  }
  void remove_tray() noexcept {
    tray_registration.remove([&]{return Shell_NotifyIconW(NIM_DELETE,&tray)!=FALSE;});
  }
  ~App(){remove_tray();}
  void initialize(HWND h) {
    window=h;
#ifdef FLITZFS_BUILD_EXPLORER_APP
    const auto credits=detail::make_winfsp_credits_menu();
    if(!SetMenu(window,credits)) {
      DestroyMenu(credits);
      throw std::runtime_error("WinFsp credits menu attachment failed");
    }
#endif
    heading=control(L"STATIC",L"FlitzFS  /  Volume manager",SS_LEFT,120);
    summary=control(L"STATIC",L"Experimental  |  CPU engine  |  Not mounted",SS_LEFT,121);
    buttons[0]=control(L"BUTTON",L"Create memory volume",WS_TABSTOP,create_id);
    buttons[1]=control(L"BUTTON",L"Save new file",WS_TABSTOP,save_id);
    buttons[2]=control(L"BUTTON",L"Read selected",WS_TABSTOP,read_id);
    buttons[3]=control(L"BUTTON",L"Optimize",WS_TABSTOP,optimize_id);
    buttons[4]=control(L"BUTTON",L"Discard temporary volume",WS_TABSTOP,discard_id);
    buttons[5]=control(L"BUTTON",L"Exit",WS_TABSTOP,exit_id);
    std::unique_ptr<VolumeAttachment> attachment;
    VolumeController::FileAttachmentFactory file_factory;
#ifdef FLITZFS_BUILD_EXPLORER_APP
    buttons[6]=control(L"BUTTON",L"Attach memory volume",WS_TABSTOP,attach_id);
    buttons[7]=control(L"BUTTON",L"Detach and retain",WS_TABSTOP,detach_id);
    buttons[8]=control(L"BUTTON",L"Open in Explorer",WS_TABSTOP,explorer_id);
    attachment=make_volume_app_attachment();
#endif
#ifdef FLITZFS_EXPLORER_FILE_BACKING
    buttons[9]=control(L"BUTTON",L"New volume file...",WS_TABSTOP,new_volume_file_id);
    buttons[10]=control(L"BUTTON",L"Open volume file...",WS_TABSTOP,open_volume_file_id);
    file_factory=[](const auto& request){return make_volume_app_file_attachment(request);};
#endif
    files=control(L"LISTBOX",L"Volume files",WS_TABSTOP|WS_BORDER|LBS_NOTIFY|WS_VSCROLL,files_id);
    name=control(L"EDIT",L"note.txt",WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL,name_id);
    text=control(L"EDIT",L"",WS_TABSTOP|WS_BORDER|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL,text_id);
    SendMessageW(name,EM_SETLIMITTEXT,127,0);
    SendMessageW(text,EM_SETLIMITTEXT,VolumeModel::text_limit,0);
    status=control(L"STATIC",L"No volume. Create a memory volume to begin.",SS_LEFT,status_id);
    taskbar_created=RegisterWindowMessageW(L"TaskbarCreated");
    if(!taskbar_created)throw std::runtime_error("Tray restart notification unavailable");
    add_tray();
    controller=std::make_unique<VolumeController>(window,std::move(attachment),std::move(file_factory));
    layout();
    refresh();
  }
  void layout() noexcept {
    RECT r{};GetClientRect(window,&r);
    const int dpi=static_cast<int>(GetDpiForWindow(window));
    auto d=[dpi](int n){return MulDiv(n,dpi?dpi:96,96);};
    const int w=r.right,h=r.bottom,p=d(16),gap=d(8),row=d(32);
    const int usable=(std::max)(1,w-2*p),left=(std::min)(d(260),usable/3);
    const int backing_line=buttons[9]?d(20):0;
    MoveWindow(heading,p,p,usable,d(28),TRUE);
    MoveWindow(summary,p,p+d(30),usable,d(44)+backing_line,TRUE);
    const int button_width=(std::max)(1,(usable-2*gap)/3);
    for(int i=0;i<static_cast<int>(buttons.size());++i)if(const auto button=buttons[static_cast<std::size_t>(i)])
      MoveWindow(button,p+(i%3)*(button_width+gap),d(94)+backing_line+(i/3)*(row+gap),button_width,row,TRUE);
    const int top=d(buttons[9]?264:(buttons[6]?224:184))+backing_line,body=(std::max)(d(60),h-top-d(88));
    MoveWindow(files,p,top,left,body,TRUE);
    MoveWindow(name,p+left+gap,top,(std::max)(1,usable-left-gap),row,TRUE);
    MoveWindow(text,p+left+gap,top+row+gap,(std::max)(1,usable-left-gap),
        (std::max)(1,body-row-gap),TRUE);
    MoveWindow(status,p,h-d(78),usable,d(64),TRUE);
  }
  void refresh() {
    if(!controller)return;
    auto v=controller->view();
    const auto state=v.attachment.state;
    const bool idle=v.idle();
    const bool can_edit=idle&&v.volume.ready&&!v.volume.fenced;
    EnableWindow(buttons[0],idle&&!v.has_volume());
    EnableWindow(buttons[1],can_edit);
    EnableWindow(buttons[3],can_edit);
    EnableWindow(buttons[4],idle&&(v.volume.ready || state==VolumeAttachmentState::detached));
    SetWindowTextW(buttons[4],v.attachment.persistent?L"Close volume file":L"Discard temporary volume");
    EnableWindow(buttons[5],v.can_exit_without_discard()&&(idle||v.stopped));
    if(buttons[6]) {
      EnableWindow(buttons[6],idle&&!v.volume.ready &&
          (state==VolumeAttachmentState::empty || state==VolumeAttachmentState::detached));
      EnableWindow(buttons[7],idle&&v.attachment.can_request_detach());
      SetWindowTextW(buttons[7],v.attachment.mount_path_check_available?L"Check detach":L"Detach and retain");
      EnableWindow(buttons[8],idle&&state==VolumeAttachmentState::attached);
      const auto attach_label=state==VolumeAttachmentState::detached?
          (v.attachment.persistent?L"Reattach volume file":L"Reattach memory volume"):L"Attach memory volume";
      SetWindowTextW(buttons[6],attach_label);
      if(buttons[9]) {
        EnableWindow(buttons[9],v.can_select_file());
        EnableWindow(buttons[10],v.can_select_file());
      }
      for(const auto editor:{files,name,text})ShowWindow(editor,v.attachment.retained()?SW_HIDE:SW_SHOW);
    }
    if(!file_list.current(v.content_generation)) {
      EnableWindow(buttons[2],FALSE);
      const auto inserted=file_list.replace(v.content_generation,std::move(v.volume.files),
          [&]{SendMessageW(files,LB_RESETCONTENT,0,0);},[&](const NativeFileInfo& file){
            const auto label=wide(file.path)+L"  ["+std::to_wstring(file.logical_bytes)+L" B]";
            return SendMessageW(files,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(label.c_str()));
          });
      if(inserted && v.text)SetWindowTextW(text,wide(*v.text).c_str());
    }
    const bool files_ready=file_list.current(v.content_generation);
    EnableWindow(buttons[2],can_edit&&files_ready);
    std::wstring summary_text=L"Experimental memory workspace";
    if(state==VolumeAttachmentState::attached) {
      summary_text=v.attachment.persistent?L"Attached volume file\r\n":L"Attached temporary volume\r\n";
      summary_text+=v.attachment.location;
      if(!v.attachment.backing_path.empty())summary_text+=L"\r\nBacking file: "+v.attachment.backing_path;
    } else if(v.attachment.retained()) {
      summary_text=v.attachment.persistent?L"Persistent volume file retained":L"Temporary volume retained in memory";
      if(!v.attachment.backing_path.empty())summary_text+=L"\r\n"+v.attachment.backing_path;
    }
    if(v.volume.ready)summary_text+=v.volume.optimization.phase==NativeOptimizationPhase::ready?
        L" | Optimization state: ready":L" | Optimization state: unavailable";
    if(v.volume.ready)summary_text+=v.maintenance_disabled?L" | Background optimization unavailable":
        v.volume.maintenance_pending?L" | Background optimization pending":L" | Background optimization idle";
    if(v.volume.ready)summary_text+=L"\r\nFile bytes: "+std::to_wstring(v.volume.logical_bytes)+
        L" | Image/head/advice bytes: "+std::to_wstring(v.volume.physical_bytes)+
        L" | Locked RAM: "+std::to_wstring(v.volume.resident)+L"/"+std::to_wstring(v.volume.capacity);
    SetWindowTextW(summary,summary_text.c_str());
    auto message=wide(v.message)+(v.busy?L"\r\nWorking...":L"");
    if(!files_ready)message+=L"\r\nThe file list could not be displayed.";
    if(v.attachment.integrity_warning)message=L"Integrity warning. Some volume data could not be verified.\r\n"+message;
    SetWindowTextW(status,message.c_str());
    if(v.stopped && quitting) {remove_tray();DestroyWindow(window);}
  }
  void command(int id) {
    if(!controller)return;
#ifdef FLITZFS_BUILD_EXPLORER_APP
    if(id==detail::kWinFspRepositoryCommand) {
      if(reinterpret_cast<INT_PTR>(ShellExecuteW(window,L"open",detail::kWinFspRepository,nullptr,nullptr,SW_SHOWNORMAL))<=32)
        SetWindowTextW(status,L"The WinFsp repository could not be opened.");
      return;
    }
#endif
    if(id==show_id){ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);return;}
    if(id==explorer_id) {
      const auto v=controller->view();
      if(!v.idle() || v.attachment.state!=VolumeAttachmentState::attached)return;
      wchar_t directory[MAX_PATH]{};
      const auto length=GetWindowsDirectoryW(directory,static_cast<UINT>(std::size(directory)));
      if(!length || length>=std::size(directory))throw std::runtime_error("Windows directory unavailable");
      const auto explorer=std::filesystem::path(directory)/L"explorer.exe";
      const auto argument=L"\""+v.attachment.location+L"\"";
      if(reinterpret_cast<INT_PTR>(ShellExecuteW(window,L"open",explorer.c_str(),argument.c_str(),nullptr,SW_SHOWNORMAL))<=32)
        SetWindowTextW(status,L"Explorer could not open the attachment.");
      return;
    }
    if(id==exit_id) {
      const auto v=controller->view();
      if(!v.can_exit_without_discard())return;
      if(v.stopped){quitting=true;remove_tray();DestroyWindow(window);return;}
      if(controller->stop(false)){quitting=true;refresh();}
      return;
    }
    VolumeCommand cmd{VolumeCommandKind::create,{},{}};
    switch(id) {
      case create_id:break;
      case save_id:cmd={VolumeCommandKind::create_text,utf8(name,127),utf8(text,VolumeModel::text_limit)};break;
      case read_id:{
        const auto selected=SendMessageW(files,LB_GETCURSEL,0,0);
        const auto* path=file_list.path_at(static_cast<std::size_t>(selected));
        if(!path)return;
        cmd={VolumeCommandKind::read_text,*path,{}};
        SetWindowTextW(name,wide(cmd.name).c_str());break;
      }
      case optimize_id:cmd.kind=VolumeCommandKind::optimize;break;
      case discard_id:cmd.kind=VolumeCommandKind::discard;break;
      case attach_id:cmd.kind=VolumeCommandKind::attach;break;
#ifdef FLITZFS_EXPLORER_FILE_BACKING
      case new_volume_file_id:
      case open_volume_file_id:
        if(!controller->view().can_select_file())return;
        cmd.file=pick_volume_file(window,id==new_volume_file_id?VolumeFileAction::create_new:VolumeFileAction::open_existing);
        if(!cmd.file)return;
        cmd.kind=VolumeCommandKind::attach_file;break;
#endif
      case detach_id:cmd.kind=VolumeCommandKind::detach;break;
      default:return;
    }
    if(controller->submit(std::move(cmd)))refresh();
  }
  void tray_event(LPARAM value) {
    const auto event=LOWORD(value);
    if(event==NIN_SELECT || event==NIN_KEYSELECT || event==WM_LBUTTONUP)command(show_id);
    if(event==WM_CONTEXTMENU) {
      HMENU menu=CreatePopupMenu();if(!menu)return;
      AppendMenuW(menu,MF_STRING,show_id,L"Show FlitzFS");
      const auto v=controller->view();
      if(buttons[6]) {
        const auto attach_label=v.attachment.state==VolumeAttachmentState::detached?
            (v.attachment.persistent?L"Reattach volume file":L"Reattach memory volume"):L"Attach memory volume";
        AppendMenuW(menu,MF_STRING|(IsWindowEnabled(buttons[6])?0:MF_GRAYED),attach_id,attach_label);
        if(buttons[9]) {
          const auto flags=MF_STRING|(v.can_select_file()?0:MF_GRAYED);
          AppendMenuW(menu,flags,new_volume_file_id,L"New volume file...");
          AppendMenuW(menu,flags,open_volume_file_id,L"Open volume file...");
        }
        AppendMenuW(menu,MF_STRING|(IsWindowEnabled(buttons[8])?0:MF_GRAYED),explorer_id,L"Open in Explorer");
        AppendMenuW(menu,MF_STRING|(IsWindowEnabled(buttons[7])?0:MF_GRAYED),detach_id,
            v.attachment.mount_path_check_available?L"Check detach":L"Detach and retain");
      }
      AppendMenuW(menu,MF_STRING|((v.can_exit_without_discard()&&(v.idle()||v.stopped))?0:MF_GRAYED),exit_id,L"Exit");
      POINT p{};GetCursorPos(&p);SetForegroundWindow(window);
      const auto selected=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,window,nullptr);
      PostMessageW(window,WM_NULL,0,0);
      DestroyMenu(menu);
      if(selected)command(static_cast<int>(selected));
    }
  }
};
LRESULT CALLBACK procedure(HWND window,UINT message,WPARAM w,LPARAM l) {
  auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));
  if(message==WM_NCCREATE) {
    app=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
    SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(app));
  }
  if(!app)return DefWindowProcW(window,message,w,l);
  try {
    if(app->taskbar_created && message==app->taskbar_created) {
      app->tray_registration.shell_restarted();
      if(!app->quitting)app->add_tray();
      return 0;
    }
    switch(message) {
      case WM_CREATE:app->initialize(window);return 0;
      case WM_SIZE:app->layout();return 0;
      case WM_GETMINMAXINFO:{
        auto* limits=reinterpret_cast<MINMAXINFO*>(l);
        const auto dpi=GetDpiForWindow(window);
        limits->ptMinTrackSize={MulDiv(760,dpi?dpi:96,96),MulDiv(560,dpi?dpi:96,96)};
        return 0;
      }
      case WM_DPICHANGED:{
        const auto* r=reinterpret_cast<RECT*>(l);
        SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        app->layout();return 0;
      }
      case WM_COMMAND:app->command(LOWORD(w));return 0;
      case VolumeController::completion_message:
        if(app->controller)app->controller->acknowledge_notification();app->refresh();return 0;
      case tray_message:
        if(app->controller && app->tray_registration.usable())app->tray_event(l);
        return 0;
      case WM_CLOSE:
        if(app->controller && !app->controller->view().can_exit_without_discard()) {
          if(app->tray_registration.usable())ShowWindow(window,SW_HIDE);
          else SetWindowTextW(app->status,app->controller->view().attachment.persistent?
              L"Detach the volume file before exit.":L"A temporary volume is active. Discard it explicitly before exit.");
        } else app->command(exit_id);
        return 0;
      case WM_QUERYENDSESSION:
        if(!app->controller)return TRUE;
        {const auto v=app->controller->view();return v.can_exit_without_discard()&&!v.busy;}
      case WM_DESTROY:PostQuitMessage(0);return 0;
      case WM_NCDESTROY:SetWindowLongPtrW(window,GWLP_USERDATA,0);break;
    }
  } catch(...) {
    if(message==WM_CREATE)return -1;
    if(app->status)SetWindowTextW(app->status,L"Operation could not complete. The volume remains owned.");
    return 0;
  }
  return DefWindowProcW(window,message,w,l);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR command_line,int) {
#if defined(FLITZFS_H10_C4C_DURABLE_APP)
  // Distinct engineering-only durable maintained app image. No ordinary
  // GUI, tray, legacy provider, default attach, or owner file activation.
  (void)instance;
  if(!command_line||!*command_line)return 2;
  int count=0;
  std::unique_ptr<wchar_t*,decltype(&LocalFree)> arguments(
      CommandLineToArgvW(GetCommandLineW(),&count),&LocalFree);
  if(!arguments||count<2||!arguments.get()[1]||
     !flitzfs::detail::h10_c4c_app_role(arguments.get()[1]))return 2;
  return flitzfs::detail::h10_c4c_app_dispatch(count,arguments.get());
#elif defined(FLITZFS_H10_C2_APP_PROBE)
  // Engineering-only app image. No normal GUI, tray or legacy activation.
  // Exactly the private hosted roles may enter the held C1 protocol.
  (void)instance;
  if(!command_line||!*command_line)return 2;
  int count=0;
  std::unique_ptr<wchar_t*,decltype(&LocalFree)> arguments(
      CommandLineToArgvW(GetCommandLineW(),&count),&LocalFree);
  if(!arguments||count<2||!arguments.get()[1]||
     !flitzfs::detail::h10_c2_app_role(arguments.get()[1]))return 2;
  return flitzfs::detail::h10_c2_app_dispatch(count,arguments.get());
#else
  if(command_line && std::wstring_view(command_line)==L"--check-installation") {
#ifdef FLITZFS_BUILD_EXPLORER_APP
    try { (void)load_volume_app_winfsp(); }
    catch(...) { return 5; }
#endif
    return 0;
  }
#ifdef FLITZFS_BUILD_EXPLORER_APP
  if(command_line && std::wstring_view(command_line)==L"--check-mount-support") {
    try { (void)load_volume_app_mount_winfsp(); }
    catch(...) { return 8; }
    return 0;
  }
#endif
#ifdef FLITZFS_EXPLORER_FILE_BACKING
  std::optional<VolumeFileRequest> startup_file;
  if(command_line && *command_line) {
    try {startup_file=startup_volume_file();}
    catch (...) {return 2;}
  }
#else
  if(command_line && *command_line)return 2;
#endif
  App app;WNDCLASSW type{};type.lpfnWndProc=procedure;type.hInstance=instance;
  type.lpszClassName=L"FlitzFS.VolumeApp.Experimental";type.hCursor=LoadCursorW(nullptr,IDC_ARROW);
  type.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);
  if(!RegisterClassW(&type))return 3;
  const auto window=CreateWindowExW(0,type.lpszClassName,L"FlitzFS — Experimental volume manager",
      WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1000,680,nullptr,nullptr,instance,&app);
  if(!window)return 4;
  ShowWindow(window,SW_SHOW);UpdateWindow(window);
#ifdef FLITZFS_EXPLORER_FILE_BACKING
  if(startup_file) {
    try {
      if(!app.controller->submit({VolumeCommandKind::attach_file,{},{},std::move(startup_file)}))
        throw std::runtime_error("Cannot queue the volume-file action");
      app.refresh();
    } catch (...) {
      SetWindowTextW(app.status,L"Could not submit the volume file action.");
    }
  }
#endif
  MSG message{};int result=0;
  while((result=GetMessageW(&message,nullptr,0,0))>0) {
    if(!IsDialogMessageW(window,&message)){TranslateMessage(&message);DispatchMessageW(&message);}
  }
  // Controller destructor joins its already-retired worker; all tray/UI objects
  // are process-local and no service, scheduled task or registry state is used.
  return result<0?5:(app.tray_registration.registered()?6:(MemoryVolumeDomain::cleanup_healthy()?0:7));
#endif
}
