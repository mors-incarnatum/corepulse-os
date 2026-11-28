#pragma once

#include "controller/KernelSnapshots.h"
#include "ui/AWindow.h"
#include "ui/TextureCache.h"

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class OSKernelController;

class UIManager {
public:
    explicit UIManager(OSKernelController& controller);
    ~UIManager() = default;

    UIManager(const UIManager&) = delete;
    UIManager& operator=(const UIManager&) = delete;
    UIManager(UIManager&&) = delete;
    UIManager& operator=(UIManager&&) = delete;

    void initialize(float dpiScale = 1.0f);
    // Must be called BEFORE destroying the OpenGL/GLFW context so RAII textures clean up safely
    void shutdown();

    void exitApplication() noexcept { applicationShouldClose_ = true; }
    void requestShutdownConfirmation() noexcept { showShutdownPrompt_ = true; }
    bool isApplicationClosing() const noexcept { return applicationShouldClose_; }

    // Unified DPI scaling helpers
    float  dpiScale() const noexcept { return dpiScale_; }
    float  scale(float px) const noexcept { return px * dpiScale_; }
    ImVec2 scale(ImVec2 size) const noexcept { return ImVec2(size.x * dpiScale_, size.y * dpiScale_); }

    // Deduplicated asset textures
    const GLTexture& texture(const std::string& assetName) { return textures_.get(assetName); }

    // Shared per-frame snapshot (refreshed at 20 Hz + on explicit events)
    const SystemFrameSnapshot& frameSnapshot() const noexcept { return frameSnapshot_; }
    void                       forceRefreshSnapshot();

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

    // Decoupled cross-window callbacks
    void setProcessInspectorByPidHandler(std::function<void(int)> handler);
    void setProcessInspectorByNameHandler(std::function<void(const std::string&)> handler);
    void setOpenProcessInspectorTabHandler(std::function<void()> handler);
    void setOpenCreateProcessDialogHandler(std::function<void()> handler);

    void openProcessInspector(int pid);
    void openProcessInspector(const std::string& processName);
    void openProcessInspectorTab();
    void openCreateProcessDialog();

    void pushToast(const std::string& message, float durationSeconds = 3.0f);

    void updateAllWindows(float deltaSeconds);
    void renderAllWindows();

private:
    void renderToastOverlay();
    void renderShutdownPromptModal();

    OSKernelController&                                           controller_;
    TextureCache                                                  textures_;
    float                                                         dpiScale_ = 1.0f;

    SystemFrameSnapshot                                           frameSnapshot_{};
    float                                                         snapshotTimer_ = 0.0f;

    std::unordered_map<std::string, std::shared_ptr<AWindow>>     windowMap_;
    std::vector<std::pair<std::string, std::shared_ptr<AWindow>>> orderedWindows_;

    std::function<void(int)>                inspectPidHandler_;
    std::function<void(const std::string&)> inspectNameHandler_;
    std::function<void()>                   openInspectorTabHandler_;
    std::function<void()>                   openCreatorHandler_;

    std::string toastMessage_;
    float       toastTimer_             = 0.0f;
    bool        showShutdownPrompt_     = false;
    bool        applicationShouldClose_ = false;
};
