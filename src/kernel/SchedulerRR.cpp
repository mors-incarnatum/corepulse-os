#include "SchedulerRR.h"

SchedulerRR::SchedulerRR(const Config& cfg, std::shared_ptr<ProcessManager> pm) : Scheduler(cfg, pm) {}

void SchedulerRR::onSliceExpired(std::shared_ptr<Process> proc) {
    if (proc) {
        enqueueProcess(proc);
    }
}
