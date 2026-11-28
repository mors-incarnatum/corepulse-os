#pragma once

#include "common/ConfigTypes.h"
#include "kernel/GlobalClock.h"
#include "kernel/MemoryManager.h"
#include "kernel/Process.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

class Scheduler : public std::enable_shared_from_this<Scheduler> {
public:
    Scheduler(const Config& cfg,
              std::shared_ptr<GlobalClock> clock,
              std::shared_ptr<MemoryManager> memoryManager);
    virtual ~Scheduler();

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    static std::shared_ptr<Scheduler> create(const Config& cfg,
                                             std::shared_ptr<GlobalClock> clock,
                                             std::shared_ptr<MemoryManager> memoryManager);

    void start();
    void stop();

    void enqueueProcess(std::shared_ptr<Process> proc);
    void terminateProcess(const std::shared_ptr<Process>& proc);
    void notifyResourcesAvailable();

    int      totalCores()     const noexcept { return static_cast<int>(cfg_.numCpu); }
    int      activeCores()    const noexcept { return activeCoresCount_.load(); }
    uint64_t activeCpuTicks() const noexcept { return activeCpuTicks_.load(); }
    uint64_t idleCpuTicks()   const noexcept { return idleCpuTicks_.load(); }

protected:
    virtual bool isPreemptive() const noexcept = 0;
    virtual int  getQuantumCycles() const noexcept = 0;
    virtual void onSliceExpired(std::shared_ptr<Process> proc) = 0;

    Config cfg_;

private:
    void                     coreWorkerLoop(int coreId);
    std::shared_ptr<Process> fetchNextProcess();
    void                     executeProcessSlice(std::shared_ptr<Process> proc, int coreId);
    void                     handleProcessContextSwitch(std::shared_ptr<Process> proc);
    void                     addWaitingProcess(std::shared_ptr<Process> proc);
    void                     waitingWorkerLoop();

    std::shared_ptr<GlobalClock>          clock_;
    std::shared_ptr<MemoryManager>        memoryManager_;
    std::vector<std::thread>              coreThreads_;
    std::atomic<bool>                     running_{ false };

    // Single fair FIFO queue prevents new-process starvation under Round Robin
    std::deque<std::shared_ptr<Process>>  readyQueue_;
    std::mutex                            queueMtx_;
    std::condition_variable               queueCv_;

    std::atomic<int>                      activeCoresCount_{ 0 };
    std::atomic<uint64_t>                 activeCpuTicks_{ 0 };
    std::atomic<uint64_t>                 idleCpuTicks_{ 0 };

    std::vector<std::shared_ptr<Process>> waitingQueue_;
    std::mutex                            waitingMtx_;
    std::condition_variable               waitingCv_;
    std::thread                           waitingWorkerThread_;
};
