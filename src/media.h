/** @file media.h
 * @brief Single-branch directory transport prototype.
 */
#ifndef GIT_OFFLINE_SRC_MEDIA_H_
#define GIT_OFFLINE_SRC_MEDIA_H_
#include <filesystem>
#include <string>

namespace git_offline {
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
void Publish(const std::filesystem::path& url, bool preview);
/** @brief Import bundles for the advertised commit without moving local
 * branches.
 * @throws std::runtime_error on an incomplete chain.
 */
void Fetch(const std::filesystem::path& url, const std::string& target);
}  // namespace git_offline
#endif  // GIT_OFFLINE_SRC_MEDIA_H_
