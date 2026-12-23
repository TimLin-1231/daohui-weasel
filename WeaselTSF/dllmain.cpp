// dllmain.cpp : Defines the entry point for the DLL application.
#include "stdafx.h"
#include "Globals.h"
#include <stdio.h>
#include <Windows.h>
#include <DbgHelp.h>
#include <tchar.h>
#include <time.h>
#pragma comment(lib, "DbgHelp.lib")

// DaoHui: this DLL is loaded into every application, and the filter is the
// whole process's. Stock wrote a dump named after this DLL for a crash
// anywhere in the application (2026-12-22: chrome.dll, tcl86t.dll) and ended
// the process there, so neither the application's own crash handler nor
// Windows Error Reporting ever saw it. Now only a crash with this DLL on
// its stack is written, and every crash goes on to the filter that was
// there before.
static LPTOP_LEVEL_EXCEPTION_FILTER g_previousFilter = NULL;

// (Read from the DLL's own header: asking the loader takes its lock, which the
// crashed thread, or one waiting for it, may hold.)
static bool _InThisModule(const void* address) {
  const BYTE* base = reinterpret_cast<const BYTE*>(g_hInst);
  const IMAGE_DOS_HEADER* dos =
      reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
  const IMAGE_NT_HEADERS* nt =
      reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
  const BYTE* at = static_cast<const BYTE*>(address);
  return at >= base && at < base + nt->OptionalHeader.SizeOfImage;
}

// Called from the filter, which runs on top of the crashed stack.
static bool _IsOwnCrash(const EXCEPTION_POINTERS* info) {
  if (_InThisModule(info->ExceptionRecord->ExceptionAddress))
    return true;
  void* frames[62];
  const USHORT n = CaptureStackBackTrace(0, _countof(frames), frames, NULL);
  USHORT i = 0;
  while (i < n && _InThisModule(frames[i]))
    ++i;  // the filter itself
  for (; i < n; ++i)
    if (_InThisModule(frames[i]))
      return true;
  return false;
}

static void _WriteDump(EXCEPTION_POINTERS* pExceptionPointers) {
  TCHAR szFileName[MAX_PATH];
  TCHAR szAppName[MAX_PATH];
  TCHAR szDllName[MAX_PATH];
  DWORD dwProcessId = GetCurrentProcessId();
  SYSTEMTIME st;
  TCHAR szDateTime[20];  // 用于存储日期时间字符串
  // 获取当前系统时间
  GetLocalTime(&st);
  // 格式化日期时间字符串
  _stprintf_s(szDateTime, 20, _T("%04d%02d%02d-%02d%02d%02d"), st.wYear,
              st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
  // 获取应用程序名称
  GetModuleFileName(NULL, szAppName, MAX_PATH);
  // 从完整路径中提取应用程序名称
  TCHAR* pszBaseName = _tcsrchr(szAppName, '\\');
  if (pszBaseName) {
    pszBaseName++;  // 移过 '\\'
  } else {
    pszBaseName = szAppName;
  }
  // 获取当前dll模块的文件名
  GetModuleFileName(g_hInst, szDllName, MAX_PATH);
  TCHAR* pszDllBaseName = _tcsrchr(szDllName, '\\');
  if (pszDllBaseName) {
    pszDllBaseName++;  // 移过 '\\'
  } else {
    pszDllBaseName = szDllName;
  }
  WCHAR _path[MAX_PATH] = {0};
  // default location
  ExpandEnvironmentStringsW(DAOHUI_LOG_DIR_W, _path, _countof(_path));
  // 构造 dump 文件名：应用程序名称-DLL名称-时间.进程号.dmp
  _stprintf_s(szFileName, MAX_PATH, _T("%s\\%s-%s-%s.%lu.dmp"), _path,
              pszBaseName, pszDllBaseName, szDateTime, dwProcessId);
  HANDLE hDumpFile = CreateFile(szFileName, GENERIC_WRITE, 0, NULL,
                                CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (hDumpFile != INVALID_HANDLE_VALUE) {
    MINIDUMP_EXCEPTION_INFORMATION dumpInfo;
    dumpInfo.ExceptionPointers = pExceptionPointers;
    dumpInfo.ThreadId = GetCurrentThreadId();
    dumpInfo.ClientPointers = TRUE;
    MiniDumpWriteDump(GetCurrentProcess(), dwProcessId, hDumpFile,
                      MiniDumpNormal, &dumpInfo, NULL, NULL);
    CloseHandle(hDumpFile);
  }
}

LONG WINAPI _UnhandledExceptionFilter(EXCEPTION_POINTERS* pExceptionPointers) {
  if (_IsOwnCrash(pExceptionPointers))
    _WriteDump(pExceptionPointers);
  return g_previousFilter ? g_previousFilter(pExceptionPointers)
                          : EXCEPTION_CONTINUE_SEARCH;
}

BOOL WINAPI DllMain(HINSTANCE hInstance, DWORD dwReason, LPVOID pvReserved) {
  switch (dwReason) {
    case DLL_PROCESS_ATTACH:
      g_hInst = hInstance;
      g_previousFilter =
          SetUnhandledExceptionFilter(_UnhandledExceptionFilter);
      if (!InitializeCriticalSectionAndSpinCount(&g_cs, 0))
        return FALSE;
      break;
    case DLL_PROCESS_DETACH:
      // DaoHui: unloaded while the process goes on (pvReserved is NULL): the
      // filter must not stay behind, pointing at code that is gone. One the
      // application set after ours is put back.
      if (pvReserved == NULL) {
        LPTOP_LEVEL_EXCEPTION_FILTER current =
            SetUnhandledExceptionFilter(g_previousFilter);
        if (current != _UnhandledExceptionFilter)
          SetUnhandledExceptionFilter(current);
      }
      DeleteCriticalSection(&g_cs);
      break;
  }
  return TRUE;
}
