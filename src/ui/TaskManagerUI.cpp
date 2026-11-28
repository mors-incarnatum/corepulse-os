#include "TaskManagerUI.h"
#include "../controller/OSKernelController.h"
#include "UIManager.h"
#include "UIConfig.h"
#include <algorithm>
#include <cstdio>

TaskManagerUI::TaskManagerUI()
    : AWindow("Task Manager", WindowLayer::Workspace),
      cpuHistory_(120, 0.0f),
      memoryHistory_(120, 0.0f)
{
}

void TaskManagerUI::update(float deltaSeconds) {
    sampleAccumulator_ += deltaSeconds;
    if (sampleAccumulator_ >= 0.10f) {
        sampleAccumulator_ = 0.0f;
        auto& ctrl = OSKernelController::getInstance();
        cachedCpu_ = ctrl.getCpuStats();
        cachedMem_ = ctrl.getMemoryStats();
        cachedProcesses_ = ctrl.getProcessSnapshots();

        if (!pauseGraphs_) {
            cpuHistory_.push_back(std::clamp(cachedCpu_.utilizationPercent, 0.0f, 100.0f));
            if (cpuHistory_.size() > 120) {
                cpuHistory_.erase(cpuHistory_.begin());
            }

            memoryHistory_.push_back(std::clamp(cachedMem_.utilizationPercent, 0.0f, 100.0f));
            if (memoryHistory_.size() > 120) {
                memoryHistory_.erase(memoryHistory_.begin());
            }
        }
    }
}

