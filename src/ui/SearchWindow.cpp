#include "SearchWindow.h"
#include "UIManager.h"
#include "../controller/OSKernelController.h"
#include "../imgui.h"
#include <algorithm>
#include <cctype>
#include <cstdio>

SearchWindow::SearchWindow()
    : AWindow("System Search", WindowLayer::Workspace) {
}

static bool caseInsensitiveContainsSearch(const std::string& str, const std::string& subStr) {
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

void SearchWindow::draw() {
    if (!isShown()) return;

    applyPendingFocus();
    ImGui::SetNextWindowSize(ImVec2(620.0f, 440.0f), ImGuiCond_FirstUseEver);

    ScopedImGuiWindow win(windowName_.c_str(), &isVisible_);
    if (!win) return;

    ImGui::InputTextWithHint("##SearchQuery", "Search OS tools, processes by name, PID, or state...", queryBuf_.data(), queryBuf_.size());
    ImGui::Separator();
    ImGui::Spacing();

    std::string q(queryBuf_.data());
    auto& uimgr = UIManager::getInstance();

    // 1. Section OS Windows & Tools
    ImGui::TextDisabled("OS Windows & Tools");
    if (ImGui::BeginChild("ToolsChild", ImVec2(0, 140), true)) {
        struct ToolMatch {
            std::string name;
            std::string key;
            bool isDialog = false;
        };

        ToolMatch tools[] = {
            {"Terminal", "terminal", false},
            {"Task Manager", "taskManager", false},
            {"Process Inspector / Spawner", "", true},
            {"Memory & Backing Store", "memoryExplorer", false},
            {"System Config", "config", false},
            {"Start Menu", "startMenu", false}
        };

        for (const auto& t : tools) {
            if (caseInsensitiveContainsSearch(t.name, q)) {
                if (ImGui::Selectable(t.name.c_str())) {
                    if (t.isDialog) {
                        uimgr.openCreateProcessDialog();
                    } else {
                        uimgr.showWindow(t.key);
                        uimgr.focusWindow(t.key);
                    }
                }
            }
        }
    }
    ImGui::EndChild();

    ImGui::Spacing();
    ImGui::TextDisabled("Live Processes");
    
    if (ImGui::BeginChild("ProcsChild", ImVec2(0, 0), true)) {
        auto procs = OSKernelController::getInstance().getProcessSnapshots();

        if (ImGui::BeginTable("SearchProcsTable", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("PID", ImGuiTableColumnFlags_WidthFixed, 50.0f);
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 150.0f);
            ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, 90.0f);
            ImGui::TableSetupColumn("Core", ImGuiTableColumnFlags_WidthFixed, 50.0f);
            ImGui::TableSetupColumn("Progress", ImGuiTableColumnFlags_WidthFixed, 100.0f);
            ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthFixed, 80.0f);
            ImGui::TableHeadersRow();

            for (const auto& p : procs) {
                std::string pidStr = std::to_string(p.pid);
                std::string stateStr = processStateToString(p.state);

                if (caseInsensitiveContainsSearch(p.name, q) ||
                    caseInsensitiveContainsSearch(pidStr, q) ||
                    caseInsensitiveContainsSearch(stateStr, q)) {

                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::Text("%d", p.pid);

                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(p.name.c_str());

                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(stateStr.c_str());

                    ImGui::TableNextColumn();
                    if (p.coreId >= 0) {
                        ImGui::Text("%d", p.coreId);
                    } else {
                        ImGui::TextUnformatted("-");
                    }

                    ImGui::TableNextColumn();
                    char progBuf[32];
                    std::snprintf(progBuf, sizeof(progBuf), "%d / %d", p.currentLine, p.totalLines);
                    float frac = (p.totalLines > 0) ? static_cast<float>(p.currentLine) / static_cast<float>(p.totalLines) : 0.0f;
                    ImGui::ProgressBar(frac, ImVec2(-1, 0), progBuf);

                    ImGui::TableNextColumn();
                    char btnId[32];
                    std::snprintf(btnId, sizeof(btnId), "Inspect##%d", p.pid);
                    if (ImGui::Button(btnId)) {
                        uimgr.openProcessInspector(p.pid);
                    }
                }
            }
            ImGui::EndTable();
        }
    }
    ImGui::EndChild();
}
