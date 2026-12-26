/** @file submodules.h
 * @brief Prepare and restore Git objects referenced by gitlinks.
 */
#ifndef GIT_OFFLINE_SRC_SUBMODULES_H_
#define GIT_OFFLINE_SRC_SUBMODULES_H_

#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace git_offline {
/** @brief A verified immutable bundle awaiting publication. */
struct PinBundle {
  std::string tip;                ///< Exact commit required by the parent.
  std::string base;               ///< Optional previous pin.
  std::string digest;             ///< Git blob ID of the bundle.
  std::filesystem::path file;     ///< Staged or published bundle path.
  std::set<std::string> shallow;  ///< Reachable shallow roots in this bundle.
};

/** @brief Collect new gitlinks from a revision range into local staging.
 * @throws std::runtime_error if any required object is unavailable.
 */
std::vector<PinBundle> StagePins(const std::filesystem::path& root,
                                 const std::filesystem::path& stage,
                                 const std::string& previous,
                                 const std::string& target, bool tips_only,
                                 std::set<std::string>& required);

/** @brief Verify all required pin bundles and their prerequisites.
 * @throws std::runtime_error if a required chain is missing or damaged.
 */
void VerifyPins(const std::filesystem::path& root,
                const std::set<std::string>& required);
/** @brief Copy verified dependencies before the main completion record.
 * @throws std::runtime_error on incomplete media writes.
 */
void WritePins(const std::filesystem::path& root,
               const std::vector<PinBundle>& pins);

/** @brief Restore indexed pins recursively from the selected offline remote.
 * @param remote Explicit remote or empty to require a unique offline remote.
 * @param checkout Root of the local parent worktree.
 * @throws std::runtime_error when local edits or missing pins block checkout.
 */
void UpdatePins(const std::string& remote,
                const std::filesystem::path& checkout);

/** @brief Select a single offline remote, rejecting network locations.
 * @throws std::runtime_error when the requested remote cannot be selected.
 */
std::string SelectRemote(const std::string& name,
                         const std::filesystem::path& checkout);
}  // namespace git_offline
#endif  // GIT_OFFLINE_SRC_SUBMODULES_H_
