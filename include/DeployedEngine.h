// DeployedEngine.h
// DaoHui: which librime compiled the files in <user folder>\build.
//
// A librime may not read what another one compiled: for 1.19.0 the prism of
// 1.13.1 is too old, and without it every key goes to the application as it
// is. The installer deploys, but only for the account that runs it. Another
// account on the computer, or a standard user whose administrator installed
// the update, would have been left like that until somebody chose "redeploy".
// So the deployer leaves a note beside the files, and a server that finds
// another librime's (or none) has them compiled again when it starts.
#pragma once

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace daohui {

// After so many deployments in a row that failed, the server no longer starts
// one by itself (a schema of the user's own that cannot be compiled).
constexpr int kDeployAttempts = 3;

inline std::filesystem::path EngineNote(const std::filesystem::path& user_dir) {
  return user_dir / L"build" / L"daohui_engine.txt";
}

// The note: "<librime version>", or "<librime version> failed <how often>".
inline std::string ReadEngineNote(const std::filesystem::path& user_dir) {
  std::ifstream f(EngineNote(user_dir), std::ios::binary);
  std::string line;
  std::getline(f, line);
  return line;
}

// How often in a row a deployment by this librime has failed.
inline int FailedDeployments(const std::string& note,
                             const std::string& version) {
  const std::string failed = version + " failed ";
  return note.compare(0, failed.size(), failed) == 0
             ? std::atoi(note.c_str() + failed.size())
             : 0;
}

// The deployer has finished; ok: everything was compiled.
inline void NoteDeployment(const std::filesystem::path& user_dir,
                           const std::string& version,
                           bool ok) {
  std::string note = version;
  if (!ok)
    note += " failed " +
            std::to_string(
                FailedDeployments(ReadEngineNote(user_dir), version) + 1);
  std::error_code ignored;
  std::filesystem::create_directories(EngineNote(user_dir).parent_path(),
                                      ignored);
  std::ofstream(EngineNote(user_dir), std::ios::binary | std::ios::trunc)
      << note << "\n";
}

// Does the server have to have them compiled again? Also when an older DaoHui,
// whose deployer leaves no note, has done it since.
inline bool NeedsDeployment(const std::filesystem::path& user_dir,
                            const std::string& version) {
  namespace fs = std::filesystem;
  const std::string note = ReadEngineNote(user_dir);
  if (note != version && FailedDeployments(note, version) < kDeployAttempts)
    return true;
  std::error_code ec;
  // (A mapped file's time may be written a little after the deployer's note.)
  const auto noted = fs::last_write_time(EngineNote(user_dir), ec) +
                     std::chrono::minutes(1);
  if (ec)
    return true;
  for (fs::directory_iterator it(EngineNote(user_dir).parent_path(), ec), end;
       !ec && it != end; it.increment(ec)) {
    std::error_code gone;
    if (it->path().extension() == L".bin" &&
        fs::last_write_time(it->path(), gone) > noted && !gone)
      return true;
  }
  return false;
}

}  // namespace daohui
