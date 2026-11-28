#include "common/PathResolver.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

bool isProjectRootCandidate(const std::filesystem::path& dir) {
    std::error_code ec;
    return std::filesystem::is_directory(dir / "assets", ec) ||
           std::filesystem::exists(dir / "corepulse-os.vcxproj", ec) ||
           std::filesystem::exists(dir / "config.txt", ec);
}

std::filesystem::path executableDirectory() {
#ifdef _WIN32
    wchar_t buffer[MAX_PATH * 4] = {};
    DWORD len = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
    if (len > 0 && len < std::size(buffer)) {
        return std::filesystem::path(buffer).parent_path();
    }
#endif
    std::error_code ec;
    return std::filesystem::current_path(ec);
}

} // namespace

namespace PathResolver {

std::filesystem::path projectRoot() {
    std::error_code ec;
    const std::filesystem::path cwd = std::filesystem::current_path(ec);
    if (!cwd.empty() && isProjectRootCandidate(cwd)) {
        return cwd;
    }

    std::filesystem::path cursor = executableDirectory();
    for (int depth = 0; depth <= 4 && !cursor.empty(); ++depth) {
        if (isProjectRootCandidate(cursor)) {
            return cursor;
        }
        const std::filesystem::path parent = cursor.parent_path();
        if (parent == cursor) {
            break;
        }
        cursor = parent;
    }

    return !cwd.empty() ? cwd : executableDirectory();
}

std::string resolveAsset(std::string_view assetFilename) {
    return (projectRoot() / "assets" / std::filesystem::path(assetFilename)).string();
}

std::string resolveRootFile(std::string_view filename) {
    if (filename.empty()) {
        return "";
    }
    const std::filesystem::path p(filename);
    if (p.is_absolute() || p.has_parent_path()) {
        return p.string();
    }
    return (projectRoot() / p).string();
}

} // namespace PathResolver
