# 島輝 DaoHui: fork notes

DaoHui (島輝) is a renamed, independent fork of [Weasel 小狼毫](https://github.com/rime/weasel)
0.17.4 (tag `0.17.4`, commit `9cc96e2`) by the RIME team, licensed under GPLv3 like
the original. Branch `daohui` of this repository holds:

1. `keep-composition TSF patch`: the TSF keeps the inline text when focus leaves or the
   application ends the composition (identical to `keep-composition.patch` v3 of the
   input-method project).
2. Build inputs (afxres.h shim, librime API headers).
3. The rename, so DaoHui can be installed **side by side** with a stock Weasel.

Every identity constant that could collide with stock Weasel lives in one header,
[`include/DaoHuiBrand.h`](include/DaoHuiBrand.h). Change values there, not in the
sources.

## Renamed identifiers

### Text service (TSF) GUIDs

All values are fresh `uuid4` GUIDs.

| What | Stock Weasel | DaoHui | Where |
|---|---|---|---|
| Text service CLSID | `{A3F4CDED-B1E9-41EE-9CA6-7B4D0DE6CB0A}` | `{FBE69A4F-6AE3-456A-A1B9-F13ACE2ACBD8}` | `DAOHUI_CLSID_TEXTSERVICE_*`; WeaselTSF/Globals.cpp, WeaselSetup/imesetup.cpp |
| Language profile GUID (zh-Hans, zh-Hant, HK, MO, SG) | `{3D02CAB6-2B8E-4781-BA20-1C9267529467}` | `{9A01A79E-97A6-491A-8E0B-7B54EC00E330}` | `DAOHUI_GUID_PROFILE_*`; same files |
| `InstallLayoutOrTip` strings | `0804:{A3F4CDED…}{3D02CAB6…}`, `0404:…` | `0804:{FBE69A4F…}{9A01A79E…}`, `0404:…` | imesetup.cpp `PSZTITLE_HANS/HANT` |
| Language bar button GUID | `{341F9E3A-B8AD-499D-936C-48701E329FB2}` | `{FB05F849-DC49-42F8-A2C3-6A7C7174C5F8}` | Globals.cpp |
| Display attribute (input) GUID | `{2AC87E79-3260-4B32-9DEA-F8390976C20B}` | `{1A8D1CEB-FD31-46A3-A232-9B1DBC93D251}` | Globals.cpp |
| Preserved key (Shift) GUID | `{0BD899FC-A8F7-4B42-A96D-CEC7C50E0EAE}` | `{6819EB7E-CCEC-4ABC-8FEC-F3397FD15762}` | Globals.cpp `GUID_IME_MODE_PRESERVED_KEY` |
| Candidate list UI element GUID | `{36C3C795-7159-45AA-AB12-30229A51DBD3}` | `{B81852D0-AD48-43E7-BF8E-127456760B42}` | WeaselTSF/CandidateList.cpp |

`GUID_LBI_INPUTMODE` and the `GUID_TFCAT_*` values are Microsoft-defined and unchanged.
The Visual Studio project GUIDs in `weasel.sln` are build-time only and unchanged.

### Binaries

| Stock Weasel | DaoHui | Project |
|---|---|---|
| `weaselx64.dll` (x64 TSF) | `daohuix64.dll` | WeaselTSF, Release\|x64 |
| `weasel.dll` (Win32 TSF) | `daohui.dll` | WeaselTSF, Release\|Win32 |
| `weaselARM.dll` / `weaselARM64.dll` / `weaselARM64X.dll` | `daohuiARM.dll` / `daohuiARM64.dll` / `daohuiARM64X.dll` (names only; ARM not built) | WeaselTSF |
| `weaselx64.ime` / `weasel.ime` (legacy IMM32 IME) | `daohuix64.ime` / `daohui.ime` | WeaselIME |
| `WeaselServer.exe` | `DaoHuiServer.exe` | WeaselServer |
| `WeaselDeployer.exe` | `DaoHuiDeployer.exe` | WeaselDeployer |
| `WeaselSetup.exe` | `DaoHuiSetup.exe` | WeaselSetup |
| `System32\weasel.dll`, `SysWOW64\weasel.dll` (copied by setup) | `System32\daohui.dll`, `SysWOW64\daohui.dll` | imesetup.cpp |
| `Ime File` = `weasel.ime` (keyboard layout) | `daohui.ime` | imesetup.cpp, Register.cpp |
| HKCR `CLSID\{…}` default value `Weasel` | `DaoHui` | `WEASEL_CODE_NAME` |

Project names (`WeaselTSF`, `WeaselServer`, …) and source file names are unchanged, so
upstream changes still merge; only `TargetName`/`OutputFile` differ.

### Run-time names (kernel objects, windows, services)

| What | Stock Weasel | DaoHui |
|---|---|---|
| IPC named pipe | `\\.\pipe\<user>\WeaselNamedPipe` | `\\.\pipe\<user>\DaoHuiNamedPipe` |
| IPC window class/title | `WeaselIPCWindow_1.0` | `DaoHuiIPCWindow_1.0` |
| Server single-instance mutex | `(WEASEL)Furandōru-Sukāretto-<user>` | `(DAOHUI)DaoHuiServer-<user>` |
| Deployer mutex | `WeaselDeployerMutex` | `DaoHuiDeployerMutex` |
| Deployer exclusive mutex | `WeaselDeployerExclusiveMutex` | `DaoHuiDeployerExclusiveMutex` |
| Service name (`WeaselService`) | `WeaselInputService` | `DaoHuiInputService` |
| Legacy IME UI window class (`CS_IME`, global) | `WeaselUIClass` | `DaoHuiUIClass` |
| TSF diagnostics env variable | `WEASEL_TSF_LOG` | `DAOHUI_TSF_LOG` |
| Tray popup menu name | `WeaselTray` | `DaoHuiTray` |
| TSF display attribute description | `Weasel Display Attribute Input` | `DaoHui Display Attribute Input` |
| Language bar button description | `WeaselTSF Button` | `DaoHui Button` |

There is no shared memory in 0.17.4 (IPC is the named pipe only). The tray window
class `TrayIconClass` is process-local and unchanged.

### Registry, folders, logs

| What | Stock Weasel | DaoHui |
|---|---|---|
| HKLM root (`WeaselRoot`, `ServerExecutable`, `InstallDir`) | `Software\Rime\Weasel` (32-bit view: `WOW6432Node\Rime\Weasel`) | `Software\DaoHui` (32-bit view: `WOW6432Node\DaoHui`) |
| HKCU root (`RimeUserDir`, `Language`, `Hant`, `ToggleImeOnOpenClose`, `UpdateChannel`) | `Software\Rime\Weasel` | `Software\DaoHui` |
| WinSparkle registry path | `Software\Rime\Weasel\Updates` | `Software\DaoHui\Updates` |
| Uninstall removes | `HKLM\Software\Rime\Weasel` **and** `HKLM\Software\Rime` | `HKLM\Software\DaoHui` only |
| WER crash dump key | `…\Windows Error Reporting\LocalDumps\WeaselServer.exe` | `…\LocalDumps\DaoHuiServer.exe` |
| Default user data dir | `%AppData%\Rime` | `%AppData%\DaoHui` |
| Log dir / glog app name | `%TEMP%\rime.weasel`, `rime.weasel.*` | `%TEMP%\rime.daohui`, `rime.daohui.*` |
| librime `distribution_code_name` | `Weasel` | `DaoHui` |
| librime `distribution_name` | `小狼毫` / `Weasel` | `島輝` / `DaoHui` |
| Deployer UI style generator id | `Weasel::UIStyleSettings` | `DaoHui::UIStyleSettings` |
| Install dir (NSIS) | `Program Files\Rime\weasel-<ver>` | `Program Files\DaoHui\daohui-<ver>` |
| Uninstall key (NSIS) | `…\CurrentVersion\Uninstall\Weasel` | `…\CurrentVersion\Uninstall\DaoHui` |
| Run value (NSIS, `install.bat`) | `WeaselServer` | `DaoHuiServer` |
| Start-menu folder (NSIS) | `小狼毫輸入法` / `Weasel` | `島輝輸入法` / `DaoHui` |
| Backup dir during upgrade (NSIS) | `%TEMP%\weasel-backup` | `%TEMP%\daohui-backup` |
| `rime-install-config.bat` user dir | `HKCU\SOFTWARE\Rime\Weasel` `RimeUserDir`, default `%APPDATA%\Rime` | `HKCU\SOFTWARE\DaoHui`, default `%APPDATA%\DaoHui` |

### Updates

| What | Stock Weasel | DaoHui |
|---|---|---|
| Appcast (`FeedURL`, `ManualUpdateFeedURL`) | `http://rime.github.io/release/weasel/appcast.xml` | `https://raw.githubusercontent.com/TimLin-1231/rime-asus-zhuyin/main/update/appcast.xml` |
| Testing appcast | `http://rime.github.io/testing/weasel/appcast.xml` | same URL as above |
| Tray "homepage" link | `https://rime.im/` | `https://github.com/TimLin-1231/rime-asus-zhuyin` |

The URL is the single constant `DAOHUI_APPCAST_URL` in `include/DaoHuiBrand.h`;
`WeaselServer/WeaselServer.rc` builds the `APPCAST` resources from it.
`update/appcast.xml` is only a template of the published feed.

### User-visible names

| Where | Stock Weasel | DaoHui |
|---|---|---|
| IME name (TSF profile description, IMM32 layout text, tray tooltip, message boxes) | `小狼毫` (Chinese UI) / `Weasel` | `島輝` / `DaoHui` (`get_weasel_ime_name()`) |
| `.rc` string tables, dialogs, menus (zh-Hans, zh-Hant, en) | `【小狼毫】…`, `Weasel …` | `【島輝】…`, `DaoHui …` |
| Version info `ProductName` / `FileDescription` / `InternalName` / `OriginalFilename` | `小狼毫`, `小狼毫算法服務`, `WeaselServer`, … | `島輝`, `島輝算法服務`, `DaoHuiServer`, `DaoHuiServer.exe`, … |
| Version info `CompanyName` | `式恕堂` / `Shishutang` | `島輝` / `DaoHui` |
| Version info `Comments` (credit) | `Powered by RIME \| 中州韻輸入法引擎` | `基於 RIME 團隊的小狼毫 (Weasel) \| Powered by RIME` (zh-Hans: 基于…团队…; en: `Based on Weasel (小狼毫) by the RIME team \| Powered by RIME`) |
| Version info `LegalCopyright` | `式恕堂 版權所無` / `Copyleft RIME Developers` | `GPLv3 \| Copyleft RIME Developers 與島輝貢獻者` / `… and DaoHui contributors` |
| NSIS installer, `README.md` (= installer `README.txt`) | 小狼毫 / Weasel | 島輝 / DaoHui, with the Weasel credits kept |

The brand name stays 島輝 in the zh-Hans resources too.

### Icons

Every icon is referenced from `resource/` by file name only:
`weasel.ico` (application / setup / installer), `zh.ico`, `en.ico`, `full.ico`, `half.ico`,
`reload.ico`. `WeaselSetup/WeaselSetup.ico` was removed; the setup now uses
`..\resource\weasel.ico`. New artwork can be dropped in under the same names.

## Kept on purpose (still named Weasel)

- Project, source and C++ identifiers (`WeaselTSF`, `weasel::Client`, `WEASEL_*` macros,
  `ID_WEASELTRAY_*` resource ids): internal, no run-time effect.
- Rime config id **`weasel`** (`weasel.yaml`, `weasel.custom.yaml`): the frontend
  settings file keeps its name so existing Rime user folders and schemas work unchanged.
- Registry value names `WeaselRoot` and `ServerExecutable` (under `Software\DaoHui`).
- Command-line switch `DaoHuiServer.exe /weaseldir` (opens the program folder).
- `WeaselIME/weasel.def`, `arm64x_wrapper/*` (ARM64X not built), `xmake.lua` files
  (unused; msbuild is the supported build), `.github/workflows` (upstream CI).
- Help/forum links (`https://rime.im/docs/`, `https://rime.im/discuss/`): DaoHui uses
  the same engine and settings as Weasel.

## AI correction (Ctrl+R)

Since 0.17.4.9. While composing, Ctrl+R asks a local language model to correct the
sentence; `lua/asus_fix.lua` (input-method data) builds the request and checks the
answer, this fork only carries it:

- `AddSession` sets the option `_asus_fix` (Lua asks only when a front end does).
- `ProcessKeyEvent`, after each key, takes a request Lua left in the session property
  `asus_fix_request` (`<id>\t<chat completions JSON>`) and hands it to
  `RimeWithWeasel/DaoHuiAI.cpp`, which asks in a thread of its own; before the key
  **F23** (`0xFFD4`) it puts a waiting answer into `asus_fix_result` for Lua. F23 is a
  key like any other here: when an answer changed nothing, Lua leaves a second request
  while handling it (asked again, any tone: 一血 → 一些; since 0.17.4.11), and that
  request is taken the same way.
- The answer cannot be pushed: the TSF client only takes a composition in reply to a
  key it sent. So `DaoHuiAI.cpp` keeps the answer for the session and presses F23 with
  `SendInput` (the English writing helper's F24 works the same way).
- `DaoHuiAI.cpp` runs llama.cpp's `llama-server` (b11559 Vulkan build, falls back to the
  CPU; `127.0.0.1:8739`, `-ngl all --reasoning off`, log in `ai\llama-server.log`) on
  Qwen3.5-4B Q4_K_M from `%USERPROFILE%\.daohui\ai` (`llama\llama-server.exe`, the
  `.gguf`), which the settings app downloads (模型 → AI 修正). Not under AppData (0.17.4.9
  used `%LOCALAPPDATA%\DaoHui\ai`): Windows redirects AppData for packaged (MSIX) apps
  and the processes they start, and the TSF client of such an app (Claude desktop, Store
  apps) may start DaoHuiServer through `start_service.bat`; that server looked in the
  app's private copy of AppData and reported the model missing. The profile folder itself
  is not redirected. (The Rime user folder under `%APPDATA%` has the same exposure; not
  addressed here.) The server is started at the
  first request inside a job object (it dies with DaoHuiServer) and stopped after 10
  minutes unused. Measured here: ready in 3.6 s (7.6 s the first time), answers in
  0.3–0.9 s; the very first answer after installing took 45 s while the driver compiled
  the Vulkan shaders (cached after), hence the 150 s answer timeout.
- Messages for the bubble come back as `!<message>` (model not downloaded, server did
  not start, no answer).

## Applications never wait long for the server (0.17.4.12)

The TSF client runs in the UI thread of every application, Explorer's taskbar
included, and stock Weasel waited for the server without limit. On a laptop whose
screen hangs off an NVIDIA card, clicking the taskbar froze it (and Chrome) for 1.5 to
4+ s: `MSCTF!CThreadInputMgr::_OnThreadFocus` → `WeaselTSF::OnSetThreadFocus` (Echo,
then the status probe, key 0) → `ReadFile` on the pipe.

- **Client** (`include/PipeChannel.h`, `WeaselIPC/PipeChannel.cpp`,
  `WeaselClientImpl.cpp`): the pipe is opened for overlapped I/O and every connect,
  write and read waits at most: 200 ms for focus in/out, caret position, the status
  probe and `OnSetThreadFocus`'s Echo; 1 s for keys and what they lead to; 5 s to start
  a session; maintenance (the deployer) without limit. A request that times out is
  cancelled and the pipe closed (a late answer can never be read as the next one's)
  and counts as failed: a key goes to the application, `GetResponseData` gives
  nothing. Then requests are skipped for a while instead of each waiting again (light
  ones for 2 s after a light one timed out, all for 3 s after any other), and
  meanwhile `_EnsureServerConnected` neither reconnects nor restarts a server that is
  there but slow (`Client::TimedOut`; up to 0.17.4.20 "meanwhile" was for ever, see
  0.17.4.21 below). Also fixed: after a failed write
  a client wrote again to the pipe it had just closed, and a server whose client had
  gone connected to itself.
- **Server**: the tray icon is refreshed in the main thread (posted command 40090).
  Stock refreshed it in the pipe thread, under the lock all requests share, and
  `Shell_NotifyIcon` waits (up to about 4 s) for Explorer's taskbar thread, which could
  itself be waiting for the server: stock deferred it for explorer.exe's own requests
  only. Focus in/out and caret moves are answered before they are handled (the answer
  is always 0). The candidate window is drawn by the CPU
  (`D2D1_RENDER_TARGET_TYPE_SOFTWARE`): its DC render target was drawn by the graphics
  card and read back after every draw, which first woke a sleeping discrete GPU.
- Requests that took 100 ms or more (waiting for the lock included) are written to
  `DaoHuiServer.slow.log` in the log folder (`%TEMP%\rime.daohui`), at most 1 MB.

## Keys that go to the application, and the first session (0.17.4.20)

Users saw raw keystrokes (letters and digits) or nothing at all while the indicator
said Chinese, until they switched input method; `frontend.log` showed no timeouts, so
the keys went by paths that wrote nothing.

- **Caps Lock** (`KeyEventSink.cpp`): when Rime has used Caps Lock and the light came
  on, the front end presses Caps Lock again (`SendInput`) to turn it off and counts the
  injected events in `keyCountToSimulate`. Stock skipped *every* key while the count was
  not 0, so an injected event that never came back left every key of the process going
  to the application, unlogged. Only Caps Lock events are skipped now. The count is not
  given up after a time (an injected press handled late would reach Rime and switch the
  mode back); a lost one costs one later Caps Lock press at most.
- **Logged now** (`weasel::LogEvent`, `%USERPROFILE%\.daohui\logs\frontend.log`):
  printable key presses that go to the application because the keyboard is closed or
  disabled (and which check said so), because Rime did not take them in Chinese mode
  while not composing (Caps Lock / Shift noted), or because the key is unknown: one
  line per reason and thread, then at most one a minute with a count. Also: every
  deactivation of the text service with the keys held (tells Ctrl+Space or Win+Space
  from the input menu), an activation step that failed, a composition still not ended
  2 s after its end was requested, an end session that could not be requested.
- `Deactivate` now takes back the thread focus sink (stock never did, so a deactivated
  instance kept receiving focus changes); `_EnsureServerConnected`'s `retry` counts
  failures in a row.
- **Server** (`RimeWithWeasel.cpp`): the first session after librime starts costs about
  1 s (schema, Lua components with their one-time setup, dictionaries, language model;
  measured 0.94-1.0 s, later sessions 5 ms), and stock paid it under the request lock on
  someone's first key after every server start or maintenance. A *keeper* session, never
  given to a client, is created at server start (`WarmUpIfIdle`, before the pipe
  listens) when there has been no input for 3 s (the backup task restarts the server
  after 2 minutes without input), otherwise by the first `AddSession`; never under
  END_MAINTENANCE, whose lock hold would make a waiting Echo time out and its key come
  out as a letter. `Finalize` destroys it. ipc session ids come from
  a counter that only grows (stock took map max + 1, and maintenance empties the map, so
  ids were handed out again and a client holding an old one could land in another
  application's session); `FindSession` no longer adds empty map entries. Logs
  (`rime.daohui.*.log`) are kept for 7 days.

## After a request timed out (0.17.4.21)

One request that got no answer in time left every later key of that application going
to the application, until the input method was switched. On 2026-11-27 the language
bar's "redeploy" in Claude.exe waited 203 ms (`request 32781 (0x9c42) got no answer`),
and the next 101 keys, over 80 s, were all logged `server late (echo)`.

- **Client** (`WeaselClientImpl.cpp`): the timeout closes the pipe, so `_Active()` is
  false, and `Echo` (like every request that needs a session) returned false without
  sending anything, leaving `timed_out` as the timed-out request had set it: true.
  `_EnsureServerConnected` took that for "late" for ever. Now such a request sets
  `timed_out` to whether requests are still paused (`_Ready`, `_Paused`): late during
  the pause (the key goes to the application, no reconnect), failed after it, and then
  `_EnsureServerConnected` opens the pipe again. A light timeout does not pause keys, so
  the next key reconnects at once. `StartSession` first echoes the old session id and
  keeps the session when the server still has it; when that echo times out too, the
  session is kept for the next try (it went on to a new session, skipped as paused:
  session 0, the old one lost). A reconnect that timed out is not counted towards
  running `start_service.bat` (the server is there, only late).
- **Server** (`WeaselServerImpl.cpp`): the language bar's commands (TrayCommand) are
  answered before they run, like focus changes: the client waits 200 ms and ignores the
  answer, and "redeploy" takes 110-190 ms and at times more to start the deployer (the
  timed-out ones are not in `DaoHuiServer.slow.log`: answering a client that has gone
  throws, so the request was never logged). A command still runs when its client has
  given up.
- **Test** (`test\TestIpcTimeout\run.bat`, x64, needs the VS 2022 Build Tools): builds
  the client from its sources against a fake server, and the real server's dispatch
  (`Run()` without `Start()`), each on a pipe of the test's own; DaoHuiServer and the
  real logs are never touched. Before the fix: 4 failed (keys after a light timeout,
  and after the pause, never taken again); the kept session and both server checks
  fail when their part of the fix is taken out (the old server answered the 500 ms
  command in 203 ms, as in the real trace).

## Every request its own answer (0.17.4.22)

A key could be taken with nothing coming of it (once) when another application's
request came in while it was being handled.

- **Server** (`WeaselServerImpl.cpp`): the pipe threads (one per client) shared the
  `PipeServer`'s one buffer, and each read its client's next request into it outside the
  lock requests are handled under (`g_api_mutex`). A request that came in while a key was
  being handled cleared `has_body`, so the key's answer went out as the result alone (the
  client then parsed what was left of its own request: nothing); one with text (a new
  application's `StartSession`) also wrote that text over the answer. The text of a
  request waiting for the lock was written over by the answer being written: a new
  session lost its client's name, and with it its `app_options`. And when writing an
  answer failed because its client had given up waiting (the timeouts of 0.17.4.12), its
  text stayed in the buffer, and the next answer with text, to any client, came after it:
  that client read the stale answer, another application's commit. Now every pipe thread
  has a `PipeConnection` with a buffer of its own; the handlers read the request's text
  and write the answer there (`ServerImpl::m_request`, set under the lock), and an
  answer's text is dropped when writing it fails. What goes over the pipe is unchanged:
  the front ends of 0.17.4.19 to 0.17.4.21 work with this server.
- **Front end** (`WeaselTSF`): a key's answer is applied in an edit session requested
  with `TF_ES_ASYNCDONTCARE`. An application that grants it later than at once
  (`TF_S_ASYNC`; Word 365, upstream #1155) can first have the text service send the key's
  release, the caret position (`_UpdateCompositionWindow`) or a focus change, and the
  session read what those had left in the client's buffer: a request without text writes
  its header over the answer's first line, the release's answer replaces it; either way
  the key's commit was lost. `_UpdateComposition` now copies the answer when it asks for
  the session (`ResponseCopy`, `include/ResponseParser.h`), and the session
  (`CUpdateCompositionEditSession`) applies the copy. Where the session is granted at once
  (most applications; Chromium's text store grants a lock at once unless it already holds
  one) it runs inside the request, before anything else is sent, and reads what it read
  before. Not yet seen in an application that grants it late.
- **Test** (`test\TestIpcConcurrency\run.bat [client-folder] [--read-late]`, x64, VS 2022
  Build Tools): the real server's dispatch (`Run()` without `Start()`) with a stand-in for
  Rime that answers every key with a text naming its session and key, on a pipe of the
  test's own; DaoHuiServer is never touched. The clients are compiled from their sources
  and read every answer with the real `ResponseParser`. Before the fix: 6 failed (a key
  while another application's key, caret move or new session came in; a new session's
  client name; the next key after a client gave up got that client's answer; four
  applications typing at once, nothing held: 9 of 800 keys without their own answer).
  After: all pass, also with the client of 0.17.4.19/0.17.4.20 (`git archive 04a7bb7
  WeaselIPC`; 0.17.4.21's is the current one). `--read-late` checks what the edit session
  read up to 0.17.4.21: the three front-end checks fail. `test\TestIpcTimeout` still
  passes.

## Busy computers, dead clients, other programs' crashes (0.17.4.23)

On 2026-12-22 the slow log had 129 keys of 100 ms or more in a day, while the server
used 159 s of CPU time in 22 hours. Requests that never reach Rime (`input_pos`) took
as long as keys, on a computer whose 16 processors were all busy (up to 70 threads
waiting for one), partly with programs at "above normal" priority.

- **Priority**: the threads that answer requests, and the thread that owns the
  candidate window, run at `THREAD_PRIORITY_HIGHEST` (10, the base of an "above normal"
  program). The process stays at normal, and so do maintenance and Ctrl+R. Measured
  with 7 ms of work after a pause on that computer (289 samples each): the slowest 1 %
  25 -> 16 ms, the slowest 45 -> 17 ms; 11 and 12 were no better than 10. No sample
  reached 100 ms, so this does not show how much of the slow keys it removes.
- **Slow log**: each line ends with the request's own CPU time and the number of
  sessions, `(cpu 12 ms, 31 sessions)`. Little CPU time in a long request: it waited.
  `tools/rsi.py` and `tools/doctor.py` of rime-asus-zhuyin read it.
- **Dead clients**: an application that is killed never ends its session, and stock kept
  it until the server stopped (210 sessions with 30 applications running; at most 678
  that day). The server now holds a handle to each client's process and, after a new
  session has its answer, removes up to four sessions whose process has ended. Sessions
  of running applications are never touched, however long they are idle.
- **Crashes**: the text service set the process-wide unhandled exception filter, wrote a
  dump for a crash anywhere in the application (that day: in `chrome.dll` and in
  `tcl86t.dll`, both in files named `...-daohui.dll-...dmp`) and ended the process, so
  the application's own crash handler never ran. Now it writes one only when this DLL
  is on the crashed stack, always passes the crash on to the filter that was there
  before, and takes its filter back when it is unloaded.
- **Tests**: `test\TestIpcConcurrency\run.bat` (new: a killed process, the priority, the
  CPU time; 4 checks fail with 0.17.4.22's server), `test\TestDeadSession\run.bat` (the
  clean-up in the handler the server is built with, on a real `rime.dll` and the packaged
  schema: what another application is typing survives it; run after `build_daohui.bat` and
  `package_daohui_data.py --smoke`) and `test\TestCrashFilter\run.bat` (the built
  `daohuix64.dll` in processes of its own; all 3 fail with the old DLL).

## librime 1.19.0 (0.17.4.24)

1.13.1 (Weasel 0.17.4's) until 0.17.4.23. Same data, same settings; only `rime.dll` and
what depended on how the old one behaved:

- **Why**: librime-lua ran a full Lua collection for every key and six for Enter. With the
  user's learned data and 21 sessions, on a busy computer, CPU time per key went from
  22.7 to 8.2 ms, keys over 50 ms from 247-398 to 2-4 of 5,041, Enter from 68 to 38 ms
  (`tools/compare_librime.py` of rime-asus-zhuyin, both versions side by side, 3 rounds).
- **Collections**: now librime-lua leaves its garbage for one long collection in 256;
  `asus_translate.lua` collects at each commit instead.
- **OpenCC 1.4** reads a table at its first lookup: `asus_shared.lua` looks something up
  when it opens one, or the first `pyth` typed waited 290 ms.
- **Logs**: `rime.daohui.<yyyymmdd-hhmmss>.<pid>.INFO.log`, lines `[time] [app] [error]
  [file:line] message`. The week-old clean-up still matches them.
- **`sync_dir`**: this librime writes `<user folder>\sync` into `installation.yaml` by
  itself; `asus_sync.lua` and the settings app count that as not set.
- **Learned data**: the same LevelDB files, read identically by both versions, also after
  1.19.0 has written to them, so going back to an older DaoHui keeps them.
- **Forgetting**: sessions now share one clock for how old a learned word is (upstream
  7dc0efb), so words fade sooner. DaoHui's own learning, the default, has its own and
  loses nothing: 33 of 38 taught words were still first after 240 other sentences, with
  either version. With it turned off, librime's own: 28 of 38 before, 22 now.
- **Compiled files** (`<user folder>\build`): 1.19.0 refuses the prism of 1.13.1 (format
  3.0; it writes 5.0), and without a prism every key goes to the application as it is.
  Nothing but a deployment compiles them again (stock has the server's
  `start_maintenance` in `#if 0`), and the installer deploys only for the account that
  runs it: another account on the computer, or a standard user whose administrator
  installed the update, could not have typed Chinese. So the deployer writes its librime's
  version into `build\daohui_engine.txt`, and a server that starts and finds another
  one there, none, or files compiled since by an older DaoHui, starts a deployment as the
  menu does; after three in a row that failed it leaves it to the user
  (`include/DeployedEngine.h`, `test\TestDeployedEngine\run.bat`).
- **Another program's deployer**: `_IsDeployerRunning` tried to create the deployer's
  mutex and took "access denied" for "not running": that is what the server gets while the
  installer's deployer runs elevated. It only looks now.

## Updates that replace every program (0.17.4.24)

The update to 0.17.4.23 on the user's busy computer registered the new version and left
`DaoHuiServer.exe` and `rime.dll` of 0.17.4.22 in place (2026-12-23): `/quit` gave up
after a second, and the installer skipped every file it could not overwrite
(`SetOverwrite try`) without a word.

- **`/quit`** tries for ten seconds, and its exit code says whether the server was asked
  (`include/ServerControl.h`). A server that takes another one's place waits for it to end.
- **Installer** (`output\files_in_use.nsh`): waits until the server's file is free, ends
  the server when it does not answer, and renames a program that is still in use (Windows
  allows that) to put the new one in its place. If a file cannot be replaced even so,
  it says which, returns 3 and keeps the old version registered, so the update is offered
  again.
- **Data**: `build_daohui.bat installer` first runs `check_data.ps1`: only the package that
  passed `package_daohui_data.py --check`, unchanged, goes into an installer.
- **Tests**: `test\TestInstaller\run.bat` (a small installer with the same functions
  against a server that obeys, ends late, never answers, refuses, or is loaded by another
  program; the old way must fail), `test\TestIpcTimeout\run.bat` (`/quit` while all pipes
  are taken).

## The update test on GitHub (`.github/workflows/update-test.yml`)

`test\TestUpdate\update_test.py` installs two released versions on GitHub's Windows, runs
the new installer over them (over a server that never answers, and while the engine's file
is locked), and types 你好 through the server's pipe before and after; then the same with
the files of the old engine that another account would have; then it uninstalls. Both of the
problems above came through every other test here. It refuses to run anywhere else.
Before a release: put the installer in a **draft** release `v<version>`, push the commit as
the branch `check/<version>`, and publish only when it has passed.

## Building

Requirements (already on the development machine):

- Visual Studio 2022 Build Tools: MSVC 14.44 (v143), ATL, Windows SDK 10.0.26100. MFC is
  not needed (`include/afxres.h` shim).
- Boost 1.84 headers at `D:\src\deps\boost_1_84_0` (override with `BOOST_ROOT`) and in
  its `stage\lib`: `libboost_{serialization,wserialization,thread,chrono}-vc143-mt-s-{x32,x64}-1_84.lib`.
  b2 does not recognise MSVC 14.44, so these were compiled directly with `cl`
  (`D:\src\deps\build_ser.bat`, `build_thread.bat`, `build_lib.bat`).
- librime: headers in `include/` (committed, from librime 1.17.0; the `RimeApi` and
  `RimeLeversApi` function tables are append-only and identical up to `change_page`,
  the last member used here) and the x64 `rime.dll` 1.19.0 in `output\` (not committed:
  `dist\lib\rime.dll` of `rime-1.19.0-Windows-msvc-x64.7z` from librime's releases,
  SHA-256 of the archive `bbe49f59…06e124`; lua, octagram and predict are inside).
  `lib64\rime.lib` is generated from it: delete it when `rime.dll` changes.
- Data in `output\data` (not committed except `weasel.yaml` and `preview/`): the stock
  Weasel 0.17.4 shared data (`*.yaml`, `essay.txt`, `opencc/`).
- `output\rime-install.bat` (plum's installer script, not committed).

Build (only builds; never installs, registers or starts anything):

```
cmd /c "D:\src\daohui\build_daohui.bat"            :: incremental
cmd /c "D:\src\daohui\build_daohui.bat" rebuild    :: clean rebuild
cmd /c "D:\src\daohui\build_daohui.bat" installer  :: also run makensis on output\install.nsi
```

Run it by full path (the shell sets `NoDefaultCurrentDirectoryInExePath`; the script
clears it). It renders `weasel.props` (version `0.17.4.<commits since 0.17.4>`, override
with `DAOHUI_BUILD`), builds `Release|x64` (WeaselTSF, WeaselIME, WeaselServer,
WeaselDeployer) and `Release|Win32` (WeaselTSF, WeaselIME, WeaselSetup), and copies
`LICENSE.txt` and `README.md` (as `README.txt`) to `output\`. Logs:
`msbuild\daohui_x64.log`, `msbuild\daohui_x86.log`.

Outputs in `output\`: `daohuix64.dll`, `daohui.dll`, `daohuix64.ime`, `daohui.ime`,
`DaoHuiServer.exe`, `DaoHuiDeployer.exe`, `DaoHuiSetup.exe`.

Not built: Win32 `DaoHuiServer.exe`/`DaoHuiDeployer.exe` (no 32-bit librime here; the
installer is x64-only), ARM/ARM64 binaries, the test projects.

Build fix: the WeaselIME project now puts its import library/`.exp` in its intermediate
directory, because the TSF and IME targets share a base name per platform and a
parallel build failed with `LNK1104 … daohuix64.exp`.

## Installer (NSIS)

`output\install.nsi` builds `output\archives\daohui-<PRODUCT_VERSION>-installer.exe`
(`build_daohui.bat installer`, or `makensis /DDAOHUI_VERSION=0.17.4 /DDAOHUI_BUILD=<n>
/DPRODUCT_VERSION=0.17.4.<n> output\install.nsi`). It is x64-only (quits on 32-bit
Windows), installs to `Program Files\DaoHui\daohui-<version>`, runs `DaoHuiSetup.exe`
(copies `daohui.dll` into System32/SysWOW64 and registers the new CLSID/profile),
deploys with `DaoHuiDeployer.exe /deploy`, adds the `DaoHuiServer` Run value and starts
the server. Uninstall only removes DaoHui's own registry keys and files.

An update asks nothing (0.17.4.14; stock Weasel asked at every update): no licence or
folder page and no "uninstall the old version first" box when DaoHui is installed
(`$Upgrading`); no schema-menu or style dialog (`/deploy`, not `/install`, which showed
them whenever the user folder had no record of them); the "check for updates
automatically?" question only when `HKCU\Software\DaoHui\Updates\CheckForUpdates` is not
set yet (a silent install sets it to 1; stock set 0); and no reboot prompt:
`DaoHuiSetup` renames a `daohui.dll` that applications have loaded and installs the new
one beside it, applications opened from then on load the new one (the finish page says
so), the renamed file goes at the next restart. A silent install (`/S`, which the
appcasts pass as `sparkle:installerArguments`) runs `DaoHuiSetup /t` (stock `/s`
registered the text service as Simplified Chinese). The deployer's dialogs say 確定
(stock: 中).

Before shipping: replace the icons in `resource/`, publish `update/appcast.xml` (with an
`<item>` per release) to the URL above, and decide whether to sign the binaries.
