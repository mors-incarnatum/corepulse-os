#include "ui/UIManager.h"
#include "controller/OSKernelController.h"

#include <algorithm>

UIManager::UIManager(OSKernelController& controller)
    : controller_(controller) {
}

void UIManager::initialize(float dpiScale) {
    dpiScale_               = std::clamp(dpiScale, 1.0f, 1.5f);
    toastTimer_             = 0.0f;
    toastMessage_.clear();
    showShutdownPrompt_     = false;
    applicationShouldClose_ = false;
    snapshotTimer_          = 0.0f;
    forceRefreshSnapshot();
}

void UIManager::shutdown() {
    orderedWindows_.clear();
    windowMap_.clear();
    textures_.clear();
    inspectPidHandler_       = nullptr;
    inspectNameHandler_      = nullptr;
    openInspectorTabHandler_ = nullptr;
    openCreatorHandler_      = nullptr;
    toastMessage_.clear();
    toastTimer_         = 0.0f;
    showShutdownPrompt_ = false;
}

void UIManager::forceRefreshSnapshot() {
    frameSnapshot_ = controller_.captureSystemSnapshot();
    snapshotTimer_ = 0.0f;
}

void UIManager::registerWindow(const std::string& key, std::shared_ptr<AWindow> window) {
    if (!window) return;
    auto it = windowMap_.find(key);
    if (it != windowMap_.end()) {
        orderedWindows_.erase(
            std::remove_if(orderedWindows_.begin(), orderedWindows_.end(),
                [&key](const auto& pair) { return pair.first == key; }),
            orderedWindows_.end()
        );
    }
    windowMap_[key] = window;
    orderedWindows_.emplace_back(key, std::move(window));
    std::stable_sort(orderedWindows_.begin(), orderedWindows_.end(), [](const auto& a, const auto& b) {
        return static_cast<int>(a.second->layer()) < static_cast<int>(b.second->layer());
    });
}

void UIManager::showWindow(const std::string& key) {
    if (auto win = getWindow(key)) win->show();
}

void UIManager::hideWindow(const std::string& key) {
    if (auto win = getWindow(key)) win->hide();
}

void UIManager::toggleWindow(const std::string& key) {
    if (auto win = getWindow(key)) win->toggle();
}

void UIManager::focusWindow(const std::string& key) {
    if (auto win = getWindow(key)) win->requestFocus();
}

std::shared_ptr<AWindow> UIManager::getWindow(const std::string& key) const {
    auto it = windowMap_.find(key);
    if (it != windowMap_.end()) return it->second;
    return nullptr;
}

void UIManager::setProcessInspectorByPidHandler(std::function<void(int)> handler) {
    inspectPidHandler_ = std::move(handler);
}

void UIManager::setProcessInspectorByNameHandler(std::function<void(const std::string&)> handler) {
    inspectNameHandler_ = std::move(handler);
}

void UIManager::setOpenProcessInspectorTabHandler(std::function<void()> handler) {
    openInspectorTabHandler_ = std::move(handler);
}

void UIManager::setOpenCreateProcessDialogHandler(std::function<void()> handler) {
    openCreatorHandler_ = std::move(handler);
}

void UIManager::openProcessInspector(int pid) {
    if (inspectPidHandler_) inspectPidHandler_(pid);
    focusWindow("process");
}

void UIManager::openProcessInspector(const std::string& processName) {
    if (inspectNameHandler_) inspectNameHandler_(processName);
    focusWindow("process");
}

void UIManager::openProcessInspectorTab() {
    if (openInspectorTabHandler_) openInspectorTabHandler_();
    focusWindow("process");
}

void UIManager::openCreateProcessDialog() {
    if (openCreatorHandler_) openCreatorHandler_();
    focusWindow("process");
}

void UIManager::pushToast(const std::string& message, float durationSeconds) {
    toastMessage_ = message;
    toastTimer_ = durationSeconds > 0.0f ? durationSeconds : 3.0f;
}

void UIManager::updateAllWindows(float deltaSeconds) {
    if (toastTimer_ > 0.0f) {
        toastTimer_ = std::max(0.0f, toastTimer_ - deltaSeconds);
    }

    snapshotTimer_ += deltaSeconds;
    if (snapshotTimer_ >= 0.05f) {
        snapshotTimer_ = 0.0f;
        frameSnapshot_ = controller_.captureSystemSnapshot();
    }

    auto windowsCopy = orderedWindows_;
    for (const auto& pair : windowsCopy) {
        if (pair.second) {
            pair.second->update(deltaSeconds);
        }
    }
}

void UIManager::renderAllWindows() {
    auto windowsCopy = orderedWindows_;
    for (const auto& pair : windowsCopy) {
        if (pair.second && pair.second->isShown()) {
            pair.second->draw();
        }
    }
    renderToastOverlay();
    renderShutdownPromptModal();
}

void UIManager::renderToastOverlay() {
    if (toastTimer_ <= 0.0f || toastMessage_.empty()) return;
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(
        ImVec2(vp->Pos.x + vp->Size.x - scale(18.0f), vp->Pos.y + vp->Size.y - scale(58.0f)),
        ImGuiCond_Always,
        ImVec2(1.0f, 1.0f));
    ImGui::SetNextWindowBgAlpha(0.85f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoMove;
    ScopedImGuiWindow win("##ToastOverlay", nullptr, flags);
    if (win) {
        ImGui::TextUnformatted(toastMessage_.c_str());
    }
}

void UIManager::renderShutdownPromptModal() {
    if (showShutdownPrompt_) {
        ImGui::OpenPopup("Shut Down CSOPESY OS");
        showShutdownPrompt_ = false;
    }
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Shut Down CSOPESY OS", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
        ImGui::Text("Are you sure you want to shut down CSOPESY Multitasking OS?\nActive worker threads and kernel subsystems will be stopped cleanly.");
        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.15f, 0.15f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.88f, 0.22f, 0.22f, 1.0f));
        if (ImGui::Button("Shut Down", ImVec2(scale(120.0f), 0.0f))) {
            exitApplication();
            ImGui::CloseCurrentPopup();
        }
        ImGui::PopStyleColor(2);
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(scale(120.0f), 0.0f))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
