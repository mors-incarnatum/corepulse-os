#include "ui/GUIApplication.h"
#include "common/PathResolver.h"
#include "ui/BIOSBootWindow.h"
#include "ui/ConfigWindow.h"
#include "ui/Desktop.h"
#include "ui/MemoryExplorerWindow.h"
#include "ui/ProcessWindow.h"
#include "ui/SearchWindow.h"
#include "ui/StartMenu.h"
#include "ui/TaskManagerUI.h"
#include "ui/Taskbar.h"
#include "ui/TerminalWindow.h"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <algorithm>
#include <iostream>

GUIApplication::GUIApplication(const char* configPath)
    : controller_(configPath ? configPath : "config.txt"),
      uiManager_(controller_) {
}

GUIApplication::~GUIApplication() {
    shutdown();
}

void GUIApplication::windowCloseCallback(GLFWwindow* window) {
    glfwSetWindowShouldClose(window, GLFW_FALSE);
    auto* app = static_cast<GUIApplication*>(glfwGetWindowUserPointer(window));
    if (app) {
        app->handleCloseRequested();
    }
}

void GUIApplication::handleCloseRequested() {
    auto bios = uiManager_.getWindow("bios");
    if (bios && bios->isShown()) {
        uiManager_.exitApplication();
    } else {
        uiManager_.requestShutdownConfirmation();
    }
}

bool GUIApplication::initialize(const char* configPath) {
    if (configPath != nullptr && configPath[0] != '\0') {
        controller_.setConfigPath(configPath);
    }

    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW\n";
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    window_ = glfwCreateWindow(1366, 768, "CSOPESY Multitasking OS", nullptr, nullptr);
    if (!window_) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(window_);
    glfwSwapInterval(1);
    glfwSetWindowUserPointer(window_, this);
    glfwSetWindowCloseCallback(window_, windowCloseCallback);

    float xscale = 1.0f, yscale = 1.0f;
    glfwGetWindowContentScale(window_, &xscale, &yscale);
    const float dpiScale = std::clamp(std::max(xscale, yscale), 1.0f, 1.5f);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    iniFilePath_ = PathResolver::resolveRootFile("imgui.ini");
    io.IniFilename = iniFilePath_.c_str();

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding    = 6.0f;
    style.FrameRounding     = 4.0f;
    style.PopupRounding     = 6.0f;
    style.ScrollbarRounding = 4.0f;
    style.GrabRounding      = 4.0f;
    style.TabRounding       = 4.0f;
    style.WindowBorderSize  = 1.0f;
    style.FrameBorderSize   = 0.0f;

    if (dpiScale > 1.0f) {
        style.ScaleAllSizes(dpiScale);
        io.FontGlobalScale = dpiScale;
    }

    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    uiManager_.initialize(dpiScale);

    auto biosWin           = std::make_shared<BIOSBootWindow>(controller_, uiManager_);
    auto desktopWin        = std::make_shared<Desktop>(controller_, uiManager_);
    auto taskbarWin        = std::make_shared<Taskbar>(controller_, uiManager_);
    auto startMenuWin      = std::make_shared<StartMenu>(controller_, uiManager_);
    auto searchWin         = std::make_shared<SearchWindow>(controller_, uiManager_);
    auto terminalWin       = std::make_shared<TerminalWindow>(controller_, uiManager_);
    auto taskManagerWin    = std::make_shared<TaskManagerUI>(controller_, uiManager_);
    auto processWin        = std::make_shared<ProcessWindow>(controller_, uiManager_);
    auto memoryExplorerWin = std::make_shared<MemoryExplorerWindow>(controller_, uiManager_);
    auto configWin         = std::make_shared<ConfigWindow>(controller_, uiManager_);

    uiManager_.registerWindow("bios", biosWin);
    uiManager_.registerWindow("desktop", desktopWin);
    uiManager_.registerWindow("taskbar", taskbarWin);
    uiManager_.registerWindow("startMenu", startMenuWin);
    uiManager_.registerWindow("search", searchWin);
    uiManager_.registerWindow("terminal", terminalWin);
    uiManager_.registerWindow("taskManager", taskManagerWin);
    uiManager_.registerWindow("process", processWin);
    uiManager_.registerWindow("memoryExplorer", memoryExplorerWin);
    uiManager_.registerWindow("config", configWin);

    uiManager_.setProcessInspectorByPidHandler([processWin](int pid) {
        processWin->inspectByPid(pid);
    });
    uiManager_.setProcessInspectorByNameHandler([processWin](const std::string& name) {
        processWin->inspectByName(name);
    });
    uiManager_.setOpenProcessInspectorTabHandler([processWin]() {
        processWin->openInspectorTab();
    });
    uiManager_.setOpenCreateProcessDialogHandler([processWin]() {
        processWin->openCreatorTab();
    });

    uiManager_.showWindow("bios");

    lastFrameTime_ = std::chrono::steady_clock::now();
    return true;
}

void GUIApplication::run() {
    while (window_ && !glfwWindowShouldClose(window_) && !uiManager_.isApplicationClosing()) {
        glfwPollEvents();
        const auto now = std::chrono::steady_clock::now();
        std::chrono::duration<float> elapsed = now - lastFrameTime_;
        lastFrameTime_ = now;
        const float deltaSeconds = std::clamp(elapsed.count(), 0.0f, 0.1f);

        updateLogic(deltaSeconds);
        renderFrame();
    }
}

void GUIApplication::updateLogic(float deltaSeconds) {
    uiManager_.updateAllWindows(deltaSeconds);
}

void GUIApplication::renderFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    uiManager_.renderAllWindows();

    ImGui::Render();
    int displayW = 0, displayH = 0;
    glfwGetFramebufferSize(window_, &displayW, &displayH);
    glViewport(0, 0, displayW, displayH);
    glClearColor(0.05f, 0.07f, 0.10f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window_);
}

void GUIApplication::shutdown() {
    if (!window_ && ImGui::GetCurrentContext() == nullptr) return;

    controller_.shutdownSystem();
    uiManager_.shutdown();

    if (ImGui::GetCurrentContext() != nullptr) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }

    if (window_) {
        glfwDestroyWindow(window_);
        window_ = nullptr;
        glfwTerminate();
    }
}
