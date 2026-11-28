#pragma once

#include "../imgui.h"
#include <cstdint>
#include <string>

// Move-only RAII wrapper for OpenGL 2D textures.
// Must be destroyed or reset() BEFORE the OpenGL context (GLFWwindow) is destroyed.
class GLTexture {
public:
    GLTexture() noexcept = default;
    ~GLTexture() noexcept { reset(); }

    GLTexture(const GLTexture&) = delete;
    GLTexture& operator=(const GLTexture&) = delete;

    GLTexture(GLTexture&& other) noexcept
        : textureId_(other.textureId_), width_(other.width_), height_(other.height_) {
        other.textureId_ = 0;
        other.width_     = 0;
        other.height_    = 0;
    }

    GLTexture& operator=(GLTexture&& other) noexcept {
        if (this != &other) {
            reset();
            textureId_       = other.textureId_;
            width_           = other.width_;
            height_          = other.height_;
            other.textureId_ = 0;
            other.width_     = 0;
            other.height_    = 0;
        }
        return *this;
    }

    bool loadFromFile(const std::string& filename);
    void reset() noexcept;

    bool         valid()   const noexcept { return textureId_ != 0; }
    unsigned int id()      const noexcept { return textureId_; }
    int          width()   const noexcept { return width_; }
    int          height()  const noexcept { return height_; }
    ImTextureID  imguiId() const noexcept { return static_cast<ImTextureID>(static_cast<uintptr_t>(textureId_)); }

private:
    unsigned int textureId_ = 0;
    int          width_     = 0;
    int          height_    = 0;
};
