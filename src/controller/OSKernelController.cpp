#include "controller/OSKernelController.h"
#include "controller/ReportFormatter.h"
#include "common/PathResolver.h"
#include "kernel/CommandGenerator.h"
#include "kernel/ConfigLoader.h"
#include "kernel/KernelContext.h"
#include "kernel/MemoryManager.h"
#include "kernel/Process.h"
#include "kernel/ProcessManager.h"
#include "kernel/Scheduler.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace {

ProcessSnapshot toProcessSnapshot(const ProcessStateSnapshot& ps, const PageCountInfo& pageInfo) {
    ProcessSnapshot snap;
    snap.pid                 = ps.pid;
    snap.name                = ps.name;
    snap.state               = ps.state;
    snap.coreId              = ps.coreId;
    snap.currentLine         = ps.currentLine;
    snap.totalLines          = ps.totalLines;
    snap.memorySize          = ps.memorySize;
    snap.residentMemoryBytes = pageInfo.residentBytes;
    snap.residentPages       = pageInfo.residentPages;
    snap.totalPages          = pageInfo.totalPages;
    snap.wakeUpTick          = ps.wakeUpTick;
    snap.creationTime        = ps.creationTime;
    snap.finishedTime        = ps.finishedTime;
    snap.hasMemoryError      = ps.hasMemoryError;
    snap.memoryErrorTime     = ps.memoryErrorTime;
    snap.memoryErrorAddress  = ps.memoryErrorAddress;
    return snap;
}

MemoryStatsSnapshot toMemoryStatsSnapshot(const MemoryStats& ms) {
    MemoryStatsSnapshot snap;
    snap.totalMemoryBytes     = ms.totalMemoryBytes;
    snap.usedMemoryBytes      = ms.usedMemoryBytes;
    snap.freeMemoryBytes      = ms.freeMemoryBytes;
    snap.activeMemoryBytes    = ms.activeMemoryBytes;
    snap.inactiveMemoryBytes  = ms.inactiveMemoryBytes;
    snap.memPerFrame          = ms.memPerFrame;
    snap.totalFrames          = ms.totalFrames;
    snap.usedFrames           = ms.usedFrames;
    snap.utilizationPercent   = ms.utilizationPercent;
    snap.numProcessesInMemory = ms.numProcessesInMemory;
    snap.numPagedIn           = ms.numPagedIn;
    snap.numPagedOut          = ms.numPagedOut;
    return snap;
}

CpuStatsSnapshot buildCpuStats(const std::shared_ptr<KernelContext>& k, bool initialized) {
    CpuStatsSnapshot st{};
    if (!initialized || !k || !k->scheduler() || !k->processManager()) {
        return st;
    }
    const auto sched = k->scheduler();
    const auto pm = k->processManager();

    const int total = sched->totalCores();
    const int active = sched->activeCores();
    const uint64_t actTicks = sched->activeCpuTicks();
    const uint64_t idleTicks = sched->idleCpuTicks();

    st.totalCores         = total;
    st.activeCores        = active;
    st.availableCores     = std::max(0, total - active);
    st.utilizationPercent = (total > 0) ? (static_cast<float>(active) / static_cast<float>(total) * 100.0f) : 0.0f;
    st.activeCpuTicks     = actTicks;
    st.idleCpuTicks       = idleTicks;
    st.totalCpuTicks      = actTicks + idleTicks;
    st.initialized        = true;
    st.generatorRunning   = pm->isGeneratorRunning();
    return st;
}

ProcessDetailSnapshot buildProcessDetail(const std::shared_ptr<Process>& proc,
                                           const std::shared_ptr<MemoryManager>& memMgr) {
    if (!proc) {
        return ProcessDetailSnapshot{};
    }

    const PageCountInfo pageInfo = memMgr ? memMgr->getProcessPageCounts(proc->pid()) : PageCountInfo{};
    ProcessDetailSnapshot detail;
    detail.found      = true;
    detail.summary    = toProcessSnapshot(proc->captureStateSnapshot(), pageInfo);
    detail.outputLogs = proc->outputLog();

    for (const auto& pair : proc->getSymbolTable().snapshot()) {
        VariableSnapshot v;
        v.name  = pair.first;
        v.value = pair.second;
        detail.variables.push_back(std::move(v));
    }
    return detail;
}

} // namespace

OSKernelController::OSKernelController(std::string configPath, std::string backingStorePath)
    : configPath_(PathResolver::resolveRootFile(configPath)),
      backingStorePath_(PathResolver::resolveRootFile(backingStorePath)) {
    Config loaded{};
    ConfigLoader::load(configPath_, loaded);
    activeCfg_ = loaded;
}

OSKernelController::~OSKernelController() {
    shutdownSystem();
}

