#pragma once

#include "kernel/Scheduler.h"

class SchedulerRR : public Scheduler {
public:
    SchedulerRR(const Config& cfg,
                std::shared_ptr<GlobalClock> clock,
                std::shared_ptr<MemoryManager> memoryManager);

protected:
    bool isPreemptive() const noexcept override { return true; }
    int  getQuantumCycles() const noexcept override { return static_cast<int>(cfg_.quantumCycles); }
    void onSliceExpired(std::shared_ptr<Process> proc) override;
};
