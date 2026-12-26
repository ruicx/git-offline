/** @file media.cc
 * @brief Append immutable branch bundles with completion records.
 */
#include "media.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

#include <nlohmann/json.hpp>

#include "git.h"
#include "submodules.h"

namespace git_offline {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;
constexpr char kFormat[] = "git-offline-prototype-1";

/** @brief Only the external user's explicit global opt-in allows writes. */
void CheckWriter() {
  if (Git({"config", "--global", "--no-includes", "--type=bool",
           "--default=false", "--get", "offline.allowWrite"}) != "true")
    throw std::runtime_error(
        "Read-only mode. External writers require global "
        "offline.allowWrite=true");
}

/** @brief Reject unsafe logical path components. */
void CheckName(const fs::path& name) {
  if (!std::regex_match(
          name.u8string(),
          std::regex("[a-zA-Z0-9_][a-zA-Z0-9_.-]*[a-zA-Z0-9_-]|[a-zA-Z0-9_]")))
    throw std::runtime_error("Expected <namespace>/<repository>");
}

/** @brief Store one compact completion record in an exclusively created
 * directory. */
void Write(const fs::path& path, const Json& record) {
  std::ofstream out;
  out.exceptions(std::ios::failbit | std::ios::badbit);
  out.open(path, std::ios::binary);
  out << record.dump() << '\n';
  out.close();
}

/** @brief Read an existing JSON record. */
Json Read(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("Cannot open " + path.u8string());
  return Json::parse(in);
}

/** @brief Validate a medium without creating any files. */
fs::path OpenMedium(const fs::path& path) {
  auto root = fs::canonical(path) / "git-offline";
  if (fs::is_symlink(root) || fs::is_symlink(root / "media.json") ||
      fs::is_symlink(root / "repositories"))
    throw std::runtime_error("Refusing linked media directory");
  if (Read(root / "media.json").at("format") != kFormat)
    throw std::runtime_error("Unknown media format");
  return root;
}

/** @brief Resolve the prototype URL without using the name as a Git argument.
 */
fs::path Repository(const fs::path& url) {
  auto repo = url.filename(), team = url.parent_path().filename();
  CheckName(repo);
  CheckName(team);
  auto dir = OpenMedium(url.parent_path().parent_path());
  for (const auto& part : {fs::path("repositories"), team, repo}) {
    dir /= part;
    if (fs::is_symlink(dir))
      throw std::runtime_error("Refusing linked repository directory");
  }
  return dir;
}

using Refs = std::map<std::string, std::string>;

/** @brief One atomic ref update, optionally carrying new objects. */
struct Entry {
  std::string id;
  Refs updates;
  std::string digest;
  fs::path bundle;
  bool tips_only;
  std::set<std::string> pins;
};

/** @brief Reconstruct branch state from ordered, completed transactions. */
struct History {
  std::vector<Entry> chain;
  Branches branches;
  std::set<std::string> partial;
  std::string last;
};

/** @brief Reject invalid branch names before protocol output or Git use. */
void CheckRef(const std::string& ref) {
  if (ref.rfind("refs/heads/", 0) != 0 || ref.find('\0') != std::string::npos)
    throw std::runtime_error("Expected a branch reference");
  Git({"check-ref-format", ref});
}

/** @brief Read legacy main records and new batches in the same append-only
 * chain. */
History Load(const fs::path& dir) {
  std::map<std::string, Entry> entries;
  if (!fs::exists(dir)) return {};
  static const std::regex oid("[a-f0-9]{40}");
  for (const auto& item : fs::directory_iterator(dir)) {
    const auto path = item.path();
    if (item.is_symlink() || !item.is_directory()) continue;
    const auto name = path.filename().u8string();
    if (name.rfind("txn-", 0) == 0 && !fs::exists(path / "complete")) continue;
    if (!fs::exists(path / "published.json")) {
      if (fs::exists(path / "complete"))
        throw std::runtime_error("Missing record " + path.u8string());
      continue;
    }
    auto record = Read(path / "published.json");
    const auto base = record.at("base").get<std::string>();
    Entry entry;
    entry.digest = record.at("digest").get<std::string>();
    if (!entry.digest.empty() && !std::regex_match(entry.digest, oid))
      throw std::runtime_error("Invalid bundle digest");
    entry.bundle = path / "data.bundle";
    entry.tips_only = record.value("tips_only", false);
    entry.pins = record.value("pins", std::set<std::string>{});
    if (record.contains("updates")) {
      entry.id = name;
      entry.updates = record.at("updates").get<Refs>();
      if (name.rfind("txn-", 0) != 0 || entry.updates.empty() ||
          entry.digest.empty() != (record.at("size") == 0) ||
          (entry.digest.empty() && base.empty()))
        throw std::runtime_error("Invalid transaction " + name);
    } else {
      entry.id = record.at("tip").get<std::string>();
      entry.updates.emplace("refs/heads/main", entry.id);
      if (!std::regex_match(entry.id, oid) || entry.digest.empty())
        throw std::runtime_error("Invalid legacy publication");
      const auto extra = dir / ("full-" + entry.id);
      if (fs::is_regular_file(extra)) {
        auto more = Read(extra).at("pins").get<std::set<std::string>>();
        entry.pins.insert(more.begin(), more.end());
        entry.tips_only = false;
      }
    }
    if (!entries.emplace(base, std::move(entry)).second)
      throw std::runtime_error("Divergent publication " + path.u8string());
  }
  History history;
  auto& branches = history.branches;
  while (!entries.empty()) {
    const auto it = entries.find(history.last);
    if (it == entries.end())
      throw std::runtime_error("Broken publication chain");
    auto& entry = it->second;
    for (const auto& [ref, tip] : entry.updates) {
      if (!branches.refs.count(ref)) CheckRef(ref);
      if (!std::regex_match(tip, oid))
        throw std::runtime_error("Invalid branch commit");
      branches.refs[ref] = tip;
      if (entry.tips_only)
        history.partial.insert(ref);
      else
        history.partial.erase(ref);
    }
    if (branches.head.empty())
      branches.head = branches.refs.count("refs/heads/main")
                          ? "refs/heads/main"
                          : branches.refs.begin()->first;
    history.last = entry.id;
    history.chain.push_back(std::move(entry));
    entries.erase(it);
  }
  return history;
}
}  // namespace