void OSKernelController::setConfigPath(const std::string& path) {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    if (!path.empty()) {
        configPath_ = PathResolver::resolveRootFile(path);
    }
}

std::string OSKernelController::getConfigPath() const {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    return configPath_;
}

Config OSKernelController::previewConfig() const {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    if (initialized_) {
        return activeCfg_;
    }
    Config cfg{};
    ConfigLoader::load(configPath_, cfg);
    return cfg;
}

bool OSKernelController::saveConfigToFile(const Config& cfg, const std::string& path) {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    const std::string targetPath = path.empty() ? configPath_ : PathResolver::resolveRootFile(path);
    const Config clean = ConfigTypes::sanitize(cfg);
    if (!ConfigLoader::save(clean, targetPath)) {
        return false;
    }
    if (!initialized_) {
        activeCfg_ = clean;
    }
    return true;
}

bool OSKernelController::initializeSystem() {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    if (initialized_) {
        return true;
    }

    Config cfg{};
    if (!ConfigLoader::load(configPath_, cfg)) {
        ConfigLoader::save(cfg, configPath_);
    }

    auto ctx = std::make_shared<KernelContext>();
    if (!ctx->start(cfg, backingStorePath_, 2)) {
        return false;
    }

    activeCfg_ = ctx->config();
    kernel_ = std::move(ctx);
    initialized_ = true;
    ++kernelEpoch_;
    return true;
}

bool OSKernelController::reinitializeSystem(const Config& newCfg) {
    std::shared_ptr<KernelContext> oldKernel;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        oldKernel = std::move(kernel_);
        initialized_ = false;
    }

    if (oldKernel) {
        oldKernel->stop();
        oldKernel.reset();
    }

    const Config cleanCfg = ConfigTypes::sanitize(newCfg);
    auto newKernel = std::make_shared<KernelContext>();
    if (!newKernel->start(cleanCfg, backingStorePath_, 2)) {
        return false;
    }

    std::lock_guard<std::mutex> lock(ctrlMtx_);
    activeCfg_ = newKernel->config();
    kernel_ = std::move(newKernel);
    initialized_ = true;
    ++kernelEpoch_;
    return true;
}

void OSKernelController::shutdownSystem() {
    std::shared_ptr<KernelContext> oldKernel;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ && !kernel_) {
            return;
        }
        oldKernel = std::move(kernel_);
        initialized_ = false;
        ++kernelEpoch_;
    }

    if (oldKernel) {
        oldKernel->stop();
    }
}

bool OSKernelController::isInitialized() const {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    return initialized_;
}

uint64_t OSKernelController::kernelEpoch() const {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    return kernelEpoch_;
}

bool OSKernelController::startBatchGenerator() {
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) return false;
        k = kernel_;
    }
    return k->processManager() ? k->processManager()->startGenerator() : false;
}

bool OSKernelController::stopBatchGenerator() {
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) return false;
        k = kernel_;
    }
    return k->processManager() ? k->processManager()->stopGenerator() : false;
}

bool OSKernelController::isBatchGeneratorRunning() const {
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) return false;
        k = kernel_;
    }
    return k->processManager() ? k->processManager()->isGeneratorRunning() : false;
}

bool OSKernelController::validateMemoryAllocation(uint32_t memSize,
                                                  uint32_t maxOverallMem,
                                                  std::string& outMessage) const {
    if (!ConfigTypes::isPowerOfTwo(memSize) ||
        memSize < ConfigTypes::kMinMemoryBytes ||
        memSize > ConfigTypes::kMaxMemoryBytes) {
        outMessage = "Invalid memory allocation";
        return false;
    }
    if (memSize > maxOverallMem) {
        outMessage = "Invalid memory allocation: exceeds max-overall-mem (" + std::to_string(maxOverallMem) + " B)";
        return false;
    }
    return true;
}

bool OSKernelController::createProcess(const std::string& name, uint32_t memSize, std::string& outMessage) {
    std::shared_ptr<KernelContext> k;
    Config cfg{};
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) {
            outMessage = "System not initialized.";
            return false;
        }
        k = kernel_;
        cfg = activeCfg_;
    }

    if (name.empty()) {
        outMessage = "Process name cannot be empty.";
        return false;
    }

    auto pm = k->processManager();
    auto sched = k->scheduler();
    if (!pm || !sched) {
        outMessage = "Kernel subsystems unavailable.";
        return false;
    }

    if (pm->getProcess(name) != nullptr) {
        outMessage = "Process " + name + " already exists.";
        return false;
    }

    if (!validateMemoryAllocation(memSize, cfg.maxOverallMem, outMessage)) {
        return false;
    }

    auto proc = pm->createProcess(name, memSize);
    if (!proc) {
        outMessage = "Failed to create process " + name + ".";
        return false;
    }

    sched->enqueueProcess(std::move(proc));
    outMessage = "Process " + name + " created successfully.";
    return true;
}

