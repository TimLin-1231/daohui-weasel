#include "stdafx.h"
#include "WeaselServerImpl.h"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <intrin.h>
#include <Windows.h>
#include <resource.h>
#include <WeaselUtility.h>

namespace weasel {
// DaoHui: one client's pipe, with a buffer of its own for the client's
// requests and their answers. Up to 0.17.4.21 every pipe thread (one per
// client) used the PipeServer's one buffer, and read its client's next
// request into it outside the lock requests are handled under (g_api_mutex).
// A request that came in while another client's key was being handled took
// that key's answer away (has_body cleared; a request with text wrote it over
// the answer): the key was taken and nothing came of it. The text of a
// request waiting for the lock (a new session's client name) was written over
// by the answer being written. Now each pipe thread reads into its own
// buffer, and the handlers read the request's text and write the answer in
// it (ServerImpl::m_request). What goes over the pipe is unchanged.
class PipeConnection : public PipeChannel<DWORD, PipeMessage> {
 public:
  PipeConnection(HANDLE pipe, size_t buffer_size)
      : PipeChannel(std::wstring(), NULL, buffer_size), pipe_(pipe) {}

  // The next request; its text, when it has one, is in ReceiveBuffer().
  PipeMessage Receive() {
    PipeMessage msg;
    _Receive(pipe_, &msg, sizeof(msg));
    return msg;
  }

  // The answer: the result and the text written here (operator<<) since the
  // last one. The text is dropped also when writing fails (the client gave
  // up waiting); up to 0.17.4.21 it stayed in the buffer, and the next answer
  // with text, to any client, came after it: that client read the stale one.
  void Respond(DWORD result) {
    try {
      _Send(pipe_, result);
    } catch (...) {
      ClearBufferStream();
      throw;
    }
  }

  // The process at the other end; 0 when Windows does not say.
  DWORD ClientProcessId() const {
    ULONG pid = 0;
    return ::GetNamedPipeClientProcessId(pipe_, &pid) ? pid : 0;
  }

 private:
  HANDLE pipe_;  // (the server's thread closes it)
};

class PipeServer : public PipeChannel<DWORD, PipeMessage> {
 public:
  using ServerRunner = std::function<void()>;
  using ServerHandler = std::function<void(PipeMessage, PipeConnection&)>;

  PipeServer(std::wstring&& pn_cmd, SECURITY_ATTRIBUTES* s);

 public:
  void Listen(ServerHandler const& handler);
  void Stop();
  void WaitWorkers(DWORD timeout_ms);
  /* Get a server runner */
  ServerRunner GetServerRunner(ServerHandler const& handler);

 private:
  void _ProcessPipeThread(HANDLE pipe, ServerHandler handler);
  std::atomic<bool> stopping_{false};
  std::atomic<int> active_workers_{0};
  std::mutex worker_mutex_;
  std::condition_variable worker_cv_;
};
}  // namespace weasel

using namespace weasel;

extern CAppModule _Module;

static std::mutex g_api_mutex;

void ServerImpl::SetRequestHandler(RequestHandler* pHandler) {
  std::lock_guard<std::mutex> guard(g_api_mutex);
  m_pRequestHandler = pHandler;
}

ServerImpl::ServerImpl()
    : m_pRequestHandler(NULL),
      m_darkMode(IsUserDarkMode()),
      channel(std::make_unique<PipeServer>(GetPipeName(), sa.get_attr())) {
  m_hUser32Module = GetModuleHandle(_T("user32.dll"));
}

ServerImpl::~ServerImpl() {
  _Finailize();
  for (auto& client : m_clients)
    ::CloseHandle(client.second);
}

void ServerImpl::_Finailize() {
  {
    std::lock_guard<std::mutex> guard(g_api_mutex);
    m_pRequestHandler = nullptr;
  }
  if (pipeThread != nullptr) {
    if (channel)
      channel->Stop();
    pipeThread->interrupt();
    if (pipeThread->joinable()) {
      pipeThread->timed_join(boost::posix_time::milliseconds(1000));
    }
    pipeThread = nullptr;
    if (channel)
      channel->WaitWorkers(1000);
  } else {
    // avoid finalize again
    return;
  }

  if (IsWindow()) {
    DestroyWindow();
  }
}

