"""A real update on a real Windows: install a released DaoHui, type with it, run
the new installer over it in the ways that have gone wrong, and type again.

    python test/TestUpdate/update_test.py <folder with the installers> <older> <old> <new>
    e.g. ... installers 0.17.4.22 0.17.4.23 0.17.4.24

It installs and removes an input method and ends its server, so it runs only on
GitHub's machines (.github/workflows/update-test.yml) and refuses to anywhere
else. The other tests in test\ have stand-ins for the server, the installer or
the engine; both of these came through all of them:

* 2026-12-23: the old server had not ended in time, and the installer left its
  program and its engine in place without a word.
* 2026-12-24: librime 1.19.0 cannot read the prism of 1.13.1. An account whose
  files the installer had not deployed could type no Chinese.

Typing goes through the server's pipe, as the text service does it.
Exit code 0: all checks passed.
"""
from __future__ import annotations

import ctypes as C
import ctypes.wintypes as W
import getpass
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import winreg
from pathlib import Path

APP = r"SOFTWARE\WOW6432Node\DaoHui"
UNINSTALL = r"SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\DaoHui"
SERVER = "DaoHuiServer.exe"
PROGRAMS = (SERVER, "DaoHuiDeployer.exe", "DaoHuiSetup.exe", "daohui.dll", "daohuix64.dll")
USER = Path(os.environ["APPDATA"]) / "DaoHui"
NOTE = USER / "build" / "daohui_engine.txt"  # include/DeployedEngine.h
LOGS = Path(os.environ["TEMP"]) / "rime.daohui"
ENTER, CTRL_ENTER = 0xFF0D, 0xFF0D | 4 << 16  # keycode | modifiers << 16 (include/KeyEvent.h)
HELLO_KEYS, HELLO = [*map(ord, "su3cl3"), ENTER], "\u4f60\u597d"  # 你好
WORD = "kubectl"
# Enter can return the letters as typed even before teaching (raw keys).
# Ask for a completion, so a passing test requires the missing suffix.
TAB = 0xFF09
COMPLETE = [*map(ord, "kube"), TAB, TAB]
BUILT_IN = re.compile(rb"(?<![0-9]\0)((?:[0-9]\0){1,3}(?:\.\0(?:[0-9]\0){1,5}){3})(?![0-9]\0|\.\0)")

k32 = C.WinDLL("kernel32", use_last_error=True)
k32.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, W.LPVOID, W.DWORD, W.DWORD, W.HANDLE]
k32.CreateFileW.restype = W.HANDLE
k32.OpenProcess.argtypes, k32.OpenProcess.restype = [W.DWORD, W.BOOL, W.DWORD], W.HANDLE
k32.CloseHandle.argtypes = [W.HANDLE]
k32.WriteFile.argtypes = k32.ReadFile.argtypes = [W.HANDLE, C.c_void_p, W.DWORD, C.POINTER(W.DWORD), C.c_void_p]
k32.SetNamedPipeHandleState.argtypes = [W.HANDLE, C.POINTER(W.DWORD), C.c_void_p, C.c_void_p]
nt = C.WinDLL("ntdll")
nt.NtSuspendProcess.argtypes = nt.NtResumeProcess.argtypes = [W.HANDLE]
INVALID = W.HANDLE(-1).value

failures = 0


def check(ok: bool, what: str, detail: object = "") -> bool:
    global failures
    failures += not ok
    print(f"  {'ok  ' if ok else 'FAIL'}  {what}" + (f"  [{detail}]" if detail != "" else ""), flush=True)
    return ok


# --- the server's pipe (include/WeaselIPC.h, include/PipeChannel.h) -----------
ECHO = 0x8001
START_SESSION, END_SESSION, KEY = ECHO + 1, ECHO + 2, ECHO + 3
BUFFER = 64 * 1024


