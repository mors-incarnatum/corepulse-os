#include "ui/SearchWindow.h"
#include "common/StringUtils.h"
#include "ui/UIManager.h"

#include <imgui.h>
#include <cstdio>

SearchWindow::SearchWindow(OSKernelController& controller, UIManager& uiManager)
    : AWindow("System Search", WindowLayer::Workspace, controller, uiManager) {
}

void SearchWindow::draw() {
    if (!isShown()) return;

    applyPendingFocus();
    ImGui::SetNextWindowSize(uiManager_.scale(ImVec2(620.0f, 440.0f)), ImGuiCond_FirstUseEver);

    ScopedImGuiWindow win(windowName_.c_str(), &isVisible_);
    if (!win) return;

    ImGui::InputTextWithHint("##SearchQuery", "Search OS tools, processes by name, PID, or state...",
                             queryBuf_.data(), queryBuf_.size());
    ImGui::Separator();
    ImGui::Spacing();

    const std::string q(queryBuf_.data());

    ImGui::TextDisabled("OS Windows & Tools");
    if (ImGui::BeginChild("ToolsChild", ImVec2(0, uiManager_.scale(150.0f)), ImGuiChildFlags_Borders)) {
        struct ToolMatch {
            const char* name;
            const char* key;
            int         action; // 0 = show/focus window, 1 = openInspectorTab, 2 = openCreateProcessDialog
        };

        const ToolMatch tools[] = {
            {"Terminal",               "terminal",       0},
            {"Task Manager",           "taskManager",    0},
            {"Process Inspector",      "",               1},
            {"Create New Process",     "",               2},
            {"Memory & Backing Store", "memoryExplorer", 0},
            {"System Config",          "config",         0},
            {"Start Menu",             "startMenu",      0}
        };

        for (const auto& t : tools) {
            if (StringUtils::caseInsensitiveContains(t.name, q)) {
                if (ImGui::Selectable(t.name)) {
                    if (t.action == 1) {
                        uiManager_.openProcessInspectorTab();
                    } else if (t.action == 2) {
                        uiManager_.openCreateProcessDialog();
                    } else {
                        uiManager_.showWindow(t.key);
                        uiManager_.focusWindow(t.key);
                    }
                }
            }
        }
    }
    ImGui::EndChild();

    ImGui::Spacing();
    ImGui::TextDisabled("Live Processes");

    if (ImGui::BeginChild("ProcsChild", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
        const auto& procs = uiManager_.frameSnapshot().processes;

        if (ImGui::BeginTable("SearchProcsTable", 6,
                              ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit)) {
            ImGui::TableSetupColumn("PID", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(50.0f));
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, uiManager_.scale(150.0f));
            ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(95.0f));
            ImGui::TableSetupColumn("Core", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(50.0f));
            ImGui::TableSetupColumn("Progress", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(100.0f));
            ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(80.0f));
            ImGui::TableHeadersRow();

            for (const auto& p : procs) {
                const std::string pidStr = std::to_string(p.pid);
                const std::string stateStr = processStateToString(p.state);

                if (StringUtils::caseInsensitiveContains(p.name, q) ||
                    StringUtils::caseInsensitiveContains(pidStr, q) ||
                    StringUtils::caseInsensitiveContains(stateStr, q)) {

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
                    const float frac = (p.totalLines > 0)
                        ? static_cast<float>(p.currentLine) / static_cast<float>(p.totalLines)
                        : 0.0f;
                    ImGui::ProgressBar(frac, ImVec2(-1, 0), progBuf);

                    ImGui::TableNextColumn();
                    char btnId[32];
                    std::snprintf(btnId, sizeof(btnId), "Inspect##%d", p.pid);
                    if (ImGui::Button(btnId)) {
                        uiManager_.openProcessInspector(p.pid);
                    }
                }
            }
            ImGui::EndTable();
        }
    }
    ImGui::EndChild();
}
