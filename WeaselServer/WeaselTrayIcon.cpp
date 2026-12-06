#include "stdafx.h"
#include "WeaselTrayIcon.h"
#include <DaoHuiHintPref.h>
#include <atlstr.h>

// nasty
#include <resource.h>

static UINT mode_icon[] = {IDI_ZH, IDI_ZH, IDI_EN, IDI_RELOAD};
static const WCHAR* mode_label[] = {NULL, /*L"中文"*/ NULL, /*L"西文"*/ NULL,
                                    L"Under maintenance"};

WeaselTrayIcon::WeaselTrayIcon(weasel::UI& ui)
    : m_style(ui.style()),
      m_status(ui.status()),
      m_mode(INITIAL),
      m_schema_zhung_icon(),
      m_schema_ascii_icon(),
      m_disabled(false) {}

void WeaselTrayIcon::CustomizeMenu(HMENU hMenu) {
  if (!hMenu)
    return;
  HMENU hHintMenu = ::CreatePopupMenu();
  if (!hHintMenu)
    return;
  int64_t show_after = daohui::ReadHintShowAfter();
  std::time_t now = std::time(nullptr);
  bool visible = daohui::IsHintVisibleAt(show_after, now);
  bool off_forever = (show_after >= daohui::kHintDisabledForever);
  std::wstring status = daohui::FormatHintStatus(show_after);

  ::AppendMenuW(hHintMenu, MF_STRING | MF_DISABLED | MF_GRAYED, 0,
                status.c_str());
  ::AppendMenuW(hHintMenu, MF_SEPARATOR, 0, NULL);
  ::AppendMenuW(hHintMenu, MF_STRING | (visible ? MF_CHECKED : 0),
                ID_DAOHUI_HINT_SHOW, L"顯示選字提示");
  ::AppendMenuW(hHintMenu, MF_SEPARATOR, 0, NULL);
  ::AppendMenuW(hHintMenu, MF_STRING, ID_DAOHUI_HINT_1H, L"隱藏 1 小時");
  ::AppendMenuW(hHintMenu, MF_STRING, ID_DAOHUI_HINT_TODAY,
                L"今天不顯示（明天再出現）");
  ::AppendMenuW(hHintMenu, MF_STRING, ID_DAOHUI_HINT_3D, L"隱藏 3 天");
  ::AppendMenuW(hHintMenu, MF_STRING, ID_DAOHUI_HINT_7D, L"隱藏 7 天");
  ::AppendMenuW(hHintMenu, MF_STRING | (off_forever ? MF_CHECKED : 0),
                ID_DAOHUI_HINT_OFF, L"永久關閉提示");

  // Insert right before "重新部署" (ID_WEASELTRAY_DEPLOY), or at the end.
  int count = ::GetMenuItemCount(hMenu);
  int insert_pos = count;
  for (int i = 0; i < count; ++i) {
    if (::GetMenuItemID(hMenu, i) == ID_WEASELTRAY_DEPLOY) {
      insert_pos = i;
      break;
    }
  }
  ::InsertMenuW(hMenu, insert_pos, MF_BYPOSITION | MF_POPUP,
                reinterpret_cast<UINT_PTR>(hHintMenu), L"選字快捷鍵提示");
}

BOOL WeaselTrayIcon::Create(HWND hTargetWnd) {
  HMODULE hModule = GetModuleHandle(NULL);
  CIcon icon;
  icon.LoadIconW(IDI_ZH);
  BOOL bRet =
      CSystemTray::Create(hModule, NULL, WM_WEASEL_TRAY_NOTIFY,
                          get_weasel_ime_name().c_str(), icon, IDR_MENU_POPUP);
  if (hTargetWnd) {
    SetTargetWnd(hTargetWnd);
  }
  if (!m_style.display_tray_icon) {
    RemoveIcon();
  } else {
    AddIcon();
  }
  return bRet;
}

void WeaselTrayIcon::CaptureSnapshot() {
  std::lock_guard<std::mutex> guard(m_snapshot_mutex);
  m_snapshot.display_tray_icon = m_style.display_tray_icon;
  m_snapshot.disabled = m_status.disabled;
  m_snapshot.ascii_mode = m_status.ascii_mode;
  m_snapshot.current_zhung_icon = m_style.current_zhung_icon;
  m_snapshot.current_ascii_icon = m_style.current_ascii_icon;
  m_snapshot.valid = true;
}

void WeaselTrayIcon::Refresh() {
  Snapshot snap;
  {
    std::lock_guard<std::mutex> guard(m_snapshot_mutex);
    if (m_snapshot.valid) {
      snap = m_snapshot;
    } else {
      snap.display_tray_icon = m_style.display_tray_icon;
      snap.disabled = m_status.disabled;
      snap.ascii_mode = m_status.ascii_mode;
      snap.current_zhung_icon = m_style.current_zhung_icon;
      snap.current_ascii_icon = m_style.current_ascii_icon;
    }
  }
  if (!snap.display_tray_icon &&
      !snap.disabled)  // display notification when deploying
  {
    if (m_mode != INITIAL) {
      RemoveIcon();
      m_mode = INITIAL;
    }
    m_disabled = false;
    return;
  }
  WeaselTrayMode mode = snap.disabled     ? DISABLED
                        : snap.ascii_mode ? ASCII
                                          : ZHUNG;
  /* change icon, when
          1,mode changed
          2,icon changed
          3,both m_schema_zhung_icon and snap.current_zhung_icon empty(for
     initialize) 4,both m_schema_ascii_icon and snap.current_ascii_icon
     empty(for initialize)
  */
  if (mode != m_mode || m_schema_zhung_icon != snap.current_zhung_icon ||
      (m_schema_zhung_icon.empty() && snap.current_zhung_icon.empty()) ||
      m_schema_ascii_icon != snap.current_ascii_icon ||
      (m_schema_ascii_icon.empty() && snap.current_ascii_icon.empty())) {
    ShowIcon();
    m_mode = mode;
    m_schema_zhung_icon = snap.current_zhung_icon;
    m_schema_ascii_icon = snap.current_ascii_icon;
    if (mode == ASCII) {
      if (m_schema_ascii_icon.empty())
        SetIcon(mode_icon[mode]);
      else
        SetIcon(m_schema_ascii_icon.c_str());
    } else if (mode == ZHUNG) {
      if (m_schema_zhung_icon.empty())
        SetIcon(mode_icon[mode]);
      else
        SetIcon(m_schema_zhung_icon.c_str());
    } else
      SetIcon(mode_icon[mode]);

    if (mode_label[mode] && m_disabled == false) {
      CString info;
      info.LoadStringW(IDS_STR_UNDER_MAINTENANCE);
      ShowBalloon(info, get_weasel_ime_name().c_str());
      m_disabled = true;
    }
    if (m_mode != DISABLED)
      m_disabled = false;
  } else if (!Visible()) {
    ShowIcon();
  }
}