void TaskManagerUI::draw() {
    if (!isVisible_) {
        return;
    }

    ImGui::SetNextWindowSize(UIConfig::scale(ImVec2(820.0f, 560.0f)), ImGuiCond_FirstUseEver);
    applyPendingFocus();

    ScopedImGuiWindow win(windowName_.c_str(), &isVisible_);
    if (!win) {
        return;
    }

    drawHardwareHeader();
    ImGui::Separator();

    if (ImGui::BeginTabBar("TaskManagerTabs")) {
        if (ImGui::BeginTabItem("Performance")) {
            drawPerformanceTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("All Processes")) {
            drawAllProcessesTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Running")) {
            drawRunningTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Waiting / Ready")) {
            drawWaitingReadyTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Finished / Crashed")) {
            drawFinishedTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

void TaskManagerUI::drawHardwareHeader() {
    auto& ctrl = OSKernelController::getInstance();

    // CPU Progress Bar
    float cpuFrac = std::clamp(cachedCpu_.utilizationPercent / 100.0f, 0.0f, 1.0f);
    char cpuOverlay[64];
    std::snprintf(cpuOverlay, sizeof(cpuOverlay), "CPU: %.1f%% (%d / %d cores)",
                  cachedCpu_.utilizationPercent, cachedCpu_.activeCores, cachedCpu_.totalCores);
    ImGui::TextUnformatted("CPU Usage");
    ImGui::ProgressBar(cpuFrac, ImVec2(-1.0f, 0.0f), cpuOverlay);

    // Memory Progress Bar
    float memFrac = std::clamp(cachedMem_.utilizationPercent / 100.0f, 0.0f, 1.0f);
    char memOverlay[64];
    std::snprintf(memOverlay, sizeof(memOverlay), "Memory: %.1f%% (%u / %u KB, %u/%u frames)",
                  cachedMem_.utilizationPercent,
                  cachedMem_.usedMemoryBytes / 1024,
                  cachedMem_.totalMemoryBytes / 1024,
                  cachedMem_.usedFrames,
                  cachedMem_.totalFrames);
    ImGui::TextUnformatted("Memory Usage");
    ImGui::ProgressBar(memFrac, ImVec2(-1.0f, 0.0f), memOverlay);

    ImGui::Spacing();

    // Action Toolbar Row
    if (ImGui::Button("+ New Process")) {
        UIManager::getInstance().openCreateProcessDialog();
    }
    ImGui::SameLine();

    bool isGenRunning = cachedCpu_.generatorRunning;
    if (isGenRunning) {
        if (ImGui::Button("Stop Batch Gen")) {
            if (ctrl.stopBatchGenerator()) {
                UIManager::getInstance().pushToast("Batch process generator stopped.");
            } else {
                UIManager::getInstance().pushToast("Failed to stop batch generator.");
            }
        }
    } else {
        if (ImGui::Button("Start Batch Gen")) {
            if (ctrl.startBatchGenerator()) {
                UIManager::getInstance().pushToast("Batch process generator started.");
            } else {
                UIManager::getInstance().pushToast("Failed to start batch generator.");
            }
        }
    }
    ImGui::SameLine();

    if (ImGui::Button("Export csopesy-log.txt")) {
        std::string absPath;
        if (ctrl.exportUtilizationReport("csopesy-log.txt", absPath)) {
            UIManager::getInstance().pushToast("Exported utilization report to: " + absPath);
        } else {
            UIManager::getInstance().pushToast("Failed to export utilization report.");
        }
    }
}

void TaskManagerUI::drawPerformanceTab() {
    ImGui::Checkbox("Pause Graphs", &pauseGraphs_);
    ImGui::Spacing();

    char cpuPlotOverlay[64];
    std::snprintf(cpuPlotOverlay, sizeof(cpuPlotOverlay), "CPU Utilization: %.1f%%", cachedCpu_.utilizationPercent);
    ImGui::TextUnformatted("CPU History (%)");
    ImGui::PlotLines("##CpuPlot", cpuHistory_.data(), static_cast<int>(cpuHistory_.size()), 0,
                     cpuPlotOverlay, 0.0f, 100.0f, ImVec2(-1.0f, 110.0f * UIConfig::getScaleFactor()));

    ImGui::Spacing();

    char memPlotOverlay[64];
    std::snprintf(memPlotOverlay, sizeof(memPlotOverlay), "Memory Utilization: %.1f%%", cachedMem_.utilizationPercent);
    ImGui::TextUnformatted("Memory History (%)");
    ImGui::PlotLines("##MemPlot", memoryHistory_.data(), static_cast<int>(memoryHistory_.size()), 0,
                     memPlotOverlay, 0.0f, 100.0f, ImVec2(-1.0f, 110.0f * UIConfig::getScaleFactor()));

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted("Live VMStat & Kernel Counters");

    if (ImGui::BeginTable("VmstatTable", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        const float scale = UIConfig::getScaleFactor();
        ImGui::TableSetupColumn("Metric", ImGuiTableColumnFlags_WidthFixed, 220.0f * scale);
        ImGui::TableSetupColumn("Value");
        ImGui::TableHeadersRow();

        auto addRow = [](const char* label, const std::string& val) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(label);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(val.c_str());
        };

        addRow("Active CPU Ticks", std::to_string(cachedCpu_.activeCpuTicks));
        addRow("Idle CPU Ticks", std::to_string(cachedCpu_.idleCpuTicks));
        addRow("Total CPU Ticks", std::to_string(cachedCpu_.totalCpuTicks));
        addRow("Used Memory Bytes", std::to_string(cachedMem_.usedMemoryBytes) + " B (" + std::to_string(cachedMem_.usedMemoryBytes / 1024) + " KB)");
        addRow("Active Memory Bytes", std::to_string(cachedMem_.activeMemoryBytes) + " B");
        addRow("Inactive Memory Bytes", std::to_string(cachedMem_.inactiveMemoryBytes) + " B");
        addRow("Free Memory Bytes", std::to_string(cachedMem_.freeMemoryBytes) + " B");
        addRow("Pages Paged In", std::to_string(cachedMem_.numPagedIn));
        addRow("Pages Paged Out", std::to_string(cachedMem_.numPagedOut));
        addRow("Processes in RAM", std::to_string(cachedMem_.numProcessesInMemory));

        ImGui::EndTable();
    }
}

ImVec4 TaskManagerUI::getStateColor(ProcessState state) noexcept {
    switch (state) {
        case ProcessState::NEW:          return ImVec4(0.40f, 0.80f, 1.00f, 1.0f); // Light Blue
        case ProcessState::READY:        return ImVec4(1.00f, 0.85f, 0.30f, 1.0f); // Yellow/Orange
        case ProcessState::RUNNING:      return ImVec4(0.30f, 0.90f, 0.40f, 1.0f); // Green
        case ProcessState::WAITING:      return ImVec4(0.85f, 0.50f, 1.00f, 1.0f); // Purple
        case ProcessState::TERMINATED:   return ImVec4(0.70f, 0.70f, 0.70f, 1.0f); // Gray
        case ProcessState::MEMORY_ERROR: return ImVec4(1.00f, 0.30f, 0.30f, 1.0f); // Red
        default:                         return ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
    }
}

static void renderProcessTable(const char* tableId, const std::vector<ProcessSnapshot>& processes,
                               ImVec4 (*stateColorFn)(ProcessState) noexcept,
                               bool showMemoryErrorDetails = false) {
    ImGuiTableFlags flags = ImGuiTableFlags_Sortable | ImGuiTableFlags_RowBg |
                            ImGuiTableFlags_Borders | ImGuiTableFlags_Resizable |
                            ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;

    const float scale = UIConfig::getScaleFactor();
    if (ImGui::BeginTable(tableId, 7, flags, ImVec2(0.0f, 320.0f * scale))) {
        ImGui::TableSetupColumn("PID", ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_WidthFixed, 55.0f * scale);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 140.0f * scale);
        ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, 95.0f * scale);
        ImGui::TableSetupColumn("Core", ImGuiTableColumnFlags_WidthFixed, 55.0f * scale);
        ImGui::TableSetupColumn("Progress", ImGuiTableColumnFlags_WidthFixed, 140.0f * scale);
        ImGui::TableSetupColumn("Memory", ImGuiTableColumnFlags_WidthFixed, 95.0f * scale);
        ImGui::TableSetupColumn("Actions", ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_WidthFixed, 80.0f * scale);
        ImGui::TableHeadersRow();

        // Handle Sorting
        std::vector<ProcessSnapshot> sorted = processes;
        if (ImGuiTableSortSpecs* sortsSpecs = ImGui::TableGetSortSpecs()) {
            if (sortsSpecs->SpecsCount > 0) {
                const ImGuiTableColumnSortSpecs& spec = sortsSpecs->Specs[0];
                std::sort(sorted.begin(), sorted.end(), [spec](const ProcessSnapshot& a, const ProcessSnapshot& b) {
                    int mul = (spec.SortDirection == ImGuiSortDirection_Ascending) ? 1 : -1;
                    switch (spec.ColumnIndex) {
                        case 0: // PID
                            if (a.pid != b.pid) return (a.pid < b.pid) ? (mul > 0) : (mul < 0);
                            break;
                        case 1: // Name
                            if (a.name != b.name) return (a.name < b.name) ? (mul > 0) : (mul < 0);
                            break;
                        case 2: // State
                            if (static_cast<int>(a.state) != static_cast<int>(b.state))
                                return (static_cast<int>(a.state) < static_cast<int>(b.state)) ? (mul > 0) : (mul < 0);
                            break;
                        case 3: // Core
                            if (a.coreId != b.coreId) return (a.coreId < b.coreId) ? (mul > 0) : (mul < 0);
                            break;
                        case 4: // Progress
                        {
                            float pa = (a.totalLines > 0) ? (static_cast<float>(a.currentLine) / static_cast<float>(a.totalLines)) : 0.0f;
                            float pb = (b.totalLines > 0) ? (static_cast<float>(b.currentLine) / static_cast<float>(b.totalLines)) : 0.0f;
                            if (pa != pb) return (pa < pb) ? (mul > 0) : (mul < 0);
                            break;
                        }
                        case 5: // Memory
                            if (a.residentMemoryBytes != b.residentMemoryBytes)
                                return (a.residentMemoryBytes < b.residentMemoryBytes) ? (mul > 0) : (mul < 0);
                            break;
                        default:
                            break;
                    }
                    return a.pid < b.pid;
                });
            }
        }

        for (const auto& p : sorted) {
            ImGui::TableNextRow();

            // PID
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%d", p.pid);

            // Name
            ImGui::TableSetColumnIndex(1);
            char labelBuf[128];
            std::snprintf(labelBuf, sizeof(labelBuf), "%s##row%d", p.name.c_str(), p.pid);
            bool selected = false;
            if (ImGui::Selectable(labelBuf, &selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)) {
                if (ImGui::IsMouseDoubleClicked(0)) {
                    UIManager::getInstance().openProcessInspector(p.pid);
                }
            }

            // State
            ImGui::TableSetColumnIndex(2);
            ImVec4 stColor = stateColorFn(p.state);
            ImGui::PushStyleColor(ImGuiCol_Text, stColor);
            ImGui::Text("%s", processStateToString(p.state));
            ImGui::PopStyleColor();

            // Core ID
            ImGui::TableSetColumnIndex(3);
            if (p.coreId >= 0) {
                ImGui::Text("CPU %d", p.coreId);
            } else {
                ImGui::TextUnformatted("-");
            }

            // Progress
            ImGui::TableSetColumnIndex(4);
            float progress = (p.totalLines > 0) ? (static_cast<float>(p.currentLine) / static_cast<float>(p.totalLines)) : 0.0f;
            progress = std::clamp(progress, 0.0f, 1.0f);
            char progOverlay[64];
            std::snprintf(progOverlay, sizeof(progOverlay), "%d / %d", p.currentLine, p.totalLines);
            ImGui::ProgressBar(progress, ImVec2(-1.0f, 0.0f), progOverlay);

            // Resident Memory
            ImGui::TableSetColumnIndex(5);
            ImGui::Text("%u B", p.residentMemoryBytes);

            // Actions
            ImGui::TableSetColumnIndex(6);
            char btnName[32];
            std::snprintf(btnName, sizeof(btnName), "Inspect##%d", p.pid);
            if (ImGui::SmallButton(btnName)) {
                UIManager::getInstance().openProcessInspector(p.pid);
            }

            // Additional details for crashed/memory error if requested
            if (showMemoryErrorDetails && p.state == ProcessState::MEMORY_ERROR) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted("[FAULT]");
                ImGui::TableSetColumnIndex(1);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.30f, 0.30f, 1.0f));
                ImGui::Text("Addr: %s | Time: %s", p.memoryErrorAddress.c_str(), p.memoryErrorTime.c_str());
                ImGui::PopStyleColor();
            }
        }

        ImGui::EndTable();
    }
}

