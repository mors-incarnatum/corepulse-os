#include "ui/ProcessWindow.h"
#include "controller/OSKernelController.h"
#include "ui/UIManager.h"

#include <algorithm>
#include <cstdio>

namespace {
ImVec4 getProcessStateBadgeColor(ProcessState state) noexcept {
    switch (state) {
        case ProcessState::NEW:          return ImVec4(0.40f, 0.80f, 1.00f, 1.0f);
        case ProcessState::READY:        return ImVec4(0.25f, 0.65f, 0.95f, 1.0f);
        case ProcessState::RUNNING:      return ImVec4(0.25f, 0.85f, 0.35f, 1.0f);
        case ProcessState::WAITING:      return ImVec4(0.95f, 0.72f, 0.22f, 1.0f);
        case ProcessState::TERMINATED:   return ImVec4(0.65f, 0.65f, 0.65f, 1.0f);
        case ProcessState::MEMORY_ERROR: return ImVec4(0.95f, 0.25f, 0.25f, 1.0f);
        default:                         return ImVec4(0.85f, 0.85f, 0.85f, 1.0f);
    }
}
} // namespace

ProcessWindow::ProcessWindow(OSKernelController& controller, UIManager& uiManager)
    : AWindow("Process Inspector", WindowLayer::Workspace, controller, uiManager) {
    std::snprintf(newProcNameBuf_.data(), newProcNameBuf_.size(), "proc1");
    memSizeIndex_ = 2; // 256 B default
}

void ProcessWindow::inspectByPid(int pid) {
    selectedPid_ = pid;
    selectedProcessName_.clear();
    focusCreatorTab_ = false;
    pendingSelectInspectorTab_ = true;
    show();
}

void ProcessWindow::inspectByName(const std::string& processName) {
    selectedProcessName_ = processName;
    selectedPid_ = -1;
    focusCreatorTab_ = false;
    pendingSelectInspectorTab_ = true;
    show();
}

void ProcessWindow::openInspectorTab() {
    focusCreatorTab_ = false;
    pendingSelectInspectorTab_ = true;
    show();
}

void ProcessWindow::openCreatorTab() {
    focusCreatorTab_ = true;
    pendingSelectInspectorTab_ = false;
    show();
}

