#include "Scheduler.h"
#include "SchedulerFCFS.h"
#include "SchedulerRR.h"
#include "GlobalClock.h"
#include "ICommand.h"

#include <algorithm>
#include <chrono>

Scheduler::Scheduler(const Config& cfg, std::shared_ptr<ProcessManager> pm)
    : cfg_(cfg), pm_(pm) {
    memoryManager_ = std::make_shared<MemoryManager>();
    memoryManager_->initialize(cfg_.maxOverallMem, cfg_.memPerFrame);
}

Scheduler::~Scheduler() {
    stop();
}

std::shared_ptr<Scheduler> Scheduler::create(const Config& cfg, std::shared_ptr<ProcessManager> pm) {
    if (cfg.scheduler == "fcfs") {
        return std::make_shared<SchedulerFCFS>(cfg, pm);
    }
    return std::make_shared<SchedulerRR>(cfg, pm);
}

void Scheduler::start() {
    if (running_.exchange(true)) return;

    std::weak_ptr<Scheduler> weakSelf = weak_from_this();
    const bool hasSharedOwner = !weakSelf.expired();
    GlobalClock::getInstance().setOnTickCallback([this, weakSelf, hasSharedOwner](uint64_t) {
        std::shared_ptr<Scheduler> selfGuard;
        if (hasSharedOwner) {
            selfGuard = weakSelf.lock();
            if (!selfGuard) return;
        }
        int active = activeCoresCount_.load();
        int total = totalCores();
        memoryManager_->incrementActiveTicks(static_cast<uint64_t>(std::max(0, active)));
        memoryManager_->incrementIdleTicks(static_cast<uint64_t>(std::max(0, total - active)));
    });

    coreThreads_.clear();
    for (int i = 0; i < totalCores(); ++i) {
        coreThreads_.emplace_back(&Scheduler::coreWorkerLoop, this, i);
    }
    waitingWorkerThread_ = std::thread(&Scheduler::waitingWorkerLoop, this);
}

void Scheduler::stop() {
    if (!running_.exchange(false)) return;

    GlobalClock::getInstance().setOnTickCallback(nullptr);
    stopGenerator();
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

bool Scheduler::startGenerator() {
    if (pm_) {
        return pm_->startGenerator();
    }
    return false;
}

bool Scheduler::stopGenerator() {
    if (pm_) {
        return pm_->stopGenerator();
    }
    return false;
}

bool Scheduler::isGeneratorRunning() const noexcept {
    if (pm_) {
        return pm_->isGeneratorRunning();
    }
    return false;
}

void Scheduler::enqueueProcess(std::shared_ptr<Process> proc) {
    if (!proc) return;
    proc->setState(ProcessState::READY);
    std::lock_guard<std::mutex> lock(queueMtx_);
    if (memoryManager_ && memoryManager_->isProcessInMemory(*proc)) {
        activeQueue_.push_back(proc);
    } else {
        readyQueue_.push_back(proc);
    }
    queueCv_.notify_one();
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

        if (!memoryManager_->isProcessInMemory(*proc)) {
            if (proc->memorySize() == 0 ||
                proc->memorySize() > memoryManager_->getTotalMemory() ||
                memoryManager_->getMemPerFrame() == 0) {
                proc->forceTerminate("Invalid or insufficient memory");
                handleProcessContextSwitch(proc);
                continue;
            }
            if (!memoryManager_->allocateMemory(proc, proc->memorySize())) {
                {
                    std::unique_lock<std::mutex> lock(queueMtx_);
                    readyQueue_.push_back(proc);
                    queueCv_.wait_for(lock, std::chrono::milliseconds(10), [this]() {
                        return !running_.load();
                    });
                }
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
        return !running_.load() || !activeQueue_.empty() || !readyQueue_.empty();
    });

    if (!running_.load()) {
        return nullptr;
    }

    if (!activeQueue_.empty()) {
        auto proc = activeQueue_.front();
        activeQueue_.pop_front();
        return proc;
    }

    if (!readyQueue_.empty()) {
        auto proc = readyQueue_.front();
        readyQueue_.pop_front();
        return proc;
    }

    return nullptr;
}

void Scheduler::executeProcessSlice(std::shared_ptr<Process> proc, int coreId) {
    (void)coreId;
    int executed = 0;
    while (running_.load()) {
        if (proc->isFinished() || proc->state() == ProcessState::MEMORY_ERROR || proc->state() == ProcessState::TERMINATED) {
            break;
        }
        if (isPreemptive() && executed >= getQuantumCycles()) {
            break;
        }

        auto cmd = proc->currentInstruction();
        if (cmd) {
            cmd->execute(*proc);
        }

        if (proc->state() == ProcessState::MEMORY_ERROR || proc->state() == ProcessState::TERMINATED) {
            break;
        }

        GlobalClock::getInstance().delayTicks(1 + cfg_.delayPerExec);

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
    ProcessState st = proc->state();

    if (st == ProcessState::MEMORY_ERROR || st == ProcessState::TERMINATED || proc->isFinished()) {
        if (proc->finishedTime().empty()) {
            proc->setFinishedTime();
        }
        proc->setState(ProcessState::TERMINATED);
        memoryManager_->deallocateMemory(*proc);
        notifyResourcesAvailable();
    }
    else if (st == ProcessState::WAITING) {
        addWaitingProcess(proc);
    }
    else {
        if (isPreemptive()) {
            onSliceExpired(proc);
        } else {
            proc->setState(ProcessState::READY);
            std::lock_guard<std::mutex> lock(queueMtx_);
            activeQueue_.push_back(proc);
            queueCv_.notify_one();
        }
    }
}

void Scheduler::addWaitingProcess(std::shared_ptr<Process> proc) {
    std::lock_guard<std::mutex> lock(waitingMtx_);
    waitingQueue_.push_back(proc);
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

            uint64_t now = GlobalClock::getInstance().getTicks();
            auto it = waitingQueue_.begin();
            while (it != waitingQueue_.end()) {
                if ((*it)->wakeUpTick() <= now) {
                    woken.push_back(*it);
                    it = waitingQueue_.erase(it);
                } else {
                    ++it;
                }
            }
        }
        for (auto& p : woken) {
            enqueueProcess(p);
        }
    }
}
