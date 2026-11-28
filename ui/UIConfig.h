#pragma once

#include "../imgui.h"
#include <GLFW/glfw3.h>

class UIConfig {
public:
    static void   initialize(GLFWwindow* window = nullptr);
    static float  getScaleFactor() noexcept { return scaleFactor_; }
    static ImVec2 scale(ImVec2 size) noexcept {
        return ImVec2(size.x * scaleFactor_, size.y * scaleFactor_);
    }

private:
    static float scaleFactor_;
};
