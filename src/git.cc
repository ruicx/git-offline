/** @file git.cc
 * @brief Run Git without a shell and isolate protocol stdout.
 */
#include "git.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
extern char** environ;
#endif

namespace git_offline {
namespace {
#ifdef _WIN32
/** @brief Quote one UTF-8 argument using Windows backslash rules. */
std::wstring Quote(const std::string& arg) {
  int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, arg.c_str(), -1,
                              nullptr, 0);
  if (!n) throw std::runtime_error("Invalid UTF-8 Git argument");
  std::wstring wide(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, arg.c_str(), -1, wide.data(), n);
  wide.pop_back();
  std::wstring result = L" \"";
  size_t slashes = 0;
  for (auto c : wide) {
    if (c == L'\\') {
      ++slashes;
      continue;
    }
    result.append(c == L'"' ? 2 * slashes + 1 : slashes, L'\\');
    slashes = 0;
    result += c;
  }
  return result.append(2 * slashes, L'\\') + L'"';
}

/** @brief Redirect child output to a local temporary file. */
int Run(const std::vector<std::string>& args, FILE* output) {
  std::wstring cmd = L"git.exe";
  for (const auto& arg : args) cmd += Quote(arg);
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
  const auto handle = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(output)));
  if (!DuplicateHandle(GetCurrentProcess(), handle, GetCurrentProcess(),
                       &si.hStdOutput, 0, TRUE, DUPLICATE_SAME_ACCESS))
    throw std::runtime_error("Cannot redirect Git output");
  PROCESS_INFORMATION proc{};
  BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, 0,
                           nullptr, nullptr, &si, &proc);
  CloseHandle(si.hStdOutput);
  if (!ok) throw std::runtime_error("Cannot start git.exe");
  CloseHandle(proc.hThread);
  DWORD status = 1;
  WaitForSingleObject(proc.hProcess, INFINITE);
  GetExitCodeProcess(proc.hProcess, &status);
  CloseHandle(proc.hProcess);
  return static_cast<int>(status);
}
#else
/** @brief Redirect child output without passing protocol stdin to Git. */
int Run(const std::vector<std::string>& args, FILE* output) {
  std::vector<char*> argv{const_cast<char*>("git")};
  for (const auto& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
  argv.push_back(nullptr);
  posix_spawn_file_actions_t actions;
  if (posix_spawn_file_actions_init(&actions))
    throw std::runtime_error("Cannot prepare Git");
  pid_t pid;
  const bool failed =
      posix_spawn_file_actions_addclose(&actions, STDIN_FILENO) ||
      posix_spawn_file_actions_adddup2(&actions, fileno(output),
                                       STDOUT_FILENO) ||
      posix_spawnp(&pid, "git", &actions, nullptr, argv.data(), environ);
  posix_spawn_file_actions_destroy(&actions);
  if (failed) throw std::runtime_error("Cannot start git");
  int status;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR) throw std::runtime_error("Cannot wait for git");
  }
  return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
#endif
}  // namespace

/** @brief Avoid the Windows CRT temporary file at the drive root. */
static FILE* OpenScratch() {
#ifdef _WIN32
  wchar_t dir[MAX_PATH + 1], path[MAX_PATH + 1];
  DWORD n = GetTempPathW(MAX_PATH, dir);
  if (!n || n >= MAX_PATH || !GetTempFileNameW(dir, L"gof", 0, path))
    return nullptr;
  FILE* file = nullptr;
  if (_wfopen_s(&file, path, L"w+bD") != 0) DeleteFileW(path);
  return file;
#else
  return std::tmpfile();
#endif
}

/** @brief Limit nested Git commands to the installed offline transport. */
void OfflineOnly() {
#ifdef _WIN32
  if (_putenv_s("GIT_ALLOW_PROTOCOL", "offline") ||
      _putenv_s("GIT_NO_LAZY_FETCH", "1"))
#else
  if (setenv("GIT_ALLOW_PROTOCOL", "offline", 1) ||
      setenv("GIT_NO_LAZY_FETCH", "1", 1))
#endif
    throw std::runtime_error("Cannot restrict Git protocols");
}

/** @brief Keep stdout available to the remote helper. */
std::string Git(const std::vector<std::string>& args) {
  std::unique_ptr<FILE, decltype(&std::fclose)> output(OpenScratch(),
                                                       std::fclose);
  if (!output) throw std::runtime_error("Cannot create temporary Git output");
  if (Run(args, output.get()) != 0)
    throw std::runtime_error("git " + args.at(0) + " failed");
  std::rewind(output.get());
  std::string data;
  char buf[8192];
  while (auto n = std::fread(buf, 1, sizeof(buf), output.get()))
    data.append(buf, n);
  if (std::ferror(output.get()))
    throw std::runtime_error("Cannot read Git output");
  while (!data.empty() && (data.back() == '\n' || data.back() == '\r'))
    data.pop_back();
  return data;
}
}  // namespace git_offline
