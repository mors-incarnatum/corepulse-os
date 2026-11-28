#pragma once

#include "kernel/Scheduler.h"

class SchedulerFCFS : public Scheduler {
public:
    SchedulerFCFS(const Config& cfg,
                  std::shared_ptr<GlobalClock> clock,
                  std::shared_ptr<MemoryManager> memoryManager);

protected:
    bool isPreemptive() const noexcept override { return false; }
    int  getQuantumCycles() const noexcept override { return 0; }
    void onSliceExpired(std::shared_ptr<Process> proc) override;
};
