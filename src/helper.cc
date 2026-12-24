/** @file helper.cc
 * @brief Git remote helper for a single main branch.
 */
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include "git.h"
#include "media.h"

namespace {
/** @brief Require one operation per batch until multi-ref support is ready. */
void EndBatch() {
  std::string line;
  if (!std::getline(std::cin, line) || !line.empty())
    throw std::runtime_error("Expected a single main branch");
}

/** @brief Dispatch protocol messages with all diagnostics on stderr. */
void Serve(const std::filesystem::path& url) {
  std::string line;
  bool preview = false;
  while (std::getline(std::cin, line) && !line.empty()) {
    if (line == "capabilities") {
      std::cout << "fetch\npush\noption\n\n";
    } else if (line.rfind("option ", 0) == 0) {
      if (line == "option dry-run true") {
        preview = true;
        std::cout << "ok\n";
      } else {
        std::cout << "unsupported\n";
      }
    } else if (line == "list" || line == "list for-push") {
      auto tip = git_offline::Head(url);
      if (!tip.empty())
        std::cout << tip << " refs/heads/main\n@refs/heads/main HEAD\n";
      std::cout << '\n';
    } else if (line.rfind("fetch ", 0) == 0) {
      std::string next;
      while (std::getline(std::cin, next) && next == line) {
      }
      if (!std::cin || !next.empty())
        throw std::runtime_error("Expected only main in fetch batch");
      git_offline::Fetch(url, line.substr(6, line.find(' ', 6) - 6));
      std::cout << '\n';
    } else if (line == "push refs/heads/main:refs/heads/main") {
      EndBatch();
      git_offline::Publish(url, preview);
      std::cout << "ok refs/heads/main\n\n";
    } else {
      throw std::runtime_error("Unsupported helper request: " + line);
    }
    std::cout.flush();
  }
}
}  // namespace

/** @brief Accept the address passed by Git after the offline:: prefix. */
#ifdef _WIN32
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
  if (argc != 3) return 2;
  try {
    git_offline::OfflineOnly();
    Serve(std::filesystem::path(argv[2]));
  } catch (const std::exception& e) {
    std::cerr << "git-remote-offline: " << e.what() << '\n';
    return 1;
  }
  return 0;
}
