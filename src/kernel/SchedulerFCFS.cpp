#include "SchedulerFCFS.h"

SchedulerFCFS::SchedulerFCFS(const Config& cfg, std::shared_ptr<ProcessManager> pm) : Scheduler(cfg, pm) {}

void SchedulerFCFS::onSliceExpired(std::shared_ptr<Process> proc) {
    if (proc) {
        enqueueProcess(proc);
    }
}