LRESULT ServerImpl::OnColorChange(UINT uMsg,
                                  WPARAM wParam,
                                  LPARAM lParam,
                                  BOOL& bHandled) {
  if (IsUserDarkMode() != m_darkMode) {
    m_darkMode = IsUserDarkMode();
    std::lock_guard<std::mutex> guard(g_api_mutex);
    if (m_pRequestHandler)
      m_pRequestHandler->UpdateColorTheme(m_darkMode);
  }
  return 0;
}

LRESULT ServerImpl::OnCreate(UINT uMsg,
                             WPARAM wParam,
                             LPARAM lParam,
                             BOOL& bHandled) {
  // not neccessary...
  ::SetWindowText(m_hWnd, WEASEL_IPC_WINDOW);
  return 0;
}

LRESULT ServerImpl::OnClose(UINT uMsg,
                            WPARAM wParam,
                            LPARAM lParam,
                            BOOL& bHandled) {
  Stop();
  return 0;
}

LRESULT ServerImpl::OnDestroy(UINT uMsg,
                              WPARAM wParam,
                              LPARAM lParam,
                              BOOL& bHandled) {
  bHandled = FALSE;
  return 1;
}

LRESULT ServerImpl::OnQueryEndSystemSession(UINT uMsg,
                                            WPARAM wParam,
                                            LPARAM lParam,
                                            BOOL& bHandled) {
  return TRUE;
}

LRESULT ServerImpl::OnEndSystemSession(UINT uMsg,
                                       WPARAM wParam,
                                       LPARAM lParam,
                                       BOOL& bHandled) {
  std::lock_guard<std::mutex> guard(g_api_mutex);
  if (m_pRequestHandler) {
    m_pRequestHandler->Finalize();
    m_pRequestHandler = nullptr;
  }
  return 0;
}

void ServerImpl::_DispatchCommand(UINT uID,
                                  LPARAM lParam,
                                  BOOL& bHandled,
                                  bool has_lock) {
  switch (uID) {
    case ID_WEASELTRAY_ENABLE_ASCII:
    case ID_WEASELTRAY_DISABLE_ASCII: {
      bool enable = (uID == ID_WEASELTRAY_ENABLE_ASCII);
      if (has_lock) {
        if (m_pRequestHandler)
          m_pRequestHandler->SetOption(lParam, "ascii_mode", enable);
      } else {
        std::lock_guard<std::mutex> guard(g_api_mutex);
        if (m_pRequestHandler)
          m_pRequestHandler->SetOption(lParam, "ascii_mode", enable);
      }
      return;
    }
    default:;
  }

  std::map<UINT, CommandHandler>::iterator it = m_MenuHandlers.find(uID);
  if (it == m_MenuHandlers.end()) {
    bHandled = FALSE;
    return;
  }
  it->second();  // execute command
}

LRESULT ServerImpl::OnCommand(UINT uMsg,
                              WPARAM wParam,
                              LPARAM lParam,
                              BOOL& bHandled) {
  _DispatchCommand(LOWORD(wParam), lParam, bHandled, false);
  return 0;
}

DWORD ServerImpl::OnCommand(WEASEL_IPC_COMMAND uMsg,
                            DWORD wParam,
                            DWORD lParam) {
  BOOL handled = TRUE;
  _DispatchCommand(LOWORD(wParam), lParam, handled, true);
  return handled;
}

int ServerImpl::Start() {
  std::wstring instanceName = DAOHUI_SERVER_MUTEX_PREFIX_W;
  instanceName += getUsername();
  HANDLE hMutexOneInstance = ::CreateMutex(NULL, FALSE, instanceName.c_str());
  bool areYouOK = (::GetLastError() == ERROR_ALREADY_EXISTS ||
                   ::GetLastError() == ERROR_ACCESS_DENIED);

  if (areYouOK) {
    return 0;  // assure single instance
  }

  HWND hwnd = Create(NULL);

  return (int)hwnd;
}

