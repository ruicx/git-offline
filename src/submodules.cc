/** @file submodules.cc
 * @brief Store immutable dependency bundles by pinned commit, independent of
 * URLs.
 */
#include "submodules.h"

#include <algorithm>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>

#include "git.h"
#include "media.h"

namespace git_offline {
namespace {
namespace fs = std::filesystem;

/** @brief Only full object IDs can become storage path components. */
bool IsOid(const std::string& oid) {
  return oid.size() == 40 &&
         oid.find_first_not_of("0123456789abcdef") == std::string::npos;
}

/** @brief Reject traversal and filesystem links before touching a child
 * checkout. */
fs::path Child(const fs::path& parent, const std::string& path) {
  auto relative = fs::u8path(path);
  if (relative.empty() || relative.has_root_path() ||
      path.find('\\') != std::string::npos ||
      path.find(':') != std::string::npos)
    throw std::runtime_error("Unsafe submodule path: " + path);
  auto result = parent;
  for (const auto& component : relative) {
    result /= component;
    if (component.empty() || component == ".." || component == "." ||
        component == ".git" || fs::is_symlink(result))
      throw std::runtime_error("Unsafe submodule path: " + path);
  }
  return result;
}

/** @brief Run Git against an explicit object store, including submodule
 * gitfiles. */
std::string Store(const fs::path& dir, std::vector<std::string> args) {
  // Deleted submodules may still have an object store but no worktree.
  if (args.front() != "init") args.insert(args.begin(), "--work-tree=.");
  args.insert(args.begin(), "--git-dir=" + dir.generic_u8string());
  return Git(args);
}

/** @brief Run an operation at a checked local worktree. */
std::string Work(const fs::path& dir, std::vector<std::string> args) {
  args.insert(args.begin(), {"-C", dir.generic_u8string()});
  return Git(args);
}

/** @brief Reuse an existing commit without requiring a branch or tag. */
bool Has(const fs::path& dir, const std::string& tip) {
  return IsOid(tip) &&
         Store(dir, {"rev-parse", "--disambiguate=" + tip}) == tip;
}

/** @brief Encode the predecessor in the bundle ref to keep optical paths short.
 */
std::string PinRef(const std::string& base) {
  return base.empty() ? "refs/heads/pin" : "refs/heads/pin-" + base;
}

/** @brief Find a completed copy by its pinned object ID. */
PinBundle Lookup(const fs::path& root, const std::string& tip) {
  if (!IsOid(tip)) throw std::runtime_error("Invalid pin " + tip);
  const auto dir = Child(root, "pins/" + tip);
  if (!fs::exists(dir)) return {};
  for (const auto& entry : fs::directory_iterator(dir)) {
    const auto file = entry.path();
    if (entry.is_symlink() || file.extension() != ".bundle") continue;
    const auto stem = file.stem().stem().generic_u8string();
    if (!IsOid(stem) ||
        Git({"hash-object", "--no-filters", file.generic_u8string()}) != stem)
      continue;
    const auto head = Git({"bundle", "list-heads", file.generic_u8string()});
    const auto prefix = tip + " " + PinRef("");
    if (head == prefix) return {tip, "", stem, file};
    if (head.rfind(prefix + "-", 0) == 0 &&
        IsOid(head.substr(prefix.size() + 1)))
      return {tip, head.substr(prefix.size() + 1), stem, file};
  }
  return {};
}

/** @brief Pack a detached pin through a scratch ref without modifying the
 * source. */
PinBundle Pack(const fs::path& source, const fs::path& stage,
               const std::string& tip, const std::string& base) {
  const auto scratch = stage / tip;
  const auto bundle = stage / (tip + ".bundle");
  Store(scratch, {"init", "--quiet", "--bare", "--template="});
  auto objects = Store(
      source, {"rev-parse", "--path-format=absolute", "--git-path", "objects"});
  if (objects.find_first_of("\r\n") != std::string::npos)
    throw std::runtime_error("Invalid object directory");
  std::ofstream alternates(scratch / "objects/info/alternates",
                           std::ios::binary);
  alternates << objects << '\n';
  alternates.close();
  if (!alternates)
    throw std::runtime_error("Cannot prepare local object store");
  Store(scratch, {"update-ref", PinRef(base), tip});
  std::vector<std::string> args = {"bundle", "create",
                                   bundle.generic_u8string(), PinRef(base)};
  if (!base.empty()) args.push_back("^" + base);
  Store(scratch, args);
  return {tip, base,
          Git({"hash-object", "--no-filters", bundle.generic_u8string()}),
          bundle};
}

/** @brief Walk changed gitlinks in parent order, including removed historical
 * paths. */
void Collect(const fs::path& root, const fs::path& stage, const fs::path& repo,
             const fs::path& tree, const std::string& previous,
             const std::string& target, std::set<std::string>& seen,
             std::vector<PinBundle>& pins, bool tips_only) {
  const auto range = previous.empty() ? target : previous + ".." + target;
  std::istringstream changes(
      tips_only
          ? Store(repo, {"ls-tree", "-rz", target, "--"})
          : Store(repo, {"log", "--raw", "--format=", "--reverse",
                         "--topo-order", "--no-abbrev", "--no-renames",
                         "--no-ext-diff", "-m", "--root", "-z", range, "--"}));
  std::string metadata, path;
  while (std::getline(changes, metadata, '\0')) {
    if (metadata.empty()) continue;
    std::string from, to, old, tip;
    if (tips_only) {
      auto tab = metadata.find('\t');
      if (tab == std::string::npos)
        throw std::runtime_error("Invalid tree entry");
      path = metadata.substr(tab + 1);
      std::string type;
      std::istringstream(metadata.substr(0, tab)) >> to >> type >> tip;
    } else {
      if (!std::getline(changes, path, '\0'))
        throw std::runtime_error("Invalid raw diff");
      std::istringstream(metadata) >> from >> to >> old >> tip;
    }
    if (to != "160000" || seen.count(tip)) continue;
    const auto local = Child(tree, path);
    try {
      const bool exists = !Lookup(root, tip).file.empty();
      if (tips_only && !previous.empty()) {
        const auto entry = Store(repo, {"--literal-pathspecs", "ls-tree", "-z",
                                        previous, "--", path});
        if (entry.rfind("160000 commit ", 0) == 0) old = entry.substr(14, 40);
      }
      auto child = local / ".git";
      if (!fs::exists(child)) {
        const auto gitdir = Store(repo, {"rev-parse", "--absolute-git-dir"});
        child = Child(fs::u8path(gitdir), "modules/" + path);
      }
      if (!fs::exists(child) || !Has(child, tip))
        throw std::runtime_error("Missing pinned commit");
      if (Store(child, {"rev-parse", "--is-shallow-repository"}) != "false")
        throw std::runtime_error("Shallow dependency requires full history");
      std::string base;
      if ((tips_only || from == ":160000") && old != tip && Has(child, old) &&
          (seen.count(old) || !Lookup(root, old).file.empty()) &&
          !Store(child, {"rev-list", "--max-count=1", tip, "^" + old}).empty())
        base = old;
      Collect(root, stage, child, local, base, tip, seen, pins, tips_only);
      if (!exists) pins.push_back(Pack(child, stage, tip, base));
      seen.insert(tip);
    } catch (const std::exception& error) {
      throw std::runtime_error(path + " @ " + tip + ": " + error.what());
    }
  }
}

/** @brief Unbundle missing prerequisites in order without using a network
 * remote. */
void Import(const fs::path& root, const fs::path& repo,
            const std::string& target) {
  std::vector<PinBundle> chain;
  std::set<std::string> visited;
  std::string tip = target;
  while (!tip.empty() && !Has(repo, tip)) {
    if (!visited.insert(tip).second)
      throw std::runtime_error("Cyclic pin prerequisites");
    auto pin = Lookup(root, tip);
    if (pin.file.empty())
      throw std::runtime_error("Missing dependency bundle " + tip);
    tip = pin.base;
    chain.push_back(pin);
  }
  for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
    if (Store(repo, {"bundle", "unbundle", it->file.generic_u8string()}) !=
        it->tip + " " + PinRef(it->base))
      throw std::runtime_error("Unexpected dependency object " + it->tip);
  }
  Store(repo, {"rev-list", "--objects", "--quiet", target, "--"});
}

/** @brief Resolve an offline URL after Git's configured URL expansion. */
std::string Address(const fs::path& checkout, const std::string& name) {
  if (name.empty() || name[0] == '-')
    throw std::runtime_error("Invalid remote name");
  return Work(checkout, {"remote", "get-url", name});
}

/** @brief Check out only the object named by each stage-zero gitlink. */
void Restore(const fs::path& root, const fs::path& tree) {
  std::istringstream index(Work(tree, {"ls-files", "--stage", "-z"}));
  std::string row;
  while (std::getline(index, row, '\0')) {
    if (row.rfind("160000 ", 0) != 0) continue;
    const auto tab = row.find('\t');
    const auto tip = row.substr(7, 40);
    if (!IsOid(tip) || tab != 49 || row[48] != '0')
      throw std::runtime_error("Unmerged or invalid gitlink");
    const auto path = row.substr(tab + 1);
    auto local = Child(tree, path);
    try {
      const auto repo = local / ".git";
      if (!fs::exists(repo)) {
        if (fs::exists(local) && !fs::is_empty(local))
          throw std::runtime_error("Nonempty uninitialized directory");
        Work(tree, {"init", "--quiet", "--template=", "--",
                    local.generic_u8string()});
      }
      if (fs::is_symlink(repo))
        throw std::runtime_error("Linked git directory");
      Import(root, repo, tip);
      if (!Work(local, {"status", "--porcelain", "--ignore-submodules=all"})
               .empty())
        throw std::runtime_error("Preserve local edits before updating");
      Work(local, {"-c", "submodule.recurse=false", "checkout", "--detach",
                   "--quiet", tip});
      Work(tree, {"submodule", "init", "--", path});
      Restore(root, local);
    } catch (const std::exception& error) {
      throw std::runtime_error(path + " @ " + tip + ": " + error.what());
    }
  }
}
}  // namespace

