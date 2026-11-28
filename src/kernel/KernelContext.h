#pragma once

#include "common/ConfigTypes.h"
#include "kernel/BackingStoreLogger.h"
#include "kernel/GlobalClock.h"
#include "kernel/MemoryManager.h"
#include "kernel/ProcessManager.h"
#include "kernel/Scheduler.h"

#include <memory>
#include <string>

// Owns one complete, isolated kernel instance (Clock, Logger, MMU, Scheduler, ProcessManager)
// with deterministic startup and teardown ordering.
class KernelContext {
public:
    KernelContext() = default;
    ~KernelContext();

    KernelContext(const KernelContext&) = delete;
    KernelContext& operator=(const KernelContext&) = delete;

    bool start(const Config& cfg,
               const std::string& backingStorePath,
               uint32_t tickDurationMs = 2);
    void stop();

    const Config&                   config()         const noexcept { return cfg_; }
    std::shared_ptr<GlobalClock>    clock()          const noexcept { return clock_; }
    std::shared_ptr<MemoryManager>  memoryManager()  const noexcept { return memoryManager_; }
    std::shared_ptr<Scheduler>      scheduler()      const noexcept { return scheduler_; }
    std::shared_ptr<ProcessManager> processManager() const noexcept { return processManager_; }

private:
    Config                              cfg_{};
    std::shared_ptr<BackingStoreLogger> logger_;
    std::shared_ptr<GlobalClock>        clock_;
    std::shared_ptr<MemoryManager>      memoryManager_;
    std::shared_ptr<Scheduler>          scheduler_;
    std::shared_ptr<ProcessManager>     processManager_;
};
