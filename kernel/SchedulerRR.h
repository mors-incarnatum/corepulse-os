#pragma once

#include "Scheduler.h"

class SchedulerRR : public Scheduler {
public:
    SchedulerRR(const Config& cfg, std::shared_ptr<ProcessManager> pm);

protected:
    bool isPreemptive() const noexcept override { return true; }
    int  getQuantumCycles() const noexcept override { return static_cast<int>(cfg_.quantumCycles); }
    void onSliceExpired(std::shared_ptr<Process> proc) override;
};
