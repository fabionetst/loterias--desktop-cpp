#pragma once

#include <filesystem>
#include <string>

namespace loterias {

std::filesystem::path resolveResourceFile(const std::string& relativePath);
std::filesystem::path userDataDir();
std::filesystem::path userCacheFile(const std::string& storageKey);

} // namespace loterias
