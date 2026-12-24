/** @file media.cc
 * @brief Append immutable main-branch bundles with completion records.
 */
#include "media.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <regex>
#include <set>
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

/** @brief A completed publication links one main commit to its predecessor. */
struct Entry {
  std::string base;
  std::string tip;
  std::string digest;
  fs::path bundle;
  bool tips_only;
  std::set<std::string> pins;
};

/** @brief Validate the ordered chain and ignore interrupted writes without a
 * record. */
std::vector<Entry> History(const fs::path& dir) {
  std::map<std::string, Entry> entries;
  if (!fs::exists(dir)) return {};
  for (const auto& item : fs::directory_iterator(dir)) {
    const auto path = item.path();
    if (item.is_symlink() || !item.is_directory()) continue;
    if (path.filename().u8string().rfind("txn-", 0) == 0 &&
        !fs::exists(path / "complete"))
      continue;
    if (!fs::exists(path / "published.json")) {
      if (fs::exists(path / "complete"))
        throw std::runtime_error("Missing record " + path.u8string());
      continue;
    }
    auto record = Read(path / "published.json");
    const auto tip = record.at("tip").get<std::string>();
    const auto base = record.at("base").get<std::string>();
    static const std::regex oid("[a-f0-9]{40}");
    if (!std::regex_match(tip, oid) ||
        (!base.empty() && !std::regex_match(base, oid)) ||
        !entries
             .emplace(
                 base,
                 Entry{base, tip, record.at("digest").get<std::string>(),
                       path / "data.bundle", record.value("tips_only", false),
                       record.value("pins", std::set<std::string>{})})
             .second)
      throw std::runtime_error("Invalid or divergent publication " +
                               path.u8string());
  }
  std::vector<Entry> chain;
  std::string base;
  while (!entries.empty()) {
    const auto it = entries.find(base);
    if (it == entries.end())
      throw std::runtime_error("Broken publication chain");
    base = it->second.tip;
    chain.push_back(std::move(it->second));
    entries.erase(it);
  }
  return chain;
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
        auto chain = History(repo.path());
        if (chain.empty()) continue;
        ++count;
        publications += chain.size();
        if (verify)
          for (const auto& e : chain) {
            if (fs::is_symlink(e.bundle) || !fs::is_regular_file(e.bundle) ||
                Git({"hash-object", "--no-filters", e.bundle.u8string()}) !=
                    e.digest)
              throw std::runtime_error("Corrupt main bundle " +
                                       e.bundle.u8string());
            pins.insert(e.pins.begin(), e.pins.end());
            auto extra = repo.path() / ("full-" + e.tip);
            if (fs::is_regular_file(extra)) {
              auto more = Read(extra).at("pins").get<std::set<std::string>>();
              pins.insert(more.begin(), more.end());
            }
          }
        if (!status)
          std::cout << repo.path().lexically_relative(repos).generic_u8string()
                    << " " << chain.back().tip << "\n";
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
  auto dir = fs::canonical(root) / "git-offline";
  if (!fs::create_directory(dir))
    throw std::runtime_error("Media directory already exists");
  Write(dir / "media.json", {{"format", kFormat}});
}

/** @brief Advertise only completed publications. */
std::string Head(const fs::path& url) {
  auto chain = History(Repository(url));
  return chain.empty() ? "" : chain.back().tip;
}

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

/** @brief Exclude previously published history when packing local main. */
void Publish(const fs::path& url, bool preview, bool tips_only,
             bool allow_large) {
  if (!preview) CheckWriter();
  const auto dir = Repository(url);
  const auto history = History(dir);
  const auto base = history.empty() ? std::string{} : history.back().tip;
  const bool incomplete = !history.empty() && history.back().tips_only &&
                          !fs::exists(dir / ("full-" + base));
  const auto tip = Git({"rev-parse", "--verify", "refs/heads/main"});
  if (tip == base && (!incomplete || tips_only)) {
    std::cerr << "Everything up-to-date\n";
    return;
  }
  if (tip.size() != 40 ||
      Git({"rev-parse", "--is-shallow-repository"}) != "false")
    throw std::runtime_error("Prototype requires a complete SHA-1 repository");
  if (!base.empty()) Git({"merge-base", "--is-ancestor", base, tip});
  const auto id = "txn-" + tip + "-" + std::to_string(std::random_device{}());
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
  const auto pins = StagePins(root, stage, incomplete && !tips_only ? "" : base,
                              tip, tips_only, required);
  uintmax_t size = 0;
  for (const auto& pin : pins) size += fs::file_size(pin.file);
  if (tip == base) {
    std::cerr << pins.size() << " supplemental bundles, " << size << " bytes\n";
    if (preview) return;
    CheckSize(root, size, allow_large);
    if (Head(url) != base) throw std::runtime_error("Cannot supplement media");
    WritePins(root, pins);
    Write(dir / ("full-" + base), {{"pins", required}});
    return;
  }

  std::vector<std::string> args = {"bundle", "create", bundle.u8string(),
                                   "refs/heads/main"};
  if (!base.empty()) args.push_back("^" + base);
  Git(args);
  if (Git({"bundle", "list-heads", bundle.u8string()}) !=
          tip + " refs/heads/main" ||
      Head(url) != base)
    throw std::runtime_error("Publication source or destination changed");
  const auto digest = Git({"hash-object", "--no-filters", bundle.u8string()});
  size += fs::file_size(bundle);
  std::cerr << pins.size() << " new dependency bundles, " << size
            << " total bytes\n";
  if (preview) return;
  CheckSize(root, size, allow_large);
  WritePins(root, pins);
  fs::create_directories(dir);
  const auto path = dir / id;
  if (!fs::create_directory(path))
    throw std::runtime_error("Publication directory collision");
  const auto copy = path / "data.bundle";
  fs::copy_file(bundle, copy);
  if (Git({"hash-object", "--no-filters", copy.u8string()}) != digest)
    throw std::runtime_error("Bundle readback failed");
  Write(path / "published.json", {{"base", base},
                                  {"tip", tip},
                                  {"size", fs::file_size(bundle)},
                                  {"digest", digest},
                                  {"tips_only", tips_only},
                                  {"pins", required}});
  fs::create_directory(path / "complete");
}

/** @brief Import the required chain without writing to the medium. */
void Fetch(const fs::path& url, const std::string& target) {
  auto chain = History(Repository(url));
  if (chain.empty() || chain.back().tip != target)
    throw std::runtime_error("Unexpected fetch target");
  auto start = chain.end();
  while (start != chain.begin()) {
    const auto& tip = (start - 1)->tip;
    if (Git({"rev-parse", "--disambiguate=" + tip}) == tip) break;
    --start;
  }
  for (auto it = start; it != chain.end(); ++it) {
    const auto& entry = *it;
    if (Git({"hash-object", "--no-filters", entry.bundle.u8string()}) !=
        entry.digest)
      throw std::runtime_error("Corrupt bundle " + entry.bundle.u8string());
    if (Git({"bundle", "unbundle", entry.bundle.u8string()}) !=
        entry.tip + " refs/heads/main")
      throw std::runtime_error("Unexpected bundle reference");
  }
  Git({"rev-list", "--objects", "--quiet", target, "--"});
}
}  // namespace git_offline
