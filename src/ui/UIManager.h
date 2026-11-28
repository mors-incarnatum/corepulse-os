#pragma once

#include "AWindow.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class UIManager {
public:
    static UIManager& getInstance();

    UIManager(const UIManager&) = delete;
    UIManager& operator=(const UIManager&) = delete;
    UIManager(UIManager&&) = delete;
    UIManager& operator=(UIManager&&) = delete;

    void initialize();
    // Must be called BEFORE destroying the OpenGL/GLFW context so RAII textures clean up safely
    void shutdown();

    void exitApplication() noexcept { applicationShouldClose_ = true; }
    void requestShutdownConfirmation() noexcept { showShutdownPrompt_ = true; }
    bool isApplicationClosing() const noexcept { return applicationShouldClose_; }

    void registerWindow(const std::string& key, std::shared_ptr<AWindow> window);
    void showWindow(const std::string& key);
    void hideWindow(const std::string& key);
    void toggleWindow(const std::string& key);
    void focusWindow(const std::string& key);

    std::shared_ptr<AWindow> getWindow(const std::string& key) const;

    template <typename T>
    std::shared_ptr<T> getTypedWindow(const std::string& key) const {
        return std::dynamic_pointer_cast<T>(getWindow(key));
    }

    const std::vector<std::pair<std::string, std::shared_ptr<AWindow>>>& orderedWindows() const noexcept {
        return orderedWindows_;
    }

    // Decoupled cross-window callbacks (avoids circular header dependencies across UI modules)
    void setProcessInspectorByPidHandler(std::function<void(int)> handler);
    void setProcessInspectorByNameHandler(std::function<void(const std::string&)> handler);
    void setOpenCreateProcessDialogHandler(std::function<void()> handler);

    void openProcessInspector(int pid);
    void openProcessInspector(const std::string& processName);
    void openCreateProcessDialog();

    // Status toast notification shown subtly on desktop/taskbar
    void pushToast(const std::string& message, float durationSeconds = 3.0f);

    void updateAllWindows(float deltaSeconds);
    void renderAllWindows();

private:
    UIManager() = default;
    ~UIManager() = default;

    void renderToastOverlay();
    void renderShutdownPromptModal();

    std::unordered_map<std::string, std::shared_ptr<AWindow>>       windowMap_;
    std::vector<std::pair<std::string, std::shared_ptr<AWindow>>>   orderedWindows_;

    std::function<void(int)>                inspectPidHandler_;
    std::function<void(const std::string&)> inspectNameHandler_;
    std::function<void()>                   openCreatorHandler_;

    std::string toastMessage_;
    float       toastTimer_             = 0.0f;
    bool        showShutdownPrompt_     = false;
    bool        applicationShouldClose_ = false;
};
