#pragma once

#include "common/ConfigTypes.h"
#include "controller/CliCommandParser.h"
#include "controller/KernelSnapshots.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class KernelContext;

class OSKernelController {
public:
    explicit OSKernelController(std::string configPath = "config.txt",
                                std::string backingStorePath = "csopesy-backing-store.txt");
    ~OSKernelController();

    OSKernelController(const OSKernelController&) = delete;
    OSKernelController& operator=(const OSKernelController&) = delete;
    OSKernelController(OSKernelController&&) = delete;
    OSKernelController& operator=(OSKernelController&&) = delete;

    // Configuration & Lifecycle
    void        setConfigPath(const std::string& path);
    std::string getConfigPath() const;
    Config      previewConfig() const;
    bool        saveConfigToFile(const Config& cfg, const std::string& path = "");

    bool     initializeSystem();
    bool     reinitializeSystem(const Config& newCfg);
    void     shutdownSystem();
    bool     isInitialized() const;
    uint64_t kernelEpoch() const;

    // Background Batch Process Generator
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
    SystemFrameSnapshot          captureSystemSnapshot() const;
    ProcessDetailSnapshot        getProcessDetailByName(const std::string& name) const;
    ProcessDetailSnapshot        getProcessDetailByPid(int pid) const;

    // Headless CLI Command Interpreter
    CommandExecutionResult executeCliCommand(const std::string& rawCommandLine,
                                             CliSessionState& ioSession);

private:
    bool validateMemoryAllocation(uint32_t memSize, uint32_t maxOverallMem, std::string& outMessage) const;

    mutable std::mutex             ctrlMtx_;
    std::string                    configPath_;
    std::string                    backingStorePath_;
    Config                         activeCfg_{};
    bool                           initialized_ = false;
    uint64_t                       kernelEpoch_ = 0;
    std::shared_ptr<KernelContext> kernel_;
    CliCommandParser               cliParser_;
};
