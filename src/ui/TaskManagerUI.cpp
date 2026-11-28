#include "ui/TaskManagerUI.h"
#include "controller/OSKernelController.h"
#include "ui/UIManager.h"

#include <algorithm>
#include <cstdio>

TaskManagerUI::TaskManagerUI(OSKernelController& controller, UIManager& uiManager)
    : AWindow("Task Manager", WindowLayer::Workspace, controller, uiManager),
      cpuHistory_(120, 0.0f),
      memoryHistory_(120, 0.0f) {
}

void TaskManagerUI::update(float deltaSeconds) {
    sampleAccumulator_ += deltaSeconds;
    if (sampleAccumulator_ >= 0.10f) {
        sampleAccumulator_ = 0.0f;
        if (!pauseGraphs_) {
            const auto& snap = uiManager_.frameSnapshot();
            cpuHistory_.push_back(std::clamp(snap.cpu.utilizationPercent, 0.0f, 100.0f));
            if (cpuHistory_.size() > 120) {
                cpuHistory_.erase(cpuHistory_.begin());
            }

            memoryHistory_.push_back(std::clamp(snap.memory.utilizationPercent, 0.0f, 100.0f));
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

    ImGui::SetNextWindowSize(uiManager_.scale(ImVec2(820.0f, 560.0f)), ImGuiCond_FirstUseEver);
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
    const auto& snap = uiManager_.frameSnapshot();
    const auto& cpu = snap.cpu;
    const auto& mem = snap.memory;

    const float cpuFrac = std::clamp(cpu.utilizationPercent / 100.0f, 0.0f, 1.0f);
    char cpuOverlay[64];
    std::snprintf(cpuOverlay, sizeof(cpuOverlay), "CPU: %.1f%% (%d / %d cores)",
                  cpu.utilizationPercent, cpu.activeCores, cpu.totalCores);
    ImGui::TextUnformatted("CPU Usage");
    ImGui::ProgressBar(cpuFrac, ImVec2(-1.0f, 0.0f), cpuOverlay);

    const float memFrac = std::clamp(mem.utilizationPercent / 100.0f, 0.0f, 1.0f);
    char memOverlay[96];
    std::snprintf(memOverlay, sizeof(memOverlay), "Memory: %.1f%% (%.1f / %.1f KB, %u/%u frames)",
                  mem.utilizationPercent,
                  static_cast<double>(mem.usedMemoryBytes) / 1024.0,
                  static_cast<double>(mem.totalMemoryBytes) / 1024.0,
                  mem.usedFrames,
                  mem.totalFrames);
    ImGui::TextUnformatted("Memory Usage");
    ImGui::ProgressBar(memFrac, ImVec2(-1.0f, 0.0f), memOverlay);

    ImGui::Spacing();

    if (ImGui::Button("+ New Process")) {
        uiManager_.openCreateProcessDialog();
    }
    ImGui::SameLine();

    if (cpu.generatorRunning) {
        if (ImGui::Button("Stop Batch Gen")) {
            if (controller_.stopBatchGenerator()) {
                uiManager_.forceRefreshSnapshot();
                uiManager_.pushToast("Batch process generator stopped.");
            } else {
                uiManager_.pushToast("Failed to stop batch generator.");
            }
        }
    } else {
        if (ImGui::Button("Start Batch Gen")) {
            if (controller_.startBatchGenerator()) {
                uiManager_.forceRefreshSnapshot();
                uiManager_.pushToast("Batch process generator started.");
            } else {
                uiManager_.pushToast("Failed to start batch generator.");
            }
        }
    }
    ImGui::SameLine();

    if (ImGui::Button("Export csopesy-log.txt")) {
        std::string absPath;
        if (controller_.exportUtilizationReport("csopesy-log.txt", absPath)) {
            uiManager_.pushToast("Exported utilization report to: " + absPath);
        } else {
            uiManager_.pushToast("Failed to export utilization report.");
        }
    }
}

void TaskManagerUI::drawPerformanceTab() {
    const auto& snap = uiManager_.frameSnapshot();
    const auto& cpu = snap.cpu;
    const auto& mem = snap.memory;

    ImGui::Checkbox("Pause Graphs", &pauseGraphs_);
    ImGui::Spacing();

    char cpuPlotOverlay[64];
    std::snprintf(cpuPlotOverlay, sizeof(cpuPlotOverlay), "CPU Utilization: %.1f%%", cpu.utilizationPercent);
    ImGui::TextUnformatted("CPU History (%)");
    ImGui::PlotLines("##CpuPlot", cpuHistory_.data(), static_cast<int>(cpuHistory_.size()), 0,
                     cpuPlotOverlay, 0.0f, 100.0f, ImVec2(-1.0f, uiManager_.scale(110.0f)));

    ImGui::Spacing();

    char memPlotOverlay[64];
    std::snprintf(memPlotOverlay, sizeof(memPlotOverlay), "Memory Utilization: %.1f%%", mem.utilizationPercent);
    ImGui::TextUnformatted("Memory History (%)");
    ImGui::PlotLines("##MemPlot", memoryHistory_.data(), static_cast<int>(memoryHistory_.size()), 0,
                     memPlotOverlay, 0.0f, 100.0f, ImVec2(-1.0f, uiManager_.scale(110.0f)));

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextUnformatted("Live VMStat & Kernel Counters");

    if (ImGui::BeginTable("VmstatTable", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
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

        char usedMemBuf[64];
        std::snprintf(usedMemBuf, sizeof(usedMemBuf), "%u B (%.2f KB)",
                      mem.usedMemoryBytes, static_cast<double>(mem.usedMemoryBytes) / 1024.0);

        addRow("Active CPU Ticks", std::to_string(cpu.activeCpuTicks));
        addRow("Idle CPU Ticks", std::to_string(cpu.idleCpuTicks));
        addRow("Total CPU Ticks", std::to_string(cpu.totalCpuTicks));
        addRow("Used Memory Bytes", usedMemBuf);
        addRow("Active Memory Bytes", std::to_string(mem.activeMemoryBytes) + " B");
        addRow("Inactive (Paged-Out) Memory Bytes", std::to_string(mem.inactiveMemoryBytes) + " B");
        addRow("Free Memory Bytes", std::to_string(mem.freeMemoryBytes) + " B");
        addRow("Pages Paged In", std::to_string(mem.numPagedIn));
        addRow("Pages Paged Out", std::to_string(mem.numPagedOut));
        addRow("Resident Processes in RAM", std::to_string(mem.numProcessesInMemory));

        ImGui::EndTable();
    }
}

ImVec4 TaskManagerUI::getStateColor(ProcessState state) noexcept {
    switch (state) {
        case ProcessState::NEW:          return ImVec4(0.40f, 0.80f, 1.00f, 1.0f);
        case ProcessState::READY:        return ImVec4(1.00f, 0.85f, 0.30f, 1.0f);
        case ProcessState::RUNNING:      return ImVec4(0.30f, 0.90f, 0.40f, 1.0f);
        case ProcessState::WAITING:      return ImVec4(0.85f, 0.50f, 1.00f, 1.0f);
        case ProcessState::TERMINATED:   return ImVec4(0.70f, 0.70f, 0.70f, 1.0f);
        case ProcessState::MEMORY_ERROR: return ImVec4(1.00f, 0.30f, 0.30f, 1.0f);
        default:                         return ImVec4(1.00f, 1.00f, 1.00f, 1.0f);
    }
}

void TaskManagerUI::renderProcessTable(const char* tableId,
                                       const std::vector<ProcessSnapshot>& processes,
                                       bool showMemoryErrorDetails) {
    ImGuiTableFlags flags = ImGuiTableFlags_Sortable | ImGuiTableFlags_RowBg |
                            ImGuiTableFlags_Borders | ImGuiTableFlags_Resizable |
                            ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;

    if (ImGui::BeginTable(tableId, 7, flags, ImVec2(0.0f, uiManager_.scale(320.0f)))) {
        ImGui::TableSetupColumn("PID", ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(55.0f));
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, uiManager_.scale(140.0f));
        ImGui::TableSetupColumn("State", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(105.0f));
        ImGui::TableSetupColumn("Core", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(55.0f));
        ImGui::TableSetupColumn("Progress", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(140.0f));
        ImGui::TableSetupColumn("Memory", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(95.0f));
        ImGui::TableSetupColumn("Actions", ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(80.0f));
        ImGui::TableHeadersRow();

        std::vector<ProcessSnapshot> sorted = processes;
        if (ImGuiTableSortSpecs* sortsSpecs = ImGui::TableGetSortSpecs()) {
            if (sortsSpecs->SpecsCount > 0) {
                const ImGuiTableColumnSortSpecs& spec = sortsSpecs->Specs[0];
                std::sort(sorted.begin(), sorted.end(), [spec](const ProcessSnapshot& a, const ProcessSnapshot& b) {
                    const int mul = (spec.SortDirection == ImGuiSortDirection_Ascending) ? 1 : -1;
                    switch (spec.ColumnIndex) {
                        case 0:
                            if (a.pid != b.pid) return (a.pid < b.pid) ? (mul > 0) : (mul < 0);
                            break;
                        case 1:
                            if (a.name != b.name) return (a.name < b.name) ? (mul > 0) : (mul < 0);
                            break;
                        case 2:
                            if (static_cast<int>(a.state) != static_cast<int>(b.state))
                                return (static_cast<int>(a.state) < static_cast<int>(b.state)) ? (mul > 0) : (mul < 0);
                            break;
                        case 3:
                            if (a.coreId != b.coreId) return (a.coreId < b.coreId) ? (mul > 0) : (mul < 0);
                            break;
                        case 4: {
                            const float pa = (a.totalLines > 0) ? (static_cast<float>(a.currentLine) / static_cast<float>(a.totalLines)) : 0.0f;
                            const float pb = (b.totalLines > 0) ? (static_cast<float>(b.currentLine) / static_cast<float>(b.totalLines)) : 0.0f;
                            if (pa != pb) return (pa < pb) ? (mul > 0) : (mul < 0);
                            break;
                        }
                        case 5:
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

            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%d", p.pid);

            ImGui::TableSetColumnIndex(1);
            char labelBuf[128];
            std::snprintf(labelBuf, sizeof(labelBuf), "%s##row%d", p.name.c_str(), p.pid);
            bool selected = false;
            if (ImGui::Selectable(labelBuf, &selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)) {
                if (ImGui::IsMouseDoubleClicked(0)) {
                    uiManager_.openProcessInspector(p.pid);
                }
            }

            ImGui::TableSetColumnIndex(2);
            ImGui::PushStyleColor(ImGuiCol_Text, getStateColor(p.state));
            ImGui::TextUnformatted(processStateToString(p.state));
            ImGui::PopStyleColor();

            ImGui::TableSetColumnIndex(3);
            if (p.coreId >= 0) {
                ImGui::Text("CPU %d", p.coreId);
            } else {
                ImGui::TextUnformatted("-");
            }

            ImGui::TableSetColumnIndex(4);
            float progress = (p.totalLines > 0) ? (static_cast<float>(p.currentLine) / static_cast<float>(p.totalLines)) : 0.0f;
            progress = std::clamp(progress, 0.0f, 1.0f);
            char progOverlay[64];
            std::snprintf(progOverlay, sizeof(progOverlay), "%d / %d", p.currentLine, p.totalLines);
            ImGui::ProgressBar(progress, ImVec2(-1.0f, 0.0f), progOverlay);

            ImGui::TableSetColumnIndex(5);
            ImGui::Text("%u B", p.residentMemoryBytes);

            ImGui::TableSetColumnIndex(6);
            char btnName[32];
            std::snprintf(btnName, sizeof(btnName), "Inspect##%d", p.pid);
            if (ImGui::SmallButton(btnName)) {
                uiManager_.openProcessInspector(p.pid);
            }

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
    renderProcessTable("AllProcessesTable", uiManager_.frameSnapshot().processes, true);
}

void TaskManagerUI::drawRunningTab() {
    ImGui::TextUnformatted("Currently Executing Processes (Running State)");
    ImGui::Spacing();

    std::vector<ProcessSnapshot> running;
    for (const auto& p : uiManager_.frameSnapshot().processes) {
        if (p.state == ProcessState::RUNNING) {
            running.push_back(p);
        }
    }
    renderProcessTable("RunningProcessesTable", running, false);
}

void TaskManagerUI::drawWaitingReadyTab() {
    ImGui::TextUnformatted("Processes in New, Ready, or Waiting State");
    ImGui::Spacing();

    std::vector<ProcessSnapshot> waitingReady;
    for (const auto& p : uiManager_.frameSnapshot().processes) {
        if (p.state == ProcessState::NEW || p.state == ProcessState::READY || p.state == ProcessState::WAITING) {
            waitingReady.push_back(p);
        }
    }
    renderProcessTable("WaitingReadyTable", waitingReady, false);
}

void TaskManagerUI::drawFinishedTab() {
    ImGui::TextUnformatted("Terminated and Memory Error Processes");
    ImGui::Spacing();

    std::vector<ProcessSnapshot> finished;
    for (const auto& p : uiManager_.frameSnapshot().processes) {
        if (isTerminalProcessState(p.state)) {
            finished.push_back(p);
        }
    }
    renderProcessTable("FinishedTable", finished, true);
}
