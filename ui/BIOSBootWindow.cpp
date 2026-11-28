#include "BIOSBootWindow.h"
#include "UIManager.h"
#include "../controller/OSKernelController.h"
#include "../kernel/TimeUtils.h"
#include <imgui.h>
#include <sstream>
#include <iomanip>

BIOSBootWindow::BIOSBootWindow()
    : AWindow("BIOS Boot", WindowLayer::BootOverlay) {
}

void BIOSBootWindow::update(float /*deltaSeconds*/) {
    // handled in draw()
}

void BIOSBootWindow::completeBootAndTransition() {
    if (bootCompleted_) return;
    bootCompleted_ = true;

    OSKernelController::getInstance().initializeSystem();

    auto& ui = UIManager::getInstance();
    ui.hideWindow("bios");
    ui.showWindow("desktop");
    ui.showWindow("taskbar");
    ui.showWindow("terminal");
    ui.pushToast("CSOPESY Kernel Initialized & Online", 3.5f);
}

void BIOSBootWindow::draw() {
    if (!timerStarted_) {
        startTime_ = std::chrono::steady_clock::now();
        timerStarted_ = true;
        bootCfg_ = OSKernelController::getInstance().previewConfig();
    }

    const float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime_).count();

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                             ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.02f, 0.02f, 0.06f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.0f, 24.0f));

    if (ImGui::Begin("##BIOSBootOverlay", nullptr, flags)) {
        // Skip button top-right
        ImGui::SetCursorPos(ImVec2(viewport->Size.x - 220.0f, 20.0f));
        if (ImGui::Button("Skip POST [Space / Esc]", ImVec2(200.0f, 30.0f)) ||
            ImGui::IsKeyPressed(ImGuiKey_Space) ||
            ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            completeBootAndTransition();
            ImGui::End();
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
            return;
        }

        // Header
        ImGui::TextColored(ImVec4(0.2f, 0.8f, 1.0f, 1.0f), "CSOPESY MEGATRENDS UEFI BIOS (v4.20-RELEASE)");
        ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f), "CPU: %u Virtual Cores | Scheduler: %s | Quantum: %u cycles",
                           bootCfg_.numCpu, bootCfg_.scheduler.c_str(), bootCfg_.quantumCycles);
        ImGui::Separator();
        ImGui::Spacing();

        // Terminal Log Box
        float logBoxHeight = viewport->Size.y - 200.0f;
        if (logBoxHeight < 150.0f) logBoxHeight = 150.0f;

        ImGui::BeginChild("BIOSLogs", ImVec2(0, logBoxHeight), true, ImGuiWindowFlags_AlwaysVerticalScrollbar);

        // 0.0s - 2.5s: POST & RAM Scan
        if (elapsed >= 0.0f) {
            ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "[ POST ] CSOPESY UEFI BIOS Initialization Sequence");
            ImGui::Text("Detecting primary memory & backing store...");
        }

        if (elapsed >= 0.4f) {
            uint64_t ramScanned = static_cast<uint64_t>(elapsed * (static_cast<float>(bootCfg_.maxOverallMem) / 2.0f));
            if (ramScanned > bootCfg_.maxOverallMem) ramScanned = bootCfg_.maxOverallMem;
            ImGui::Text("[  OK  ] Memory Test: %llu / %llu Bytes (%u B/frame)",
                        (unsigned long long)ramScanned, (unsigned long long)bootCfg_.maxOverallMem, bootCfg_.memPerFrame);
        }

        if (elapsed >= 0.9f) {
            ImGui::Text("[  OK  ] Virtual Backing Store Mounted: csopesy-backing-store.txt");
            ImGui::Text("[  OK  ] CPU Subsystem online: %u Cores active", bootCfg_.numCpu);
        }

        if (elapsed >= 1.5f) {
            ImGui::Text("[  OK  ] Inter-Core Synchronization Primitives Ready");
            ImGui::Text("[  OK  ] Demand-Paged MMU & Page Fault Handler Registered");
        }

        // 2.5s - 6.5s: Kernel Subsystem Loading Logs
        if (elapsed >= 2.5f) {
            ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "[ KERNEL ] Booting CSOPESY Microkernel Subsystems...");
        }

        if (elapsed >= 3.0f) {
            ImGui::Text("[  OK  ] Initializing GlobalClock...");
        }

        if (elapsed >= 3.7f) {
            ImGui::Text("[  OK  ] Configuring Demand-Paged MMU...");
        }

        if (elapsed >= 4.4f) {
            ImGui::Text("[  OK  ] Spawning Multiprocessor Core Threads...");
        }

        if (elapsed >= 5.1f) {
            ImGui::Text("[  OK  ] Mounting OSKernelController & CLI Router...");
        }

        if (elapsed >= 5.8f) {
            ImGui::Text("[  OK  ] Starting Desktop Shell & Telemetry Services...");
            ImGui::TextColored(ImVec4(0.8f, 1.0f, 0.8f, 1.0f), "[ READY  ] Handshaking GUI compositor & launching desktop...");
        }

        // Auto scroll to bottom of log
        if (ImGui::GetScrollY() < ImGui::GetScrollMaxY()) {
            ImGui::SetScrollHereY(1.0f);
        }

        ImGui::EndChild();

        ImGui::Spacing();

        // Progress bar
        float progress = elapsed / 6.5f;
        if (progress > 1.0f) progress = 1.0f;

        std::ostringstream progOverlay;
        progOverlay << "Boot Progress: " << static_cast<int>(progress * 100.0f) << "%";
        ImGui::ProgressBar(progress, ImVec2(-1.0f, 24.0f), progOverlay.str().c_str());

        if (elapsed >= 6.5f) {
            completeBootAndTransition();
        }
    }
    ImGui::End();

    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}
