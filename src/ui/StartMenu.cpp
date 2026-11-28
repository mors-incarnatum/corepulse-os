#include "ui/StartMenu.h"
#include "common/StringUtils.h"
#include "controller/OSKernelController.h"
#include "ui/UIManager.h"

#include <imgui.h>

StartMenu::StartMenu(OSKernelController& controller, UIManager& uiManager)
    : AWindow("Start Menu", WindowLayer::Shell, controller, uiManager) {
}

void StartMenu::draw() {
    if (!isShown()) return;

    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(
        ImVec2(vp->Pos.x + uiManager_.scale(8.0f), vp->Pos.y + vp->Size.y - uiManager_.scale(50.0f)),
        ImGuiCond_Always,
        ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSize(uiManager_.scale(ImVec2(480.0f, 380.0f)), ImGuiCond_Always);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoTitleBar;

    ScopedImGuiWindow win("##StartMenuWindow", &isVisible_, flags);
    if (!win) return;

    ImGui::TextUnformatted("CSOPESY Multitasking OS");
    ImGui::Separator();

    ImGui::InputTextWithHint("##StartFilter", "Filter apps & actions...",
                             quickFilterBuf_.data(), quickFilterBuf_.size());
    ImGui::Spacing();

    const std::string filterStr(quickFilterBuf_.data());

    if (ImGui::BeginTable("StartMenuCols", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableNextColumn();
        ImGui::TextDisabled("App Launchers");
        ImGui::Separator();

        if (StringUtils::caseInsensitiveContains("Terminal root:\\>", filterStr)) {
            if (ImGui::Selectable("Terminal (root:\\>)")) {
                uiManager_.showWindow("terminal");
                uiManager_.focusWindow("terminal");
                uiManager_.hideWindow("startMenu");
            }
        }

        if (StringUtils::caseInsensitiveContains("Task Manager", filterStr)) {
            if (ImGui::Selectable("Task Manager")) {
                uiManager_.showWindow("taskManager");
                uiManager_.focusWindow("taskManager");
                uiManager_.hideWindow("startMenu");
            }
        }

        if (StringUtils::caseInsensitiveContains("Process Inspector", filterStr)) {
            if (ImGui::Selectable("Process Inspector")) {
                uiManager_.openProcessInspectorTab();
                uiManager_.hideWindow("startMenu");
            }
        }

        if (StringUtils::caseInsensitiveContains("Create New Process", filterStr)) {
            if (ImGui::Selectable("Create New Process")) {
                uiManager_.openCreateProcessDialog();
                uiManager_.hideWindow("startMenu");
            }
        }

        if (StringUtils::caseInsensitiveContains("Memory & Backing Store", filterStr)) {
            if (ImGui::Selectable("Memory & Backing Store")) {
                uiManager_.showWindow("memoryExplorer");
                uiManager_.focusWindow("memoryExplorer");
                uiManager_.hideWindow("startMenu");
            }
        }

        if (StringUtils::caseInsensitiveContains("System Search", filterStr)) {
            if (ImGui::Selectable("System Search")) {
                uiManager_.showWindow("search");
                uiManager_.focusWindow("search");
                uiManager_.hideWindow("startMenu");
            }
        }

        ImGui::TableNextColumn();
        ImGui::TextDisabled("System Actions");
        ImGui::Separator();

        if (StringUtils::caseInsensitiveContains("Kernel Config config.txt", filterStr)) {
            if (ImGui::Selectable("Kernel Config (config.txt)")) {
                uiManager_.showWindow("config");
                uiManager_.focusWindow("config");
                uiManager_.hideWindow("startMenu");
            }
        }

        if (StringUtils::caseInsensitiveContains("Export csopesy-log.txt", filterStr)) {
            if (ImGui::Selectable("Export csopesy-log.txt")) {
                std::string absPath;
                if (controller_.exportUtilizationReport("csopesy-log.txt", absPath)) {
                    uiManager_.pushToast("Exported: csopesy-log.txt");
                } else {
                    uiManager_.pushToast("Export failed!");
                }
                uiManager_.hideWindow("startMenu");
            }
        }

        const bool batchRunning = uiManager_.frameSnapshot().cpu.generatorRunning;
        const std::string batchActionLabel = batchRunning ? "Stop Batch Generator" : "Start Batch Generator";
        if (StringUtils::caseInsensitiveContains(batchActionLabel, filterStr)) {
            if (ImGui::Selectable(batchActionLabel.c_str())) {
                if (batchRunning) {
                    if (controller_.stopBatchGenerator()) {
                        uiManager_.pushToast("Batch Generator Stopped");
                    } else {
                        uiManager_.pushToast("Batch Generator is not running");
                    }
                } else {
                    if (controller_.startBatchGenerator()) {
                        uiManager_.pushToast("Batch Generator Started");
                    } else {
                        uiManager_.pushToast("Failed to start Batch Generator");
                    }
                }
                uiManager_.forceRefreshSnapshot();
                uiManager_.hideWindow("startMenu");
            }
        }

        if (StringUtils::caseInsensitiveContains("Shut Down", filterStr)) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.3f, 0.3f, 1.0f));
            if (ImGui::Selectable("Shut Down")) {
                uiManager_.requestShutdownConfirmation();
                uiManager_.hideWindow("startMenu");
            }
            ImGui::PopStyleColor();
        }

        ImGui::EndTable();
    }
}
