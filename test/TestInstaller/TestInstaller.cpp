// TestInstaller.cpp - does an update replace the programs, whatever the old
// server is doing? (output\files_in_use.nsh)
//
// Nothing here is DaoHui's: the "server" is this program under another name,
// the installer has only output\files_in_use.nsh in common with the real one,
// and everything happens in msbuild\test\TestInstaller.
//
// Compiled three times: the test, and as FakeDaoHuiServer.exe with VERSION old
// and new. The fake server keeps the rime.dll beside it loaded, as
// DaoHuiServer does. FakeDaoHuiServer.exe <mode>:
//   obeys  ends at /quit          late  ends five seconds after it
//   deaf   does not hear it       refuses  nor does it; its /quit says so (1)
//   /quit  asks the one that runs to end
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#ifdef VERSION

#define STR2(x) #x
#define STR(x) STR2(x)
extern "C" __declspec(dllexport) const char kVersion[] =
    "fake server, version " STR(VERSION);

int wmain(int argc, wchar_t** argv) {
  const std::wstring mode = argc > 1 ? argv[1] : L"";
  const wchar_t* name = L"Local\\TestInstallerQuit";
  if (mode == L"/quit") {
    if (HANDLE refuses =
            OpenEventW(SYNCHRONIZE, FALSE, L"Local\\TestInstallerRefuses")) {
      CloseHandle(refuses);
      Sleep(1000);
      return 1;
    }
    HANDLE quit = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);
    if (quit)
      SetEvent(quit);
    return 0;
  }
  HANDLE quit = CreateEventW(NULL, TRUE, FALSE, name);
  if (!LoadLibraryW(L"rime.dll"))
    return 2;
  HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\TestInstallerReady");
  if (ready)
    SetEvent(ready);
  if (mode == L"deaf" || mode == L"refuses")
    Sleep(120000);
  WaitForSingleObject(quit, 120000);
  if (mode == L"late")
    Sleep(5000);
  return 0;
}

#else

static std::string Read(const std::wstring& path) {
  std::ifstream f(path.c_str(), std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(f), {});
}

static HANDLE Run(std::wstring command, const std::wstring& dir) {
  STARTUPINFOW si = {sizeof(si)};
  PROCESS_INFORMATION pi = {};
  if (!CreateProcessW(NULL, &command[0], NULL, NULL, FALSE, CREATE_NO_WINDOW,
                      NULL, dir.c_str(), &si, &pi))
    return NULL;
  CloseHandle(pi.hThread);
  return pi.hProcess;
}

static int failures = 0;
static void Check(bool ok, const std::string& what) {
  printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
  failures += !ok;
}

// argv: <folder with the files> <installer>
int wmain(int argc, wchar_t** argv) {
  if (argc < 3)
    return 2;
  const std::wstring root = argv[1], installer = argv[2];
  const std::string new_exe = Read(root + L"\\new\\FakeDaoHuiServer.exe"),
                    new_dll = Read(root + L"\\new\\rime.dll");
  if (new_exe.empty() || new_dll.empty())
    return 2;
  // "loaded": another program than the server has the engine loaded;
  // "locked": something keeps it open so that it cannot even be renamed.
  for (const char* mode :
       {"none", "obeys", "late", "deaf", "refuses", "loaded", "locked"}) {
    const std::wstring wmode(mode, mode + strlen(mode)),
        box = root + L"\\box-" + wmode, exe = box + L"\\FakeDaoHuiServer.exe",
        dll = box + L"\\rime.dll";
    CreateDirectoryW(box.c_str(), NULL);
    CopyFileW((root + L"\\old\\FakeDaoHuiServer.exe").c_str(), exe.c_str(), FALSE);
    CopyFileW((root + L"\\old\\rime.dll").c_str(), dll.c_str(), FALSE);
    DeleteFileW((box + L"\\not-replaced.txt").c_str());
    HANDLE quit = CreateEventW(NULL, TRUE, FALSE, L"Local\\TestInstallerQuit"),
           ready = CreateEventW(NULL, TRUE, FALSE, L"Local\\TestInstallerReady");
    HANDLE server = NULL, lock = INVALID_HANDLE_VALUE, refuses = NULL;
    const std::string m = mode;
    if (m == "refuses")
      refuses =
          CreateEventW(NULL, TRUE, FALSE, L"Local\\TestInstallerRefuses");
    if (m == "loaded") {  // (the same program under a name nobody asks to quit)
      const std::wstring other = box + L"\\Other.exe";
      CopyFileW(exe.c_str(), other.c_str(), FALSE);
      server = Run(L"\"" + other + L"\" deaf", box);
    } else if (m == "locked") {
      lock = CreateFileW(dll.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
                         OPEN_EXISTING, 0, NULL);
    } else if (m != "none") {
      server = Run(L"\"" + exe + L"\" " + wmode, box);
    }
    if (server && WaitForSingleObject(ready, 20000) != WAIT_OBJECT_0) {
      printf("the fake server did not start\n");
      return 2;
    }
    const ULONGLONG start = GetTickCount64();
    HANDLE run = Run(L"\"" + installer + L"\" /S /D=" + box, root);
    DWORD code = 99;
    if (run && WaitForSingleObject(run, 90000) == WAIT_OBJECT_0)
      GetExitCodeProcess(run, &code);
    const int seconds = static_cast<int>((GetTickCount64() - start) / 1000);
    const std::string left = Read(box + L"\\not-replaced.txt");
    printf("%s (%d s, exit code %lu%s%s)\n", mode, seconds, code,
           left.empty() ? "" : ", not replaced:", left.c_str());
    Check(Read(exe) == new_exe, "the new server is in place");
    if (m == "locked") {
      Check(Read(dll) != new_dll && left == " rime.dll" && code == 3,
            "an engine that cannot be replaced is named, exit code 3");
    } else {
      Check(Read(dll) == new_dll, "the new engine is in place");
      Check(code == 0 && left.empty(), "...and the installer says so");
    }
    if (server) {
      if (m == "loaded")
        TerminateProcess(server, 0);
      else
        Check(WaitForSingleObject(server, 0) == WAIT_OBJECT_0,
              "the old server has ended");
      TerminateProcess(server, 0);
      WaitForSingleObject(server, 5000);
      CloseHandle(server);
    }
    if (refuses) {
      Check(seconds < 6, "it is not asked again and again");
      CloseHandle(refuses);
    }
    if (lock != INVALID_HANDLE_VALUE)
      CloseHandle(lock);
    if (run)
      CloseHandle(run);
    CloseHandle(quit);
    CloseHandle(ready);
  }
  printf("%s\n", failures ? "FAILED" : "PASSED");
  return failures ? 1 : 0;
}

#endif
