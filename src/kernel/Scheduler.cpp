#include "kernel/Scheduler.h"
#include "kernel/SchedulerFCFS.h"
#include "kernel/SchedulerRR.h"
#include "kernel/ICommand.h"

#include <algorithm>
#include <chrono>

Scheduler::Scheduler(const Config& cfg,
                     std::shared_ptr<GlobalClock> clock,
                     std::shared_ptr<MemoryManager> memoryManager)
    : cfg_(cfg),
      clock_(std::move(clock)),
      memoryManager_(std::move(memoryManager)) {
}

Scheduler::~Scheduler() {
    stop();
}

std::shared_ptr<Scheduler> Scheduler::create(const Config& cfg,
                                             std::shared_ptr<GlobalClock> clock,
                                             std::shared_ptr<MemoryManager> memoryManager) {
    if (cfg.scheduler == "fcfs") {
        return std::make_shared<SchedulerFCFS>(cfg, std::move(clock), std::move(memoryManager));
    }
    return std::make_shared<SchedulerRR>(cfg, std::move(clock), std::move(memoryManager));
}

void Scheduler::start() {
    if (running_.exchange(true)) return;

    activeCpuTicks_.store(0);
    idleCpuTicks_.store(0);

    if (clock_) {
        std::weak_ptr<Scheduler> weakSelf = weak_from_this();
        const bool hasSharedOwner = !weakSelf.expired();
        clock_->setOnTickCallback([this, weakSelf, hasSharedOwner](uint64_t) {
            std::shared_ptr<Scheduler> selfGuard;
            if (hasSharedOwner) {
                selfGuard = weakSelf.lock();
                if (!selfGuard) return;
            }
            const int active = activeCoresCount_.load();
            const int total = totalCores();
            activeCpuTicks_.fetch_add(static_cast<uint64_t>(std::max(0, active)));
            idleCpuTicks_.fetch_add(static_cast<uint64_t>(std::max(0, total - active)));
        });
    }

    coreThreads_.clear();
    for (int i = 0; i < totalCores(); ++i) {
        coreThreads_.emplace_back(&Scheduler::coreWorkerLoop, this, i);
    }
    waitingWorkerThread_ = std::thread(&Scheduler::waitingWorkerLoop, this);
}

void Scheduler::stop() {
    if (!running_.exchange(false)) return;

    if (clock_) {
        clock_->setOnTickCallback(nullptr);
    }
    queueCv_.notify_all();
    waitingCv_.notify_all();

    for (auto& t : coreThreads_) {
        if (t.joinable()) {
            t.join();
        }
    }
    coreThreads_.clear();

    if (waitingWorkerThread_.joinable()) {
        waitingWorkerThread_.join();
    }
}

void Scheduler::enqueueProcess(std::shared_ptr<Process> proc) {
    if (!proc || proc->isTerminatedOrFaulted()) {
        return;
    }
    proc->setState(ProcessState::READY);
    if (proc->isTerminatedOrFaulted()) {
        return;
    }
    std::lock_guard<std::mutex> lock(queueMtx_);
    readyQueue_.push_back(std::move(proc));
    queueCv_.notify_one();
}

void Scheduler::terminateProcess(const std::shared_ptr<Process>& proc) {
    if (!proc) return;

    proc->forceTerminate("Terminated via Task Manager");

    {
        std::lock_guard<std::mutex> lock(queueMtx_);
        readyQueue_.erase(
            std::remove_if(readyQueue_.begin(), readyQueue_.end(),
                [&proc](const std::shared_ptr<Process>& p) { return p == proc; }),
            readyQueue_.end());
    }

    {
        std::lock_guard<std::mutex> lock(waitingMtx_);
        waitingQueue_.erase(
            std::remove_if(waitingQueue_.begin(), waitingQueue_.end(),
                [&proc](const std::shared_ptr<Process>& p) { return p == proc; }),
            waitingQueue_.end());
    }

    // Only deallocate immediately when the process is not mid-slice on a worker thread.
    // If coreId >= 0, executeProcessSlice breaks out and handleProcessContextSwitch deallocates safely.
    if (proc->coreId() < 0) {
        proc->releaseInstructions();
        if (memoryManager_) {
            memoryManager_->deallocateMemory(*proc);
        }
    }

    notifyResourcesAvailable();
}

void Scheduler::notifyResourcesAvailable() {
    queueCv_.notify_all();
    waitingCv_.notify_all();
}

