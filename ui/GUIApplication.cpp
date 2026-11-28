#include "GUIApplication.h"
#include "UIConfig.h"
#include "UIManager.h"
#include "BIOSBootWindow.h"
#include "Desktop.h"
#include "Taskbar.h"
#include "StartMenu.h"
#include "SearchWindow.h"
#include "TerminalWindow.h"
#include "TaskManagerUI.h"
#include "ProcessWindow.h"
#include "MemoryExplorerWindow.h"
#include "ConfigWindow.h"
#include "../controller/OSKernelController.h"
#include "../imgui.h"
#include "../imgui_impl_glfw.h"
#include "../imgui_impl_opengl3.h"
#include <iostream>

GUIApplication::~GUIApplication() {
    shutdown();
}

static void windowCloseCallback(GLFWwindow* window) {
    glfwSetWindowShouldClose(window, GLFW_FALSE);
    auto bios = UIManager::getInstance().getWindow("bios");
    if (bios && bios->isShown()) {
        UIManager::getInstance().exitApplication();
    } else {
        UIManager::getInstance().requestShutdownConfirmation();
    }
}

bool GUIApplication::initialize(const char* configPath) {
    OSKernelController::getInstance().setConfigPath(configPath ? configPath : "config.txt");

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
    glfwSetWindowCloseCallback(window_, windowCloseCallback);

    UIConfig::initialize(window_);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.PopupRounding = 6.0f;
    style.ScrollbarRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.TabRounding = 4.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;

    if (UIConfig::getScaleFactor() > 1.0f) {
        style.ScaleAllSizes(UIConfig::getScaleFactor());
        io.FontGlobalScale = UIConfig::getScaleFactor();
    }

    ImGui_ImplGlfw_InitForOpenGL(window_, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    UIManager::getInstance().initialize();

    auto biosWin = std::make_shared<BIOSBootWindow>();
    auto desktopWin = std::make_shared<Desktop>();
    auto taskbarWin = std::make_shared<Taskbar>();
    auto startMenuWin = std::make_shared<StartMenu>();
    auto searchWin = std::make_shared<SearchWindow>();
    auto terminalWin = std::make_shared<TerminalWindow>();
    auto taskManagerWin = std::make_shared<TaskManagerUI>();
    auto processWin = std::make_shared<ProcessWindow>();
    auto memoryExplorerWin = std::make_shared<MemoryExplorerWindow>();
    auto configWin = std::make_shared<ConfigWindow>();

    UIManager::getInstance().registerWindow("bios", biosWin);
    UIManager::getInstance().registerWindow("desktop", desktopWin);
    UIManager::getInstance().registerWindow("taskbar", taskbarWin);
    UIManager::getInstance().registerWindow("startMenu", startMenuWin);
    UIManager::getInstance().registerWindow("search", searchWin);
    UIManager::getInstance().registerWindow("terminal", terminalWin);
    UIManager::getInstance().registerWindow("taskManager", taskManagerWin);
    UIManager::getInstance().registerWindow("process", processWin);
    UIManager::getInstance().registerWindow("memoryExplorer", memoryExplorerWin);
    UIManager::getInstance().registerWindow("config", configWin);

    UIManager::getInstance().setProcessInspectorByPidHandler([processWin](int pid) {
        processWin->inspectByPid(pid);
    });
    UIManager::getInstance().setProcessInspectorByNameHandler([processWin](const std::string& name) {
        processWin->inspectByName(name);
    });
    UIManager::getInstance().setOpenCreateProcessDialogHandler([processWin]() {
        processWin->openCreatorTab();
    });

    UIManager::getInstance().showWindow("bios");

    lastFrameTime_ = std::chrono::steady_clock::now();
    return true;
}

void GUIApplication::run() {
    while (window_ && !glfwWindowShouldClose(window_) && !UIManager::getInstance().isApplicationClosing()) {
        glfwPollEvents();
        auto now = std::chrono::steady_clock::now();
        std::chrono::duration<float> elapsed = now - lastFrameTime_;
        lastFrameTime_ = now;
        float deltaSeconds = elapsed.count();
        if (deltaSeconds < 0.0f) deltaSeconds = 0.0f;
        if (deltaSeconds > 0.1f) deltaSeconds = 0.1f;

        updateLogic(deltaSeconds);
        renderFrame();
    }
}

void GUIApplication::updateLogic(float deltaSeconds) {
    UIManager::getInstance().updateAllWindows(deltaSeconds);
}

void GUIApplication::renderFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    UIManager::getInstance().renderAllWindows();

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

    OSKernelController::getInstance().shutdownSystem();
    UIManager::getInstance().shutdown();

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