/** @brief Inspect the publication chain without requiring a working repository.
 */
void Inspect(const fs::path& path, bool verify, bool status) {
  const auto root = OpenMedium(path);
  const auto repos = root / "repositories";
  std::set<std::string> pins;
  size_t count = 0, publications = 0;
  if (fs::exists(repos))
    for (auto& team : fs::directory_iterator(repos)) {
      if (team.is_symlink() || !team.is_directory()) continue;
      for (auto& repo : fs::directory_iterator(team)) {
        if (repo.is_symlink() || !repo.is_directory()) continue;
        auto history = Load(repo.path());
        const auto& chain = history.chain;
        if (chain.empty()) continue;
        ++count;
        publications += chain.size();
        if (verify)
          for (const auto& e : chain) {
            if (!e.digest.empty() &&
                (fs::is_symlink(e.bundle) || !fs::is_regular_file(e.bundle) ||
                 Git({"hash-object", "--no-filters", e.bundle.u8string()}) !=
                     e.digest))
              throw std::runtime_error("Corrupt main bundle " +
                                       e.bundle.u8string());
            pins.insert(e.pins.begin(), e.pins.end());
          }
        if (!status)
          for (const auto& [ref, tip] : history.branches.refs)
            std::cout
                << repo.path().lexically_relative(repos).generic_u8string()
                << " " << tip << " " << ref << "\n";
      }
    }
  if (verify) {
    VerifyPins(root, pins);
    std::cout << "Verified " << publications << " publications and "
              << pins.size() << " pins\n";
  }
  if (status) {
    auto space = fs::space(root);
    std::cout << count << " repositories, " << publications << " publications, "
              << space.available << " available of " << space.capacity
              << " bytes\n";
  }
}

/** @brief Validate the medium before reading dependencies. */
fs::path MediaRoot(const fs::path& url) {
  return Repository(url).parent_path().parent_path().parent_path();
}

