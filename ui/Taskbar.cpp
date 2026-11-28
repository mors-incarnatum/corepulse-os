#include "Taskbar.h"
#include "UIManager.h"
#include "UIConfig.h"
#include "../controller/OSKernelController.h"
#include "../kernel/TimeUtils.h"
#include "../imgui.h"
#include <cstdio>

Taskbar::Taskbar()
    : AWindow("Taskbar", WindowLayer::Shell) {
    if (!startBtnIcon_.loadFromFile("Start-Button-Vector-PNG-Images.png")) {
        startBtnIcon_.loadFromFile("start.png");
    }
    folderIcon_.loadFromFile("folder.png");
    initIcon_.loadFromFile("init.png");
    startGenIcon_.loadFromFile("start.png");
    stopGenIcon_.loadFromFile("stop.png");
    chartIcon_.loadFromFile("chart.png");
    searchIcon_.loadFromFile("search.png");
}

void Taskbar::draw() {
    ImGuiViewport* vp = ImGui::GetMainViewport();
    float barHeight = 44.0f;
    
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x, vp->Pos.y + vp->Size.y - barHeight));
    ImGui::SetNextWindowSize(ImVec2(vp->Size.x, barHeight));
    
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | 
                             ImGuiWindowFlags_NoMove | 
                             ImGuiWindowFlags_NoResize | 
                             ImGuiWindowFlags_NoSavedSettings | 
                             ImGuiWindowFlags_NoScrollWithMouse | 
                             ImGuiWindowFlags_NoScrollbar;

    if (ImGui::Begin("##TaskbarWindow", nullptr, flags)) {
        drawAppIcons();
        ImGui::SameLine();
        drawOpenWindowPills();
        ImGui::SameLine();
        drawSystemTray();
    }
    ImGui::End();
}

