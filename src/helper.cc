/** @file helper.cc
 * @brief Git remote helper for offline branch batches.
 */
#include <filesystem>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>

#include "git.h"
#include "media.h"

namespace {
/** @brief Gather a complete batch before importing or publishing anything. */
std::set<std::string> Batch(std::string line, bool push) {
  std::set<std::string> values;
  do {
    if (push) {
      const auto colon = line.find(':');
      if (line.rfind("push refs/heads/", 0) != 0 ||
          colon == std::string::npos ||
          line.substr(5, colon - 5) != line.substr(colon + 1))
        throw std::runtime_error("Expected same-name branch push");
      values.insert(line.substr(colon + 1));
    } else {
      if (line.rfind("fetch ", 0) != 0)
        throw std::runtime_error("Expected fetch request");
      values.insert(line.substr(6, line.find(' ', 6) - 6));
    }
    if (!std::getline(std::cin, line))
      throw std::runtime_error("Incomplete request batch");
  } while (!line.empty());
  return values;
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
      auto branches = git_offline::Advertise(url);
      for (const auto& [ref, tip] : branches.refs)
        std::cout << tip << " " << ref << '\n';
      if (!branches.head.empty())
        std::cout << "@" << branches.head << " HEAD\n";
      std::cout << '\n';
    } else if (line.rfind("fetch ", 0) == 0) {
      git_offline::Fetch(url, Batch(line, false));
      std::cout << '\n';
    } else if (line.rfind("push ", 0) == 0) {
      auto refs = Batch(line, true);
      git_offline::Publish(url, refs, preview);
      for (const auto& ref : refs) std::cout << "ok " << ref << '\n';
      std::cout << '\n';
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
