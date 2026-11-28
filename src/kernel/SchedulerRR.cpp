#include "kernel/SchedulerRR.h"

SchedulerRR::SchedulerRR(const Config& cfg,
                         std::shared_ptr<GlobalClock> clock,
                         std::shared_ptr<MemoryManager> memoryManager)
    : Scheduler(cfg, std::move(clock), std::move(memoryManager)) {}

void SchedulerRR::onSliceExpired(std::shared_ptr<Process> proc) {
    if (proc) {
        enqueueProcess(std::move(proc));
    }
}