class Pipe:
    def __enter__(self):
        name, end = rf"\\.\pipe\{getpass.getuser()}\DaoHuiNamedPipe", time.monotonic() + 5
        while True:
            self.h = k32.CreateFileW(name, 0xC0000000, 0, None, 3, 0, None)
            if self.h != INVALID:
                break
            if C.get_last_error() != 231 or time.monotonic() > end:  # (231: every pipe is taken)
                raise OSError(C.get_last_error(), "no server")
            time.sleep(0.05)
        k32.SetNamedPipeHandleState(self.h, C.byref(W.DWORD(2)), None, None)  # (message mode)
        return self

    def __exit__(self, *_):
        k32.CloseHandle(self.h)

    def ask(self, command: int, wparam: int = 0, lparam: int = 0, body: str = "") -> tuple[int, str]:
        data = struct.pack("<III", command, wparam, lparam)
        if body:
            data = (data + body.encode("utf-16-le")).ljust(BUFFER, b"\0")
        n = W.DWORD()
        if not k32.WriteFile(self.h, data, len(data), C.byref(n), None):
            raise OSError(C.get_last_error(), "write")
        reply = C.create_string_buffer(BUFFER + 4)
        if not k32.ReadFile(self.h, reply, len(reply), C.byref(n), None):
            raise OSError(C.get_last_error(), "read")
        raw = reply.raw[:n.value]
        return struct.unpack_from("<I", raw)[0], raw[4:].decode("utf-16-le", "replace").split("\0")[0]


def type_once(keys: list[int] = HELLO_KEYS) -> str:
    """What the server sends to a (new) application for the last of `keys`."""
    with Pipe() as p:
        session, _ = p.ask(START_SESSION, body="action=session\nsession.client_app=update_test.exe\n"
                                               "session.client_type=tsf\n.\n")
        if not session:
            return "(no session: the server is being deployed)"
        taken, answer = 1, ""
        for k in keys:
            taken, answer = p.ask(KEY, k, session)
        p.ask(END_SESSION, 0, session)
        m = re.search(r"^commit=(.*)$", answer, re.M)
        return m.group(1) if m else f"(nothing; the last key was {'taken' if taken else 'not taken'})"


def typed(want: str = HELLO, seconds: float = 90) -> str:
    """type_once() until it gives `want` or the time is over."""
    end, got = time.monotonic() + seconds, ""
    while True:
        try:
            got = type_once()
        except OSError as e:
            got = f"({e})"
        if got == want or time.monotonic() > end:
            return got
        time.sleep(1)


# --- programs, files, registry --------------------------------------------------
def pids(image: str = SERVER) -> list[int]:
    out = subprocess.run(["tasklist", "/FI", f"IMAGENAME eq {image}", "/NH", "/FO", "CSV"], capture_output=True).stdout
    return [int(m) for m in re.findall(rb'^"[^"]+","(\d+)"', out, re.M)]


def on_process(function, pid: int) -> None:
    h = k32.OpenProcess(0x0800, False, pid)  # PROCESS_SUSPEND_RESUME
    if not h or function(h) != 0:
        raise OSError(f"cannot suspend or resume {pid}")
    k32.CloseHandle(h)


def registered(key: str = UNINSTALL, name: str = "DisplayVersion") -> str:
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, key) as k:
            return winreg.QueryValueEx(k, name)[0]
    except OSError:
        return ""


def root() -> Path:
    return Path(registered(APP, "WeaselRoot"))


def versions() -> dict[str, str]:
    """What each program says it is."""
    out = {}
    for name in (*PROGRAMS, "rime.dll"):
        p = root() / name
        found = {m.decode("utf-16-le") for m in BUILT_IN.findall(p.read_bytes())} if p.exists() else {"missing"}
        out[name] = "/".join(sorted(found - {"127.0.0.1"}))
    return out


def prism() -> str:
    p = USER / "build" / "asus_zhuyin.prism.bin"
    return p.read_bytes()[:16].split(b"\0")[0].decode() if p.exists() else "missing"


def note() -> str:
    return NOTE.read_text(encoding="utf-8").strip() if NOTE.exists() else ""