void ProcessWindow::draw() {
    if (!isVisible_) {
        return;
    }

    ImGui::SetNextWindowSize(uiManager_.scale(ImVec2(760.0f, 540.0f)), ImGuiCond_FirstUseEver);
    applyPendingFocus();

    ScopedImGuiWindow win(windowName_.c_str(), &isVisible_);
    if (!win) {
        return;
    }

    if (ImGui::BeginTabBar("ProcessWindowTabs")) {
        const ImGuiTabItemFlags inspectorFlags = (!focusCreatorTab_ && pendingSelectInspectorTab_)
            ? ImGuiTabItemFlags_SetSelected
            : ImGuiTabItemFlags_None;
        if (ImGui::BeginTabItem("Live Process Inspector (screen -r)", nullptr, inspectorFlags)) {
            pendingSelectInspectorTab_ = false;
            drawInspectorSection();
            ImGui::EndTabItem();
        }

        const ImGuiTabItemFlags creatorFlags = focusCreatorTab_ ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None;
        if (ImGui::BeginTabItem("Create Process (screen -s / -c)", nullptr, creatorFlags)) {
            focusCreatorTab_ = false;
            drawCreateProcessSection();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
}

void ProcessWindow::drawInspectorSection() {
    const auto& procs = uiManager_.frameSnapshot().processes;

    std::string currentLabel = "Select Process...";
    if (selectedPid_ >= 0) {
        auto it = std::find_if(procs.begin(), procs.end(), [this](const ProcessSnapshot& p) {
            return p.pid == selectedPid_;
        });
        if (it != procs.end()) {
            currentLabel = "PID " + std::to_string(it->pid) + ": " + it->name + " [" + processStateToString(it->state) + "]";
        }
    } else if (!selectedProcessName_.empty()) {
        auto it = std::find_if(procs.begin(), procs.end(), [this](const ProcessSnapshot& p) {
            return p.name == selectedProcessName_;
        });
        if (it != procs.end()) {
            currentLabel = "PID " + std::to_string(it->pid) + ": " + it->name + " [" + processStateToString(it->state) + "]";
        } else {
            currentLabel = selectedProcessName_;
        }
    } else if (!procs.empty()) {
        currentLabel = "PID " + std::to_string(procs[0].pid) + ": " + procs[0].name + " [" + processStateToString(procs[0].state) + "]";
    }

    if (ImGui::BeginCombo("Target Process", currentLabel.c_str())) {
        for (const auto& p : procs) {
            const std::string label = "PID " + std::to_string(p.pid) + ": " + p.name + " [" + processStateToString(p.state) + "]";
            const bool isSelected = (selectedPid_ == p.pid) || (!selectedProcessName_.empty() && selectedProcessName_ == p.name);
            if (ImGui::Selectable(label.c_str(), isSelected)) {
                selectedPid_ = p.pid;
                selectedProcessName_ = p.name;
            }
            if (isSelected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }

    ImGui::Separator();

    ProcessDetailSnapshot detail;
    if (selectedPid_ >= 0) {
        detail = controller_.getProcessDetailByPid(selectedPid_);
    } else if (!selectedProcessName_.empty()) {
        detail = controller_.getProcessDetailByName(selectedProcessName_);
    } else if (!procs.empty()) {
        detail = controller_.getProcessDetailByPid(procs[0].pid);
    }

    if (!detail.found) {
        ImGui::TextColored(ImVec4(0.90f, 0.65f, 0.30f, 1.0f), "No process selected or kernel not initialized.");
        return;
    }

    const auto& s = detail.summary;

    ImGui::Text("PID: %d", s.pid);
    ImGui::SameLine();
    ImGui::Text("| Name: %s", s.name.c_str());
    ImGui::SameLine();
    if (s.coreId >= 0) {
        ImGui::Text("| Core: CPU %d", s.coreId);
    } else {
        ImGui::TextUnformatted("| Core: -");
    }
    ImGui::SameLine();
    ImGui::TextColored(getProcessStateBadgeColor(s.state), "[%s]", processStateToString(s.state));

    if (s.hasMemoryError) {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.45f, 0.08f, 0.08f, 0.85f));
        if (ImGui::BeginChild("MemErrorBanner", ImVec2(0.0f, uiManager_.scale(52.0f)), ImGuiChildFlags_Borders)) {
            ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.45f, 1.0f), "MEMORY ACCESS VIOLATION DETECTED");
            ImGui::Text("Time: %s | Fault Address: %s", s.memoryErrorTime.c_str(), s.memoryErrorAddress.c_str());
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
    }

    float progress = (s.totalLines > 0) ? (static_cast<float>(s.currentLine) / static_cast<float>(s.totalLines)) : 0.0f;
    progress = std::clamp(progress, 0.0f, 1.0f);
    char progBuf[64];
    std::snprintf(progBuf, sizeof(progBuf), "Line %d / %d", s.currentLine, s.totalLines);
    ImGui::ProgressBar(progress, ImVec2(-1.0f, 0.0f), progBuf);

    ImGui::Text("Resident Memory: %u B / %u B (%u / %u pages)",
                s.residentMemoryBytes, s.memorySize, s.residentPages, s.totalPages);
    ImGui::SameLine();

    const bool isAlreadyEnded = isTerminalProcessState(s.state);
    ImGui::BeginDisabled(isAlreadyEnded);
    if (ImGui::Button("Terminate Process")) {
        std::string termMsg;
        const bool ok = controller_.terminateProcess(s.pid, termMsg);
        uiManager_.forceRefreshSnapshot();
        uiManager_.pushToast(termMsg.empty() ? (ok ? "Process terminated." : "Failed to terminate.") : termMsg);
    }
    ImGui::EndDisabled();

    ImGui::Separator();
    ImGui::TextUnformatted("Symbol Table / Variables:");
    if (ImGui::BeginTable("SymbolTable", 2,
                          ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                          ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp,
                          ImVec2(0.0f, uiManager_.scale(130.0f)))) {
        ImGui::TableSetupColumn("Variable", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed, uiManager_.scale(110.0f));
        ImGui::TableHeadersRow();

        for (const auto& var : detail.variables) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(var.name.c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%u", var.value);
        }
        ImGui::EndTable();
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Output Log:");
    ImGui::SameLine();
    ImGui::Checkbox("Auto-scroll", &autoScrollLogs_);

    if (ImGui::BeginChild("ProcessOutputLogs", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders)) {
        for (const auto& logLine : detail.outputLogs) {
            ImGui::TextUnformatted(logLine.c_str());
        }
        if (autoScrollLogs_ && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
            ImGui::SetScrollHereY(1.0f);
        }
    }
    ImGui::EndChild();
}

void ProcessWindow::drawCreateProcessSection() {
    ImGui::TextUnformatted("Create New Process (screen -s / screen -c)");
    ImGui::Separator();

    ImGui::InputText("Process Name", newProcNameBuf_.data(), newProcNameBuf_.size());

    static constexpr uint32_t kMemSizes[] = {64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536};
    static constexpr const char* kMemSizeLabels[] = {
        "64 B", "128 B", "256 B", "512 B", "1 KB", "2 KB", "4 KB", "8 KB", "16 KB", "32 KB", "64 KB"
    };

    const uint32_t maxOverall = std::max<uint32_t>(64u, uiManager_.frameSnapshot().activeConfig.maxOverallMem);
    int validCount = 0;
    while (validCount < 11 && kMemSizes[validCount] <= maxOverall) {
        ++validCount;
    }
    if (validCount == 0) {
        validCount = 1;
    }
    if (memSizeIndex_ < 0 || memSizeIndex_ >= validCount) {
        memSizeIndex_ = validCount - 1;
    }

    if (ImGui::BeginCombo("Memory Size", kMemSizeLabels[memSizeIndex_])) {
        for (int i = 0; i < validCount; ++i) {
            const bool isSelected = (memSizeIndex_ == i);
            if (ImGui::Selectable(kMemSizeLabels[i], isSelected)) {
                memSizeIndex_ = i;
            }
            if (isSelected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }

    const int mode = useCustomInstructions_ ? 1 : 0;
    if (ImGui::RadioButton("Random Instructions (screen -s)", mode == 0)) {
        useCustomInstructions_ = false;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("Custom Instructions (screen -c)", mode == 1)) {
        useCustomInstructions_ = true;
    }

    if (useCustomInstructions_) {
        ImGui::Spacing();
        ImGui::TextUnformatted("1-Click Presets:");
        if (ImGui::Button("Arithmetic + Print")) {
            std::snprintf(customInstrBuf_.data(), customInstrBuf_.size(),
                          "DECLARE x 10; DECLARE y 25; ADD sum x y; PRINT(\"sum=\" + sum)");
        }
        ImGui::SameLine();
        if (ImGui::Button("Nested FOR Loop")) {
            std::snprintf(customInstrBuf_.data(), customInstrBuf_.size(),
                          "DECLARE v 0; FOR([ADD v v 1; FOR([PRINT(\"tick=\" + v)], 2)], 3); PRINT(\"final=\" + v)");
        }
        ImGui::SameLine();
        if (ImGui::Button("Valid Paging WRITE/READ")) {
            std::snprintf(customInstrBuf_.data(), customInstrBuf_.size(),
                          "WRITE 0x0000 42; READ y 0x0000; PRINT(\"read_y=\" + y)");
        }
        ImGui::SameLine();
        if (ImGui::Button("Access Violation Demo (0xFFFF)")) {
            std::snprintf(customInstrBuf_.data(), customInstrBuf_.size(),
                          "WRITE 0xFFFF 99; PRINT(\"done\")");
        }

        ImGui::TextUnformatted("Custom Instructions (semicolon-separated, 1..50):");
        ImGui::InputTextMultiline("##customInstr", customInstrBuf_.data(), customInstrBuf_.size(),
                                  ImVec2(-1.0f, uiManager_.scale(130.0f)));
    }

    ImGui::Spacing();
    if (ImGui::Button("Create & Inspect")) {
        const std::string procName(newProcNameBuf_.data());
        const uint32_t memSize = kMemSizes[memSizeIndex_];
        std::string outMsg;
        bool success = false;

        if (useCustomInstructions_) {
            const std::string rawInstr(customInstrBuf_.data());
            success = controller_.createProcessFromRawString(procName, memSize, rawInstr, outMsg);
        } else {
            success = controller_.createProcess(procName, memSize, outMsg);
        }

        statusMessage_ = outMsg;
        statusIsError_ = !success;

        if (success) {
            uiManager_.forceRefreshSnapshot();
            uiManager_.pushToast("Created process: " + procName);
            inspectByName(procName);
        }
    }

    if (!statusMessage_.empty()) {
        const ImVec4 msgCol = statusIsError_
            ? ImVec4(0.95f, 0.30f, 0.30f, 1.0f)
            : ImVec4(0.30f, 0.90f, 0.35f, 1.0f);
        ImGui::TextColored(msgCol, "%s", statusMessage_.c_str());
    }
}
