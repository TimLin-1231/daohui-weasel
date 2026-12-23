// DaoHui: the real server's dispatch (WeaselServerImpl.cpp) on the test's
// pipe, with a stand-in for Rime (RimeWithWeasel.cpp) that answers every key
// with a text naming its session and its key, so that a client can tell its
// own answer from another's. Run() only: no Start(), so no window and no
// single-instance mutex, and DaoHuiServer is never touched. See
// TestIpcConcurrency.cpp.

#include "../../WeaselIPCServer/stdafx.h"
#include <WeaselIPC.h>

namespace weasel {
std::wstring TestPipeName();
}
#define GetPipeName TestPipeName
#include "../../WeaselIPCServer/WeaselServerImpl.cpp"
#undef GetPipeName
#include "../../WeaselIPCServer/SecurityAttribute.cpp"

#include <KeyEvent.h>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>

CAppModule _Module;

namespace server_part {

enum Stage { kBeforeAnswer, kAfterAnswer };
// Called in the server's pipe thread, under the lock every request is
// handled under, before and after a key's answer is written. (RimeWithWeasel
// draws the candidate window after it, _UpdateUI.)
using Hold = std::function<void(Stage, DWORD session, UINT keycode)>;

namespace {

std::mutex g_mutex;
Hold g_hold;
std::map<DWORD, std::wstring> g_apps;  // session -> its client's name
DWORD g_next_session = 1;
DWORD g_last_session = 0;

void CallHold(Stage stage, DWORD session, UINT keycode) {
  Hold hold;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    hold = g_hold;
  }
  if (hold)
    hold(stage, session, keycode);
}

// As RimeWithWeaselHandler::_ReadClientInfo.
std::wstring ClientApp(LPWSTR buffer) {
  boost::interprocess::wbufferstream bs(buffer, WEASEL_IPC_BUFFER_LENGTH);
  const std::wstring key = L"session.client_app=";
  std::wstring line;
  while (bs.good()) {
    std::getline(bs, line);
    if (!bs.good() || line == L".")
      break;
    if (line.compare(0, key.size(), key) == 0)
      return line.substr(key.size());
  }
  return L"";
}

void Answer(const weasel::RequestHandler::EatLine& eat,
            std::initializer_list<std::wstring> lines) {
  for (std::wstring line : lines)
    eat(line);
}

}  // namespace

// What the answer to a key press commits: "s<session>k<keycode>".
std::wstring CommitFor(DWORD session, UINT keycode) {
  return L"s" + std::to_wstring(session) + L"k" + std::to_wstring(keycode);
}

class FakeRime : public weasel::RequestHandler {
 public:
  DWORD FindSession(DWORD id) override {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_apps.count(id) ? id : 0;
  }

  DWORD AddSession(LPWSTR buffer, EatLine eat) override {
    // (Read first, as RimeWithWeasel reads it before it answers.)
    const std::wstring app = ClientApp(buffer);
    DWORD id;
    {
      std::lock_guard<std::mutex> lock(g_mutex);
      id = g_next_session++;
      g_apps[id] = app;
      g_last_session = id;
    }
    if (eat)
      Answer(eat, {L"action=status\n", L"status.ascii_mode=0\n",
                   L"status.composing=0\n", L".\n"});
    return id;
  }

  DWORD RemoveSession(DWORD id) override {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_apps.erase(id);
    return 0;
  }

  void RemoveDeadSession(DWORD id) override { RemoveSession(id); }

  BOOL ProcessKeyEvent(weasel::KeyEvent ke,
                       DWORD session,
                       EatLine eat) override {
    CallHold(kBeforeAnswer, session, ke.keycode);
    // As Rime: a press commits; its release has nothing left to commit.
    if (ke.mask & ibus::RELEASE_MASK)
      Answer(eat, {L"action=status\n", L"status.ascii_mode=0\n",
                   L"status.composing=0\n", L".\n"});
    else
      Answer(eat, {L"action=commit,status\n",
                   L"commit=" + CommitFor(session, ke.keycode) + L"\n",
                   L"status.ascii_mode=0\n", L"status.composing=0\n",
                   L".\n"});
    CallHold(kAfterAnswer, session, ke.keycode);
    return TRUE;
  }
};

void SetHold(Hold hold) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_hold = std::move(hold);
}

// The session the last StartSession got.
DWORD LastSession() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_last_session;
}

// The client's name the server read for a session.
std::wstring AppOf(DWORD session) {
  std::lock_guard<std::mutex> lock(g_mutex);
  auto it = g_apps.find(session);
  return it == g_apps.end() ? L"(no session)" : it->second;
}

// The server listens on TestPipeName() when this returns true.
bool Start() {
  _Module.Init(NULL, ::GetModuleHandle(NULL));
  static FakeRime rime;
  static weasel::Server server;  // (its pipe: TestPipeName(), now)
  server.SetRequestHandler(&rime);
  std::thread([] { server.Run(); }).detach();
  const std::wstring name = weasel::TestPipeName();
  for (int i = 0; i < 100; ++i) {
    if (::WaitNamedPipeW(name.c_str(), 50))
      return true;
    ::Sleep(50);
  }
  return false;
}

}  // namespace server_part
