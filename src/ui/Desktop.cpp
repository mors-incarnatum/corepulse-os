#include "Desktop.h"
#include "UIManager.h"
#include "../controller/OSKernelController.h"
#include "../kernel/TimeUtils.h"
#include "../imgui.h"
#include <sstream>

Desktop::Desktop()
    : AWindow("Desktop", WindowLayer::Background) {
    wallpaperTexture_.loadFromFile("bliss.png");
    folderIcon_.loadFromFile("folder.png");
    chartIcon_.loadFromFile("chart.png");
    initIcon_.loadFromFile("init.png");
    searchIcon_.loadFromFile("search.png");
}

void Desktop::draw() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                             ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoBringToFrontOnFocus |
                             ImGuiWindowFlags_NoFocusOnAppearing;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

    if (ImGui::Begin("##DesktopBackground", nullptr, flags)) {
        // Draw Wallpaper or Multi-Stop Gradient Fallback
        ImDrawList* drawList = ImGui::GetWindowDrawList();
        if (wallpaperTexture_.valid()) {
            drawList->AddImage(wallpaperTexture_.imguiId(),
                               viewport->Pos,
                               ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y));
        } else {
            // Crisp multi-stop gradient background (deep navy / azure)
            drawList->AddRectFilledMultiColor(
                viewport->Pos,
                ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y),
                IM_COL32(15, 32, 67, 255),   // Top-left
                IM_COL32(8, 20, 45, 255),    // Top-right
                IM_COL32(28, 60, 110, 255),  // Bottom-right
                IM_COL32(20, 40, 80, 255)    // Bottom-left
            );
        }

        drawDesktopIcons();
    }
    ImGui::End();

    ImGui::PopStyleVar(3);

    drawClockOverlay();
    drawSystemMonitorHUD();
}

void Desktop::drawDesktopIcons() {
    ImGui::SetCursorPos(ImVec2(24.0f, 24.0f));
    ImGui::BeginGroup();

    struct Shortcut {
        const char* label;
        GLTexture*  icon;
        const char* actionId;
        bool        isCreateProcess = false;
        bool        isMemoryExplorer = false;
        bool        isConfig = false;
    };

    Shortcut shortcuts[] = {
        {"Terminal",       &folderIcon_, "terminal",       false, false, false},
        {"Task Manager",   &chartIcon_,  "taskManager",    false, false, false},
        {"Create Process", &initIcon_,   "",               true,  false, false},
        {"Memory & Logs",  &folderIcon_, "memoryExplorer", false, true,  false},
        {"System Config",  &searchIcon_, "config",         false, false, true}
    };

    ImVec2 iconSize(48.0f, 48.0f);

    for (const auto& s : shortcuts) {
        ImGui::PushID(s.label);
        bool clicked = false;

        if (s.icon->valid()) {
            clicked = ImGui::ImageButton(s.label, s.icon->imguiId(), iconSize);
        } else {
            clicked = ImGui::Button(s.label, ImVec2(80.0f, 60.0f));
        }

        if (clicked) {
            auto& ui = UIManager::getInstance();
            if (s.isCreateProcess) {
                ui.openCreateProcessDialog();
            } else if (s.isMemoryExplorer) {
                ui.showWindow("memoryExplorer");
                ui.focusWindow("memoryExplorer");
            } else if (s.isConfig) {
                ui.showWindow("config");
                ui.focusWindow("config");
            } else {
                ui.showWindow(s.actionId);
                ui.focusWindow(s.actionId);
            }
        }

        // Label below icon
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 4.0f);
        ImGui::TextUnformatted(s.label);
        ImGui::Spacing();
        ImGui::Spacing();

        ImGui::PopID();
    }

    ImGui::EndGroup();
}