void Scheduler::coreWorkerLoop(int coreId) {
    while (running_.load()) {
        auto proc = fetchNextProcess();
        if (!proc) {
            if (!running_.load()) break;
            continue;
        }

        if (proc->isTerminatedOrFaulted()) {
            handleProcessContextSwitch(proc);
            continue;
        }

        if (memoryManager_ && !memoryManager_->isProcessInMemory(*proc)) {
            if (proc->memorySize() == 0 ||
                proc->memorySize() > memoryManager_->getTotalMemory() ||
                memoryManager_->getMemPerFrame() == 0) {
                proc->forceTerminate("Invalid or insufficient memory");
                handleProcessContextSwitch(proc);
                continue;
            }
            if (!memoryManager_->allocateMemory(proc, proc->memorySize())) {
                if (proc->isTerminatedOrFaulted()) {
                    handleProcessContextSwitch(proc);
                    continue;
                }
                std::unique_lock<std::mutex> lock(queueMtx_);
                readyQueue_.push_back(proc);
                queueCv_.wait_for(lock, std::chrono::milliseconds(10), [this]() {
                    return !running_.load();
                });
                continue;
            }
        }

        activeCoresCount_.fetch_add(1);
        proc->setCoreId(coreId);
        proc->setState(ProcessState::RUNNING);

        executeProcessSlice(proc, coreId);

        activeCoresCount_.fetch_sub(1);
        handleProcessContextSwitch(proc);
    }
}

std::shared_ptr<Process> Scheduler::fetchNextProcess() {
    std::unique_lock<std::mutex> lock(queueMtx_);
    queueCv_.wait(lock, [this]() {
        return !running_.load() || !readyQueue_.empty();
    });

    if (!running_.load() || readyQueue_.empty()) {
        return nullptr;
    }

    auto proc = readyQueue_.front();
    readyQueue_.pop_front();
    return proc;
}

void Scheduler::executeProcessSlice(std::shared_ptr<Process> proc, int /*coreId*/) {
    int executed = 0;
    while (running_.load()) {
        if (proc->isFinished() || proc->isTerminatedOrFaulted()) {
            break;
        }
        if (isPreemptive() && executed >= getQuantumCycles()) {
            break;
        }

        auto cmd = proc->currentInstruction();
        if (cmd) {
            cmd->execute(*proc);
        }

        if (proc->isTerminatedOrFaulted()) {
            break;
        }

        if (clock_) {
            clock_->delayTicks(1 + cfg_.delayPerExec);
        }

        if (!cmd || cmd->isFinished()) {
            proc->advanceLine();
        }
        ++executed;

        if (proc->state() == ProcessState::WAITING) {
            break;
        }
    }
}

void Scheduler::handleProcessContextSwitch(std::shared_ptr<Process> proc) {
    proc->setCoreId(-1);
    const ProcessState st = proc->state();

    if (st == ProcessState::MEMORY_ERROR || st == ProcessState::TERMINATED || proc->isFinished()) {
        if (proc->finishedTime().empty()) {
            proc->setFinishedTime();
        }
        if (st != ProcessState::MEMORY_ERROR) {
            proc->setState(ProcessState::TERMINATED);
        }
        proc->releaseInstructions();
        if (memoryManager_) {
            memoryManager_->deallocateMemory(*proc);
        }
        notifyResourcesAvailable();
    } else if (st == ProcessState::WAITING) {
        addWaitingProcess(proc);
    } else {
        if (isPreemptive()) {
            onSliceExpired(proc);
        } else {
            enqueueProcess(proc);
        }
    }
}

void Scheduler::addWaitingProcess(std::shared_ptr<Process> proc) {
    if (!proc || proc->isTerminatedOrFaulted()) {
        return;
    }
    std::lock_guard<std::mutex> lock(waitingMtx_);
    waitingQueue_.push_back(std::move(proc));
    waitingCv_.notify_one();
}

void Scheduler::waitingWorkerLoop() {
    while (running_.load()) {
        std::vector<std::shared_ptr<Process>> woken;
        {
            std::unique_lock<std::mutex> lock(waitingMtx_);
            if (waitingCv_.wait_for(lock, std::chrono::milliseconds(2), [this]() { return !running_.load(); })) {
                if (!running_.load()) break;
            }

            const uint64_t now = clock_ ? clock_->getTicks() : 0;
            auto it = waitingQueue_.begin();
            while (it != waitingQueue_.end()) {
                if ((*it)->isTerminatedOrFaulted()) {
                    it = waitingQueue_.erase(it);
                } else if ((*it)->wakeUpTick() <= now) {
                    woken.push_back(*it);
                    it = waitingQueue_.erase(it);
                } else {
                    ++it;
                }
            }
        }
        for (auto& p : woken) {
            enqueueProcess(std::move(p));
        }
    }
}
