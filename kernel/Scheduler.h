#pragma once

#include "ConfigHandler.h"
#include "MemoryManager.h"
#include "Process.h"
#include "ProcessManager.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

class Scheduler : public std::enable_shared_from_this<Scheduler> {
public:
    Scheduler(const Config& cfg, std::shared_ptr<ProcessManager> pm);
    virtual ~Scheduler();

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    static std::shared_ptr<Scheduler> create(const Config& cfg, std::shared_ptr<ProcessManager> pm);

    void start();
    void stop();

    bool startGenerator();
    bool stopGenerator();
    bool isGeneratorRunning() const noexcept;

    void enqueueProcess(std::shared_ptr<Process> proc);
    void notifyResourcesAvailable();

    int totalCores() const noexcept { return static_cast<int>(cfg_.numCpu); }
    int activeCores() const noexcept { return activeCoresCount_.load(); }

    std::shared_ptr<MemoryManager> getMemoryManager() const noexcept { return memoryManager_; }

protected:
    // If false (FCFS), process runs continuously until finished, WAITING, or MEMORY_ERROR/TERMINATED.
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

    std::shared_ptr<ProcessManager>       pm_;
    std::vector<std::thread>              coreThreads_;
    std::atomic<bool>                     running_{ false };

    std::deque<std::shared_ptr<Process>>  readyQueue_;
    std::deque<std::shared_ptr<Process>>  activeQueue_;
    std::mutex                            queueMtx_;
    std::condition_variable               queueCv_;

    std::atomic<int>                      activeCoresCount_{ 0 };

    std::vector<std::shared_ptr<Process>> waitingQueue_;
    std::mutex                            waitingMtx_;
    std::condition_variable               waitingCv_;
    std::thread                           waitingWorkerThread_;

    std::shared_ptr<MemoryManager>        memoryManager_;
};
