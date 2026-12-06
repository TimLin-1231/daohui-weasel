#pragma once

#include <DaoHuiBrand.h>
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <limits>
#include <string>

namespace daohui {

constexpr int64_t kHintDisabledForever =
    (std::numeric_limits<int64_t>::max)();
constexpr wchar_t kHintRegValueW[] = L"HintShowAfter";

inline int64_t ReadHintShowAfter() {
  HKEY hKey = NULL;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, DAOHUI_REG_KEY_W, 0, KEY_READ, &hKey) !=
      ERROR_SUCCESS) {
    return 0;
  }
  ULONGLONG val = 0;
  DWORD type = 0;
  DWORD size = sizeof(val);
  LONG rc = RegQueryValueExW(hKey, kHintRegValueW, NULL, &type,
                             reinterpret_cast<LPBYTE>(&val), &size);
  RegCloseKey(hKey);
  if (rc == ERROR_SUCCESS && type == REG_QWORD && size == sizeof(val)) {
    return static_cast<int64_t>(val);
  }
  return 0;
}

inline void WriteHintShowAfter(int64_t value) {
  HKEY hKey = NULL;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, DAOHUI_REG_KEY_W, 0, NULL, 0,
                      KEY_WRITE, NULL, &hKey, NULL) != ERROR_SUCCESS) {
    return;
  }
  ULONGLONG val = static_cast<ULONGLONG>(value < 0 ? 0 : value);
  RegSetValueExW(hKey, kHintRegValueW, 0, REG_QWORD,
                 reinterpret_cast<const BYTE*>(&val), sizeof(val));
  RegCloseKey(hKey);
}

inline int64_t ComputeHintShowAfter(UINT cmd) {
  std::time_t now = std::time(nullptr);
  switch (cmd) {
    case ID_DAOHUI_HINT_SHOW:
      return 0;
    case ID_DAOHUI_HINT_1H:
      return static_cast<int64_t>(now) + 3600;
    case ID_DAOHUI_HINT_TODAY: {
      std::tm local_tm = {};
      if (localtime_s(&local_tm, &now) == 0) {
        local_tm.tm_mday += 1;
        local_tm.tm_hour = 0;
        local_tm.tm_min = 0;
        local_tm.tm_sec = 0;
        local_tm.tm_isdst = -1;
        std::time_t tomorrow = std::mktime(&local_tm);
        if (tomorrow > now)
          return static_cast<int64_t>(tomorrow);
      }
      return static_cast<int64_t>(now) + 86400;
    }
    case ID_DAOHUI_HINT_3D:
      return static_cast<int64_t>(now) + 3 * 86400;
    case ID_DAOHUI_HINT_7D:
      return static_cast<int64_t>(now) + 7 * 86400;
    case ID_DAOHUI_HINT_OFF:
      return kHintDisabledForever;
    default:
      return ReadHintShowAfter();
  }
}

inline bool IsHintVisibleAt(int64_t show_after, std::time_t now) {
  if (show_after <= 0)
    return true;
  if (show_after >= kHintDisabledForever)
    return false;
  return static_cast<int64_t>(now) >= show_after;
}

inline std::wstring FormatHintStatus(int64_t show_after) {
  std::time_t now = std::time(nullptr);
  if (IsHintVisibleAt(show_after, now)) {
    return L"目前：顯示中";
  }
  if (show_after >= kHintDisabledForever) {
    return L"目前：已永久關閉";
  }
  std::time_t target = static_cast<std::time_t>(show_after);
  std::tm local_tm = {};
  if (localtime_s(&local_tm, &target) == 0) {
    wchar_t buf[64] = {0};
    swprintf_s(buf, L"下次顯示：%02d/%02d %02d:%02d", local_tm.tm_mon + 1,
               local_tm.tm_mday, local_tm.tm_hour, local_tm.tm_min);
    return buf;
  }
  return L"目前：暫時隱藏";
}

}  // namespace daohui
