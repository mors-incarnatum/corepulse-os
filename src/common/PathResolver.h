#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace PathResolver {

// Locates the project root containing assets/, config.txt, or corepulse-os.vcxproj.
// Checks CWD first, then walks up from the running executable directory.
std::filesystem::path projectRoot();

// Resolves an asset path under <projectRoot>/assets/<assetFilename>.
std::string resolveAsset(std::string_view assetFilename);

// Resolves a root-anchored runtime/config filename unless an explicit path is supplied.
std::string resolveRootFile(std::string_view filename);

} // namespace PathResolver
