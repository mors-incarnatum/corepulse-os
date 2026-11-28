#include "StartMenu.h"
#include "UIManager.h"
#include "../controller/OSKernelController.h"
#include "imgui.h"
#include <algorithm>
#include <cctype>

StartMenu::StartMenu()
    : AWindow("Start Menu", WindowLayer::Shell) {
}

static bool caseInsensitiveContains(const std::string& str, const std::string& subStr) {
    if (subStr.empty()) return true;
    auto it = std::search(
        str.begin(), str.end(),
        subStr.begin(), subStr.end(),
        [](unsigned char ch1, unsigned char ch2) {
            return std::tolower(ch1) == std::tolower(ch2);
        }
    );
    return (it != str.end());
}

void StartMenu::draw() {
    if (!isShown()) return;

    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->Pos.x + 8.0f, vp->Pos.y + vp->Size.y - 50.0f), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(480.0f, 380.0f), ImGuiCond_Always);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | 
                             ImGuiWindowFlags_NoMove | 
                             ImGuiWindowFlags_NoCollapse | 
                             ImGuiWindowFlags_NoSavedSettings | 
                             ImGuiWindowFlags_NoTitleBar;

    if (ImGui::Begin("##StartMenuWindow", &isVisible_, flags)) {
        // Top header
        ImGui::Text("CSOPESY Multitasking OS");
        ImGui::Separator();
        
        ImGui::InputTextWithHint("##StartFilter", "Filter apps & actions...", quickFilterBuf_.data(), quickFilterBuf_.size());
        ImGui::Spacing();

        std::string filterStr(quickFilterBuf_.data());

        if (ImGui::BeginTable("StartMenuCols", 2, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchSame)) {
            ImGui::TableNextColumn();
            ImGui::TextDisabled("App Launchers");
            ImGui::Separator();

            auto& uimgr = UIManager::getInstance();

            // Terminal
            if (caseInsensitiveContains("Terminal root:\\>", filterStr)) {
                if (ImGui::Selectable("Terminal (root:\\>)")) {
                    uimgr.showWindow("terminal");
                    uimgr.focusWindow("terminal");
                    uimgr.hideWindow("startMenu");
                }
            }

            // Task Manager
            if (caseInsensitiveContains("Task Manager", filterStr)) {
                if (ImGui::Selectable("Task Manager")) {
                    uimgr.showWindow("taskManager");
                    uimgr.focusWindow("taskManager");
                    uimgr.hideWindow("startMenu");
                }
            }

            // Process Inspector / Spawner
            if (caseInsensitiveContains("Process Inspector / Spawner", filterStr)) {
                if (ImGui::Selectable("Process Inspector / Spawner")) {
                    uimgr.openCreateProcessDialog();
                    uimgr.hideWindow("startMenu");
                }
            }

            // Memory & Backing Store
            if (caseInsensitiveContains("Memory & Backing Store", filterStr)) {
                if (ImGui::Selectable("Memory & Backing Store")) {
                    uimgr.showWindow("memoryExplorer");
                    uimgr.focusWindow("memoryExplorer");
                    uimgr.hideWindow("startMenu");
                }
            }

            // System Search
            if (caseInsensitiveContains("System Search", filterStr)) {
                if (ImGui::Selectable("System Search")) {
                    uimgr.showWindow("search");
                    uimgr.focusWindow("search");
                    uimgr.hideWindow("startMenu");
                }
            }

            ImGui::TableNextColumn();
            ImGui::TextDisabled("System Actions");
            ImGui::Separator();

            // Kernel Config
            if (caseInsensitiveContains("Kernel Config config.txt", filterStr)) {
                if (ImGui::Selectable("Kernel Config (config.txt)")) {
                    uimgr.showWindow("config");
                    uimgr.focusWindow("config");
                    uimgr.hideWindow("startMenu");
                }
            }

            // Export csopesy-log.txt
            if (caseInsensitiveContains("Export csopesy-log.txt", filterStr)) {
                if (ImGui::Selectable("Export csopesy-log.txt")) {
                    std::string absPath;
                    bool success = OSKernelController::getInstance().exportUtilizationReport("csopesy-log.txt", absPath);
                    if (success) {
                        uimgr.pushToast("Exported: csopesy-log.txt");
                    } else {
                        uimgr.pushToast("Export failed!");
                    }
                    uimgr.hideWindow("startMenu");
                }
            }

            // Start/Stop Batch Generator
            bool batchRunning = OSKernelController::getInstance().isBatchGeneratorRunning();
            std::string batchActionLabel = batchRunning ? "Stop Batch Generator" : "Start Batch Generator";
            if (caseInsensitiveContains(batchActionLabel, filterStr)) {
                if (ImGui::Selectable(batchActionLabel.c_str())) {
                    if (batchRunning) {
                        OSKernelController::getInstance().stopBatchGenerator();
                        uimgr.pushToast("Batch Generator Stopped");
                    } else {
                        OSKernelController::getInstance().startBatchGenerator();
                        uimgr.pushToast("Batch Generator Started");
                    }
                    uimgr.hideWindow("startMenu");
                }
            }

            // Shut Down
            if (caseInsensitiveContains("Shut Down", filterStr)) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.9f, 0.3f, 0.3f, 1.0f));
                if (ImGui::Selectable("Shut Down")) {
                    uimgr.requestShutdownConfirmation();
                    uimgr.hideWindow("startMenu");
                }
                ImGui::PopStyleColor();
            }

            ImGui::EndTable();
        }
    }
    ImGui::End();
}
