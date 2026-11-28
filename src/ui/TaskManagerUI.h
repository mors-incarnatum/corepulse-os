#pragma once

#include "AWindow.h"
#include "../controller/KernelSnapshots.h"
#include <vector>

class TaskManagerUI : public AWindow {
public:
    TaskManagerUI();
    void update(float deltaSeconds) override;
    void draw() override;

private:
    void drawHardwareHeader();
    void drawPerformanceTab();
    void drawAllProcessesTab();
    void drawRunningTab();
    void drawWaitingReadyTab();
    void drawFinishedTab();

    static ImVec4 getStateColor(ProcessState state) noexcept;

    float                        sampleAccumulator_ = 0.0f;
    bool                         pauseGraphs_       = false;
    std::vector<float>           cpuHistory_;
    std::vector<float>           memoryHistory_;
    CpuStatsSnapshot             cachedCpu_{};
    MemoryStatsSnapshot          cachedMem_{};
    std::vector<ProcessSnapshot> cachedProcesses_;
};
