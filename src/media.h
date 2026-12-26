/** @file media.h
 * @brief Offline directory transport prototype.
 */
#ifndef GIT_OFFLINE_SRC_MEDIA_H_
#define GIT_OFFLINE_SRC_MEDIA_H_
#include <filesystem>
#include <map>
#include <set>
#include <string>

namespace git_offline {
/** @brief Resolve a validated logical URL to its physical medium directory.
 * @throws std::runtime_error on invalid media or path.
 */
std::filesystem::path MediaRoot(const std::filesystem::path& url);
/** @brief List branch tips or check their required bundles without writes.
 * @throws std::runtime_error on invalid metadata or damaged content.
 */
void Inspect(const std::filesystem::path& root, bool verify, bool status);
/** @brief Initialize a medium with explicit user permission.
 * @param root Media directory, created along with any missing parents.
 * @throws std::runtime_error on failure or repeated initialization.
 */
void Initialize(const std::filesystem::path& root);

/** @brief Full branch names mapped to commit IDs, with a stable clone default.
 */
struct Branches {
  std::map<std::string, std::string> refs;
  std::string head;
};

/** @brief Return completed branch publications, or empty refs for a new
 * repository.
 * @throws std::runtime_error on invalid media.
 */
Branches Advertise(const std::filesystem::path& url);
/** @brief Publish same-name branches together, or preview without writing.
 * @param refs Full local branch names, or an empty set for all local branches.
 * @throws std::runtime_error on a rejected or incomplete publication.
 */
void Publish(const std::filesystem::path& url,
             const std::set<std::string>& refs, bool preview,
             bool tips_only = true, bool allow_large = false);
/** @brief Import bundles for the advertised commits without moving local
 * branches.
 * @throws std::runtime_error on an incomplete chain.
 */
void Fetch(const std::filesystem::path& url,
           const std::set<std::string>& targets);
}  // namespace git_offline
#endif  // GIT_OFFLINE_SRC_MEDIA_H_
