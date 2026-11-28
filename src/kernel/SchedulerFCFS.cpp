#include "kernel/SchedulerFCFS.h"

SchedulerFCFS::SchedulerFCFS(const Config& cfg,
                             std::shared_ptr<GlobalClock> clock,
                             std::shared_ptr<MemoryManager> memoryManager)
    : Scheduler(cfg, std::move(clock), std::move(memoryManager)) {}

void SchedulerFCFS::onSliceExpired(std::shared_ptr<Process> proc) {
    if (proc) {
        enqueueProcess(std::move(proc));
    }
}
