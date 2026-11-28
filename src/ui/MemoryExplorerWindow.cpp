#include "ui/MemoryExplorerWindow.h"
#include "controller/OSKernelController.h"
#include "controller/ReportFormatter.h"
#include "ui/UIManager.h"

#include <cstdio>

namespace {
ImVec4 colorForOwnerPid(int ownerPid) noexcept {
    const float r = 0.22f + 0.65f * (static_cast<float>((ownerPid * 13 + 3) % 7) / 6.0f);
    const float g = 0.28f + 0.52f * (static_cast<float>((ownerPid * 17 + 1) % 5) / 4.0f);
    const float b = 0.38f + 0.52f * (static_cast<float>((ownerPid * 23 + 5) % 9) / 8.0f);
    return ImVec4(r, g, b, 0.92f);
}
} // namespace

MemoryExplorerWindow::MemoryExplorerWindow(OSKernelController& controller, UIManager& uiManager)
    : AWindow("Memory Explorer", WindowLayer::Workspace, controller, uiManager) {
}

void MemoryExplorerWindow::update(float deltaSeconds) {
    if (!isVisible_) {
        return;
    }

    logRefreshTimer_ += deltaSeconds;
    if (logRefreshTimer_ >= 1.0f) {
        logRefreshTimer_ = 0.0f;
        refreshDiskLogs();
    }
}

void MemoryExplorerWindow::refreshDiskLogs() {
    backingStoreLines_ = controller_.readRecentFileLines("csopesy-backing-store.txt", 300);
    reportLogLines_ = controller_.readRecentFileLines("csopesy-log.txt", 300);
}

