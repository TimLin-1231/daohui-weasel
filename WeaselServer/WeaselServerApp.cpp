#include "stdafx.h"
#include "WeaselServerApp.h"
#include <DeployedEngine.h>
#include <filesystem>
#include <rime_api.h>

// DaoHui: the command that refreshes the tray icon in the main thread.
static constexpr UINT kRefreshTrayCommand = 40090;

WeaselServerApp::WeaselServerApp()
    : m_handler(std::make_unique<RimeWithWeaselHandler>(&m_ui)),
      tray_icon(m_ui) {
  // m_handler.reset(new RimeWithWeaselHandler(&m_ui));
  m_server.SetRequestHandler(m_handler.get());
  SetupMenuHandlers();
}

WeaselServerApp::~WeaselServerApp() {}

int WeaselServerApp::Run() {
  if (!m_server.Start())
    return -1;

  // win_sparkle_set_appcast_url("http://localhost:8000/weasel/update/appcast.xml");
  win_sparkle_set_registry_path(DAOHUI_UPDATES_REG_KEY);
  if (GetThreadUILanguage() ==
      MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_TRADITIONAL))
    win_sparkle_set_lang("zh-TW");
  else if (GetThreadUILanguage() ==
           MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED))
    win_sparkle_set_lang("zh-CN");
  else
    win_sparkle_set_lang("en");
  win_sparkle_init();
  m_ui.Create(m_server.GetHWnd());
  m_ui.SetHintCallback([this](UINT cmd) {
    if (m_handler)
      m_handler->ApplyHintCommand(cmd);
  });

  m_handler->Initialize();
  // DaoHui: files that another librime compiled are compiled again, as with
  // "redeploy" in the menu, as soon as this server listens (the deployer has
  // to find it, or it would not load the new ones).
  if (daohui::NeedsDeployment(WeaselUserDataPath(),
                              rime_get_api()->get_version()))
    ::PostMessage(m_server.GetHWnd(), WM_COMMAND, ID_WEASELTRAY_DEPLOY, 0);
  else
    m_handler->WarmUpIfIdle();  // DaoHui (RimeWithWeasel.cpp)
  // DaoHui: requests are handled in the pipe threads, under a lock all of
  // them share, and Shell_NotifyIcon waits for Explorer's taskbar thread
  // (up to 4 s). That thread may itself be waiting for this server (a TSF
  // focus event), and the request it waits for for the lock: Explorer froze.
  // Stock deferred the refresh for explorer.exe's requests only; now it is
  // always left to the main thread.
  m_handler->OnUpdateUI([this]() {
    tray_icon.CaptureSnapshot();
    if (!tray_refresh_posted.exchange(true))
      ::PostMessage(m_server.GetHWnd(), WM_COMMAND, kRefreshTrayCommand, 0);
  });

  tray_icon.Create(m_server.GetHWnd());
  tray_icon.CaptureSnapshot();
  tray_icon.Refresh();

  int ret = m_server.Run();

  m_handler->Finalize();
  m_ui.Destroy();
  tray_icon.RemoveIcon();
  win_sparkle_cleanup();

  return ret;
}

void WeaselServerApp::SetupMenuHandlers() {
  std::filesystem::path dir = install_dir();
  m_server.AddMenuHandler(kRefreshTrayCommand, [this] {
    tray_refresh_posted = false;
    tray_icon.Refresh();
    return true;
  });
  for (UINT cmd : {ID_DAOHUI_HINT_SHOW, ID_DAOHUI_HINT_1H,
                   ID_DAOHUI_HINT_TODAY, ID_DAOHUI_HINT_3D,
                   ID_DAOHUI_HINT_7D, ID_DAOHUI_HINT_OFF}) {
    m_server.AddMenuHandler(cmd, [this, cmd] {
      if (m_handler)
        m_handler->ApplyHintCommand(cmd);
      return true;
    });
  }
  m_server.AddMenuHandler(ID_WEASELTRAY_QUIT,
                          [this] { return m_server.Stop() == 0; });
  m_server.AddMenuHandler(ID_WEASELTRAY_DEPLOY,
                          std::bind(execute, dir / DAOHUI_DEPLOYER_EXE_W,
                                    std::wstring(L"/deploy")));
  m_server.AddMenuHandler(
      ID_WEASELTRAY_SETTINGS,
      std::bind(execute, dir / DAOHUI_DEPLOYER_EXE_W, std::wstring()));
  m_server.AddMenuHandler(
      ID_WEASELTRAY_DICT_MANAGEMENT,
      std::bind(execute, dir / DAOHUI_DEPLOYER_EXE_W, std::wstring(L"/dict")));
  m_server.AddMenuHandler(
      ID_WEASELTRAY_SYNC,
      std::bind(execute, dir / DAOHUI_DEPLOYER_EXE_W, std::wstring(L"/sync")));
  m_server.AddMenuHandler(ID_WEASELTRAY_WIKI,
                          std::bind(open, L"https://rime.im/docs/"));
  m_server.AddMenuHandler(ID_WEASELTRAY_HOMEPAGE,
                          std::bind(open, DAOHUI_HOMEPAGE_URL_W));
  m_server.AddMenuHandler(ID_WEASELTRAY_FORUM,
                          std::bind(open, L"https://rime.im/discuss/"));
  m_server.AddMenuHandler(ID_WEASELTRAY_CHECKUPDATE, check_update);
  m_server.AddMenuHandler(ID_WEASELTRAY_INSTALLDIR, std::bind(explore, dir));
  m_server.AddMenuHandler(ID_WEASELTRAY_USERCONFIG,
                          std::bind(explore, WeaselUserDataPath()));
  m_server.AddMenuHandler(ID_WEASELTRAY_LOGDIR,
                          std::bind(explore, WeaselLogPath()));
}