void Taskbar::drawAppIcons() {
    ImVec2 iconSize(24.0f, 24.0f);

    // 1. Start Menu
    if (startBtnIcon_.valid()) {
        if (ImGui::ImageButton("##TaskbarStart", startBtnIcon_.imguiId(), iconSize)) {
            UIManager::getInstance().toggleWindow("startMenu");
        }
    } else {
        if (ImGui::Button("Start")) {
            UIManager::getInstance().toggleWindow("startMenu");
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Start Menu");
    }
    ImGui::SameLine();

    // 2. Terminal
    if (folderIcon_.valid()) {
        if (ImGui::ImageButton("##TaskbarTerminal", folderIcon_.imguiId(), iconSize)) {
            UIManager::getInstance().toggleWindow("terminal");
        }
    } else {
        if (ImGui::Button("Term")) {
            UIManager::getInstance().toggleWindow("terminal");
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Terminal (root:\\>)");
    }
    ImGui::SameLine();

    // 3. Task Manager
    if (chartIcon_.valid()) {
        if (ImGui::ImageButton("##TaskbarTaskManager", chartIcon_.imguiId(), iconSize)) {
            UIManager::getInstance().toggleWindow("taskManager");
        }
    } else {
        if (ImGui::Button("Tasks")) {
            UIManager::getInstance().toggleWindow("taskManager");
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Task Manager");
    }
    ImGui::SameLine();

    // 4. Memory & Logs
    if (folderIcon_.valid()) {
        if (ImGui::ImageButton("##TaskbarMemExplorer", folderIcon_.imguiId(), iconSize)) {
            UIManager::getInstance().toggleWindow("memoryExplorer");
        }
    } else {
        if (ImGui::Button("Mem")) {
            UIManager::getInstance().toggleWindow("memoryExplorer");
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Memory & Logs");
    }
    ImGui::SameLine();

    // 5. Init / Config
    if (initIcon_.valid()) {
        if (ImGui::ImageButton("##TaskbarInit", initIcon_.imguiId(), iconSize)) {
            if (!OSKernelController::getInstance().isInitialized()) {
                OSKernelController::getInstance().initializeSystem();
                UIManager::getInstance().pushToast("Kernel Initialized");
            } else {
                UIManager::getInstance().toggleWindow("config");
            }
        }
    } else {
        if (ImGui::Button("Init")) {
            if (!OSKernelController::getInstance().isInitialized()) {
                OSKernelController::getInstance().initializeSystem();
                UIManager::getInstance().pushToast("Kernel Initialized");
            } else {
                UIManager::getInstance().toggleWindow("config");
            }
        }
    }
    if (ImGui::IsItemHovered()) {
        if (!OSKernelController::getInstance().isInitialized()) {
            ImGui::SetTooltip("Initialize Kernel");
        } else {
            ImGui::SetTooltip("System Config");
        }
    }
    ImGui::SameLine();

    // 6. Batch Gen Start
    bool batchRunning = OSKernelController::getInstance().isBatchGeneratorRunning();
    if (batchRunning) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.65f, 0.15f, 1.0f));
    }
    if (startGenIcon_.valid()) {
        if (ImGui::ImageButton("##TaskbarStartGen", startGenIcon_.imguiId(), iconSize)) {
            OSKernelController::getInstance().startBatchGenerator();
            UIManager::getInstance().pushToast("Batch Generator Started");
        }
    } else {
        if (ImGui::Button("StartGen")) {
            OSKernelController::getInstance().startBatchGenerator();
            UIManager::getInstance().pushToast("Batch Generator Started");
        }
    }
    if (batchRunning) {
        ImGui::PopStyleColor();
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Start Batch Generator");
    }
    ImGui::SameLine();

    // 7. Batch Gen Stop
    if (stopGenIcon_.valid()) {
        if (ImGui::ImageButton("##TaskbarStopGen", stopGenIcon_.imguiId(), iconSize)) {
            OSKernelController::getInstance().stopBatchGenerator();
            UIManager::getInstance().pushToast("Batch Generator Stopped");
        }
    } else {
        if (ImGui::Button("StopGen")) {
            OSKernelController::getInstance().stopBatchGenerator();
            UIManager::getInstance().pushToast("Batch Generator Stopped");
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Stop Batch Generator");
    }
    ImGui::SameLine();

    // 8. Search
    if (searchIcon_.valid()) {
        if (ImGui::ImageButton("##TaskbarSearch", searchIcon_.imguiId(), iconSize)) {
            UIManager::getInstance().toggleWindow("search");
        }
    } else {
        if (ImGui::Button("Search")) {
            UIManager::getInstance().toggleWindow("search");
        }
    }
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("System Search");
    }
}

void Taskbar::drawOpenWindowPills() {
    auto& uimgr = UIManager::getInstance();
    for (const auto& [key, win] : uimgr.orderedWindows()) {
        if (win && win->layer() == WindowLayer::Workspace && win->isShown()) {
            ImGui::SameLine();
            if (ImGui::Button(win->name().c_str())) {
                uimgr.focusWindow(key);
            }
        }
    }
}

void Taskbar::drawSystemTray() {
    CpuStatsSnapshot cpu = OSKernelController::getInstance().getCpuStats();
    MemoryStatsSnapshot mem = OSKernelController::getInstance().getMemoryStats();
    std::string clockStr = TimeUtils::nowTrayClock();

    char trayBuf[128];
    std::snprintf(trayBuf, sizeof(trayBuf), "CPU %d%% | MEM %d%% | %s",
                  static_cast<int>(cpu.utilizationPercent),
                  static_cast<int>(mem.utilizationPercent),
                  clockStr.c_str());

    float availWidth = ImGui::GetContentRegionAvail().x;
    float pwrButtonWidth = 45.0f;
    float textWidth = ImGui::CalcTextSize(trayBuf).x;
    float totalTrayWidth = textWidth + pwrButtonWidth + 30.0f;

    if (availWidth > totalTrayWidth) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (availWidth - totalTrayWidth));
    }

    ImGui::TextUnformatted(trayBuf);
    ImGui::SameLine();

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.15f, 0.15f, 1.0f));
    if (ImGui::Button("PWR", ImVec2(pwrButtonWidth, 24.0f))) {
        UIManager::getInstance().requestShutdownConfirmation();
    }
    ImGui::PopStyleColor();
}
