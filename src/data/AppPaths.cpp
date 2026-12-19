#include "data/AppPaths.hpp"

#include <glib.h>

#include <vector>

namespace loterias {

namespace {

std::filesystem::path executableDir() {
    std::error_code ec;
    auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec && !exe.empty()) {
        return exe.parent_path();
    }
    return std::filesystem::current_path();
}

} // namespace

std::filesystem::path resolveResourceFile(const std::string& relativePath) {
    const auto exeDir = executableDir();
    const auto cwd = std::filesystem::current_path();

    const std::vector<std::filesystem::path> candidates = {
        exeDir / relativePath,
        cwd / relativePath,
        exeDir.parent_path() / relativePath,
    };

    for (const auto& candidate : candidates) {
        std::error_code ec;
        if (std::filesystem::exists(candidate, ec)) {
            return candidate;
        }
    }
    return exeDir / relativePath;
}

std::filesystem::path userDataDir() {
    const char* xdg = g_get_user_data_dir();
    std::filesystem::path dir = xdg && *xdg ? std::filesystem::path(xdg) : std::filesystem::current_path();
    dir /= "loterias-desktop";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

std::filesystem::path userCacheFile(const std::string& storageKey) {
    return userDataDir() / (storageKey + ".json");
}

} // namespace loterias
