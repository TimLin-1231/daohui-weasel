// DaoHui: RimeWithWeaselHandler::RemoveDeadSession on a real librime.
//
// TestIpcConcurrency covers when the server calls it (a client process that
// was killed), with a stand-in for Rime. This is the other half: the handler
// the server is built with, a real rime.dll and the real schema. Removing
// one session must leave the others, what is being typed in them included,
// as they were.
//
// Nothing here is the installed DaoHui's: no pipe, no window, and the data
// folders are the two arguments (this file replaces WeaselUtility.cpp, which
// would find the user's own). TEMP must be a private folder too: librime
// logs to %TEMP%\rime.daohui. Usage:
//   TestDeadSession <shared data folder> <deployed user folder> [none|all]
// Build and run: test\TestDeadSession\run.bat. Exit code 0: all passed.

#include <winsock2.h>
#include <windows.h>
#include <WeaselIPC.h>
#include <WeaselUI.h>
#include <WeaselUtility.h>
#include <RimeWithWeasel.h>
#include <cstdio>
#include <string>
#include <vector>

static fs::path g_shared, g_user;

fs::path WeaselSharedDataPath() {
  return g_shared;
}
fs::path WeaselUserDataPath() {
  return g_user;
}
std::string GetCustomResource(const char*, const char*) {
  return std::string();
}

namespace {

const UINT kReturn = 0xff0d;  // (X11 keysym, as librime's)
int g_failures = 0;

void Check(bool ok, const char* name, const std::wstring& detail = L"") {
  std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", name);
  if (!ok) {
    ++g_failures;
    std::printf("        got: %s\n", wtou8(detail).c_str());
  }
}

DWORD Start(RimeWithWeaselHandler& rime) {
  std::vector<wchar_t> text(64 * 1024, L'\0');
  return rime.AddSession(text.data());
}

// Types the keys; returns what the server would answer to the last one.
std::wstring Type(RimeWithWeaselHandler& rime,
                  DWORD session,
                  const char* keys,
                  UINT last = 0) {
  std::wstring answer;
  auto eat = [&answer](std::wstring& line) {
    answer += line;
    return true;
  };
  auto press = [&](UINT key) {
    answer.clear();
    rime.ProcessKeyEvent(weasel::KeyEvent(key, 0), session, eat);
  };
  for (const char* k = keys; *k; ++k)
    press(static_cast<UINT>(*k));
  if (last)
    press(last);
  return answer;
}

// What is being tested, or (third argument) a broken one, which the checks
// must notice: "none" removes nothing, "all" the living session as well.
std::wstring g_mutant;
void Remove(RimeWithWeaselHandler& rime, DWORD dead, DWORD living) {
  if (g_mutant == L"none")
    return;
  rime.RemoveDeadSession(dead);
  if (g_mutant == L"all" && living)
    rime.RemoveDeadSession(living);
}

bool Has(const std::wstring& text, const wchar_t* part) {
  return text.find(part) != std::wstring::npos;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  if (argc != 3 && argc != 4) {
    std::printf("usage: TestDeadSession <shared> <user> [none|all]\n");
    return 2;
  }
  g_shared = argv[1];
  g_user = argv[2];
  g_mutant = argc == 4 ? argv[3] : L"";
  const wchar_t* kHello = L"commit=\u4f60\u597d";  // su3cl3, Enter

  weasel::UI ui;  // (never created: no window)
  RimeWithWeaselHandler rime(&ui);
  rime.Initialize();

  const DWORD a = Start(rime);
  const DWORD b = Start(rime);
  Check(a && b && a != b, "two sessions");
  std::wstring answer = Type(rime, a, "su3cl3", kReturn);
  Check(Has(answer, kHello), "the first one types Chinese", answer);

  Type(rime, b, "su3");
  Remove(rime, a, b);
  Check(!rime.FindSession(a), "the dead session is gone");
  Check(rime.FindSession(b) == b, "the one being typed in is not");
  answer = Type(rime, b, "cl3", kReturn);
  Check(Has(answer, kHello), "and keeps what was typed before", answer);

  Remove(rime, a, b);
  rime.RemoveDeadSession(0);
  rime.RemoveDeadSession(0xfffffff0);
  Check(rime.FindSession(b) == b, "unknown and removed ids change nothing");

  Type(rime, b, "su3");
  Remove(rime, b, 0);
  Check(!rime.FindSession(b), "the last active one can go, while typing");
  const DWORD c = Start(rime);
  answer = Type(rime, c, "su3cl3", kReturn);
  Check(c && c != a && c != b && Has(answer, kHello),
        "a new session types Chinese", answer);

  // As on the computer where 678 of them had gathered.
  std::vector<DWORD> dead;
  for (int i = 0; i < 100; ++i)
    dead.push_back(Start(rime));
  Type(rime, c, "su3");
  const ULONGLONG start = ::GetTickCount64();
  for (DWORD id : dead)
    Remove(rime, id, c);
  const ULONGLONG ms = ::GetTickCount64() - start;
  bool none = true;
  for (DWORD id : dead)
    none = none && !rime.FindSession(id);
  Check(none && rime.FindSession(c) == c, "100 dead sessions are gone");
  answer = Type(rime, c, "cl3", kReturn);
  Check(Has(answer, kHello), "and typing went on across that", answer);
  std::printf("        (100 removed in %llu ms)\n", ms);

  rime.Finalize();
  rime.RemoveDeadSession(c);
  Check(true, "nothing happens during maintenance");

  std::printf("%s: %d failed\n", g_failures ? "FAILED" : "PASSED", g_failures);
  return g_failures ? 1 : 0;
}
