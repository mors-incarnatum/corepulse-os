#include "UIConfig.h"
#include <algorithm>

float UIConfig::scaleFactor_ = 1.0f;

void UIConfig::initialize(GLFWwindow* window) {
    float scale = 1.0f;
    if (window != nullptr) {
        float xscale = 1.0f, yscale = 1.0f;
        glfwGetWindowContentScale(window, &xscale, &yscale);
        scale = std::max(xscale, yscale);
    }
    scaleFactor_ = std::clamp(scale, 1.0f, 1.5f);
}
