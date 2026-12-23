// DaoHui: what the text service's crash filter does with a crash of the
// application it is loaded into (WeaselTSF/dllmain.cpp).
//
// Stock's filter took every unhandled exception of the process: it wrote a
// dump named after the DLL and ended the process there. A crash in the
// application's own code looked like the input method's, and the
// application's crash handler never ran.
//
// This program loads the built DLL as an application does (nothing is
// registered or started) in a child process per case, with TEMP in a folder
// of its own, and crashes there. Usage: TestCrashFilter <daohuix64.dll>
// Build and run: test\TestCrashFilter\run.bat. Exit code 0: all passed.

#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>

namespace {

const UINT kApplicationsFilterRan = 77;

LONG WINAPI ApplicationsFilter(EXCEPTION_POINTERS*) {
  ::TerminateProcess(::GetCurrentProcess(), kApplicationsFilterRan);
  return EXCEPTION_CONTINUE_SEARCH;
}

void CrashHere() {
  ::RaiseException(0xE0001234, EXCEPTION_NONCONTINUABLE, 0, NULL);
}

// An address in the DLL's code that is a breakpoint instruction (the padding
// between functions): running it crashes in the DLL.
void* BreakpointIn(HMODULE dll) {
  auto base = reinterpret_cast<BYTE*>(dll);
  auto dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
  auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
  auto section = IMAGE_FIRST_SECTION(nt);
  for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
    if (std::memcmp(section->Name, ".text", 6) != 0)
      continue;
    BYTE* code = base + section->VirtualAddress;
    for (DWORD k = 0; k + 4 < section->Misc.VirtualSize; ++k)
      if (std::memcmp(code + k, "\xCC\xCC\xCC\xCC", 4) == 0)
        return code + k;
  }
  return NULL;
}

// The child: `what` is app (the application crashes), dll (the DLL does) or
// unload (the application crashes after the DLL is unloaded).
int Crash(const wchar_t* dll_path, const std::wstring& what) {
  ::SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  ::SetUnhandledExceptionFilter(ApplicationsFilter);
  HMODULE dll = ::LoadLibraryW(dll_path);
  if (!dll)
    return 3;
  if (what == L"dll") {
    void* at = BreakpointIn(dll);
    if (!at)
      return 4;
    reinterpret_cast<void (*)()>(at)();
  }
  if (what == L"unload") {
    ::FreeLibrary(dll);
    if (::GetModuleHandleW(std::wcsrchr(dll_path, L'\\') + 1))
      return 5;
  }
  CrashHere();
  return 6;
}

int CountDumps(const std::wstring& temp) {
  int n = 0;
  WIN32_FIND_DATAW found;
  HANDLE h =
      ::FindFirstFileW((temp + L"\\rime.daohui\\*.dmp").c_str(), &found);
  if (h != INVALID_HANDLE_VALUE) {
    do {
      ++n;
      ::DeleteFileW((temp + L"\\rime.daohui\\" + found.cFileName).c_str());
    } while (::FindNextFileW(h, &found));
    ::FindClose(h);
  }
  return n;
}

int g_failures = 0;

void Case(const wchar_t* dll,
          const std::wstring& temp,
          const wchar_t* what,
          int dumps,
          const char* name) {
  wchar_t self[MAX_PATH] = {0};
  ::GetModuleFileNameW(NULL, self, MAX_PATH);
  std::wstring line = L"\"" + std::wstring(self) + L"\" --crash \"" + dll +
                      L"\" " + what;
  STARTUPINFOW si = {sizeof(si)};
  PROCESS_INFORMATION pi = {};
  DWORD code = 0;
  CountDumps(temp);
  if (::CreateProcessW(NULL, &line[0], NULL, NULL, FALSE, CREATE_NO_WINDOW,
                       NULL, NULL, &si, &pi)) {
    if (::WaitForSingleObject(pi.hProcess, 30000) != WAIT_OBJECT_0)
      ::TerminateProcess(pi.hProcess, 9);
    ::GetExitCodeProcess(pi.hProcess, &code);
    ::CloseHandle(pi.hProcess);
    ::CloseHandle(pi.hThread);
  }
  const int written = CountDumps(temp);
  const bool ok = code == kApplicationsFilterRan && written == dumps;
  std::printf("  %s  %s (exit code %lx, %d dump)\n", ok ? "ok  " : "FAIL", name,
              code, written);
  if (!ok)
    ++g_failures;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  if (argc == 4 && std::wcscmp(argv[1], L"--crash") == 0)
    return Crash(argv[2], argv[3]);
  if (argc != 2) {
    std::printf("usage: TestCrashFilter <full path of daohuix64.dll>\n");
    return 2;
  }
  wchar_t temp[MAX_PATH] = {0};
  ::GetTempPathW(MAX_PATH, temp);
  const std::wstring home = std::wstring(temp) + L"TestCrashFilter";
  ::CreateDirectoryW(home.c_str(), NULL);
  ::CreateDirectoryW((home + L"\\rime.daohui").c_str(), NULL);
  ::SetEnvironmentVariableW(L"TEMP", home.c_str());
  ::SetEnvironmentVariableW(L"TMP", home.c_str());

  Case(argv[1], home, L"app", 0,
       "the application crashes: its own filter runs, no dump of ours");
  Case(argv[1], home, L"dll", 1,
       "the DLL crashes: a dump, and the application's filter still runs");
  Case(argv[1], home, L"unload", 0,
       "a crash after the DLL is unloaded: the application's filter runs");
  std::printf("%s: %d failed\n", g_failures ? "FAILED" : "PASSED", g_failures);
  return g_failures ? 1 : 0;
}
