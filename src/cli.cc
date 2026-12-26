/** @file cli.cc
 * @brief Manage offline media and recursive checkouts.
 */
#include <filesystem>
#include <iostream>
#include <set>
#include <stdexcept>

#include <CLI/CLI.hpp>

#include "git.h"
#include "media.h"
#include "submodules.h"

namespace {
namespace fs = std::filesystem;

/** @brief Avoid creating a checkout on the medium. */
void Clone(const std::string& url, const std::string& destination) {
  if (url.rfind("offline::", 0) != 0)
    throw std::runtime_error("Expected offline:: URL");
  const auto source = fs::u8path(url.substr(9));
  if (!source.is_absolute())
    throw std::runtime_error("Use an absolute offline URL");
  const auto medium = git_offline::MediaRoot(source).parent_path();
  const auto target = fs::weakly_canonical(fs::absolute(
      destination.empty() ? source.filename() : fs::u8path(destination)));
  auto relative = target.lexically_relative(medium);
  if (!relative.empty() && *relative.begin() != "..")
    throw std::runtime_error("Checkout must be outside the medium");
  git_offline::Git({"clone", "--origin", "origin", "--no-recurse-submodules",
                    "--", url, target.u8string()});
  git_offline::UpdatePins("origin", target);
}
}  // namespace

/** @brief Dispatch enhanced operations without changing tracked URLs. */
int main(int argc, char** argv) {
  CLI::App app{"git-offline branch transport"};
  argv = app.ensure_utf8(argv);
  app.require_subcommand(1, 1);
  auto media = app.add_subcommand("media", "Manage offline media");
  media->require_subcommand(1, 1);
  auto init = media->add_subcommand(
      "init", "Initialize a medium, creating missing directories");
  std::string path, remote, branch, destination;
  init->add_option("path", path)->required();
  auto list = media->add_subcommand("list", "List published repositories");
  auto status = media->add_subcommand("status", "Show medium usage");
  auto verify =
      media->add_subcommand("verify", "Verify published bundle contents");
  for (auto cmd : {list, status, verify})
    cmd->add_option("path", path)->required();
  auto clone = app.add_subcommand(
      "clone", "Clone the default branch and restore pinned submodules");
  clone->add_option("url", path)->required();
  clone->add_option("directory", destination);
  auto modules = app.add_subcommand("submodule", "Manage offline dependencies");
  modules->require_subcommand(1, 1);
  auto update =
      modules->add_subcommand("update", "Restore indexed pins recursively");
  update->add_option("--from", remote);
  auto push =
      app.add_subcommand("push", "Publish local branches and dependencies");
  push->add_option("remote", remote)->required();
  auto selected = push->add_option("branch", branch,
                                   "Local branch (default: current branch)");
  bool all = false;
  push->add_flag("--all", all, "Publish all local branches")
      ->excludes(selected);
  bool preview = false, full_history = false, allow_large = false;
  push->add_flag("--allow-large", allow_large,
                 "Override the configured publication size limit");
  push->add_flag("--dry-run", preview);
  auto tips = push->add_flag("--tips-only",
                             "Collect dependencies at branch tips (default)");
  push->add_flag("--full-history", full_history,
                 "Require dependencies throughout reachable history")
      ->excludes(tips);
  auto pull =
      app.add_subcommand("pull", "Integrate a branch then restore submodules");
  pull->add_option("remote", remote);
  pull->add_option("branch", branch, "Source branch (default: main)");
  bool rebase = false, merge = false;
  auto flag = pull->add_flag("--rebase", rebase);
  pull->add_flag("--no-rebase", merge)->excludes(flag);
  CLI11_PARSE(app, argc, argv);
  try {
    git_offline::OfflineOnly();
    if (*init)
      git_offline::Initialize(fs::u8path(path));
    else if (*media)
      git_offline::Inspect(fs::u8path(path), verify->parsed(),
                           status->parsed());
    else if (*clone)
      Clone(path, destination);
    else {
      const auto tree =
          fs::u8path(git_offline::Git({"rev-parse", "--show-toplevel"}));
      remote = git_offline::SelectRemote(remote, tree);
      if (*push) {
        const auto address =
            git_offline::Git({"remote", "get-url", "--push", remote});
        if (address.rfind("offline::", 0) != 0)
          throw std::runtime_error("Expected offline push URL");
        std::set<std::string> refs;
        if (!all)
          refs.insert(branch.empty()
                          ? git_offline::Git({"symbolic-ref", "HEAD"})
                          : "refs/heads/" + branch);
        git_offline::Publish(fs::u8path(address.substr(9)), refs, preview,
                             !full_history, allow_large);
        return 0;
      }
      if (*pull) {
        if (branch.empty()) branch = "main";
        git_offline::Git({"check-ref-format", "refs/heads/" + branch});
        std::cout << git_offline::Git({"pull", "--no-recurse-submodules",
                                       rebase  ? "--rebase"
                                       : merge ? "--no-rebase"
                                               : "--ff-only",
                                       remote, "refs/heads/" + branch})
                  << '\n';
      }
      try {
        git_offline::UpdatePins(remote, tree);
      } catch (const std::exception&) {
        if (*pull)
          std::cerr << "Main integrated. Retry with git offline submodule "
                       "update --from "
                    << remote << '\n';
        throw;
      }
    }
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
  return 0;
}
