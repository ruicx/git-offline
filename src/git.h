/** @file git.h
 * @brief Git subprocess boundary.
 */
#ifndef GIT_OFFLINE_SRC_GIT_H_
#define GIT_OFFLINE_SRC_GIT_H_

#include <string>
#include <vector>

namespace git_offline {
/** @brief Restrict child Git transports for the lifetime of this command.
 * @throws std::runtime_error if setting the process environment fails.
 */
void OfflineOnly();
/** @brief Execute Git with literal arguments, returning stdout without trailing
 * line breaks.
 * @throws std::runtime_error if Git fails.
 */
std::string Git(const std::vector<std::string>& args);
}  // namespace git_offline

#endif  // GIT_OFFLINE_SRC_GIT_H_
