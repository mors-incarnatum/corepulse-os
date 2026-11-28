#include "ui/Taskbar.h"
#include "common/TimeUtils.h"
#include "controller/OSKernelController.h"
#include "ui/UIManager.h"

#include <imgui.h>
#include <cstdio>

Taskbar::Taskbar(OSKernelController& controller, UIManager& uiManager)
    : AWindow("Taskbar", WindowLayer::Shell, controller, uiManager) {
}

void Taskbar::draw() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    const float barHeight = uiManager_.scale(44.0f);

    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, vp->Pos.y + vp->Size.y - barHeight));
    ImGui::SetNextWindowSize(ImVec2(vp->Size.x, barHeight));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                             ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoScrollWithMouse |
                             ImGuiWindowFlags_NoScrollbar;

    ScopedImGuiWindow win("##TaskbarWindow", nullptr, flags);
    if (!win) {
        return;
    }

    drawAppIcons();
    ImGui::SameLine();
    drawOpenWindowPills();
    ImGui::SameLine();
    drawSystemTray();
}

void Taskbar::drawAppIcons() {
    const ImVec2 iconSize = uiManager_.scale(ImVec2(24.0f, 24.0f));
    const auto& snap = uiManager_.frameSnapshot();

    auto iconButton = [&iconSize](const char* id, const GLTexture& tex, const char* fallbackLabel) -> bool {
        if (tex.valid()) {
            return ImGui::ImageButton(id, tex.imguiId(), iconSize);
        }
        return ImGui::Button(fallbackLabel);
    };

    // 1. Start Menu
    const GLTexture& startBtnTex = uiManager_.texture("start-button.png").valid()
        ? uiManager_.texture("start-button.png")
        : uiManager_.texture("start.png");
    if (iconButton("##TaskbarStart", startBtnTex, "Start")) {
        uiManager_.toggleWindow("startMenu");
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Start Menu");
    ImGui::SameLine();

    // 2. Terminal
    if (iconButton("##TaskbarTerminal", uiManager_.texture("folder.png"), "Term")) {
        uiManager_.toggleWindow("terminal");
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Terminal (root:\\>)");
    ImGui::SameLine();

    // 3. Task Manager
    if (iconButton("##TaskbarTaskManager", uiManager_.texture("chart.png"), "Tasks")) {
        uiManager_.toggleWindow("taskManager");
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Task Manager");
    ImGui::SameLine();

    // 4. Memory & Logs
    if (iconButton("##TaskbarMemExplorer", uiManager_.texture("folder.png"), "Mem")) {
        uiManager_.toggleWindow("memoryExplorer");
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Memory & Logs");
    ImGui::SameLine();

    // 5. Init / Config
    if (iconButton("##TaskbarInit", uiManager_.texture("init.png"), "Init")) {
        if (!snap.initialized) {
            if (controller_.initializeSystem()) {
                uiManager_.forceRefreshSnapshot();
                uiManager_.pushToast("Kernel Initialized");
            } else {
                uiManager_.pushToast("Failed to initialize kernel");
            }
        } else {
            uiManager_.toggleWindow("config");
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(snap.initialized ? "System Config" : "Initialize Kernel");
    }
    ImGui::SameLine();

    // 6. Batch Gen Start
    const bool batchRunning = snap.cpu.generatorRunning;
    if (batchRunning) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.65f, 0.15f, 1.0f));
    }
    if (iconButton("##TaskbarStartGen", uiManager_.texture("start.png"), "StartGen")) {
        if (controller_.startBatchGenerator()) {
            uiManager_.forceRefreshSnapshot();
            uiManager_.pushToast("Batch Generator Started");
        } else {
            uiManager_.pushToast(snap.initialized ? "Batch Generator Already Running" : "System not initialized");
        }
    }
    if (batchRunning) {
        ImGui::PopStyleColor();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Start Batch Generator");
    ImGui::SameLine();

    // 7. Batch Gen Stop
    if (iconButton("##TaskbarStopGen", uiManager_.texture("stop.png"), "StopGen")) {
        if (controller_.stopBatchGenerator()) {
            uiManager_.forceRefreshSnapshot();
            uiManager_.pushToast("Batch Generator Stopped");
        } else {
            uiManager_.pushToast("Batch Generator is not running");
        }
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Stop Batch Generator");
    ImGui::SameLine();

    // 8. Search
    if (iconButton("##TaskbarSearch", uiManager_.texture("search.png"), "Search")) {
        uiManager_.toggleWindow("search");
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("System Search");
}

void Taskbar::drawOpenWindowPills() {
    for (const auto& [key, win] : uiManager_.orderedWindows()) {
        if (win && win->layer() == WindowLayer::Workspace && win->isShown()) {
            ImGui::SameLine();
            if (ImGui::Button(win->name().c_str())) {
                uiManager_.focusWindow(key);
            }
        }
    }
}

void Taskbar::drawSystemTray() {
    const auto& snap = uiManager_.frameSnapshot();
    const std::string clockStr = TimeUtils::nowTrayClock();

    char trayBuf[128];
    std::snprintf(trayBuf, sizeof(trayBuf), "CPU %d%% | MEM %d%% | %s",
                  static_cast<int>(snap.cpu.utilizationPercent),
                  static_cast<int>(snap.memory.utilizationPercent),
                  clockStr.c_str());

    const float availWidth = ImGui::GetContentRegionAvail().x;
    const float pwrButtonWidth = uiManager_.scale(45.0f);
    const float textWidth = ImGui::CalcTextSize(trayBuf).x;
    const float totalTrayWidth = textWidth + pwrButtonWidth + uiManager_.scale(30.0f);

    if (availWidth > totalTrayWidth) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availWidth - totalTrayWidth));
    }

    ImGui::TextUnformatted(trayBuf);
    ImGui::SameLine();

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.15f, 0.15f, 1.0f));
    if (ImGui::Button("PWR", ImVec2(pwrButtonWidth, uiManager_.scale(24.0f)))) {
        uiManager_.requestShutdownConfirmation();
    }
    ImGui::PopStyleColor();
}