int ServerImpl::Stop() {
  // DO NOT exit process or finalize here
  // Let WeaselServer handle this
  PostMessage(WM_QUIT);
  return 0;
}

// DaoHui: a request that took 100 ms or more (waiting for the lock included)
// is written to DaoHuiServer.slow.log in the log folder, for finding what
// keeps applications waiting. Called under g_api_mutex. The CPU time is
// this thread's own: much less than the handling time means that it waited
// (for a processor, a page, the window's thread), not that it computed.
static void LogSlowRequest(const PipeMessage& msg,
                           ULONGLONG start,
                           ULONGLONG locked,
                           ULONGLONG done,
                           ULONGLONG cpu_ms,
                           size_t sessions) {
  if (done - start < 100)
    return;
  static const char* const names[] = {
      "echo",        "start_session",   "end_session",      "key",
      "shutdown",    "focus_in",        "focus_out",        "input_pos",
      "start_maint", "end_maint",       "commit",           "clear",
      "tray_command", "select",         "highlight",        "change_page"};
  int i = static_cast<int>(msg.Msg) - WEASEL_IPC_ECHO;
  const char* name =
      i >= 0 && i < static_cast<int>(_countof(names)) ? names[i] : "?";
  try {
    fs::path path = WeaselLogPath() / L"DaoHuiServer.slow.log";
    std::error_code ec;
    if (fs::file_size(path, ec) > (1u << 20))
      fs::remove(path, ec);  // (kept small)
    FILE* f = nullptr;
    if (_wfopen_s(&f, path.c_str(), L"a") != 0 || !f)
      return;
    SYSTEMTIME t;
    ::GetLocalTime(&t);
    fprintf(f,
            "%04d-%02d-%02d %02d:%02d:%02d.%03d %s wParam=%lu session=%lu: "
            "waited %llu ms for the lock, handled in %llu ms "
            "(cpu %llu ms, %zu sessions)\n",
            t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond,
            t.wMilliseconds, name, msg.wParam, msg.lParam, locked - start,
            done - locked, cpu_ms, sessions);
    fclose(f);
  } catch (...) {
  }
}

// DaoHui: the CPU time this thread has used, in processor cycles.
// (GetThreadTimes counts in clock ticks of 15.6 ms.)
static ULONG64 ThreadCycles() {
  ULONG64 cycles = 0;
  ::QueryThreadCycleTime(::GetCurrentThread(), &cycles);
  return cycles;
}

void ServerImpl::_RememberClient(DWORD session) {
  const DWORD pid = session && m_request ? m_request->ClientProcessId() : 0;
  // (It is waiting for this request's answer: the id is still its own. One
  // that may not be opened keeps its session, as in stock.)
  HANDLE process = pid ? ::OpenProcess(SYNCHRONIZE, FALSE, pid) : NULL;
  if (!process)
    return;
  _ForgetClient(session);
  m_clients[session] = process;
}

void ServerImpl::_ForgetClient(DWORD session) {
  auto it = m_clients.find(session);
  if (it == m_clients.end())
    return;
  ::CloseHandle(it->second);
  m_clients.erase(it);
}

// Called after a new session's client has its answer. Each new session
// leaves at most one dead one behind, so a few at a time keep up, and the
// next key does not wait for a long clean-up.
void ServerImpl::_RemoveDeadSessions() {
  int left = 4;
  for (auto it = m_clients.begin(); it != m_clients.end() && left > 0;) {
    if (::WaitForSingleObject(it->second, 0) != WAIT_OBJECT_0) {
      ++it;
      continue;
    }
    if (m_pRequestHandler)
      m_pRequestHandler->RemoveDeadSession(it->first);
    ::CloseHandle(it->second);
    it = m_clients.erase(it);
    --left;
  }
}