def install(folder: Path, version: str, meanwhile=None) -> int:
    """Run an installer as the automatic update does; its exit code."""
    start = time.monotonic()
    p = subprocess.Popen([str(folder / f"daohui-{version}-installer.exe"), "/S"])
    while p.poll() is None and time.monotonic() - start < 400:
        if meanwhile and meanwhile():
            meanwhile = None
        time.sleep(0.2)
    if p.poll() is None:
        p.kill()
        print("  (the installer did not end; killed)")
        return -1
    print(f"  (installer {version}: exit code {p.returncode} after {time.monotonic() - start:.0f} s)", flush=True)
    return p.returncode


def server(seconds: float = 20) -> int:
    """The running server; started as at the next sign-in if there is none
    (the installer asks Explorer to, and there may be no Explorer here)."""
    end = time.monotonic() + seconds
    while not pids() and time.monotonic() < end:
        time.sleep(0.5)
    if not pids():
        print("  (started here: no Explorer did it)")
        subprocess.Popen([str(root() / SERVER)], cwd=root())
        time.sleep(3)
    return pids()[0]


def quit_server() -> bool:
    code = subprocess.run([str(root() / SERVER), "/quit"], timeout=60).returncode
    end = time.monotonic() + 15
    while pids() and time.monotonic() < end:
        time.sleep(0.2)
    return code == 0 and not pids()


def new_log_errors(since: float) -> list[str]:
    """Error lines of the engine, but for the language model, which is a
    download of its own."""
    out = []
    for p in LOGS.glob("rime.daohui.*.log"):
        if p.stat().st_mtime >= since:
            out += [l for l in p.read_text(encoding="utf-8", errors="replace").splitlines()
                    if re.match(r"[EF]\d{8} |\[[^\]]+\] \[[^\]]*\] \[(error|critical)\]", l)
                    and "wanxiang-lts" not in l and "octagram" not in l]
    return sorted(set(out))


def check_typing() -> None:
    got = typed()
    check(got == HELLO, "types Chinese", got)


def half_replaced(folder: Path, old: str) -> int:
    """Install `old` over a server that is too slow to end, as on a busy
    computer: it goes on when the files have been copied."""
    slow = server()
    on_process(nt.NtSuspendProcess, slow)

    def goes_on_too_late() -> bool:
        if registered() != old:
            return False
        on_process(nt.NtResumeProcess, slow)
        return True
    return install(folder, old, goes_on_too_late)