void TaskManagerUI::drawAllProcessesTab() {
    ImGui::TextUnformatted("All Active and Terminated Processes in System");
    ImGui::Spacing();
    renderProcessTable("AllProcessesTable", cachedProcesses_, &TaskManagerUI::getStateColor, true);
}

void TaskManagerUI::drawRunningTab() {
    ImGui::TextUnformatted("Currently Executing Processes (Running State)");
    ImGui::Spacing();

    std::vector<ProcessSnapshot> running;
    for (const auto& p : cachedProcesses_) {
        if (p.state == ProcessState::RUNNING) {
            running.push_back(p);
        }
    }
    renderProcessTable("RunningProcessesTable", running, &TaskManagerUI::getStateColor, false);
}

void TaskManagerUI::drawWaitingReadyTab() {
    ImGui::TextUnformatted("Processes in New, Ready, or Waiting State");
    ImGui::Spacing();

    std::vector<ProcessSnapshot> waitingReady;
    for (const auto& p : cachedProcesses_) {
        if (p.state == ProcessState::NEW || p.state == ProcessState::READY || p.state == ProcessState::WAITING) {
            waitingReady.push_back(p);
        }
    }
    renderProcessTable("WaitingReadyTable", waitingReady, &TaskManagerUI::getStateColor, false);
}

void TaskManagerUI::drawFinishedTab() {
    ImGui::TextUnformatted("Terminated and Memory Error Processes");
    ImGui::Spacing();

    std::vector<ProcessSnapshot> finished;
    for (const auto& p : cachedProcesses_) {
        if (p.state == ProcessState::TERMINATED || p.state == ProcessState::MEMORY_ERROR) {
            finished.push_back(p);
        }
    }
    renderProcessTable("FinishedTable", finished, &TaskManagerUI::getStateColor, true);
}