int ServerImpl::Run() {
  // This workaround causes a VC internal error:
  // void PipeServer::Listen(ServerHandler handler);
  //
  // auto handler = boost::bind(&ServerImpl::HandlePipeMessage, this);
  // auto listener = boost::bind(&PipeServer::Listen, channel.get(), handler);
  //
  PipeServer::ServerHandler listener = [this](PipeMessage msg,
                                              PipeConnection& request) -> void {
    ULONGLONG start = ::GetTickCount64();
    std::lock_guard<std::mutex> guard(g_api_mutex);
    ULONGLONG locked = ::GetTickCount64();
    const ULONG64 cycles = ThreadCycles();
    const unsigned __int64 clock = ::__rdtsc();
    // DaoHui: the handlers read the request's text and write the answer in
    // this client's own buffer (PipeConnection), under the lock.
    struct Current {
      PipeConnection*& request;
      ~Current() { request = nullptr; }
    } current{m_request};
    m_request = &request;
    HandlePipeMessage(msg,
                      [&request](DWORD result) { request.Respond(result); });
    const ULONGLONG done = ::GetTickCount64();
    if (done - start >= 100) {
      // (Both count at the processor's fixed rate, so their ratio is the
      // share of the time this thread was running.)
      const double elapsed = static_cast<double>(::__rdtsc() - clock);
      const double ran = static_cast<double>(ThreadCycles() - cycles);
      const ULONGLONG cpu_ms =
          elapsed > 0 ? static_cast<ULONGLONG>((done - locked) *
                                               (std::min)(ran / elapsed, 1.0))
                      : 0;
      LogSlowRequest(msg, start, locked, done, cpu_ms, m_clients.size());
    }
    if (msg.Msg == WEASEL_IPC_START_SESSION)
      _RemoveDeadSessions();
  };
  pipeThread = std::make_unique<boost::thread>(
      [this, listener]() { channel->Listen(listener); });

  CMessageLoop theLoop;
  _Module.AddMessageLoop(&theLoop);
  int nRet = theLoop.Run();
  _Module.RemoveMessageLoop();
  // DaoHui: stop the pipe server and drain active request threads before
  // returning, so RimeWithWeaselHandler::Finalize() never races with live
  // pipe workers.
  _Finailize();
  return nRet;
}

DWORD ServerImpl::OnEcho(WEASEL_IPC_COMMAND uMsg, DWORD wParam, DWORD lParam) {
  if (!m_pRequestHandler)
    return 0;
  return m_pRequestHandler->FindSession(lParam);
}

DWORD ServerImpl::OnStartSession(WEASEL_IPC_COMMAND uMsg,
                                 DWORD wParam,
                                 DWORD lParam) {
  if (!m_pRequestHandler)
    return 0;
  const DWORD session = m_pRequestHandler->AddSession(
      reinterpret_cast<LPWSTR>(m_request->ReceiveBuffer()),
      [this](std::wstring& msg) -> bool {
        *m_request << msg;
        return true;
      });
  _RememberClient(session);
  return session;
}

DWORD ServerImpl::OnEndSession(WEASEL_IPC_COMMAND uMsg,
                               DWORD wParam,
                               DWORD lParam) {
  if (!m_pRequestHandler)
    return 0;
  _ForgetClient(lParam);
  return m_pRequestHandler->RemoveSession(lParam);
}

DWORD ServerImpl::OnKeyEvent(WEASEL_IPC_COMMAND uMsg,
                             DWORD wParam,
                             DWORD lParam) {
  if (!m_pRequestHandler /* || !m_pSharedMemory*/)
    return 0;

  auto eat = [this](std::wstring& msg) -> bool {
    *m_request << msg;
    return true;
  };
  return m_pRequestHandler->ProcessKeyEvent(KeyEvent(wParam), lParam, eat);
}

DWORD ServerImpl::OnShutdownServer(WEASEL_IPC_COMMAND uMsg,
                                   DWORD wParam,
                                   DWORD lParam) {
  Stop();
  return 0;
}

DWORD ServerImpl::OnFocusIn(WEASEL_IPC_COMMAND uMsg,
                            DWORD wParam,
                            DWORD lParam) {
  if (!m_pRequestHandler)
    return 0;
  m_pRequestHandler->FocusIn(wParam, lParam);
  return 0;
}