/** @brief Create the experimental format marker exactly once. */
void Initialize(const fs::path& root) {
  CheckWriter();
  fs::create_directories(root);
  auto dir = fs::canonical(root) / "git-offline";
  if (!fs::create_directory(dir))
    throw std::runtime_error("Media directory already exists");
  Write(dir / "media.json", {{"format", kFormat}});
}

/** @brief Advertise only completed publications. */
Branches Advertise(const fs::path& url) {
  return Load(Repository(url)).branches;
}

namespace {

/** @brief Check capacity independently of the optional per-push limit. */
static void CheckSize(const fs::path& root, uintmax_t size, bool allow_large) {
  const auto limit =
      std::stoll(Git({"config", "--global", "--no-includes", "--type=int",
                      "--default=0", "--get", "offline.maxPushSize"}));
  if (!allow_large && limit > 0 && size > static_cast<uintmax_t>(limit))
    throw std::runtime_error(
        "Exceeds offline.maxPushSize. Review the preview before using git "
        "offline push --allow-large");
  if (fs::space(root).available < size)
    throw std::runtime_error("Insufficient media capacity");
}

/** @brief A remote branch and a directory of the same name cannot coexist. */
void CheckNamespace(const Refs& previous, const std::string& ref) {
  for (auto slash = ref.find('/'); slash != std::string::npos;
       slash = ref.find('/', slash + 1))
    if (previous.count(ref.substr(0, slash)))
      throw std::runtime_error("Branch conflicts with a published name: " +
                               ref);
  const auto next = previous.lower_bound(ref + "/");
  if (next != previous.end() && next->first.rfind(ref + "/", 0) == 0)
    throw std::runtime_error("Branch conflicts with a published name: " + ref);
}

/** @brief Resolve only exact local heads, excluding remote refs and tags. */
Refs LocalBranches(const std::set<std::string>& refs) {
  Refs local;
  std::istringstream lines(Git(
      {"for-each-ref", "--format=%(objectname) %(refname)", "refs/heads/"}));
  std::string tip, ref;
  while (lines >> tip >> ref) {
    if (!refs.empty() && !refs.count(ref)) continue;
    if (tip.size() != 40) throw std::runtime_error("Expected SHA-1 commits");
    local.emplace(ref, tip);
  }
  if (local.empty() || (!refs.empty() && local.size() != refs.size()))
    throw std::runtime_error("Missing local branch");
  return local;
}

/** @brief Check each bundle header against the corresponding published refs. */
void CheckHeads(const std::string& output, const Refs& refs) {
  std::istringstream lines(output);
  std::string tip, ref;
  if (output.empty()) throw std::runtime_error("Missing bundle references");
  while (lines >> tip) {
    if (!(lines >> ref) || !refs.count(ref) || refs.at(ref) != tip)
      throw std::runtime_error("Unexpected bundle reference");
  }
}

/** @brief Pack the union of new history once, including ref-only publications.
 */
std::string PackBranches(const fs::path& bundle, const Refs& updates,
                         const Refs& previous) {
  std::vector<std::string> args;
  for (const auto& [ref, tip] : updates) args.push_back(ref);
  std::set<std::string> excluded;
  for (const auto& [ref, tip] : previous)
    if (excluded.insert(tip).second &&
        Git({"rev-parse", "--disambiguate=" + tip}) == tip)
      args.push_back("^" + tip);
  auto probe = args;
  probe.insert(probe.begin(), {"rev-list", "--max-count=1"});
  probe.push_back("--");
  if (Git(probe).empty()) return {};
  args.push_back("--");
  args.insert(args.begin(), {"bundle", "create", bundle.u8string()});
  Git(args);
  CheckHeads(Git({"bundle", "list-heads", bundle.u8string()}), updates);
  return Git({"hash-object", "--no-filters", bundle.u8string()});
}
}  // namespace