bool OSKernelController::createProcessWithInstructions(const std::string& name,
                                                       uint32_t memSize,
                                                       const std::vector<std::string>& instructions,
                                                       std::string& outMessage) {
    std::shared_ptr<KernelContext> k;
    Config cfg{};
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) {
            outMessage = "System not initialized.";
            return false;
        }
        k = kernel_;
        cfg = activeCfg_;
    }

    if (name.empty()) {
        outMessage = "Process name cannot be empty.";
        return false;
    }

    auto pm = k->processManager();
    auto sched = k->scheduler();
    if (!pm || !sched) {
        outMessage = "Kernel subsystems unavailable.";
        return false;
    }

    if (pm->getProcess(name) != nullptr) {
        outMessage = "Process " + name + " already exists.";
        return false;
    }

    if (!validateMemoryAllocation(memSize, cfg.maxOverallMem, outMessage)) {
        return false;
    }

    std::vector<std::string> expanded;
    for (const auto& block : instructions) {
        auto parts = CommandGenerator::splitSemicolonInstructions(block);
        expanded.insert(expanded.end(),
                        std::make_move_iterator(parts.begin()),
                        std::make_move_iterator(parts.end()));
    }

    if (expanded.empty() || expanded.size() > 50) {
        outMessage = "Invalid command: instruction count must be 1..50.";
        return false;
    }

    std::string parseError;
    auto proc = pm->createProcessWithInstructions(name, memSize, expanded, parseError);
    if (!proc) {
        outMessage = parseError.empty() ? ("Failed to create process " + name + ".") : parseError;
        return false;
    }

    sched->enqueueProcess(std::move(proc));
    outMessage = "Process " + name + " created successfully.";
    return true;
}

bool OSKernelController::createProcessFromRawString(const std::string& name,
                                                    uint32_t memSize,
                                                    const std::string& semicolonSeparatedInstructions,
                                                    std::string& outMessage) {
    std::vector<std::string> instructions = CommandGenerator::splitSemicolonInstructions(semicolonSeparatedInstructions);
    if (instructions.empty() || instructions.size() > 50) {
        outMessage = "Invalid command: instruction count must be 1..50.";
        return false;
    }
    return createProcessWithInstructions(name, memSize, instructions, outMessage);
}

bool OSKernelController::terminateProcess(int pid, std::string& outMessage) {
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) {
            outMessage = "System not initialized.";
            return false;
        }
        k = kernel_;
    }

    auto pm = k->processManager();
    auto sched = k->scheduler();
    if (!pm || !sched) {
        outMessage = "Kernel subsystems unavailable.";
        return false;
    }

    auto proc = pm->getProcessByPid(pid);
    if (!proc) {
        outMessage = "Process with PID " + std::to_string(pid) + " not found.";
        return false;
    }

    sched->terminateProcess(proc);
    outMessage = "Process PID " + std::to_string(pid) + " terminated.";
    return true;
}

std::string OSKernelController::generateScreenLsReport() const {
    return ReportFormatter::formatScreenLs(getCpuStats(), getProcessSnapshots());
}

std::string OSKernelController::generateProcessSmiReport() const {
    return ReportFormatter::formatProcessSmi(getCpuStats(), getMemoryStats(), getProcessSnapshots());
}

std::string OSKernelController::generateVmstatReport() const {
    return ReportFormatter::formatVmstat(getCpuStats(), getMemoryStats());
}

bool OSKernelController::exportUtilizationReport(const std::string& outputPath, std::string& outAbsPath) {
    const std::string target = PathResolver::resolveRootFile(outputPath.empty() ? "csopesy-log.txt" : outputPath);
    const std::string report = generateScreenLsReport();
    std::ofstream file(target);
    if (!file.is_open()) {
        return false;
    }
    file << report;
    file.close();
    std::error_code ec;
    const std::filesystem::path abs = std::filesystem::absolute(target, ec);
    outAbsPath = ec ? target : abs.string();
    return true;
}

std::vector<std::string> OSKernelController::readRecentFileLines(const std::string& filePath, size_t maxLines) const {
    return ReportFormatter::readRecentFileLines(PathResolver::resolveRootFile(filePath), maxLines);
}

Config OSKernelController::getActiveConfig() const {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    return activeCfg_;
}

CpuStatsSnapshot OSKernelController::getCpuStats() const {
    std::shared_ptr<KernelContext> k;
    bool init = false;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        init = initialized_;
        k = kernel_;
    }
    return buildCpuStats(k, init);
}