DWORD ServerImpl::OnFocusOut(WEASEL_IPC_COMMAND uMsg,
                             DWORD wParam,
                             DWORD lParam) {
  if (!m_pRequestHandler)
    return 0;
  m_pRequestHandler->FocusOut(wParam, lParam);
  return 0;
}

DWORD ServerImpl::OnUpdateInputPosition(WEASEL_IPC_COMMAND uMsg,
                                        DWORD wParam,
                                        DWORD lParam) {
  if (!m_pRequestHandler)
    return 0;
  /*
   * 移位标志 = 1bit == 0
   * height: 0~127 = 7bit
   * top:-2048~2047 = 12bit（有符号）
   * left:-2048~2047 = 12bit（有符号）
   *
   * 高解析度下：
   * 移位标志 = 1bit == 1
   * height: 0~254 = 7bit（舍弃低1位）
   * top: -4096~4094 = 12bit（有符号，舍弃低1位）
   * left: -4096~4094 = 12bit（有符号，舍弃低1位）
   */
  RECT rc;
  int hi_res = (wParam >> 31) & 0x01;
  rc.left = ((wParam & 0x7ff) - (wParam & 0x800)) << hi_res;
  rc.top = (((wParam >> 12) & 0x7ff) - ((wParam >> 12) & 0x800)) << hi_res;
  const int width = 6;
  int height = ((wParam >> 24) & 0x7f) << hi_res;
  rc.right = rc.left + width;
  rc.bottom = rc.top + height;

  {
    using PPTLPFPMDPI = BOOL(WINAPI*)(HWND, LPPOINT);
    PPTLPFPMDPI PhysicalToLogicalPointForPerMonitorDPI =
        (PPTLPFPMDPI)::GetProcAddress(m_hUser32Module,
                                      "PhysicalToLogicalPointForPerMonitorDPI");
    POINT lt = {rc.left, rc.top};
    POINT rb = {rc.right, rc.bottom};
    PhysicalToLogicalPointForPerMonitorDPI(NULL, &lt);
    PhysicalToLogicalPointForPerMonitorDPI(NULL, &rb);
    rc = {lt.x, lt.y, rb.x, rb.y};
  }

  m_pRequestHandler->UpdateInputPosition(rc, lParam);
  return 0;
}

DWORD ServerImpl::OnStartMaintenance(WEASEL_IPC_COMMAND uMsg,
                                     DWORD wParam,
                                     DWORD lParam) {
  if (m_pRequestHandler)
    m_pRequestHandler->StartMaintenance();
  return 0;
}

DWORD ServerImpl::OnEndMaintenance(WEASEL_IPC_COMMAND uMsg,
                                   DWORD wParam,
                                   DWORD lParam) {
  if (m_pRequestHandler)
    m_pRequestHandler->EndMaintenance();
  return 0;
}

DWORD ServerImpl::OnCommitComposition(WEASEL_IPC_COMMAND uMsg,
                                      DWORD wParam,
                                      DWORD lParam) {
  if (m_pRequestHandler)
    m_pRequestHandler->CommitComposition(lParam);
  return 0;
}

DWORD ServerImpl::OnClearComposition(WEASEL_IPC_COMMAND uMsg,
                                     DWORD wParam,
                                     DWORD lParam) {
  if (m_pRequestHandler)
    m_pRequestHandler->ClearComposition(lParam);
  return 0;
}

DWORD ServerImpl::OnSelectCandidateOnCurrentPage(WEASEL_IPC_COMMAND uMsg,
                                                 DWORD wParam,
                                                 DWORD lParam) {
  if (m_pRequestHandler)
    m_pRequestHandler->SelectCandidateOnCurrentPage(wParam, lParam);
  return 0;
}

DWORD ServerImpl::OnHighlightCandidateOnCurrentPage(WEASEL_IPC_COMMAND uMsg,
                                                    DWORD wParam,
                                                    DWORD lParam) {
  if (m_pRequestHandler) {
    auto eat = [this](std::wstring& msg) -> bool {
      *m_request << msg;
      return true;
    };
    m_pRequestHandler->HighlightCandidateOnCurrentPage(wParam, lParam, eat);
  }
  return 0;
}

