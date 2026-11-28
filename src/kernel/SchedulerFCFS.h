#pragma once

#include "Scheduler.h"

class SchedulerFCFS : public Scheduler {
public:
    SchedulerFCFS(const Config& cfg, std::shared_ptr<ProcessManager> pm);

protected:
    bool isPreemptive() const noexcept override { return false; }
    int  getQuantumCycles() const noexcept override { return 0; }
    void onSliceExpired(std::shared_ptr<Process> proc) override;
};
