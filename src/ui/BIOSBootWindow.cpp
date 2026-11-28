#include "ui/BIOSBootWindow.h"
#include "controller/OSKernelController.h"
#include "ui/UIManager.h"

#include <imgui.h>
#include <iomanip>
#include <sstream>

BIOSBootWindow::BIOSBootWindow(OSKernelController& controller, UIManager& uiManager)
    : AWindow("BIOS Boot", WindowLayer::BootOverlay, controller, uiManager) {
}

void BIOSBootWindow::update(float /*deltaSeconds*/) {
}

void BIOSBootWindow::completeBootAndTransition() {
    if (bootCompleted_) return;
    bootCompleted_ = true;

    controller_.initializeSystem();
    uiManager_.forceRefreshSnapshot();

    uiManager_.hideWindow("bios");
    uiManager_.showWindow("desktop");
    uiManager_.showWindow("taskbar");
    uiManager_.showWindow("terminal");
    uiManager_.pushToast("CSOPESY Kernel Initialized & Online", 3.5f);
}

void BIOSBootWindow::draw() {
    if (!timerStarted_) {
        startTime_ = std::chrono::steady_clock::now();
        timerStarted_ = true;
        bootCfg_ = controller_.previewConfig();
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
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, uiManager_.scale(ImVec2(24.0f, 24.0f)));

    {
        ScopedImGuiWindow win("##BIOSBootOverlay", nullptr, flags);
        if (win) {
            ImGui::SetCursorPos(ImVec2(viewport->Size.x - uiManager_.scale(220.0f), uiManager_.scale(20.0f)));
            if (ImGui::Button("Skip POST [Space / Esc]", uiManager_.scale(ImVec2(200.0f, 30.0f))) ||
                ImGui::IsKeyPressed(ImGuiKey_Space) ||
                ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                completeBootAndTransition();
            } else {
                ImGui::TextColored(ImVec4(0.2f, 0.8f, 1.0f, 1.0f), "CSOPESY MEGATRENDS UEFI BIOS (v4.20-RELEASE)");
                ImGui::TextColored(ImVec4(0.7f, 0.7f, 0.7f, 1.0f),
                                   "CPU: %u Virtual Cores | Scheduler: %s | Quantum: %u cycles",
                                   bootCfg_.numCpu, bootCfg_.scheduler.c_str(), bootCfg_.quantumCycles);
                ImGui::Separator();
                ImGui::Spacing();

                float logBoxHeight = viewport->Size.y - uiManager_.scale(200.0f);
                if (logBoxHeight < uiManager_.scale(150.0f)) {
                    logBoxHeight = uiManager_.scale(150.0f);
                }

                if (ImGui::BeginChild("BIOSLogs", ImVec2(0, logBoxHeight), ImGuiChildFlags_Borders,
                                      ImGuiWindowFlags_AlwaysVerticalScrollbar)) {
                    if (elapsed >= 0.0f) {
                        ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "[ POST ] CSOPESY UEFI BIOS Initialization Sequence");
                        ImGui::TextUnformatted("Detecting primary memory & backing store...");
                    }

                    if (elapsed >= 0.4f) {
                        uint64_t ramScanned = static_cast<uint64_t>(elapsed * (static_cast<float>(bootCfg_.maxOverallMem) / 2.0f));
                        if (ramScanned > bootCfg_.maxOverallMem) ramScanned = bootCfg_.maxOverallMem;
                        ImGui::Text("[  OK  ] Memory Test: %llu / %llu Bytes (%u B/frame)",
                                    static_cast<unsigned long long>(ramScanned),
                                    static_cast<unsigned long long>(bootCfg_.maxOverallMem),
                                    bootCfg_.memPerFrame);
                    }

                    if (elapsed >= 0.9f) {
                        ImGui::TextUnformatted("[  OK  ] Virtual Backing Store Mounted: csopesy-backing-store.txt");
                        ImGui::Text("[  OK  ] CPU Subsystem online: %u Cores active", bootCfg_.numCpu);
                    }

                    if (elapsed >= 1.5f) {
                        ImGui::TextUnformatted("[  OK  ] Inter-Core Synchronization Primitives Ready");
                        ImGui::TextUnformatted("[  OK  ] Demand-Paged MMU & Page Fault Handler Registered");
                    }

                    if (elapsed >= 2.5f) {
                        ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "[ KERNEL ] Booting CSOPESY Microkernel Subsystems...");
                    }

                    if (elapsed >= 3.0f) {
                        ImGui::TextUnformatted("[  OK  ] Initializing GlobalClock...");
                    }

                    if (elapsed >= 3.7f) {
                        ImGui::TextUnformatted("[  OK  ] Configuring Demand-Paged MMU...");
                    }

                    if (elapsed >= 4.4f) {
                        ImGui::TextUnformatted("[  OK  ] Spawning Multiprocessor Core Threads...");
                    }

                    if (elapsed >= 5.1f) {
                        ImGui::TextUnformatted("[  OK  ] Mounting OSKernelController & CLI Router...");
                    }

                    if (elapsed >= 5.8f) {
                        ImGui::TextUnformatted("[  OK  ] Starting Desktop Shell & Telemetry Services...");
                        ImGui::TextColored(ImVec4(0.8f, 1.0f, 0.8f, 1.0f), "[ READY  ] Handshaking GUI compositor & launching desktop...");
                    }

                    if (ImGui::GetScrollY() < ImGui::GetScrollMaxY()) {
                        ImGui::SetScrollHereY(1.0f);
                    }
                }
                ImGui::EndChild();

                ImGui::Spacing();

                float progress = elapsed / 6.5f;
                if (progress > 1.0f) progress = 1.0f;

                std::ostringstream progOverlay;
                progOverlay << "Boot Progress: " << static_cast<int>(progress * 100.0f) << "%";
                ImGui::ProgressBar(progress, ImVec2(-1.0f, uiManager_.scale(24.0f)), progOverlay.str().c_str());

                if (elapsed >= 6.5f) {
                    completeBootAndTransition();
                }
            }
        }
    }

    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}
