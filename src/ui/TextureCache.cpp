#include "ui/TextureCache.h"
#include "common/PathResolver.h"

const GLTexture& TextureCache::get(const std::string& assetName) {
    auto it = cache_.find(assetName);
    if (it != cache_.end()) {
        return it->second;
    }

    GLTexture tex;
    tex.loadFromFile(PathResolver::resolveAsset(assetName));
    auto [inserted, _] = cache_.emplace(assetName, std::move(tex));
    return inserted->second;
}

void TextureCache::clear() noexcept {
    cache_.clear();
}
