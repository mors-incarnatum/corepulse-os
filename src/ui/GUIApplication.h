#pragma once

#include "controller/OSKernelController.h"
#include "ui/UIManager.h"

#include <GLFW/glfw3.h>
#include <chrono>
#include <string>

class GUIApplication {
public:
    explicit GUIApplication(const char* configPath = "config.txt");
    ~GUIApplication();

    GUIApplication(const GUIApplication&) = delete;
    GUIApplication& operator=(const GUIApplication&) = delete;

    bool initialize(const char* configPath = nullptr);
    void run();

private:
    static void windowCloseCallback(GLFWwindow* window);
    void        handleCloseRequested();
    void        updateLogic(float deltaSeconds);
    void        renderFrame();
    void        shutdown();

    OSKernelController                    controller_;
    UIManager                             uiManager_;
    std::string                           iniFilePath_;
    GLFWwindow*                           window_ = nullptr;
    std::chrono::steady_clock::time_point lastFrameTime_{};
};
