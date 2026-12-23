// DaoHui: every client gets the answer to its own request while the server
// handles other applications' requests (OPEN.md, 2026-11-26).
//
// Up to 0.17.4.21 the server's pipe threads (one per client) shared the
// server's one buffer, and each read its client's next request outside the
// lock every request is handled under. A request that came in while a key
// was being handled marked that key's answer as having no text (has_body),
// and one with text of its own (a new application's StartSession) wrote it
// over the answer: the key was taken, and nothing came of it. A request of
// that kind waiting for the lock had its own text written over by the answer
// before it was read. And when writing an answer failed (its client had
// given up waiting), the answer's text stayed in the buffer, and the next
// answer, to any client, came after it: that client read the stale answer.
//
// The real server's dispatch (ServerPart.cpp, with a stand-in for Rime) on a
// pipe of the test's own (never DaoHuiServer's); the clients are compiled
// from their sources (run.bat can take those of an older version: old front
// ends with this server), and every answer is read with the real
// ResponseParser, as WeaselTSF reads it.
// Build and run: test\TestIpcConcurrency\run.bat. Exit code 0: all passed.

#include <WeaselIPC.h>

// The client under test (run.bat puts its folder first on the include path),
// on the test's pipe.
namespace weasel {
std::wstring TestPipeName();
}
#define GetPipeName TestPipeName
#include <WeaselClientImpl.cpp>
#undef GetPipeName
#include "../../WeaselIPC/PipeChannel.cpp"

#include <KeyEvent.h>
#include <ResponseParser.h>
#include <cstdio>
#include <fstream>
#include <cwchar>
#include <functional>
#include <string>
#include <thread>

// ServerPart.cpp
namespace server_part {
enum Stage { kBeforeAnswer, kAfterAnswer };
using Hold = std::function<void(Stage, DWORD session, UINT keycode)>;
void SetHold(Hold hold);
DWORD LastSession();
std::wstring AppOf(DWORD session);
std::wstring CommitFor(DWORD session, UINT keycode);
bool Start();
}  // namespace server_part

