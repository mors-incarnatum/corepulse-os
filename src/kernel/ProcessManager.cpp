#include "kernel/ProcessManager.h"
#include "kernel/CommandGenerator.h"

#include <algorithm>
#include <iomanip>
#include <limits>
#include <random>
#include <sstream>

static std::mt19937& getLocalRng() {
    thread_local std::random_device rd;
    thread_local std::mt19937 gen(rd());
    return gen;
}

ProcessManager::ProcessManager(const Config& cfg,
                               std::shared_ptr<GlobalClock> clock,
                               std::shared_ptr<MemoryManager> memoryManager,
                               EnqueueCallback onEnqueue)
    : cfg_(cfg),
      clock_(std::move(clock)),
      memoryManager_(std::move(memoryManager)),
      onEnqueue_(std::move(onEnqueue)) {
}

ProcessManager::~ProcessManager() {
    stopGenerator();
}

std::shared_ptr<Process> ProcessManager::createProcess(const std::string& name, uint32_t memSize) {
    auto& gen = getLocalRng();
    const int minI = static_cast<int>(std::min(cfg_.minIns, cfg_.maxIns));
    const int maxI = static_cast<int>(std::max(cfg_.minIns, cfg_.maxIns));
    std::uniform_int_distribution<int> dist(minI, maxI);
    return createProcess(name, dist(gen), memSize);
}

std::shared_ptr<Process> ProcessManager::createProcess(const std::string& name, int numInstructions, uint32_t memSize) {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        auto existing = processes_.find(name);
        if (existing != processes_.end()) {
            return existing->second;
        }
    }

    const int pid = nextPid();
    auto proc = std::make_shared<Process>(pid, name);
    proc->setMemorySize(memSize);
    proc->setState(ProcessState::NEW);

    CommandGenerator::populateInstructions(proc, numInstructions, memoryManager_, clock_);

    std::lock_guard<std::mutex> lock(mtx_);
    auto it = processes_.find(name);
    if (it != processes_.end()) {
        return it->second;
    }
    processes_[name] = proc;
    return proc;
}

std::shared_ptr<Process> ProcessManager::createProcessWithInstructions(const std::string& name,
                                                                       uint32_t memSize,
                                                                       const std::vector<std::string>& instructions,
                                                                       std::string& outError) {
    outError.clear();
    {
        std::lock_guard<std::mutex> lock(mtx_);
        auto existing = processes_.find(name);
        if (existing != processes_.end()) {
            outError = "Process " + name + " already exists.";
            return nullptr;
        }
    }

    const int pid = nextPid();
    auto proc = std::make_shared<Process>(pid, name);
    proc->setMemorySize(memSize);
    proc->setState(ProcessState::NEW);

    if (!CommandGenerator::populateFromStrings(proc, instructions, memoryManager_, clock_, outError)) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(mtx_);
    auto it = processes_.find(name);
    if (it != processes_.end()) {
        outError = "Process " + name + " already exists.";
        return nullptr;
    }
    processes_[name] = proc;
    return proc;
}

std::shared_ptr<Process> ProcessManager::getProcess(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mtx_);
    auto it = processes_.find(name);
    return (it != processes_.end()) ? it->second : nullptr;
}

std::shared_ptr<Process> ProcessManager::getProcessByPid(int pid) const {
    std::lock_guard<std::mutex> lock(mtx_);
    for (const auto& pair : processes_) {
        if (pair.second->pid() == pid) {
            return pair.second;
        }
    }
    return nullptr;
}

std::vector<std::shared_ptr<Process>> ProcessManager::allProcesses() const {
    std::lock_guard<std::mutex> lock(mtx_);
    std::vector<std::shared_ptr<Process>> result;
    result.reserve(processes_.size());
    for (const auto& pair : processes_) {
        result.push_back(pair.second);
    }
    return result;
}

int ProcessManager::nextPid() noexcept {
    return pidCounter_.fetch_add(1) + 1;
}

bool ProcessManager::startGenerator() {
    if (running_.exchange(true)) return false;
    workerThread_ = std::thread(&ProcessManager::generatorLoop, this);
    return true;
}

bool ProcessManager::stopGenerator() {
    if (!running_.exchange(false)) return false;
    if (workerThread_.joinable()) {
        workerThread_.join();
    }
    return true;
}

void ProcessManager::generatorLoop() {
    while (running_.load()) {
        if (clock_) {
            clock_->delayTicks(std::max<uint32_t>(1, cfg_.batchProcessFreq));
        }
        if (!running_.load()) break;

        const uint32_t minMem = std::min(cfg_.minMemPerProc, cfg_.maxMemPerProc);
        const uint32_t maxMem = std::max(cfg_.minMemPerProc, cfg_.maxMemPerProc);
        std::vector<uint32_t> memSizes;
        for (uint32_t p = 1; p <= maxMem; ) {
            if (p >= minMem) {
                memSizes.push_back(p);
            }
            if (p > (std::numeric_limits<uint32_t>::max)() / 2) {
                break;
            }
            p <<= 1;
        }
        if (memSizes.empty()) {
            memSizes.push_back(ConfigTypes::nearestPowerOfTwo(
                minMem > 0 ? minMem : 64u, minMem > 0 ? minMem : 64u, maxMem > 0 ? maxMem : 64u));
        }

        auto& gen = getLocalRng();
        std::uniform_int_distribution<size_t> indexDist(0, memSizes.size() - 1);
        const uint32_t memSize = memSizes[indexDist(gen)];

        std::string procName;
        {
            std::lock_guard<std::mutex> lock(mtx_);
            while (true) {
                ++batchNameCounter_;
                std::ostringstream oss;
                oss << "p" << std::setw(2) << std::setfill('0') << batchNameCounter_;
                std::string candidate = oss.str();
                if (processes_.find(candidate) == processes_.end()) {
                    procName = std::move(candidate);
                    break;
                }
            }
        }

        auto proc = createProcess(procName, memSize);
        if (proc && onEnqueue_) {
            onEnqueue_(std::move(proc));
        }
    }
}