MemoryStatsSnapshot OSKernelController::getMemoryStats() const {
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) {
            return MemoryStatsSnapshot{};
        }
        k = kernel_;
    }
    auto memMgr = k->memoryManager();
    return memMgr ? toMemoryStatsSnapshot(memMgr->captureStats()) : MemoryStatsSnapshot{};
}

std::vector<FrameSnapshot> OSKernelController::getFrameSnapshots() const {
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) {
            return {};
        }
        k = kernel_;
    }
    auto memMgr = k->memoryManager();
    if (!memMgr) {
        return {};
    }
    const auto frames = memMgr->captureFrames();
    std::vector<FrameSnapshot> result;
    result.reserve(frames.size());
    for (size_t i = 0; i < frames.size(); ++i) {
        FrameSnapshot fs{};
        fs.frameNumber = static_cast<int>(i);
        fs.allocated   = frames[i].allocated;
        fs.ownerPid    = frames[i].ownerPid;
        fs.ownerName   = frames[i].ownerName;
        fs.pageNumber  = frames[i].pageNumber;
        result.push_back(std::move(fs));
    }
    return result;
}

std::vector<ProcessSnapshot> OSKernelController::getProcessSnapshots() const {
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) {
            return {};
        }
        k = kernel_;
    }
    auto pm = k->processManager();
    auto memMgr = k->memoryManager();
    if (!pm) {
        return {};
    }

    const auto pageCounts = memMgr ? memMgr->getAllProcessPageCounts()
                                   : std::unordered_map<int, PageCountInfo>{};
    const auto allProcs = pm->allProcesses();
    std::vector<ProcessSnapshot> snapshots;
    snapshots.reserve(allProcs.size());
    for (const auto& p : allProcs) {
        auto it = pageCounts.find(p->pid());
        const PageCountInfo info = (it != pageCounts.end()) ? it->second : PageCountInfo{};
        snapshots.push_back(toProcessSnapshot(p->captureStateSnapshot(), info));
    }
    return snapshots;
}

SystemFrameSnapshot OSKernelController::captureSystemSnapshot() const {
    SystemFrameSnapshot snap{};
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        snap.kernelEpoch  = kernelEpoch_;
        snap.initialized  = initialized_;
        snap.activeConfig = activeCfg_;
        k = kernel_;
    }

    if (!snap.initialized || !k) {
        return snap;
    }

    snap.cpu = buildCpuStats(k, true);

    if (const auto memMgr = k->memoryManager()) {
        snap.memory = toMemoryStatsSnapshot(memMgr->captureStats());
        const auto frames = memMgr->captureFrames();
        snap.frames.reserve(frames.size());
        for (size_t i = 0; i < frames.size(); ++i) {
            FrameSnapshot fs{};
            fs.frameNumber = static_cast<int>(i);
            fs.allocated   = frames[i].allocated;
            fs.ownerPid    = frames[i].ownerPid;
            fs.ownerName   = frames[i].ownerName;
            fs.pageNumber  = frames[i].pageNumber;
            snap.frames.push_back(std::move(fs));
        }
    }

    if (const auto pm = k->processManager()) {
        const auto memMgr = k->memoryManager();
        const auto pageCounts = memMgr ? memMgr->getAllProcessPageCounts()
                                       : std::unordered_map<int, PageCountInfo>{};
        const auto allProcs = pm->allProcesses();
        snap.processes.reserve(allProcs.size());
        for (const auto& p : allProcs) {
            auto it = pageCounts.find(p->pid());
            const PageCountInfo info = (it != pageCounts.end()) ? it->second : PageCountInfo{};
            snap.processes.push_back(toProcessSnapshot(p->captureStateSnapshot(), info));
        }
    }

    return snap;
}

ProcessDetailSnapshot OSKernelController::getProcessDetailByName(const std::string& name) const {
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) {
            return ProcessDetailSnapshot{};
        }
        k = kernel_;
    }
    auto pm = k->processManager();
    if (!pm) return ProcessDetailSnapshot{};
    return buildProcessDetail(pm->getProcess(name), k->memoryManager());
}

ProcessDetailSnapshot OSKernelController::getProcessDetailByPid(int pid) const {
    std::shared_ptr<KernelContext> k;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !kernel_) {
            return ProcessDetailSnapshot{};
        }
        k = kernel_;
    }
    auto pm = k->processManager();
    if (!pm) return ProcessDetailSnapshot{};
    return buildProcessDetail(pm->getProcessByPid(pid), k->memoryManager());
}

CommandExecutionResult OSKernelController::executeCliCommand(const std::string& rawCommandLine,
                                                               CliSessionState& ioSession) {
    return cliParser_.execute(rawCommandLine, ioSession, *this);
}