namespace {

std::wstring g_pipe_name;
bool g_read_late = false;  // --read-late: see ClientRequestsInBetween

int g_failures = 0;

void Check(bool ok, const char* what) {
  std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
  std::fflush(stdout);
  if (!ok)
    ++g_failures;
}

struct Event {
  HANDLE h = ::CreateEventW(NULL, TRUE, FALSE, NULL);
  ~Event() { ::CloseHandle(h); }
  void Set() { ::SetEvent(h); }
  bool Wait(DWORD ms) { return ::WaitForSingleObject(h, ms) == WAIT_OBJECT_0; }
};

// What WeaselTSF::DoEditSession makes of an answer.
struct Answer {
  bool taken = false;   // the request's result (a key: Rime took it)
  bool parsed = false;  // GetResponseData's
  std::wstring commit;
};

Answer Parse(const std::function<bool(weasel::ResponseParser&)>& read) {
  Answer a;
  weasel::Context context;
  weasel::Status status;
  weasel::Config config;
  weasel::UIStyle style;
  weasel::ResponseParser parser(&a.commit, &context, &status, &config, &style);
  a.parsed = read(parser);
  return a;
}

Answer Read(weasel::ClientImpl& c) {
  return Parse([&c](weasel::ResponseParser& parser) {
    return c.GetResponseData(std::ref(parser));
  });
}

// A key pressed in the application of `c`, and its answer read at once (as
// in an application that grants the edit session at once).
Answer Type(weasel::ClientImpl& c, UINT keycode) {
  const bool taken = c.ProcessKeyEvent(weasel::KeyEvent(keycode, 0));
  Answer a = Read(c);
  a.taken = taken;
  return a;
}

// An application with a session of its own.
struct App {
  weasel::ClientImpl client;
  DWORD session = 0;
  void Start() {
    client.Connect(weasel::ServerLauncher());
    client.StartSession();
    session = server_part::LastSession();
  }
};

void CheckOwn(const Answer& a, const App& app, UINT key, const char* what) {
  const std::wstring own = server_part::CommitFor(app.session, key);
  if (a.commit != own)
    std::printf("        (committed \"%ls\", its own is \"%ls\")\n",
                a.commit.c_str(), own.c_str());
  Check(a.taken && a.parsed && a.commit == own, what);
}

// The hold of a key's handler: tells `in_handler`, then waits `ms`.
server_part::Hold HoldKey(server_part::Stage stage,
                          DWORD session,
                          UINT key,
                          Event& in_handler,
                          DWORD ms) {
  return [stage, session, key, &in_handler, ms](server_part::Stage s,
                                               DWORD sess, UINT k) {
    if (s == stage && sess == session && k == key) {
      in_handler.Set();
      ::Sleep(ms);
    }
  };
}

// The name every session of this process should have (ClientImpl's).
std::wstring OwnAppName() {
  wchar_t path[MAX_PATH] = {0};
  ::GetModuleFileNameW(NULL, path, MAX_PATH);
  const wchar_t* base = std::wcsrchr(path, L'\\');
  std::wstring name = base ? base + 1 : path;
  for (auto& ch : name)
    ch = static_cast<wchar_t>(::towlower(ch));
  return name;
}

void CheckApp(const App& app, const char* what) {
  const std::wstring got = server_part::AppOf(app.session);
  if (got != OwnAppName())
    std::printf("        (the server read \"%ls\")\n", got.c_str());
  Check(got == OwnAppName(), what);
}

// --- the server ---------------------------------------------------------------

// Another application's key comes in while a key is handled (its answer
// written, the candidate window being drawn).
void KeyWhileKey() {
  std::printf("Another application's key while a key is handled\n");
  App a, b;
  a.Start();
  b.Start();
  Event in_handler;
  server_part::SetHold(
      HoldKey(server_part::kAfterAnswer, a.session, 'x', in_handler, 150));
  Answer other;
  std::thread t([&] {
    if (in_handler.Wait(3000))
      other = Type(b.client, 'y');
  });
  const Answer own = Type(a.client, 'x');
  t.join();
  server_part::SetHold(nullptr);
  CheckOwn(own, a, 'x', "the key being handled: its own answer");
  CheckOwn(other, b, 'y', "the other application's key: its own answer");
}

// Another application's caret move (a request answered without text) comes
// in while a key is handled.
void CaretWhileKey() {
  std::printf("Another application's caret move while a key is handled\n");
  App a, b;
  a.Start();
  b.Start();
  Event in_handler;
  server_part::SetHold(
      HoldKey(server_part::kAfterAnswer, a.session, 'x', in_handler, 100));
  std::thread t([&] {
    if (in_handler.Wait(3000)) {
      RECT rc = {100, 100, 102, 120};
      b.client.UpdateInputPosition(rc);
    }
  });
  const Answer own = Type(a.client, 'x');
  t.join();
  server_part::SetHold(nullptr);
  CheckOwn(own, a, 'x', "the key being handled: its own answer");
}

// An application starts a session (a request with text: its name) while a
// key is handled.
void SessionWhileKey() {
  std::printf("A new session (a request with text) while a key is handled\n");
  App a, b;
  a.Start();
  Event in_handler;
  server_part::SetHold(
      HoldKey(server_part::kAfterAnswer, a.session, 'x', in_handler, 150));
  std::thread t([&] {
    if (in_handler.Wait(3000))
      b.Start();
  });
  const Answer own = Type(a.client, 'x');
  t.join();
  server_part::SetHold(nullptr);
  CheckOwn(own, a, 'x', "the key being handled: its own answer");
  CheckApp(b, "the new session: its own client's name");
}

// A new session's request waits for the lock while a key's answer is
// written: its text must still be there when it is handled.
void SessionWaitsForKey() {
  std::printf("A new session waits while a key's answer is written\n");
  App a, b;
  a.Start();
  Event in_handler;
  server_part::SetHold(
      HoldKey(server_part::kBeforeAnswer, a.session, 'x', in_handler, 150));
  std::thread t([&] {
    if (in_handler.Wait(3000))
      b.Start();
  });
  const Answer own = Type(a.client, 'x');
  t.join();
  server_part::SetHold(nullptr);
  CheckOwn(own, a, 'x', "the key: its own answer");
  CheckApp(b, "the session that waited: its own client's name");
  CheckOwn(Type(b.client, 'y'), b, 'y', "and its first key: its own answer");
}

// A client gave up waiting for its key's answer (the server took longer
// than 1 s), so writing that answer fails. The next key, of another
// application, waits for the lock meanwhile.
void AfterClientGaveUp() {
  std::printf("The next key after a client gave up waiting\n");
  App late, a;
  late.Start();
  a.Start();
  Event in_handler;
  server_part::SetHold(
      HoldKey(server_part::kAfterAnswer, late.session, 'z', in_handler, 1300));
  const Answer gave_up = Type(late.client, 'z');
  Check(!gave_up.taken && late.client.TimedOut(),
        "the slow key: its client gave up after 1 s");
  const Answer own = Type(a.client, 'x');
  server_part::SetHold(nullptr);
  CheckOwn(own, a, 'x', "the next key, another application's: its own answer");
  CheckOwn(Type(a.client, 'w'), a, 'w', "and the key after: its own answer");
}

// Several applications typing at once, none held: every key its own answer.
void ManyAtOnce() {
  std::printf("Four applications typing at once (200 keys each)\n");
  const int kApps = 4, kKeys = 200;
  App apps[kApps];
  for (auto& app : apps)
    app.Start();
  int wrong[kApps] = {};
  std::thread threads[kApps];
  for (int i = 0; i < kApps; ++i)
    threads[i] = std::thread([&, i] {
      for (int k = 0; k < kKeys; ++k) {
        const UINT key = 'a' + (k % 26);
        const Answer an = Type(apps[i].client, key);
        if (!an.taken || !an.parsed ||
            an.commit != server_part::CommitFor(apps[i].session, key))
          ++wrong[i];
      }
    });
  for (auto& t : threads)
    t.join();
  int total = 0;
  for (int n : wrong)
    total += n;
  std::printf("        (%d of %d keys without their own answer)\n", total,
              kApps * kKeys);
  Check(total == 0, "every key: its own answer");
}

// --- the client ---------------------------------------------------------------

// WeaselTSF reads a key's answer in an edit session. An application that
// grants it later than at once (TF_S_ASYNC: Word 365, see upstream #1155) can
// first hand the text service the key's release, and _UpdateComposition asks
// for the caret position right after the session. Up to 0.17.4.21 the session
// read what those requests had left in the client's buffer (printed below);
// since 0.17.4.22 it applies the ResponseCopy _UpdateComposition took (the
// checks). --read-late checks what the session read up to 0.17.4.21 instead:
// those checks then fail.
void ClientRequestsInBetween() {
  std::printf("The client: requests between a key's answer and its edit "
              "session\n");
  struct Between {
    const char* what;
    std::function<void(weasel::ClientImpl&)> request;
  } const betweens[] = {
      {"the caret position",
       [](weasel::ClientImpl& c) {
         RECT rc = {100, 100, 102, 120};
         c.UpdateInputPosition(rc);
       }},
      {"the key's release",
       [](weasel::ClientImpl& c) {
         c.ProcessKeyEvent(weasel::KeyEvent('x', ibus::RELEASE_MASK));
       }},
      {"a focus change",
       [](weasel::ClientImpl& c) { c.FocusOut(); }},
  };
  for (const auto& between : betweens) {
    App a;
    a.Start();
    const bool taken = a.client.ProcessKeyEvent(weasel::KeyEvent('x', 0));
    // (as WeaselTSF::_UpdateComposition)
    weasel::ResponseCopy copy = weasel::ResponseCopy::Take(a.client);
    between.request(a.client);
    Answer late = Read(a.client);
    late.taken = taken;
    Answer copied = Parse(
        [&copy](weasel::ResponseParser& parser) { return copy.Parse(parser); });
    copied.taken = taken;
    const std::wstring own = server_part::CommitFor(a.session, 'x');
    std::printf("        after %s, read when the session runs (as up to "
                "0.17.4.21): \"%ls\"%s\n",
                between.what, late.commit.c_str(),
                late.commit == own ? "" : "  -- the key's commit is lost");
    char what[160];
    std::snprintf(what, sizeof what,
                  "after %s: the edit session applies the key's own answer",
                  between.what);
    CheckOwn(g_read_late ? late : copied, a, 'x', what);
  }
  // A timed-out key's copy gives nothing, as GetResponseData did.
  App a;
  a.Start();
  Event in_handler;
  server_part::SetHold(
      HoldKey(server_part::kAfterAnswer, a.session, 'x', in_handler, 1300));
  a.client.ProcessKeyEvent(weasel::KeyEvent('x', 0));
  weasel::ResponseCopy copy = weasel::ResponseCopy::Take(a.client);
  server_part::SetHold(nullptr);
  const Answer none = Parse(
      [&copy](weasel::ResponseParser& parser) { return copy.Parse(parser); });
  Check(a.client.TimedOut() && !none.parsed && none.commit.empty(),
        "a key that got no answer in time: its copy gives nothing");
  ::Sleep(400);  // (the server's late answer fails; its lock is free again)
}

// --- clients that are gone, and time ------------------------------------------

// This program again, as another application: it starts a session and waits
// (AnotherProcess below) until it is killed.
struct Process {
  PROCESS_INFORMATION info = {};
  DWORD session = 0;
  bool Start() {
    wchar_t path[MAX_PATH] = {0};
    ::GetModuleFileNameW(NULL, path, MAX_PATH);
    const std::wstring name =
        L"DaoHuiIpcTestReady-" + std::to_wstring(::GetTickCount64());
    HANDLE ready = ::CreateEventW(NULL, TRUE, FALSE, name.c_str());
    std::wstring line = L"\"" + std::wstring(path) + L"\" --client " +
                        g_pipe_name + L" " + name;
    STARTUPINFOW si = {sizeof(si)};
    const bool ok =
        ::CreateProcessW(NULL, &line[0], NULL, NULL, FALSE, CREATE_NO_WINDOW,
                         NULL, NULL, &si, &info) &&
        ::WaitForSingleObject(ready, 10000) == WAIT_OBJECT_0;
    ::CloseHandle(ready);
    session = server_part::LastSession();
    return ok;
  }
  void Kill() {
    ::TerminateProcess(info.hProcess, 1);
    ::WaitForSingleObject(info.hProcess, 5000);
  }
  ~Process() {
    if (info.hProcess) {
      Kill();
      ::CloseHandle(info.hProcess);
      ::CloseHandle(info.hThread);
    }
  }
};

// The other process's part.
int AnotherProcess(const wchar_t* ready_name) {
  App a;
  a.client.Connect(weasel::ServerLauncher());
  a.client.StartSession();
  HANDLE ready = ::OpenEventW(EVENT_MODIFY_STATE, FALSE, ready_name);
  if (ready)
    ::SetEvent(ready);
  ::Sleep(60000);  // (killed long before)
  return 0;
}

bool HasSession(DWORD session) {
  return server_part::AppOf(session) != L"(no session)";
}

// An application that is killed never ends its session: the server does,
// when the next one starts; those still running keep theirs.
void KilledApplication() {
  std::printf("An application is killed without ending its session\n");
  App here;
  here.Start();
  Process killed, running;
  if (!killed.Start() || !running.Start()) {
    Check(false, "the two other processes started");
    return;
  }
  Check(HasSession(killed.session) && HasSession(running.session) &&
            killed.session != running.session,
        "both have a session");
  App before;
  before.Start();
  Check(HasSession(killed.session), "while it runs, its session stays");
  killed.Kill();
  App after;
  after.Start();
  // (Removed after the new session's answer: the next request waits for it.)
  const Answer own = Type(here.client, 'x');
  Check(!HasSession(killed.session), "killed: its session is removed");
  Check(HasSession(running.session), "the other process keeps its own");
  CheckOwn(own, here, 'x', "and so does this one, whose keys go on");
}

// The slow log's last line about a key, and its CPU time (-1: none).
std::string LastSlowKey(int* cpu) {
  wchar_t temp[MAX_PATH] = {0};
  ::GetEnvironmentVariableW(L"TEMP", temp, MAX_PATH);
  std::ifstream log(std::wstring(temp) +
                    L"\\rime.daohui\\DaoHuiServer.slow.log");
  std::string line, last;
  while (std::getline(log, line))
    if (line.find(" key wParam=") != std::string::npos)
      last = line;
  const size_t at = last.find("(cpu ");
  *cpu = at == std::string::npos ? -1 : std::atoi(last.c_str() + at + 5);
  return last;
}

// The thread that answers a key runs above normal, and the slow log tells a
// key that waited from one that computed.
void PriorityAndSlowLog() {
  std::printf("Priority of a key's thread, and its CPU time in the slow log\n");
  App a;
  a.Start();
  int priority = THREAD_PRIORITY_ERROR_RETURN;
  server_part::SetHold([&](server_part::Stage s, DWORD, UINT) {
    if (s == server_part::kBeforeAnswer) {
      priority = ::GetThreadPriority(::GetCurrentThread());
      ::Sleep(300);
    }
  });
  Type(a.client, 'x');
  server_part::SetHold(nullptr);
  Check(priority == THREAD_PRIORITY_HIGHEST, "a key is handled at +2");
  Type(a.client, 'y');  // (waits for the lock: the line above is written)
  int cpu = -1;
  std::string line = LastSlowKey(&cpu);
  std::printf("        %s\n", line.c_str());
  Check(cpu >= 0 && cpu < 60, "300 ms asleep: little CPU time");

  server_part::SetHold([&](server_part::Stage s, DWORD, UINT) {
    if (s != server_part::kBeforeAnswer)
      return;
    // 300 ms of this thread's own time, however busy the computer is.
    FILETIME c, e, k, u;
    auto used = [&] {
      ::GetThreadTimes(::GetCurrentThread(), &c, &e, &k, &u);
      return (k.dwLowDateTime + 0ull + u.dwLowDateTime) / 10000;
    };
    const auto from = used();
    while (used() - from < 300) {
    }
  });
  Type(a.client, 'x');
  server_part::SetHold(nullptr);
  Type(a.client, 'y');
  line = LastSlowKey(&cpu);
  std::printf("        %s\n", line.c_str());
  Check(cpu >= 200, "300 ms computing: that much CPU time");
}

}  // namespace