/** @brief Stage all missing pins before the first write to the medium. */
std::vector<PinBundle> StagePins(const fs::path& root, const fs::path& stage,
                                 const std::string& previous,
                                 const std::string& target, bool tips_only,
                                 std::set<std::string>& seen) {
  std::vector<PinBundle> pins;
  Collect(root, stage, fs::u8path(Git({"rev-parse", "--absolute-git-dir"})),
          fs::u8path(Git({"rev-parse", "--show-toplevel"})), previous, target,
          seen, pins, tips_only);
  return pins;
}

/** @brief Detect missing predecessors even when their successors are intact. */
void VerifyPins(const fs::path& root, const std::set<std::string>& required) {
  std::set<std::string> verified;
  for (auto tip : required) {
    std::set<std::string> chain;
    while (!tip.empty() && !verified.count(tip)) {
      if (!chain.insert(tip).second)
        throw std::runtime_error("Cyclic pin " + tip);
      auto pin = Lookup(root, tip);
      if (pin.file.empty())
        throw std::runtime_error("Missing or corrupt dependency " + tip);
      tip = pin.base;
    }
    verified.insert(chain.begin(), chain.end());
  }
}

/** @brief Publish bundles under content-specific names. */
void WritePins(const fs::path& root, const std::vector<PinBundle>& pins) {
  for (const auto& pin : pins) {
    auto dir = Child(root, "pins/" + pin.tip);
    fs::create_directories(dir);
    auto dest = dir / (pin.digest + "." +
                       std::to_string(std::random_device{}()) + ".bundle");
    fs::copy_file(pin.file, dest);
    if (Git({"hash-object", "--no-filters", dest.generic_u8string()}) !=
        pin.digest)
      throw std::runtime_error("Dependency readback failed " + pin.tip);
  }
}

/** @brief Auto-select only a single offline source. */
std::string SelectRemote(const std::string& name, const fs::path& checkout) {
  if (!name.empty()) {
    if (Address(checkout, name).rfind("offline::", 0) != 0)
      throw std::runtime_error("Expected an offline remote");
    return name;
  }
  std::istringstream names(Work(checkout, {"remote"}));
  std::string candidate, selected;
  while (std::getline(names, candidate)) {
    if (Address(checkout, candidate).rfind("offline::", 0) != 0) continue;
    if (!selected.empty())
      throw std::runtime_error("Choose --from " + selected + " or " +
                               candidate);
    selected = candidate;
  }
  if (selected.empty())
    throw std::runtime_error("No offline remote configured");
  return selected;
}

/** @brief Never use a child remote to resolve a pinned commit. */
void UpdatePins(const std::string& remote, const fs::path& checkout) {
  auto selected = SelectRemote(remote, checkout);
  auto url = fs::u8path(Address(checkout, selected).substr(9));
  auto root = MediaRoot(url);
  Restore(root, fs::absolute(checkout));
}
}  // namespace git_offline