DWORD ServerImpl::OnChangePage(WEASEL_IPC_COMMAND uMsg,
                               DWORD wParam,
                               DWORD lParam) {
  if (m_pRequestHandler) {
    auto eat = [this](std::wstring& msg) -> bool {
      *m_request << msg;
      return true;
    };
    m_pRequestHandler->ChangePage(wParam, lParam, eat);
  }
  return 0;
}

#define MAP_PIPE_MSG_HANDLE(__msg, __wParam, __lParam) \
  {                                                    \
    auto lParam = __lParam;                            \
    auto wParam = __wParam;                            \
    LRESULT _result = 0;                               \
    switch (__msg) {
#define PIPE_MSG_HANDLE(__msg, __func)       \
  case __msg:                                \
    _result = __func(__msg, wParam, lParam); \
    break;

#define END_MAP_PIPE_MSG_HANDLE(__result) \
  }                                       \
  __result = _result;                     \
  }

template <typename _Resp>
void ServerImpl::HandlePipeMessage(PipeMessage pipe_msg, _Resp resp) {
  // DaoHui: focus changes and caret moves are answered before they are
  // handled (the answer is always 0, without data). The client waits for it
  // in an application's UI thread, and handling them draws the candidate
  // window, which can take long while the graphics card wakes up.
  bool answered = false;
  switch (pipe_msg.Msg) {
    case WEASEL_IPC_FOCUS_IN:
    case WEASEL_IPC_FOCUS_OUT:
    case WEASEL_IPC_UPDATE_INPUT_POS:
      resp(0);
      answered = true;
      break;
    case WEASEL_IPC_TRAY_COMMAND:
      // DaoHui: so are the language bar's commands: the client waits 200 ms
      // and does not look at the answer. "Redeploy" starts the deployer in
      // 110-190 ms, at times more, and then the client gave up and closed
      // its pipe (Explorer 2026-11-26, Claude.exe 2026-11-27). A command
      // runs even when its client has given up (answering it throws).
      try {
        resp(TRUE);
      } catch (...) {
      }
      answered = true;
      break;
    default:
      break;
  }
  DWORD result;

  MAP_PIPE_MSG_HANDLE(pipe_msg.Msg, pipe_msg.wParam, pipe_msg.lParam)
  PIPE_MSG_HANDLE(WEASEL_IPC_ECHO, OnEcho)
  PIPE_MSG_HANDLE(WEASEL_IPC_START_SESSION, OnStartSession)
  PIPE_MSG_HANDLE(WEASEL_IPC_END_SESSION, OnEndSession)
  PIPE_MSG_HANDLE(WEASEL_IPC_PROCESS_KEY_EVENT, OnKeyEvent)
  PIPE_MSG_HANDLE(WEASEL_IPC_SHUTDOWN_SERVER, OnShutdownServer)
  PIPE_MSG_HANDLE(WEASEL_IPC_FOCUS_IN, OnFocusIn)
  PIPE_MSG_HANDLE(WEASEL_IPC_FOCUS_OUT, OnFocusOut)
  PIPE_MSG_HANDLE(WEASEL_IPC_UPDATE_INPUT_POS, OnUpdateInputPosition)
  PIPE_MSG_HANDLE(WEASEL_IPC_START_MAINTENANCE, OnStartMaintenance)
  PIPE_MSG_HANDLE(WEASEL_IPC_END_MAINTENANCE, OnEndMaintenance)
  PIPE_MSG_HANDLE(WEASEL_IPC_COMMIT_COMPOSITION, OnCommitComposition)
  PIPE_MSG_HANDLE(WEASEL_IPC_CLEAR_COMPOSITION, OnClearComposition);
  PIPE_MSG_HANDLE(WEASEL_IPC_SELECT_CANDIDATE_ON_CURRENT_PAGE,
                  OnSelectCandidateOnCurrentPage);
  PIPE_MSG_HANDLE(WEASEL_IPC_HIGHLIGHT_CANDIDATE_ON_CURRENT_PAGE,
                  OnHighlightCandidateOnCurrentPage);
  PIPE_MSG_HANDLE(WEASEL_IPC_CHANGE_PAGE, OnChangePage);
  PIPE_MSG_HANDLE(WEASEL_IPC_TRAY_COMMAND, OnCommand);
  END_MAP_PIPE_MSG_HANDLE(result);

  if (!answered)
    resp(result);
}