std::wstring weasel::TestPipeName() {
  return g_pipe_name;
}

int wmain(int argc, wchar_t** argv) {
  if (argc == 4 && std::wcscmp(argv[1], L"--client") == 0) {
    g_pipe_name = argv[2];
    return AnotherProcess(argv[3]);
  }
  for (int i = 1; i < argc; ++i)
    if (std::wcscmp(argv[i], L"--read-late") == 0)
      g_read_late = true;

  // What the client and the server write about what went wrong goes to
  // %USERPROFILE%\.daohui\logs (LogEvent) and %TEMP%\rime.daohui
  // (DaoHuiServer.slow.log): not the real ones.
  wchar_t temp[MAX_PATH] = {0};
  ::GetTempPathW(MAX_PATH, temp);
  std::wstring home = std::wstring(temp) + L"TestIpcConcurrency";
  ::CreateDirectoryW(home.c_str(), NULL);
  ::SetEnvironmentVariableW(L"USERPROFILE", home.c_str());
  ::SetEnvironmentVariableW(L"TEMP", home.c_str());
  ::SetEnvironmentVariableW(L"TMP", home.c_str());

  g_pipe_name = L"\\\\.\\pipe\\DaoHuiIpcConcurrencyTest-" +
                std::to_wstring(::GetCurrentProcessId());
  if (!server_part::Start()) {
    std::printf("FAIL  the server's dispatch did not start\n");
    return 2;
  }

  KeyWhileKey();
  CaretWhileKey();
  SessionWhileKey();
  SessionWaitsForKey();
  AfterClientGaveUp();
  ManyAtOnce();
  ClientRequestsInBetween();
  KilledApplication();
  PriorityAndSlowLog();

  std::printf("%s: %d failed\n", g_failures ? "FAILED" : "PASSED", g_failures);
  std::fflush(stdout);
  return g_failures ? 1 : 0;
}
