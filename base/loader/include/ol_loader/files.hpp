#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <sys/types.h>

namespace ol::loader {

std::optional<std::string> readFile(const char *path);

/* Nothing for one that is larger, or what is not a file. */
std::optional<std::string> readSmallFile(const std::string &path, off_t most);

/* Goes through a second file, so that a write that is cut off leaves the old one alone. */
bool replaceFile(const std::string &path, std::string_view text);

/* Whether a name comes first in a list. Case does not matter, as it does not on most computers either. */
bool comesBefore(std::string_view a, std::string_view b);

/* Whether the name of a file or folder can be shown, and is the same after it was saved in the settings. `room` is with
 * the zero at its end. */
bool isUsableName(std::string_view name, size_t room);

/* What is in a folder, sorted, without what is hidden. */
std::vector<std::string> namesIn(const std::string &folder);
std::vector<std::string> foldersIn(const std::string &folder);

} // namespace ol::loader
