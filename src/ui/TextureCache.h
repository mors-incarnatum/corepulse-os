#pragma once

#include "ui/GLTexture.h"
#include <string>
#include <unordered_map>

// Deduplicated OpenGL texture cache resolving assets relative to the project root.
class TextureCache {
public:
    TextureCache() = default;
    ~TextureCache() = default;

    TextureCache(const TextureCache&) = delete;
    TextureCache& operator=(const TextureCache&) = delete;

    const GLTexture& get(const std::string& assetName);
    void clear() noexcept;

private:
    std::unordered_map<std::string, GLTexture> cache_;
};
