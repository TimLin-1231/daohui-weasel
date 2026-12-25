// ServerControl.h
// DaoHui: make the running server quit, and know whether it has.
//
// "DaoHuiServer.exe /quit" made one try, gave up after a second when the
// computer was busy, and said nothing: the installer went on and could not
// replace the programs of a server that was still there. A server that starts
// in the place of another waited half a second for that one to end, and then
// ended itself: after the same update no server was left (2026-12-23).
#pragma once

#include <WeaselIPC.h>
#include <string>

namespace weasel {

// A server keeps this mutex until its process ends (ServerImpl::Start).
inline bool ServerRuns(const std::wstring& mutex) {
  HANDLE h = ::OpenMutexW(SYNCHRONIZE, FALSE, mutex.c_str());
  const DWORD error = ::GetLastError();
  if (h)
    ::CloseHandle(h);
  return h != NULL || error == ERROR_ACCESS_DENIED;
}

// Try for `ms` to ask the running server to quit. True when it was asked, or
// none runs. (Only asked: it still has its databases to close.)
template <class ClientT>
bool AskServerToQuit(const std::wstring& mutex, DWORD ms) {
  const ULONGLONG deadline = ::GetTickCount64() + ms;
  while (ServerRuns(mutex)) {
    ClientT client;  // (a new one each time: after a timeout a client rests)
    if (client.Connect(ServerLauncher())) {
      client.ShutdownServer();
      if (!client.TimedOut())
        return true;
    }
    if (::GetTickCount64() >= deadline)
      return false;
    ::Sleep(100);
  }
  return true;
}

inline bool WaitForServerToEnd(const std::wstring& mutex, DWORD ms) {
  const ULONGLONG deadline = ::GetTickCount64() + ms;
  while (ServerRuns(mutex)) {
    if (::GetTickCount64() >= deadline)
      return false;
    ::Sleep(50);
  }
  return true;
}

}  // namespace weasel
