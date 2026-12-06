#pragma once

#include <windows.h>
#include <stdexcept>

namespace flitzfs::detail {

inline constexpr auto kWinFspCopyright=L"WinFsp - Windows File System Proxy, Copyright (C) Bill Zissimopoulos";
inline constexpr auto kWinFspRepository=L"https://github.com/winfsp/winfsp";
inline constexpr int kWinFspRepositoryCommand=117;

// Return an owned menu bar. SetMenu transfers the successful attachment to
// the window; the caller destroys it if attachment fails.
inline HMENU make_winfsp_credits_menu() {
  struct Menu {
    HMENU handle;
    ~Menu(){if(handle)DestroyMenu(handle);}
    HMENU release() noexcept {const auto result=handle;handle=nullptr;return result;}
  } bar{CreateMenu()},credits{CreatePopupMenu()};
  if(!bar.handle || !credits.handle ||
      !AppendMenuW(credits.handle,MF_STRING|MF_GRAYED,0,kWinFspCopyright) ||
      !AppendMenuW(credits.handle,MF_STRING,kWinFspRepositoryCommand,kWinFspRepository) ||
      !AppendMenuW(bar.handle,MF_POPUP,reinterpret_cast<UINT_PTR>(credits.handle),L"&Credits"))
    throw std::runtime_error("WinFsp credits menu creation failed");
  (void)credits.release(); // The menu bar now owns the submenu.
  return bar.release();
}

} // namespace flitzfs::detail