/** @brief Validate all selected branches before staging shared dependencies. */
void Publish(const fs::path& url, const std::set<std::string>& refs,
             bool preview, bool tips_only, bool allow_large) {
  if (!preview) CheckWriter();
  const auto dir = Repository(url);
  const auto history = Load(dir);
  const auto& previous = history.branches.refs;
  const auto local = LocalBranches(refs);
  if (Git({"rev-parse", "--is-shallow-repository"}) != "false")
    throw std::runtime_error("Prototype requires a complete SHA-1 repository");
  Refs updates;
  for (const auto& [ref, tip] : local) {
    const auto old = previous.find(ref);
    if (old != previous.end()) {
      if (old->second == tip && (tips_only || !history.partial.count(ref)))
        continue;
      Git({"merge-base", "--is-ancestor", old->second, tip});
    } else {
      CheckNamespace(previous, ref);
    }
    updates.emplace(ref, tip);
    std::cerr << ref << " -> " << tip << '\n';
  }
  if (updates.empty()) {
    std::cerr << "Everything up-to-date\n";
    return;
  }
  const auto id = "txn-" + updates.begin()->second + "-" +
                  std::to_string(std::random_device{}());
  const auto stage = fs::temp_directory_path() / ("git-offline-" + id);
  if (!fs::create_directory(stage))
    throw std::runtime_error("Cannot create staging directory");
  const auto bundle = stage / "data.bundle";

  /** @brief Scope local output to one push attempt. */
  struct Cleanup {
    fs::path path;

    /** @brief Remove only our local scratch files. */
    ~Cleanup() {
      std::error_code ec;
      fs::remove_all(path, ec);
    }
  } cleanup{stage};

  const auto root = MediaRoot(url);
  std::set<std::string> required;
  std::vector<PinBundle> pins;
  for (const auto& [ref, tip] : updates) {
    const auto base =
        previous.count(ref) && (tips_only || !history.partial.count(ref))
            ? previous.at(ref)
            : "";
    const auto staged = StagePins(root, stage, base, tip, tips_only, required);
    pins.insert(pins.end(), staged.begin(), staged.end());
  }
  const auto digest = PackBranches(bundle, updates, previous);
  if (LocalBranches(refs) != local || Load(dir).last != history.last)
    throw std::runtime_error("Publication source or destination changed");
  const auto bytes = digest.empty() ? 0 : fs::file_size(bundle);
  uintmax_t size = bytes;
  for (const auto& pin : pins) size += fs::file_size(pin.file);
  std::cerr << pins.size() << " new dependency bundles, " << size
            << " total bytes\n";
  if (preview) return;
  CheckSize(root, size, allow_large);
  WritePins(root, pins);
  fs::create_directories(dir);
  const auto path = dir / id;
  if (!fs::create_directory(path))
    throw std::runtime_error("Publication directory collision");
  if (!digest.empty()) {
    const auto copy = path / "data.bundle";
    fs::copy_file(bundle, copy);
    if (Git({"hash-object", "--no-filters", copy.u8string()}) != digest)
      throw std::runtime_error("Bundle readback failed");
  }
  Write(path / "published.json", {{"base", history.last},
                                  {"updates", updates},
                                  {"size", bytes},
                                  {"digest", digest},
                                  {"tips_only", tips_only},
                                  {"pins", required}});
  fs::create_directory(path / "complete");
}

/** @brief Import each missing batch once without moving local branches. */
void Fetch(const fs::path& url, const std::set<std::string>& targets) {
  const auto history = Load(Repository(url));
  std::set<std::string> advertised;
  for (const auto& [ref, tip] : history.branches.refs) advertised.insert(tip);
  for (const auto& target : targets)
    if (!advertised.count(target))
      throw std::runtime_error("Unexpected fetch target");
  for (const auto& entry : history.chain) {
    if (entry.digest.empty()) continue;
    if (std::all_of(
            entry.updates.begin(), entry.updates.end(), [](const auto& update) {
              return Git({"rev-parse", "--disambiguate=" + update.second}) ==
                     update.second;
            }))
      continue;
    if (fs::is_symlink(entry.bundle) ||
        Git({"hash-object", "--no-filters", entry.bundle.u8string()}) !=
            entry.digest)
      throw std::runtime_error("Corrupt bundle " + entry.bundle.u8string());
    CheckHeads(Git({"bundle", "unbundle", entry.bundle.u8string()}),
               entry.updates);
  }
  for (const auto& target : targets)
    Git({"rev-list", "--objects", "--quiet", target, "--"});
}
}  // namespace git_offline
