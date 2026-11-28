#pragma once

#include "controller/KernelSnapshots.h"
#include "ui/AWindow.h"
#include <vector>

class TaskManagerUI : public AWindow {
public:
    TaskManagerUI(OSKernelController& controller, UIManager& uiManager);
    void update(float deltaSeconds) override;
    void draw() override;

private:
    void drawHardwareHeader();
    void drawPerformanceTab();
    void drawAllProcessesTab();
    void drawRunningTab();
    void drawWaitingReadyTab();
    void drawFinishedTab();
    void renderProcessTable(const char* tableId,
                            const std::vector<ProcessSnapshot>& processes,
                            bool showMemoryErrorDetails);

    static ImVec4 getStateColor(ProcessState state) noexcept;

    float              sampleAccumulator_ = 0.0f;
    bool               pauseGraphs_       = false;
    std::vector<float> cpuHistory_;
    std::vector<float> memoryHistory_;
};
