#pragma once

#include <imgui.h>
#include <string>

class OSKernelController;
class UIManager;

enum class WindowLayer : int {
    Background  = 0, // Desktop wallpaper & desktop icons
    Workspace   = 1, // Floating user/system windows (Terminal, TaskManager, ProcessWindow, etc.)
    Shell       = 2, // Taskbar & StartMenu
    BootOverlay = 3  // BIOS POST / Boot screen
};

// RAII scope guard guaranteeing ImGui::End() is ALWAYS paired with ImGui::Begin(),
// even when the window is collapsed (ImGui::Begin returns false) or on early return.
class ScopedImGuiWindow {
public:
    ScopedImGuiWindow(const char* name, bool* pOpen = nullptr, ImGuiWindowFlags flags = 0)
        : active_(true), expanded_(ImGui::Begin(name, pOpen, flags)) {}

    ~ScopedImGuiWindow() {
        if (active_) {
            ImGui::End();
        }
    }

    ScopedImGuiWindow(const ScopedImGuiWindow&) = delete;
    ScopedImGuiWindow& operator=(const ScopedImGuiWindow&) = delete;

    explicit operator bool() const noexcept { return expanded_; }
    bool isExpanded() const noexcept { return expanded_; }

private:
    bool active_   = false;
    bool expanded_ = false;
};

class AWindow {
public:
    AWindow(std::string name,
            WindowLayer layer,
            OSKernelController& controller,
            UIManager& uiManager)
        : windowName_(std::move(name)),
          layer_(layer),
          controller_(controller),
          uiManager_(uiManager) {}

    virtual ~AWindow() = default;

    AWindow(const AWindow&) = delete;
    AWindow& operator=(const AWindow&) = delete;

    virtual void update(float /*deltaSeconds*/) {}
    virtual void draw() = 0;

    void show() noexcept {
        isVisible_    = true;
        pendingFocus_ = true;
    }
    void hide() noexcept {
        isVisible_    = false;
        pendingFocus_ = false;
    }
    void toggle() noexcept {
        if (isVisible_) hide();
        else show();
    }
    void requestFocus() noexcept {
        isVisible_    = true;
        pendingFocus_ = true;
    }

    bool               isShown() const noexcept { return isVisible_; }
    WindowLayer        layer()   const noexcept { return layer_; }
    const std::string& name()    const noexcept { return windowName_; }

protected:
    void applyPendingFocus() noexcept {
        if (pendingFocus_) {
            ImGui::SetNextWindowFocus();
            pendingFocus_ = false;
        }
    }

    std::string         windowName_;
    WindowLayer         layer_        = WindowLayer::Workspace;
    OSKernelController& controller_;
    UIManager&          uiManager_;
    bool                isVisible_    = false;
    bool                pendingFocus_ = false;
};
