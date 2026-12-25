// TestDeployedEngine.cpp - when does the server have the user's files compiled
// again by itself? (include\DeployedEngine.h)
//
// Files in a folder of the test's own; no librime, no DaoHui.
// TestDeployedEngine <folder> [never|always]: with "never" or "always" the
// answer is that, whatever the files say, to show that the checks can fail.
// Build and run: test\TestDeployedEngine\run.bat. Exit code 0: all passed.
#include <windows.h>
#include <DeployedEngine.h>
#include <cstdio>

namespace fs = std::filesystem;
static int failures = 0;
static std::wstring mutant;

static bool Needs(const fs::path& user, const char* version) {
  if (mutant == L"never")
    return false;
  if (mutant == L"always")
    return true;
  return daohui::NeedsDeployment(user, version);
}

static void Check(bool ok, const char* what) {
  std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
  failures += !ok;
}

int wmain(int argc, wchar_t** argv) {
  if (argc < 2)
    return 2;
  mutant = argc > 2 ? argv[2] : L"";
  const fs::path user = fs::path(argv[1]) / L"\u8f38\u5165\u6cd5",  // 輸入法
      build = user / L"build", prism = build / L"asus_zhuyin.prism.bin";
  fs::remove_all(user);
  const char *kOld = "1.13.1", *kNew = "1.19.0";
  Check(Needs(user, kNew), "nothing was ever deployed (another account)");

  fs::create_directories(build);
  std::ofstream(prism) << "Rime::Prism/3.0";
  Check(Needs(user, kNew), "deployed by an older DaoHui, which leaves no note");

  daohui::NoteDeployment(user, kNew, true);
  Check(!Needs(user, kNew), "deployed by this librime");
  Check(Needs(user, "1.20.0"), "a newer librime comes");
  Check(Needs(user, kOld), "an older librime comes back");
  Check(Needs(user, "1.19.0.1"), "a version that only begins the same");

  const auto now = fs::last_write_time(daohui::EngineNote(user));
  fs::last_write_time(prism, now + std::chrono::seconds(20));
  Check(!Needs(user, kNew), "a file written while the deployer finished");
  fs::last_write_time(prism, now + std::chrono::hours(2));
  Check(Needs(user, kNew), "an older DaoHui deployed after that");
  fs::last_write_time(prism, now - std::chrono::hours(2));
  Check(!Needs(user, kNew), "a file that needed no compiling");

  daohui::NoteDeployment(user, kNew, false);
  Check(Needs(user, kNew), "a deployment failed: another try");
  daohui::NoteDeployment(user, kNew, false);
  Check(Needs(user, kNew), "...and another");
  daohui::NoteDeployment(user, kNew, false);
  Check(!Needs(user, kNew), "...but not at every start for good");
  Check(Needs(user, "1.20.0"), "a new librime tries again");
  daohui::NoteDeployment(user, kNew, true);
  daohui::NoteDeployment(user, kNew, false);
  Check(Needs(user, kNew), "after a success the count starts again");

  daohui::NoteDeployment(user, kOld, true);
  Check(daohui::ReadEngineNote(user) == kOld && Needs(user, kNew),
        "the note names the librime that compiled them");
  fs::remove_all(build);
  Check(Needs(user, kOld), "the build folder was deleted");
  fs::remove_all(user);
  std::printf("%s: %d failed\n", failures ? "FAILED" : "PASSED", failures);
  return failures ? 1 : 0;
}
