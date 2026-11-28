#pragma once

#include "KernelSnapshots.h"
#include "../kernel/ConfigHandler.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class ProcessManager;
class Scheduler;

struct CommandExecutionResult {
    std::vector<std::string> outputLines;
    bool                     clearTerminal    = false;
    bool                     exitRequested    = false;
    std::string              attachedProcessName;
};

class OSKernelController {
public:
    static OSKernelController& getInstance();

    OSKernelController(const OSKernelController&) = delete;
    OSKernelController& operator=(const OSKernelController&) = delete;
    OSKernelController(OSKernelController&&) = delete;
    OSKernelController& operator=(OSKernelController&&) = delete;

    // Configuration & Lifecycle
    void        setConfigPath(const std::string& path);
    std::string getConfigPath() const;
    Config      previewConfig() const;
    bool        saveConfigToFile(const Config& cfg, const std::string& path = "");

    bool initializeSystem();
    bool reinitializeSystem(const Config& newCfg);
    void shutdownSystem();
    bool isInitialized() const;

    // Background Batch Process Generator (scheduler-start / scheduler-stop)
    bool startBatchGenerator();
    bool stopBatchGenerator();
    bool isBatchGeneratorRunning() const;

    // Process Creation & Control
    bool createProcess(const std::string& name, uint32_t memSize, std::string& outMessage);
    bool createProcessWithInstructions(const std::string& name, uint32_t memSize,
                                       const std::vector<std::string>& instructions,
                                       std::string& outMessage);
    bool createProcessFromRawString(const std::string& name, uint32_t memSize,
                                    const std::string& semicolonSeparatedInstructions,
                                    std::string& outMessage);
    bool terminateProcess(int pid, std::string& outMessage);

    // Formatted Reports & Backing Store Reader
    bool                     exportUtilizationReport(const std::string& outputPath, std::string& outAbsPath);
    std::string              generateScreenLsReport() const;
    std::string              generateProcessSmiReport() const;
    std::string              generateVmstatReport() const;
    std::vector<std::string> readRecentFileLines(const std::string& filePath, size_t maxLines = 250) const;

    // Thread-Safe Snapshots for 60 FPS GUI
    Config                       getActiveConfig() const;
    CpuStatsSnapshot             getCpuStats() const;
    MemoryStatsSnapshot          getMemoryStats() const;
    std::vector<FrameSnapshot>   getFrameSnapshots() const;
    std::vector<ProcessSnapshot> getProcessSnapshots() const;
    ProcessDetailSnapshot        getProcessDetailByName(const std::string& name) const;
    ProcessDetailSnapshot        getProcessDetailByPid(int pid) const;

    // Headless CLI Command Interpreter (100% MO2 command parity)
    // Pass ioAttachedProcess == "" when at root:\>, or the attached process name when inside `screen`.
    CommandExecutionResult executeCliCommand(const std::string& rawCommandLine,
                                             std::string& ioAttachedProcess);

    // Validation utilities ([64, 65536] power-of-two bytes)
    static bool     isPowerOfTwo(uint32_t v) noexcept;
    static bool     isValidProcessMemorySize(uint32_t bytes) noexcept;
    static uint32_t clampToValidMemorySize(uint32_t bytes) noexcept;

private:
    OSKernelController();
    ~OSKernelController();

    void shutdownSystem_nolock();

    mutable std::mutex              ctrlMtx_;
    std::string                     configPath_  = "config.txt";
    Config                          activeCfg_{};
    bool                            initialized_ = false;
    std::shared_ptr<ProcessManager> pm_;
    std::shared_ptr<Scheduler>      scheduler_;
};
