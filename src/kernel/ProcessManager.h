#pragma once

#include "common/ConfigTypes.h"
#include "kernel/GlobalClock.h"
#include "kernel/MemoryManager.h"
#include "kernel/Process.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class ProcessManager {
public:
    using EnqueueCallback = std::function<void(std::shared_ptr<Process>)>;

    ProcessManager(const Config& cfg,
                   std::shared_ptr<GlobalClock> clock,
                   std::shared_ptr<MemoryManager> memoryManager,
                   EnqueueCallback onEnqueue);
    ~ProcessManager();

    ProcessManager(const ProcessManager&) = delete;
    ProcessManager& operator=(const ProcessManager&) = delete;

    std::shared_ptr<Process> createProcess(const std::string& name, uint32_t memSize);
    std::shared_ptr<Process> createProcess(const std::string& name, int numInstructions, uint32_t memSize);
    std::shared_ptr<Process> createProcessWithInstructions(const std::string& name,
                                                           uint32_t memSize,
                                                           const std::vector<std::string>& instructions,
                                                           std::string& outError);

    std::shared_ptr<Process>              getProcess(const std::string& name) const;
    std::shared_ptr<Process>              getProcessByPid(int pid) const;
    std::vector<std::shared_ptr<Process>> allProcesses() const;

    int nextPid() noexcept;

    bool startGenerator();
    bool stopGenerator();
    bool isGeneratorRunning() const noexcept { return running_.load(); }

private:
    void generatorLoop();

    Config                                          cfg_;
    std::shared_ptr<GlobalClock>                    clock_;
    std::shared_ptr<MemoryManager>                  memoryManager_;
    EnqueueCallback                                 onEnqueue_;

    std::map<std::string, std::shared_ptr<Process>> processes_;
    std::atomic<int>                                pidCounter_{ 0 };
    mutable std::mutex                              mtx_;

    std::atomic<bool>                               running_{ false };
    std::thread                                     workerThread_;
    int                                             batchNameCounter_ = 0;
};
