#pragma once
#include <WeaselUI.h>
#include <WeaselIPC.h>
#include <mutex>
#include "SystemTraySDK.h"

#define WM_WEASEL_TRAY_NOTIFY (WEASEL_IPC_LAST_COMMAND + 100)

class WeaselTrayIcon : public CSystemTray {
 public:
  enum WeaselTrayMode {
    INITIAL,
    ZHUNG,
    ASCII,
    DISABLED,
  };

  WeaselTrayIcon(weasel::UI& ui);

  BOOL Create(HWND hTargetWnd);
  void CaptureSnapshot();
  void Refresh();

 protected:
  virtual void CustomizeMenu(HMENU hMenu);

  struct Snapshot {
    bool valid = false;
    bool display_tray_icon = true;
    bool disabled = false;
    bool ascii_mode = false;
    std::wstring current_zhung_icon;
    std::wstring current_ascii_icon;
  };

  weasel::UIStyle& m_style;
  weasel::Status& m_status;
  std::mutex m_snapshot_mutex;
  Snapshot m_snapshot;
  WeaselTrayMode m_mode;
  std::wstring m_schema_zhung_icon;
  std::wstring m_schema_ascii_icon;
  bool m_disabled;
};