void MemoryExplorerWindow::draw() {
    if (!isVisible_) {
        return;
    }

    ImGui::SetNextWindowSize(uiManager_.scale(ImVec2(780.0f, 520.0f)), ImGuiCond_FirstUseEver);
    applyPendingFocus();

    ScopedImGuiWindow win(windowName_.c_str(), &isVisible_);
    if (!win) {
        return;
    }

    if (ImGui::BeginTabBar("MemoryExplorerTabs")) {
        if (ImGui::BeginTabItem("Physical Frame Map")) {
            drawFrameGridTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("VMStat & Process-SMI")) {
            drawVmstatTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Backing Store (csopesy-backing-store.txt)")) {
            drawBackingStoreTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Utilization Report (csopesy-log.txt)")) {
            drawUtilizationReportTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

void MemoryExplorerWindow::drawFrameGridTab() {
    const auto& snap = uiManager_.frameSnapshot();
    const auto& frames = snap.frames;
    const auto& memStats = snap.memory;

    ImGui::TextUnformatted("Physical RAM Frame Allocation Map");
    if (frames.empty()) {
        ImGui::Separator();
        ImGui::TextColored(ImVec4(0.90f, 0.65f, 0.25f, 1.0f), "Kernel not initialized or no frames available.");
        return;
    }

    ImGui::Text("Frames Used: %u / %u | Frame Size: %u B | Memory Utilization: %.1f%%",
                memStats.usedFrames, memStats.totalFrames, memStats.memPerFrame, memStats.utilizationPercent);
    ImGui::Separator();

    const float windowVisibleX2 = ImGui::GetWindowPos().x + ImGui::GetWindowContentRegionMax().x;
    const float panelWidth = uiManager_.scale(68.0f);
    const float panelHeight = uiManager_.scale(48.0f);

    if (ImGui::BeginChild("FrameGridScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
        for (const auto& f : frames) {
            ImGui::PushID(f.frameNumber);

            const ImVec4 col = (f.allocated && f.ownerPid >= 0)
                ? colorForOwnerPid(f.ownerPid)
                : ImVec4(0.28f, 0.28f, 0.30f, 0.70f);

            ImGui::PushStyleColor(ImGuiCol_Button, col);
            char btnLabel[48];
            std::snprintf(btnLabel, sizeof(btnLabel), "F%d\n%s",
                          f.frameNumber, f.allocated ? f.ownerName.c_str() : "FREE");

            if (ImGui::Button(btnLabel, ImVec2(panelWidth, panelHeight))) {
                if (f.allocated && f.ownerPid >= 0) {
                    uiManager_.openProcessInspector(f.ownerPid);
                }
            }

            if (ImGui::IsItemHovered()) {
                ImGui::BeginTooltip();
                ImGui::Text("Frame #%d", f.frameNumber);
                if (f.allocated) {
                    ImGui::TextUnformatted("Status: Allocated");
                    ImGui::Text("Owner: %s (PID %d)", f.ownerName.c_str(), f.ownerPid);
                    ImGui::Text("Virtual Page #%d", f.pageNumber);
                    ImGui::TextDisabled("Click to inspect owner process");
                } else {
                    ImGui::TextUnformatted("Status: Free");
                }
                ImGui::EndTooltip();
            }

            ImGui::PopStyleColor();
            ImGui::PopID();

            const float lastX2 = ImGui::GetItemRectMax().x;
            const float nextX2 = lastX2 + panelWidth + ImGui::GetStyle().ItemSpacing.x;
            if (nextX2 < windowVisibleX2) {
                ImGui::SameLine();
            }
        }
    }
    ImGui::EndChild();
}

void MemoryExplorerWindow::drawVmstatTab() {
    const auto& snap = uiManager_.frameSnapshot();
    const auto& memStats = snap.memory;
    const auto& cpuStats = snap.cpu;
    const std::string vmstatText = ReportFormatter::formatVmstat(cpuStats, memStats);
    const std::string smiText = ReportFormatter::formatProcessSmi(cpuStats, memStats, snap.processes);

    if (ImGui::CollapsingHeader("Live Memory & VMStat Counters", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::BeginTable("MemExplorerVmstatTable", 2,
                              ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Metric", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(220.0f));
            ImGui::TableSetupColumn("Value");
            ImGui::TableHeadersRow();

            auto addRow = [](const char* label, const std::string& val) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(label);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(val.c_str());
            };

            addRow("Total Memory", std::to_string(memStats.totalMemoryBytes) + " B");
            addRow("Used / Free Memory", std::to_string(memStats.usedMemoryBytes) + " B / " + std::to_string(memStats.freeMemoryBytes) + " B");
            addRow("Active / Inactive (Swapped) Memory", std::to_string(memStats.activeMemoryBytes) + " B / " + std::to_string(memStats.inactiveMemoryBytes) + " B");
            addRow("Memory Utilization", std::to_string(static_cast<int>(memStats.utilizationPercent)) + "%");
            addRow("Frames (Used / Total)", std::to_string(memStats.usedFrames) + " / " + std::to_string(memStats.totalFrames) + " (" + std::to_string(memStats.memPerFrame) + " B/frame)");
            addRow("Pages Paged In / Out", std::to_string(memStats.numPagedIn) + " / " + std::to_string(memStats.numPagedOut));
            addRow("Resident Processes in RAM", std::to_string(memStats.numProcessesInMemory));
            addRow("CPU Ticks (Active / Idle / Total)",
                   std::to_string(cpuStats.activeCpuTicks) + " / " +
                   std::to_string(cpuStats.idleCpuTicks) + " / " +
                   std::to_string(cpuStats.totalCpuTicks));

            ImGui::EndTable();
        }
    }

    if (ImGui::CollapsingHeader("vmstat Report", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::BeginChild("VmstatChild", ImVec2(0.0f, uiManager_.scale(150.0f)), ImGuiChildFlags_Borders)) {
            ImGui::TextUnformatted(vmstatText.c_str());
        }
        ImGui::EndChild();
    }

    if (ImGui::CollapsingHeader("process-smi Report", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (ImGui::BeginChild("SmiChild", ImVec2(0.0f, uiManager_.scale(160.0f)), ImGuiChildFlags_Borders)) {
            ImGui::TextUnformatted(smiText.c_str());
        }
        ImGui::EndChild();
    }
}

void MemoryExplorerWindow::drawBackingStoreTab() {
    ImGui::TextUnformatted("Backing Store Viewer (Virtual Memory Swap / Disk)");
    ImGui::Separator();

    if (ImGui::Button("Refresh")) {
        refreshDiskLogs();
    }

    ImGui::Separator();
    if (ImGui::BeginChild("BackingStoreChild", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
        if (backingStoreLines_.empty()) {
            ImGui::TextDisabled("Backing store is empty or file not found ('csopesy-backing-store.txt').");
        } else {
            for (const auto& line : backingStoreLines_) {
                ImGui::TextUnformatted(line.c_str());
            }
        }
    }
    ImGui::EndChild();
}

void MemoryExplorerWindow::drawUtilizationReportTab() {
    ImGui::TextUnformatted("Kernel Utilization Report & System Log");
    ImGui::Separator();

    if (ImGui::Button("Generate Report (report-util)")) {
        std::string absPath;
        if (controller_.exportUtilizationReport("csopesy-log.txt", absPath)) {
            lastExportStatus_ = "Successfully generated report at: " + absPath;
            uiManager_.pushToast("Exported report to: " + absPath);
        } else {
            lastExportStatus_ = "Failed to generate utilization report.";
            uiManager_.pushToast("Failed to export utilization report.");
        }
        refreshDiskLogs();
    }
    ImGui::SameLine();
    if (ImGui::Button("Refresh")) {
        refreshDiskLogs();
    }

    if (!lastExportStatus_.empty()) {
        const bool isFail = (lastExportStatus_.rfind("Failed", 0) == 0);
        const ImVec4 col = isFail ? ImVec4(0.95f, 0.30f, 0.30f, 1.0f) : ImVec4(0.30f, 0.90f, 0.35f, 1.0f);
        ImGui::TextColored(col, "%s", lastExportStatus_.c_str());
    }

    ImGui::Separator();
    if (ImGui::BeginChild("ReportChild", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
        if (reportLogLines_.empty()) {
            ImGui::TextDisabled("Utilization log is empty or file not found ('csopesy-log.txt'). Click 'Generate Report'.");
        } else {
            for (const auto& line : reportLogLines_) {
                ImGui::TextUnformatted(line.c_str());
            }
        }
    }
    ImGui::EndChild();
}