def main() -> int:
    sys.stdout.reconfigure(encoding="utf-8")
    if os.environ.get("GITHUB_ACTIONS") != "true" or os.environ.get("RUNNER_ENVIRONMENT") != "github-hosted":
        print("This installs and removes an input method: only on GitHub's own machines.")
        return 2
    folder, older, old, new = Path(sys.argv[1]).resolve(), *sys.argv[2:5]

    print(f"1. {older}, new on this computer")
    check(install(folder, older) == 0 and registered() == older, "installed", registered())
    server()
    check_typing()

    print(f"2. The way it was: {old} over a server that is slow to end (these checks notice that)")
    half_replaced(folder, old)
    v = versions()
    check(registered() == old and v[SERVER] == older, f"{old} is registered, the server is still {older}",
          f"{registered()}: {v}")
    subprocess.run(["taskkill", "/F", "/IM", SERVER], capture_output=True)

    print(f"3. {new} while something keeps the engine's file from being replaced")
    lock = k32.CreateFileW(str(root() / "rime.dll"), 0x80000000, 1, None, 3, 0, None)  # (others may only read)
    code = install(folder, new)
    k32.CloseHandle(lock)
    v = versions()
    check(code == 3 and registered() == old, "says so (exit code 3) and stays registered as the old version",
          f"{code}, {registered()}: {v}")
    server()
    check_typing()
    check(quit_server(), "/quit ends the server")

    print(f"4. {old} again, now completely")
    check(install(folder, old) == 0, "installed")
    v = versions()
    check(all(v[p] == old for p in PROGRAMS), "every program is of this version", v)
    server()
    check_typing()
    first = type_once(COMPLETE)
    taught = type_once([*map(ord, WORD), CTRL_ENTER])
    got = type_once(COMPLETE)
    check(first != WORD and taught == got == WORD, "learns to complete a word", f"{first}, taught {taught}: {got}")
    old_engine, old_prism = v["rime.dll"], prism()
    saved = Path(os.environ["TEMP"]) / "build-of-the-old-engine"
    shutil.rmtree(saved, ignore_errors=True)
    shutil.copytree(USER / "build", saved, ignore=shutil.ignore_patterns(NOTE.name))

    print(f"5. {new} over a server that never answers")
    dead = server()
    on_process(nt.NtSuspendProcess, dead)
    began = time.time()
    code = install(folder, new)
    v = versions()
    check(code == 0 and registered() == new, "installed", f"{code}, {registered()}")
    check(all(v[p] == new for p in PROGRAMS), "every program is of this version", v)
    check(v["rime.dll"] != old_engine, "a new engine", f"{old_engine} -> {v['rime.dll']}")
    check(dead not in pids(), "the old server has ended")
    check(v["rime.dll"].startswith(note() or "?"), "deployed by the new engine", f"{note()}, {old_prism} -> {prism()}")
    server()
    check_typing()
    got = type_once(COMPLETE)
    check(got == WORD, "still knows what it was taught", got)
    errors = new_log_errors(began)
    check(not errors, "no error in the engine's log", errors[:4] or "")

    print("6. An account the installer did not deploy for: files of the old engine")
    check(quit_server(), "/quit ends the server")
    engine = note()

    def old_files(with_note: bool) -> None:
        shutil.rmtree(USER / "build")
        shutil.copytree(saved, USER / "build")
        if with_note:
            # Match NoteDeployment's binary LF. A text-mode CRLF leaves a
            # literal CR in ReadEngineNote, correctly triggering a rebuild.
            NOTE.write_bytes((engine + "\n").encode("utf-8"))
            check(NOTE.read_bytes() == (engine + "\n").encode() and prism() == old_prism,
                  "old files with an exact new-engine marker", prism())
    old_files(with_note=True)  # what the note says is believed
    server(seconds=0)
    got = typed(seconds=8)
    check(got != HELLO and prism() == old_prism,
          "with a note that is not true: no Chinese (the typing check notices)", f"{got}, {prism()}")
    check(quit_server(), "/quit ends the server")
    old_files(with_note=False)
    server(seconds=0)
    got = typed()
    check(got == HELLO and note() == engine, "the server has them compiled again by itself, and types Chinese",
          f"{got}, {note()}, {prism()}")
    noted = NOTE.stat().st_mtime_ns
    check(quit_server(), "/quit ends the server")
    server(seconds=0)
    got = typed(seconds=15)
    time.sleep(5)
    check(got == HELLO and NOTE.stat().st_mtime_ns == noted and not pids("DaoHuiDeployer.exe"),
          "the next start does not deploy again", got)

    print("7. Uninstall while the server runs")
    program = root()
    shutil.copy(program / "uninstall.exe", os.environ["TEMP"])
    subprocess.run(f'"{os.environ["TEMP"]}\\uninstall.exe" /S _?={program}', timeout=200)
    check(not pids() and not (program / SERVER).exists() and not registered(), "server, programs and entry are gone")
    check((USER / "asus_learn.userdb" / "CURRENT").exists(), "what the user taught it is kept")

    print(f"{'FAILED' if failures else 'PASSED'}: {failures} failed")
    if failures:
        for p in sorted(LOGS.glob("*.log"), key=lambda p: p.stat().st_mtime)[-3:]:
            print(f"--- {p.name}\n" + "\n".join(p.read_text(encoding="utf-8", errors="replace").splitlines()[-25:]))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
