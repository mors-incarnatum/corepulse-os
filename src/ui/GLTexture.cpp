#include "ui/GLTexture.h"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#include <GLFW/glfw3.h>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

bool GLTexture::loadFromFile(const std::string& filename) {
    reset();
    int w = 0, h = 0, channels = 0;
    unsigned char* data = stbi_load(filename.c_str(), &w, &h, &channels, 4);
    if (!data || w <= 0 || h <= 0) {
        if (data) stbi_image_free(data);
        return false;
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    if (tex == 0) {
        stbi_image_free(data);
        return false;
    }

    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(data);
    textureId_ = static_cast<unsigned int>(tex);
    width_     = w;
    height_    = h;
    return true;
}

void GLTexture::reset() noexcept {
    if (textureId_ != 0) {
        GLuint tex = static_cast<GLuint>(textureId_);
        glDeleteTextures(1, &tex);
        textureId_ = 0;
        width_     = 0;
        height_    = 0;
    }
}