PipeServer::PipeServer(std::wstring&& pn_cmd, SECURITY_ATTRIBUTES* s)
    : PipeChannel(std::move(pn_cmd), s) {}

void PipeServer::Stop() {
  stopping_.store(true);
  // Wake a thread blocked in ConnectNamedPipe() by opening and closing a
  // dummy client connection to this server's pipe.
  HANDLE wake = ::CreateFileW(pname.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
                              NULL, OPEN_EXISTING, 0, NULL);
  if (wake != INVALID_HANDLE_VALUE) {
    ::CloseHandle(wake);
  }
}

void PipeServer::WaitWorkers(DWORD timeout_ms) {
  std::unique_lock<std::mutex> lock(worker_mutex_);
  worker_cv_.wait_for(lock, std::chrono::milliseconds(timeout_ms),
                      [this] { return active_workers_.load() == 0; });
}

void PipeServer::Listen(ServerHandler const& handler) {
  while (!stopping_.load()) {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    try {
      boost::this_thread::interruption_point();
      pipe = _ConnectServerPipe(pname);
      if (stopping_.load()) {
        _FinalizePipe(pipe);
        break;
      }
      active_workers_.fetch_add(1);
      try {
        boost::thread th([handler, pipe, this] {
          _ProcessPipeThread(pipe, handler);
        });
      } catch (...) {
        if (active_workers_.fetch_sub(1) == 1) {
          std::lock_guard<std::mutex> lock(worker_mutex_);
          worker_cv_.notify_all();
        }
        _FinalizePipe(pipe);
      }
    } catch (DWORD ex) {
      _FinalizePipe(pipe);
    }
    boost::this_thread::interruption_point();
  }
}

PipeServer::ServerRunner PipeServer::GetServerRunner(
    ServerHandler const& handler) {
  return [handler, this]() { Listen(handler); };
}

void PipeServer::_ProcessPipeThread(HANDLE pipe, ServerHandler handler) {
  struct WorkerGuard {
    PipeServer* self;
    ~WorkerGuard() {
      if (self->active_workers_.fetch_sub(1) == 1) {
        std::lock_guard<std::mutex> lock(self->worker_mutex_);
        self->worker_cv_.notify_all();
      }
    }
  } guard{this};
  // DaoHui: somebody is waiting for the answer to a key. At the normal
  // priority every busy program above it (browsers' renderers, games and
  // scripts at "above normal") goes first. This is their level, for the few
  // milliseconds a request takes; the rest of the server stays at normal.
  ::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
  try {
    // DaoHui: this client's own buffer (see PipeConnection).
    PipeConnection connection(pipe, buff_size);
    while (!stopping_.load()) {
      PipeMessage msg = connection.Receive();
      if (stopping_.load())
        break;
      handler(msg, connection);
    }
  } catch (...) {
  }
  _FinalizePipe(pipe);
}

// weasel::Server

Server::Server() : m_pImpl(new ServerImpl) {}

Server::~Server() {
  if (m_pImpl)
    delete m_pImpl;
}

int Server::Start() {
  return m_pImpl->Start();
}

int Server::Stop() {
  return m_pImpl->Stop();
}

int Server::Run() {
  return m_pImpl->Run();
}

void Server::SetRequestHandler(RequestHandler* pHandler) {
  m_pImpl->SetRequestHandler(pHandler);
}

void Server::AddMenuHandler(UINT uID, CommandHandler handler) {
  m_pImpl->AddMenuHandler(uID, handler);
}

HWND Server::GetHWnd() {
  return m_pImpl->m_hWnd;
}
