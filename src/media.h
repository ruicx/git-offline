/** @file media.h
 * @brief Single-branch directory transport prototype.
 */
#ifndef GIT_OFFLINE_SRC_MEDIA_H_
#define GIT_OFFLINE_SRC_MEDIA_H_
#include <filesystem>
#include <string>

namespace git_offline {
/** @brief Resolve a validated logical URL to its physical medium directory.
 * @throws std::runtime_error on invalid media or path.
 */
std::filesystem::path MediaRoot(const std::filesystem::path& url);
/** @brief List main tips or check their required bundles without writes.
 * @throws std::runtime_error on invalid metadata or damaged content.
 */
void Inspect(const std::filesystem::path& root, bool verify, bool status);
/** @brief Initialize an empty medium under root with explicit user permission.
 * @throws std::runtime_error on failure or repeated initialization.
 */
void Initialize(const std::filesystem::path& root);
/** @brief Return the published main commit or an empty string for a new
 * repository.
 * @throws std::runtime_error on invalid media.
 */
std::string Head(const std::filesystem::path& url);
/** @brief Publish a fast-forward from local main or preview it without writing.
 * @throws std::runtime_error on a rejected or incomplete publication.
 */
void Publish(const std::filesystem::path& url, bool preview,
             bool tips_only = false, bool allow_large = false);
/** @brief Import bundles for the advertised commit without moving local
 * branches.
 * @throws std::runtime_error on an incomplete chain.
 */
void Fetch(const std::filesystem::path& url, const std::string& target);
}  // namespace git_offline
#endif  // GIT_OFFLINE_SRC_MEDIA_H_
