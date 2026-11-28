#pragma once

#include "ConfigHandler.h"
#include "Process.h"

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class Scheduler;

class ProcessManager {
public:
    explicit ProcessManager(const Config& cfg);
    ~ProcessManager();

    ProcessManager(const ProcessManager&) = delete;
    ProcessManager& operator=(const ProcessManager&) = delete;

    std::shared_ptr<Process> createProcess(const std::string& name, uint32_t memSize);
    std::shared_ptr<Process> createProcess(const std::string& name, int numInstructions, uint32_t memSize);
    std::shared_ptr<Process> createProcessWithInstructions(const std::string& name,
                                                           uint32_t memSize,
                                                           const std::vector<std::string>& instructions);

    std::shared_ptr<Process>              getProcess(const std::string& name) const;
    std::shared_ptr<Process>              getProcessByPid(int pid) const;
    std::vector<std::shared_ptr<Process>> allProcesses() const;

    int nextPid() noexcept;

    void setScheduler(std::shared_ptr<Scheduler> scheduler);
    bool startGenerator();
    bool stopGenerator();
    bool isGeneratorRunning() const noexcept { return running_.load(); }

private:
    void populateInstructions(std::shared_ptr<Process>& proc, int count);
    void generatorLoop();

    Config                                          cfg_;
    std::map<std::string, std::shared_ptr<Process>> processes_;
    std::atomic<int>                                pidCounter_{ 0 };
    mutable std::mutex                              mtx_;

    std::weak_ptr<Scheduler>                        scheduler_;
    std::atomic<bool>                               running_{ false };
    std::thread                                     workerThread_;
    int                                             batchNameCounter_ = 0;
};
