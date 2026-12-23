/** @file media.cc
 * @brief Append immutable main-branch bundles with completion records.
 */
#include "media.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <random>
#include <regex>
#include <stdexcept>
#include <vector>

#include <nlohmann/json.hpp>

#include "git.h"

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

/** @brief Resolve the prototype URL without using the name as a Git argument.
 */
fs::path Repository(const fs::path& url) {
  auto repo = url.filename(), team = url.parent_path().filename();
  CheckName(repo);
  CheckName(team);
  auto root = fs::canonical(url.parent_path().parent_path()) / "git-offline";
  if (Read(root / "media.json").at("format") != kFormat)
    throw std::runtime_error("Unknown media format");
  auto dir = root;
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
};

/** @brief Validate the ordered chain and ignore interrupted writes without a
 * record. */
std::vector<Entry> History(const fs::path& dir) {
  std::vector<Entry> entries;
  if (!fs::exists(dir)) return entries;
  for (const auto& item : fs::directory_iterator(dir)) {
    const auto path = item.path();
    if (!fs::exists(path / "published.json")) continue;
    auto record = Read(path / "published.json");
    const auto tip = record.at("tip").get<std::string>();
    if (!std::regex_match(tip, std::regex("[a-f0-9]{40}")) ||
        fs::file_size(path / "data.bundle") !=
            record.at("size").get<uintmax_t>())
      throw std::runtime_error("Invalid publication " + path.u8string());
    entries.push_back({record.at("base").get<std::string>(), tip,
                       record.at("digest").get<std::string>(),
                       path / "data.bundle"});
  }
  std::vector<Entry> chain;
  std::string base;
  while (!entries.empty()) {
    auto it = std::find_if(entries.begin(), entries.end(),
                           [&](const Entry& e) { return e.base == base; });
    if (it == entries.end())
      throw std::runtime_error("Broken or divergent publication chain");
    base = it->tip;
    chain.push_back(*it);
    entries.erase(it);
  }
  return chain;
}
}  // namespace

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

/** @brief Exclude previously published history when packing local main. */
void Publish(const fs::path& url, bool preview) {
  if (!preview) CheckWriter();
  const auto dir = Repository(url);
  const auto base = Head(url);
  const auto tip = Git({"rev-parse", "--verify", "refs/heads/main"});
  if (tip == base) return;
  if (tip.size() != 40 ||
      Git({"rev-parse", "--is-shallow-repository"}) != "false")
    throw std::runtime_error("Prototype requires a complete SHA-1 repository");
  if (!base.empty()) Git({"merge-base", "--is-ancestor", base, tip});
  const auto range = base.empty() ? tip : base + ".." + tip;
  auto changes = Git({"log", "--raw", "--format=", "--no-renames", "-m",
                      "--root", range, "--"});
  if (changes.find(":160000 ") != std::string::npos ||
      changes.find(" 160000 ") != std::string::npos)
    throw std::runtime_error(
        "Submodule publication is not supported in this prototype");
  if (preview) {
    std::cerr << "Would publish " << range << '\n';
    return;
  }
  const auto id = tip + "-" + std::to_string(std::random_device{}());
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
      fs::remove(path, ec);
      fs::remove(path.parent_path(), ec);
    }
  } cleanup{bundle};

  std::vector<std::string> args = {"bundle", "create", bundle.u8string(),
                                   "refs/heads/main"};
  if (!base.empty()) args.push_back("^" + base);
  Git(args);
  if (Git({"bundle", "list-heads", bundle.u8string()}) !=
          tip + " refs/heads/main" ||
      Head(url) != base)
    throw std::runtime_error("Publication source or destination changed");
  const auto digest = Git({"hash-object", "--no-filters", bundle.u8string()});
  if (fs::space(dir.parent_path().parent_path().parent_path()).available <
      fs::file_size(bundle))
    throw std::runtime_error("Insufficient media capacity");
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
                                  {"digest", digest}});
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
