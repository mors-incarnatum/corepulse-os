#pragma once

#include <chrono>
#include <GLFW/glfw3.h>

class GUIApplication {
public:
    GUIApplication() = default;
    ~GUIApplication();

    GUIApplication(const GUIApplication&) = delete;
    GUIApplication& operator=(const GUIApplication&) = delete;

    bool initialize(const char* configPath = "config.txt");
    void run();

private:
    void updateLogic(float deltaSeconds);
    void renderFrame();
    void shutdown();

    GLFWwindow*                           window_       = nullptr;
    std::chrono::steady_clock::time_point lastFrameTime_{};
};