void Desktop::drawClockOverlay() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    std::string clockStr = TimeUtils::nowDesktopClock();

    ImVec2 textSize = ImGui::CalcTextSize(clockStr.c_str());
    float pillWidth = textSize.x + 24.0f;
    float pillHeight = textSize.y + 12.0f;

    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x + viewport->Size.x - pillWidth - 24.0f, viewport->Pos.y + 24.0f));
    ImGui::SetNextWindowSize(ImVec2(pillWidth, pillHeight));

    ImGuiWindowFlags pillFlags = ImGuiWindowFlags_NoDecoration |
                                 ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoBringToFrontOnFocus |
                                 ImGuiWindowFlags_NoFocusOnAppearing;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.1f, 0.12f, 0.18f, 0.75f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 6.0f));

    if (ImGui::Begin("##DesktopClockOverlay", nullptr, pillFlags)) {
        ImGui::TextColored(ImVec4(0.9f, 0.95f, 1.0f, 1.0f), "%s", clockStr.c_str());
    }
    ImGui::End();

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

void Desktop::drawSystemMonitorHUD() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();

    float hudWidth = 320.0f;
    float hudHeight = 220.0f;
    float posX = viewport->Pos.x + viewport->Size.x - hudWidth - 24.0f;
    float posY = viewport->Pos.y + 76.0f; // Below clock overlay

    ImGui::SetNextWindowPos(ImVec2(posX, posY));
    ImGui::SetNextWindowSize(ImVec2(hudWidth, hudHeight));

    ImGuiWindowFlags hudFlags = ImGuiWindowFlags_NoDecoration |
                                ImGuiWindowFlags_NoMove |
                                ImGuiWindowFlags_NoResize |
                                ImGuiWindowFlags_NoSavedSettings |
                                ImGuiWindowFlags_NoBringToFrontOnFocus |
                                ImGuiWindowFlags_NoFocusOnAppearing;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.08f, 0.1f, 0.15f, 0.85f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 14.0f));

    if (ImGui::Begin("##SystemMonitorHUD", nullptr, hudFlags)) {
        auto& kernel = OSKernelController::getInstance();
        auto cpu = kernel.getCpuStats();
        auto mem = kernel.getMemoryStats();
        auto cfg = kernel.getActiveConfig();

        // Title
        ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "CSOPESY System Monitor HUD");
        ImGui::Separator();
        ImGui::Spacing();

        // Kernel Status & Scheduler
        if (cpu.initialized) {
            ImGui::Text("Status: [ONLINE]");
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Status: [OFFLINE / BOOTING]");
        }

        ImGui::Text("Scheduler: %s (%u Cores, Quantum %u)",
                    cfg.scheduler.c_str(), cfg.numCpu, cfg.quantumCycles);
        ImGui::Spacing();

        // CPU Core Utilization Progress Bar
        float cpuFrac = cpu.utilizationPercent / 100.0f;
        if (cpuFrac < 0.0f) cpuFrac = 0.0f;
        if (cpuFrac > 1.0f) cpuFrac = 1.0f;

        std::ostringstream cpuOverlay;
        cpuOverlay << "CPU: " << cpu.activeCores << "/" << cpu.totalCores << " Cores (" << static_cast<int>(cpu.utilizationPercent) << "%)";
        ImGui::ProgressBar(cpuFrac, ImVec2(-1.0f, 18.0f), cpuOverlay.str().c_str());

        // Demand Paging RAM Progress Bar
        float memFrac = mem.utilizationPercent / 100.0f;
        if (memFrac < 0.0f) memFrac = 0.0f;
        if (memFrac > 1.0f) memFrac = 1.0f;

        std::ostringstream memOverlay;
        memOverlay << "RAM: " << mem.usedMemoryBytes << " / " << mem.totalMemoryBytes << " B (" << mem.usedFrames << "/" << mem.totalFrames << " frames)";
        ImGui::ProgressBar(memFrac, ImVec2(-1.0f, 18.0f), memOverlay.str().c_str());
        ImGui::Spacing();

        // Paging & Processes Stats
        ImGui::Text("Paged In:  %u  |  Paged Out: %u", mem.numPagedIn, mem.numPagedOut);
        ImGui::Text("Active Processes in RAM: %u", mem.numProcessesInMemory);
    }
    ImGui::End();

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}
