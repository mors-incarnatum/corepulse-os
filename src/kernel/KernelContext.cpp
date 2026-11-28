#include "kernel/KernelContext.h"

KernelContext::~KernelContext() {
    stop();
}

bool KernelContext::start(const Config& cfg,
                          const std::string& backingStorePath,
                          uint32_t tickDurationMs) {
    stop();

    cfg_ = ConfigTypes::sanitize(cfg);

    logger_ = std::make_shared<BackingStoreLogger>();
    logger_->initialize(backingStorePath, true);

    clock_ = std::make_shared<GlobalClock>();

    memoryManager_ = std::make_shared<MemoryManager>();
    memoryManager_->initialize(cfg_.maxOverallMem, cfg_.memPerFrame, logger_);

    scheduler_ = Scheduler::create(cfg_, clock_, memoryManager_);

    std::weak_ptr<Scheduler> weakSched = scheduler_;
    processManager_ = std::make_shared<ProcessManager>(
        cfg_,
        clock_,
        memoryManager_,
        [weakSched](std::shared_ptr<Process> proc) {
            if (auto s = weakSched.lock()) {
                s->enqueueProcess(std::move(proc));
            }
        });

    scheduler_->start();
    clock_->start(tickDurationMs);
    return true;
}

void KernelContext::stop() {
    if (processManager_) {
        processManager_->stopGenerator();
    }
    if (scheduler_) {
        scheduler_->stop();
    }
    if (clock_) {
        clock_->stop();
    }
    if (logger_) {
        logger_->stop();
    }

    processManager_.reset();
    scheduler_.reset();
    memoryManager_.reset();
    clock_.reset();
    logger_.reset();
}
