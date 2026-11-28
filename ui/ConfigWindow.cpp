#include "ConfigWindow.h"
#include "UIConfig.h"
#include "UIManager.h"
#include "../controller/OSKernelController.h"

#include <algorithm>
#include <array>
#include <cstdio>

namespace {
bool drawPowerOfTwoCombo(const char* label, uint32_t& value, const uint32_t* options, int count) {
    int currentIdx = 0;
    uint32_t bestDiff = UINT32_MAX;
    for (int i = 0; i < count; ++i) {
        uint32_t diff = (value > options[i]) ? (value - options[i]) : (options[i] - value);
        if (diff < bestDiff) {
            bestDiff = diff;
            currentIdx = i;
        }
    }

    char previewBuf[32];
    std::snprintf(previewBuf, sizeof(previewBuf), "%u B", options[currentIdx]);

    bool changed = false;
    if (ImGui::BeginCombo(label, previewBuf)) {
        for (int i = 0; i < count; ++i) {
            char itemBuf[32];
            std::snprintf(itemBuf, sizeof(itemBuf), "%u B", options[i]);
            bool isSelected = (currentIdx == i);
            if (ImGui::Selectable(itemBuf, isSelected)) {
                value = options[i];
                changed = true;
            }
            if (isSelected) {
                ImGui::SetItemDefaultFocus();
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}
} // namespace

ConfigWindow::ConfigWindow()
    : AWindow("Kernel Configuration", WindowLayer::Workspace) {
}

void ConfigWindow::reloadFromController() {
    draftCfg_ = OSKernelController::getInstance().previewConfig();
    schedulerIdx_ = (draftCfg_.scheduler == "fcfs") ? 0 : 1;
    loaded_ = true;
}

void ConfigWindow::draw() {
    if (!isVisible_) {
        return;
    }

    if (!loaded_) {
        reloadFromController();
    }

    ImGui::SetNextWindowSize(UIConfig::scale(ImVec2(540.0f, 520.0f)), ImGuiCond_FirstUseEver);
    applyPendingFocus();

    ScopedImGuiWindow win(windowName_.c_str(), &isVisible_);
    if (!win) {
        return;
    }

    ImGui::TextUnformatted("CSOPESY Kernel Configuration (config.txt)");
    ImGui::Separator();

    int numCpu = static_cast<int>(draftCfg_.numCpu);
    if (ImGui::InputInt("CPU Cores (num-cpu)", &numCpu)) {
        draftCfg_.numCpu = static_cast<uint32_t>(std::clamp(numCpu, 1, 128));
    }

    const char* schedNames[] = {"fcfs", "rr"};
    if (ImGui::Combo("Scheduler", &schedulerIdx_, schedNames, 2)) {
        draftCfg_.scheduler = (schedulerIdx_ == 0) ? "fcfs" : "rr";
    }

    int quantum = static_cast<int>(draftCfg_.quantumCycles);
    if (ImGui::InputInt("Quantum Cycles", &quantum)) {
        draftCfg_.quantumCycles = static_cast<uint32_t>(std::max(1, quantum));
    }

    int batchFreq = static_cast<int>(draftCfg_.batchProcessFreq);
    if (ImGui::InputInt("Batch Process Frequency", &batchFreq)) {
        draftCfg_.batchProcessFreq = static_cast<uint32_t>(std::max(1, batchFreq));
    }

    int minIns = static_cast<int>(draftCfg_.minIns);
    if (ImGui::InputInt("Min Instructions", &minIns)) {
        draftCfg_.minIns = static_cast<uint32_t>(std::max(1, minIns));
    }

    int maxIns = static_cast<int>(draftCfg_.maxIns);
    if (ImGui::InputInt("Max Instructions", &maxIns)) {
        draftCfg_.maxIns = static_cast<uint32_t>(std::max(1, maxIns));
    }

    int delay = static_cast<int>(draftCfg_.delayPerExec);
    if (ImGui::InputInt("Delay per Exec (cycles)", &delay)) {
        draftCfg_.delayPerExec = static_cast<uint32_t>(std::max(0, delay));
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Memory Subsystem Configuration (Power of 2):");

    static constexpr uint32_t kOverallMemOptions[] = {
        64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536, 131072, 262144, 524288, 1048576
    };
    static constexpr uint32_t kFrameSizeOptions[] = {
        16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536
    };
    static constexpr uint32_t kProcMemOptions[] = {
        64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536
    };

    drawPowerOfTwoCombo("Max Overall Memory", draftCfg_.maxOverallMem, kOverallMemOptions, 15);
    drawPowerOfTwoCombo("Memory Per Frame", draftCfg_.memPerFrame, kFrameSizeOptions, 13);
    drawPowerOfTwoCombo("Min Memory Per Process", draftCfg_.minMemPerProc, kProcMemOptions, 11);
    drawPowerOfTwoCombo("Max Memory Per Process", draftCfg_.maxMemPerProc, kProcMemOptions, 11);

    ImGui::Separator();

    if (ImGui::Button("Reload")) {
        reloadFromController();
        statusMessage_ = "Reloaded configuration from controller/disk.";
        statusIsError_ = false;
    }
    ImGui::SameLine();

    auto& ctrl = OSKernelController::getInstance();

    if (ImGui::Button("Save config.txt")) {
        draftCfg_ = ConfigHandler::sanitize(draftCfg_);
        schedulerIdx_ = (draftCfg_.scheduler == "fcfs") ? 0 : 1;
        if (ctrl.saveConfigToFile(draftCfg_)) {
            statusMessage_ = "Saved configuration to config.txt.";
            statusIsError_ = false;
            UIManager::getInstance().pushToast("Saved config.txt");
        } else {
            statusMessage_ = "Failed to save configuration file.";
            statusIsError_ = true;
        }
    }
    ImGui::SameLine();

    if (ImGui::Button("Save & Re-Initialize Kernel")) {
        draftCfg_ = ConfigHandler::sanitize(draftCfg_);
        schedulerIdx_ = (draftCfg_.scheduler == "fcfs") ? 0 : 1;
        bool saved = ctrl.saveConfigToFile(draftCfg_);
        bool reinit = ctrl.reinitializeSystem(draftCfg_);
        if (saved && reinit) {
            statusMessage_ = "Saved config.txt and re-initialized kernel!";
            statusIsError_ = false;
            UIManager::getInstance().pushToast("Kernel re-initialized with updated config.");
        } else if (reinit) {
            statusMessage_ = "Kernel re-initialized, but failed to write config.txt.";
            statusIsError_ = true;
        } else {
            statusMessage_ = "Failed to re-initialize kernel.";
            statusIsError_ = true;
        }
    }

    if (!statusMessage_.empty()) {
        ImVec4 col = statusIsError_ ? ImVec4(0.95f, 0.30f, 0.30f, 1.0f) : ImVec4(0.30f, 0.90f, 0.35f, 1.0f);
        ImGui::TextColored(col, "%s", statusMessage_.c_str());
    }
}
