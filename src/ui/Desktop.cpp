#include "ui/Desktop.h"
#include "common/TimeUtils.h"
#include "ui/UIManager.h"

#include <imgui.h>
#include <sstream>

Desktop::Desktop(OSKernelController& controller, UIManager& uiManager)
    : AWindow("Desktop", WindowLayer::Background, controller, uiManager) {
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

    {
        ScopedImGuiWindow win("##DesktopBackground", nullptr, flags);
        if (win) {
            ImDrawList* drawList = ImGui::GetWindowDrawList();
            const GLTexture& wallpaper = uiManager_.texture("bliss.png");
            if (wallpaper.valid()) {
                drawList->AddImage(wallpaper.imguiId(),
                                   viewport->Pos,
                                   ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y));
            } else {
                drawList->AddRectFilledMultiColor(
                    viewport->Pos,
                    ImVec2(viewport->Pos.x + viewport->Size.x, viewport->Pos.y + viewport->Size.y),
                    IM_COL32(15, 32, 67, 255),
                    IM_COL32(8, 20, 45, 255),
                    IM_COL32(28, 60, 110, 255),
                    IM_COL32(20, 40, 80, 255)
                );
            }

            drawDesktopIcons();
        }
    }

    ImGui::PopStyleVar(3);

    drawClockOverlay();
    drawSystemMonitorHUD();
}

void Desktop::drawDesktopIcons() {
    ImGui::SetCursorPos(uiManager_.scale(ImVec2(24.0f, 24.0f)));
    ImGui::BeginGroup();

    struct Shortcut {
        const char* label;
        const char* iconAsset;
        const char* actionId;
        bool        isCreateProcess;
    };

    const Shortcut shortcuts[] = {
        {"Terminal",       "folder.png", "terminal",       false},
        {"Task Manager",   "chart.png",  "taskManager",    false},
        {"Create Process", "init.png",   "",               true},
        {"Memory & Logs",  "folder.png", "memoryExplorer", false},
        {"System Config",  "search.png", "config",         false}
    };

    const ImVec2 iconSize = uiManager_.scale(ImVec2(48.0f, 48.0f));
    const ImVec2 fallbackSize = uiManager_.scale(ImVec2(80.0f, 60.0f));

    for (const auto& s : shortcuts) {
        ImGui::PushID(s.label);
        const GLTexture& icon = uiManager_.texture(s.iconAsset);
        bool clicked = false;

        if (icon.valid()) {
            clicked = ImGui::ImageButton(s.label, icon.imguiId(), iconSize);
        } else {
            clicked = ImGui::Button(s.label, fallbackSize);
        }

        if (clicked) {
            if (s.isCreateProcess) {
                uiManager_.openCreateProcessDialog();
            } else {
                uiManager_.showWindow(s.actionId);
                uiManager_.focusWindow(s.actionId);
            }
        }

        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + uiManager_.scale(4.0f));
        ImGui::TextUnformatted(s.label);
        ImGui::Spacing();
        ImGui::Spacing();

        ImGui::PopID();
    }

    ImGui::EndGroup();
}

void Desktop::drawClockOverlay() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const std::string clockStr = TimeUtils::nowDesktopClock();

    const ImVec2 textSize = ImGui::CalcTextSize(clockStr.c_str());
    const float pillWidth = textSize.x + uiManager_.scale(24.0f);
    const float pillHeight = textSize.y + uiManager_.scale(12.0f);
    const float margin = uiManager_.scale(24.0f);

    ImGui::SetNextWindowPos(ImVec2(viewport->Pos.x + viewport->Size.x - pillWidth - margin, viewport->Pos.y + margin));
    ImGui::SetNextWindowSize(ImVec2(pillWidth, pillHeight));

    ImGuiWindowFlags pillFlags = ImGuiWindowFlags_NoDecoration |
                                 ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_NoBringToFrontOnFocus |
                                 ImGuiWindowFlags_NoFocusOnAppearing;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.1f, 0.12f, 0.18f, 0.75f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, uiManager_.scale(12.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, uiManager_.scale(ImVec2(12.0f, 6.0f)));

    {
        ScopedImGuiWindow win("##DesktopClockOverlay", nullptr, pillFlags);
        if (win) {
            ImGui::TextColored(ImVec4(0.9f, 0.95f, 1.0f, 1.0f), "%s", clockStr.c_str());
        }
    }

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

void Desktop::drawSystemMonitorHUD() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();

    const float hudWidth = uiManager_.scale(320.0f);
    const float hudHeight = uiManager_.scale(220.0f);
    const float posX = viewport->Pos.x + viewport->Size.x - hudWidth - uiManager_.scale(24.0f);
    const float posY = viewport->Pos.y + uiManager_.scale(76.0f);

    ImGui::SetNextWindowPos(ImVec2(posX, posY));
    ImGui::SetNextWindowSize(ImVec2(hudWidth, hudHeight));

    ImGuiWindowFlags hudFlags = ImGuiWindowFlags_NoDecoration |
                                ImGuiWindowFlags_NoMove |
                                ImGuiWindowFlags_NoResize |
                                ImGuiWindowFlags_NoSavedSettings |
                                ImGuiWindowFlags_NoBringToFrontOnFocus |
                                ImGuiWindowFlags_NoFocusOnAppearing;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.08f, 0.1f, 0.15f, 0.85f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, uiManager_.scale(8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, uiManager_.scale(ImVec2(14.0f, 14.0f)));

    {
        ScopedImGuiWindow win("##SystemMonitorHUD", nullptr, hudFlags);
        if (win) {
            const auto& snap = uiManager_.frameSnapshot();
            const auto& cpu = snap.cpu;
            const auto& mem = snap.memory;
            const auto& cfg = snap.activeConfig;

            ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "CSOPESY System Monitor HUD");
            ImGui::Separator();
            ImGui::Spacing();

            if (cpu.initialized) {
                ImGui::TextUnformatted("Status: [ONLINE]");
            } else {
                ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Status: [OFFLINE / BOOTING]");
            }

            ImGui::Text("Scheduler: %s (%u Cores, Quantum %u)",
                        cfg.scheduler.c_str(), cfg.numCpu, cfg.quantumCycles);
            ImGui::Spacing();

            float cpuFrac = cpu.utilizationPercent / 100.0f;
            if (cpuFrac < 0.0f) cpuFrac = 0.0f;
            if (cpuFrac > 1.0f) cpuFrac = 1.0f;

            std::ostringstream cpuOverlay;
            cpuOverlay << "CPU: " << cpu.activeCores << "/" << cpu.totalCores
                       << " Cores (" << static_cast<int>(cpu.utilizationPercent) << "%)";
            ImGui::ProgressBar(cpuFrac, ImVec2(-1.0f, uiManager_.scale(18.0f)), cpuOverlay.str().c_str());

            float memFrac = mem.utilizationPercent / 100.0f;
            if (memFrac < 0.0f) memFrac = 0.0f;
            if (memFrac > 1.0f) memFrac = 1.0f;

            std::ostringstream memOverlay;
            memOverlay << "RAM: " << mem.usedMemoryBytes << " / " << mem.totalMemoryBytes
                       << " B (" << mem.usedFrames << "/" << mem.totalFrames << " frames)";
            ImGui::ProgressBar(memFrac, ImVec2(-1.0f, uiManager_.scale(18.0f)), memOverlay.str().c_str());
            ImGui::Spacing();

            ImGui::Text("Paged In:  %u  |  Paged Out: %u", mem.numPagedIn, mem.numPagedOut);
            ImGui::Text("Active Processes in RAM: %u", mem.numProcessesInMemory);
        }
    }

    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}
