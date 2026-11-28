#include "OSKernelController.h"
#include "../kernel/GlobalClock.h"
#include "../kernel/ProcessManager.h"
#include "../kernel/Scheduler.h"
#include "../kernel/CommandGenerator.h"
#include "../kernel/TimeUtils.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>

namespace {

std::string trimSpaces(const std::string& str) {
    size_t first = 0;
    while (first < str.size() && std::isspace(static_cast<unsigned char>(str[first]))) {
        ++first;
    }
    size_t last = str.size();
    while (last > first && std::isspace(static_cast<unsigned char>(str[last - 1]))) {
        --last;
    }
    return str.substr(first, last - first);
}

bool parseStrictUint32(const std::string& token, uint32_t& out) {
    if (token.empty()) return false;
    for (char c : token) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    try {
        size_t pos = 0;
        unsigned long long val = std::stoull(token, &pos, 10);
        if (pos != token.size() || val > std::numeric_limits<uint32_t>::max()) {
            return false;
        }
        out = static_cast<uint32_t>(val);
        return true;
    } catch (...) {
        return false;
    }
}

ProcessDetailSnapshot buildProcessDetail(const std::shared_ptr<Process>& proc,
                                           const std::shared_ptr<MemoryManager>& memMgr) {
    if (!proc) {
        return ProcessDetailSnapshot{};
    }

    uint32_t residentBytes = 0;
    uint32_t residentPages = 0;
    uint32_t totalPages = 0;
    if (memMgr) {
        memMgr->getProcessPageCounts(proc->pid(), residentBytes, residentPages, totalPages);
    }

    ProcessDetailSnapshot detail;
    detail.found = true;
    detail.summary = proc->captureSnapshot(residentBytes, residentPages, totalPages);
    detail.outputLogs = proc->outputLog();

    for (const auto& pair : proc->getSymbolTable().snapshot()) {
        VariableSnapshot v;
        v.name = pair.first;
        v.value = pair.second;
        detail.variables.push_back(std::move(v));
    }
    return detail;
}

} // namespace

OSKernelController& OSKernelController::getInstance() {
    static OSKernelController instance;
    return instance;
}

OSKernelController::OSKernelController() {
    configPath_ = "config.txt";
    activeCfg_ = ConfigHandler::getInstance().load(configPath_) ? ConfigHandler::getInstance().getConfig() : Config{};
    initialized_ = false;
}

OSKernelController::~OSKernelController() {
    shutdownSystem_nolock();
}

void OSKernelController::setConfigPath(const std::string& path) {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    if (!path.empty()) {
        configPath_ = path;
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
    ConfigHandler::getInstance().load(configPath_);
    return ConfigHandler::getInstance().getConfig();
}

bool OSKernelController::saveConfigToFile(const Config& cfg, const std::string& path) {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    std::string targetPath = path.empty() ? configPath_ : path;
    return ConfigHandler::getInstance().save(cfg, targetPath);
}

bool OSKernelController::initializeSystem() {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    if (initialized_) {
        return true;
    }

    if (!ConfigHandler::getInstance().load(configPath_)) {
        ConfigHandler::getInstance().save(ConfigHandler::getInstance().getConfig(), configPath_);
        ConfigHandler::getInstance().load(configPath_);
    }

    activeCfg_ = ConfigHandler::getInstance().getConfig();

    GlobalClock::getInstance().stop();
    GlobalClock::getInstance().resetTicks();

    pm_ = std::make_shared<ProcessManager>(activeCfg_);
    scheduler_ = Scheduler::create(activeCfg_, pm_);
    pm_->setScheduler(scheduler_);
    scheduler_->start();

    GlobalClock::getInstance().start(2);
    initialized_ = true;
    return true;
}

bool OSKernelController::reinitializeSystem(const Config& newCfg) {
    std::shared_ptr<ProcessManager> oldPm;
    std::shared_ptr<Scheduler> oldScheduler;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        oldPm = std::move(pm_);
        oldScheduler = std::move(scheduler_);
        initialized_ = false;
    }

    if (oldPm) {
        oldPm->stopGenerator();
    }
    if (oldScheduler) {
        oldScheduler->stop();
    }
    GlobalClock::getInstance().stop();

    std::lock_guard<std::mutex> lock(ctrlMtx_);
    ConfigHandler::getInstance().setConfig(newCfg);
    activeCfg_ = ConfigHandler::getInstance().getConfig();

    GlobalClock::getInstance().resetTicks();

    pm_ = std::make_shared<ProcessManager>(activeCfg_);
    scheduler_ = Scheduler::create(activeCfg_, pm_);
    pm_->setScheduler(scheduler_);
    scheduler_->start();

    GlobalClock::getInstance().start(2);
    initialized_ = true;
    return true;
}

void OSKernelController::shutdownSystem() {
    std::shared_ptr<ProcessManager> oldPm;
    std::shared_ptr<Scheduler> oldScheduler;

    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_) {
            return;
        }
        oldPm = std::move(pm_);
        oldScheduler = std::move(scheduler_);
        initialized_ = false;
    }

    if (oldPm) {
        oldPm->stopGenerator();
    }
    if (oldScheduler) {
        oldScheduler->stop();
    }
    GlobalClock::getInstance().stop();
}

void OSKernelController::shutdownSystem_nolock() {
    std::shared_ptr<ProcessManager> oldPm = std::move(pm_);
    std::shared_ptr<Scheduler> oldScheduler = std::move(scheduler_);
    initialized_ = false;

    if (oldPm) {
        oldPm->stopGenerator();
    }
    if (oldScheduler) {
        oldScheduler->stop();
    }
    GlobalClock::getInstance().stop();
}

bool OSKernelController::isInitialized() const {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    return initialized_;
}

bool OSKernelController::startBatchGenerator() {
    std::shared_ptr<ProcessManager> pm;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !pm_) {
            return false;
        }
        pm = pm_;
    }
    return pm->startGenerator();
}

bool OSKernelController::stopBatchGenerator() {
    std::shared_ptr<ProcessManager> pm;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !pm_) {
            return false;
        }
        pm = pm_;
    }
    return pm->stopGenerator();
}

bool OSKernelController::isBatchGeneratorRunning() const {
    std::shared_ptr<ProcessManager> pm;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !pm_) {
            return false;
        }
        pm = pm_;
    }
    return pm->isGeneratorRunning();
}

bool OSKernelController::isPowerOfTwo(uint32_t v) noexcept {
    return v > 0 && (v & (v - 1)) == 0;
}

bool OSKernelController::isValidProcessMemorySize(uint32_t bytes) noexcept {
    return isPowerOfTwo(bytes) && bytes >= 64 && bytes <= 65536;
}

uint32_t OSKernelController::clampToValidMemorySize(uint32_t bytes) noexcept {
    return ConfigHandler::nearestPowerOfTwo(bytes, 64, 65536);
}

bool OSKernelController::createProcess(const std::string& name, uint32_t memSize, std::string& outMessage) {
    std::shared_ptr<ProcessManager> pm;
    std::shared_ptr<Scheduler> sched;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_) {
            outMessage = "System not initialized.";
            return false;
        }
        pm = pm_;
        sched = scheduler_;
    }

    if (name.empty()) {
        outMessage = "Process name cannot be empty.";
        return false;
    }

    if (pm->getProcess(name) != nullptr) {
        outMessage = "Process " + name + " already exists.";
        return false;
    }

    if (!isValidProcessMemorySize(memSize)) {
        outMessage = "Invalid memory allocation";
        return false;
    }

    auto proc = pm->createProcess(name, memSize);
    if (!proc) {
        outMessage = "Failed to create process " + name + ".";
        return false;
    }

    sched->enqueueProcess(proc);
    outMessage = "Process " + name + " created successfully.";
    return true;
}

bool OSKernelController::createProcessWithInstructions(const std::string& name, uint32_t memSize,
                                                       const std::vector<std::string>& instructions,
                                                       std::string& outMessage) {
    std::shared_ptr<ProcessManager> pm;
    std::shared_ptr<Scheduler> sched;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_) {
            outMessage = "System not initialized.";
            return false;
        }
        pm = pm_;
        sched = scheduler_;
    }

    if (name.empty()) {
        outMessage = "Process name cannot be empty.";
        return false;
    }

    if (pm->getProcess(name) != nullptr) {
        outMessage = "Process " + name + " already exists.";
        return false;
    }

    if (!isValidProcessMemorySize(memSize)) {
        outMessage = "Invalid memory allocation";
        return false;
    }

    if (instructions.empty() || instructions.size() > 50) {
        outMessage = "Invalid command: instruction count must be 1..50.";
        return false;
    }

    auto proc = pm->createProcessWithInstructions(name, memSize, instructions);
    if (!proc) {
        outMessage = "Failed to create process " + name + ".";
        return false;
    }

    sched->enqueueProcess(proc);
    outMessage = "Process " + name + " created successfully.";
    return true;
}

bool OSKernelController::createProcessFromRawString(const std::string& name, uint32_t memSize,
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
    std::shared_ptr<ProcessManager> pm;
    std::shared_ptr<Scheduler> sched;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_) {
            outMessage = "System not initialized.";
            return false;
        }
        pm = pm_;
        sched = scheduler_;
    }

    auto proc = pm->getProcessByPid(pid);
    if (!proc) {
        outMessage = "Process with PID " + std::to_string(pid) + " not found.";
        return false;
    }

    proc->forceTerminate("Terminated via Task Manager");
    auto memMgr = sched->getMemoryManager();
    if (memMgr) {
        memMgr->deallocateMemory(*proc);
    }
    sched->notifyResourcesAvailable();
    outMessage = "Process PID " + std::to_string(pid) + " terminated.";
    return true;
}

std::string OSKernelController::generateScreenLsReport() const {
    std::shared_ptr<Scheduler> sched;
    std::shared_ptr<ProcessManager> pm;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !scheduler_ || !pm_) {
            return "System not initialized.\n";
        }
        sched = scheduler_;
        pm = pm_;
    }

    int totalCores = sched->totalCores();
    int activeCores = sched->activeCores();
    double cpuUtil = (totalCores > 0) ? (static_cast<double>(activeCores) / totalCores * 100.0) : 0.0;

    std::ostringstream oss;
    oss << "CPU utilization: " << static_cast<int>(cpuUtil) << "%\n";
    oss << "Cores used: " << activeCores << "\n";
    oss << "Cores available: " << std::max(0, totalCores - activeCores) << "\n\n";

    oss << "-----------------------------------------\n";
    oss << "Running processes:\n";

    auto processes = pm->allProcesses();
    for (const auto& p : processes) {
        if (p->state() != ProcessState::TERMINATED) {
            oss << std::left << std::setw(12) << p->name()
                << std::setw(28) << p->creationTime()
                << "Core: " << std::setw(5) << p->coreId()
                << p->currentLine() << " / " << p->totalLines() << "\n";
        }
    }

    oss << "\nFinished processes:\n";
    for (const auto& p : processes) {
        if (p->state() == ProcessState::TERMINATED) {
            oss << std::left << std::setw(12) << p->name()
                << std::setw(28) << p->finishedTime()
                << std::setw(11) << "Finished"
                << p->totalLines() << " / " << p->totalLines() << "\n";
        }
    }
    oss << "-----------------------------------------\n";
    return oss.str();
}

std::string OSKernelController::generateProcessSmiReport() const {
    std::shared_ptr<Scheduler> sched;
    std::shared_ptr<ProcessManager> pm;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !scheduler_ || !pm_) {
            return "System not initialized.\n";
        }
        sched = scheduler_;
        pm = pm_;
    }

    int totalCores = sched->totalCores();
    int active = sched->activeCores();
    double cpuUtil = (totalCores > 0) ? (static_cast<double>(active) / totalCores * 100.0) : 0.0;

    auto memMgr = sched->getMemoryManager();
    uint32_t usedMem = memMgr ? memMgr->getUsedMemory() : 0;
    uint32_t totalMem = memMgr ? memMgr->getTotalMemory() : 0;
    double memUtil = memMgr ? memMgr->getMemoryUtilization() : 0.0;

    std::ostringstream oss;
    oss << "--------------------------------------\n";
    oss << "| PROCESS-SMI V01.00 Driver Version: 01.00 |\n";
    oss << "--------------------------------------\n";
    oss << "CPU utilization: " << static_cast<int>(cpuUtil) << "%\n";
    oss << "Memory Usage: " << usedMem << " Bytes / " << totalMem << " Bytes\n";
    oss << "Memory Utilization: " << std::fixed << std::setprecision(0) << memUtil << "%\n\n";

    oss << "--------------------------------------\n";
    oss << "Running processes and memory usage:\n";
    oss << "--------------------------------------\n";

    auto processes = pm->allProcesses();
    for (const auto& p : processes) {
        if (p->state() != ProcessState::TERMINATED) {
            oss << std::left << std::setw(20) << p->name()
                << p->memorySize() << " Bytes\n";
        }
    }
    oss << "--------------------------------------\n";
    return oss.str();
}

std::string OSKernelController::generateVmstatReport() const {
    std::shared_ptr<Scheduler> sched;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !scheduler_) {
            return "System not initialized.\n";
        }
        sched = scheduler_;
    }

    auto memMgr = sched->getMemoryManager();
    if (!memMgr) {
        return "Memory manager unavailable.\n";
    }

    uint32_t totalMem = memMgr->getTotalMemory();
    uint32_t usedMem = memMgr->getUsedMemory();
    uint32_t freeMem = memMgr->getFreeMemory();
    uint32_t activeMem = memMgr->getActiveMemory();
    uint32_t inactiveMem = memMgr->getInactiveMemory();

    uint32_t idleTicks = static_cast<uint32_t>(memMgr->getIdleCpuTicks());
    uint32_t activeTicks = static_cast<uint32_t>(memMgr->getActiveCpuTicks());

    uint32_t pagedIn = memMgr->getNumPagedIn();
    uint32_t pagedOut = memMgr->getNumPagedOut();

    std::ostringstream oss;
    oss << std::setw(14) << totalMem << " K total memory\n";
    oss << std::setw(14) << usedMem << " K used memory\n";
    oss << std::setw(14) << activeMem << " K active memory\n";
    oss << std::setw(14) << inactiveMem << " K inactive memory\n";
    oss << std::setw(14) << freeMem << " K free memory\n";
    oss << std::setw(14) << 0 << " K buffer memory\n";
    oss << std::setw(14) << 0 << " K swap cache\n";
    oss << std::setw(14) << 0 << " K total swap\n";
    oss << std::setw(14) << 0 << " K used swap\n";
    oss << std::setw(14) << 0 << " K free swap\n";
    oss << std::setw(14) << 0 << " non-nice user cpu ticks\n";
    oss << std::setw(14) << 0 << " nice user cpu ticks\n";
    oss << std::setw(14) << activeTicks << " system cpu ticks\n";
    oss << std::setw(14) << idleTicks << " idle cpu ticks\n";
    oss << std::setw(14) << 0 << " IO-wait cpu ticks\n";
    oss << std::setw(14) << 0 << " IRQ cpu ticks\n";
    oss << std::setw(14) << 0 << " softirq cpu ticks\n";
    oss << std::setw(14) << 0 << " stolen cpu ticks\n";
    oss << std::setw(14) << pagedIn << " pages paged in\n";
    oss << std::setw(14) << pagedOut << " pages paged out\n";
    oss << std::setw(14) << 0 << " pages swapped in\n";
    oss << std::setw(14) << 0 << " pages swapped out\n";
    oss << std::setw(14) << 0 << " interrupts\n";
    oss << std::setw(14) << 0 << " CPU context switches\n";
    oss << std::setw(14) << 0 << " boot time\n";
    oss << std::setw(14) << 0 << " forks\n";
    return oss.str();
}

bool OSKernelController::exportUtilizationReport(const std::string& outputPath, std::string& outAbsPath) {
    std::string target = outputPath.empty() ? "csopesy-log.txt" : outputPath;
    std::string report = generateScreenLsReport();
    std::ofstream file(target);
    if (!file.is_open()) {
        return false;
    }
    file << report;
    file.close();
    outAbsPath = std::filesystem::absolute(target).string();
    return true;
}

std::vector<std::string> OSKernelController::readRecentFileLines(const std::string& filePath, size_t maxLines) const {
    std::vector<std::string> lines;
    if (maxLines == 0) {
        return lines;
    }
    std::ifstream file(filePath);
    if (!file.is_open()) {
        return lines;
    }
    std::deque<std::string> window;
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        window.push_back(std::move(line));
        if (window.size() > maxLines) {
            window.pop_front();
        }
    }
    lines.assign(std::make_move_iterator(window.begin()), std::make_move_iterator(window.end()));
    return lines;
}

Config OSKernelController::getActiveConfig() const {
    std::lock_guard<std::mutex> lock(ctrlMtx_);
    return activeCfg_;
}

CpuStatsSnapshot OSKernelController::getCpuStats() const {
    std::shared_ptr<Scheduler> sched;
    std::shared_ptr<ProcessManager> pm;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !scheduler_ || !pm_) {
            return CpuStatsSnapshot{};
        }
        sched = scheduler_;
        pm = pm_;
    }

    int total = sched->totalCores();
    int active = sched->activeCores();
    auto memMgr = sched->getMemoryManager();
    uint64_t idle = memMgr ? memMgr->getIdleCpuTicks() : 0;
    uint64_t actTicks = memMgr ? memMgr->getActiveCpuTicks() : 0;
    uint64_t totTicks = idle + actTicks;
    float util = (total > 0) ? (static_cast<float>(active) / static_cast<float>(total) * 100.0f) : 0.0f;

    CpuStatsSnapshot st;
    st.totalCores = total;
    st.activeCores = active;
    st.availableCores = std::max(0, total - active);
    st.utilizationPercent = util;
    st.totalCpuTicks = totTicks;
    st.activeCpuTicks = actTicks;
    st.idleCpuTicks = idle;
    st.initialized = true;
    st.generatorRunning = pm->isGeneratorRunning();
    return st;
}

MemoryStatsSnapshot OSKernelController::getMemoryStats() const {
    std::shared_ptr<Scheduler> sched;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !scheduler_) {
            return MemoryStatsSnapshot{};
        }
        sched = scheduler_;
    }

    auto memMgr = sched->getMemoryManager();
    if (!memMgr) {
        return MemoryStatsSnapshot{};
    }
    return memMgr->captureStatsSnapshot();
}

std::vector<FrameSnapshot> OSKernelController::getFrameSnapshots() const {
    std::shared_ptr<Scheduler> sched;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !scheduler_) {
            return {};
        }
        sched = scheduler_;
    }

    auto memMgr = sched->getMemoryManager();
    if (!memMgr) {
        return {};
    }
    return memMgr->captureFrameSnapshots();
}

std::vector<ProcessSnapshot> OSKernelController::getProcessSnapshots() const {
    std::shared_ptr<Scheduler> sched;
    std::shared_ptr<ProcessManager> pm;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !scheduler_ || !pm_) {
            return {};
        }
        sched = scheduler_;
        pm = pm_;
    }

    auto memMgr = sched->getMemoryManager();
    auto allProcs = pm->allProcesses();
    std::vector<ProcessSnapshot> snapshots;
    snapshots.reserve(allProcs.size());

    for (const auto& p : allProcs) {
        uint32_t residentBytes = 0;
        uint32_t residentPages = 0;
        uint32_t totalPages = 0;
        if (memMgr) {
            memMgr->getProcessPageCounts(p->pid(), residentBytes, residentPages, totalPages);
        }
        snapshots.push_back(p->captureSnapshot(residentBytes, residentPages, totalPages));
    }
    return snapshots;
}

ProcessDetailSnapshot OSKernelController::getProcessDetailByName(const std::string& name) const {
    std::shared_ptr<Scheduler> sched;
    std::shared_ptr<ProcessManager> pm;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !scheduler_ || !pm_) {
            return ProcessDetailSnapshot{};
        }
        sched = scheduler_;
        pm = pm_;
    }

    return buildProcessDetail(pm->getProcess(name), sched->getMemoryManager());
}

ProcessDetailSnapshot OSKernelController::getProcessDetailByPid(int pid) const {
    std::shared_ptr<Scheduler> sched;
    std::shared_ptr<ProcessManager> pm;
    {
        std::lock_guard<std::mutex> lock(ctrlMtx_);
        if (!initialized_ || !scheduler_ || !pm_) {
            return ProcessDetailSnapshot{};
        }
        sched = scheduler_;
        pm = pm_;
    }

    return buildProcessDetail(pm->getProcessByPid(pid), sched->getMemoryManager());
}

CommandExecutionResult OSKernelController::executeCliCommand(const std::string& rawCommandLine,
                                             std::string& ioAttachedProcess) {
    CommandExecutionResult res;
    std::istringstream iss(rawCommandLine);
    std::string cmd;
    iss >> cmd;

    if (cmd.empty()) {
        return res;
    }

    // Attached process mode
    if (!ioAttachedProcess.empty()) {
        std::shared_ptr<ProcessManager> pm;
        {
            std::lock_guard<std::mutex> lock(ctrlMtx_);
            if (initialized_ && pm_) {
                pm = pm_;
            }
        }

        std::shared_ptr<Process> proc = pm ? pm->getProcess(ioAttachedProcess) : nullptr;

        if (cmd == "exit") {
            ioAttachedProcess.clear();
            res.attachedProcessName = "";
            res.outputLines.push_back("Detached from process.");
            return res;
        }
        else if (cmd == "clear") {
            res.clearTerminal = true;
            return res;
        }
        else if (cmd == "help") {
            res.outputLines.push_back("Available commands in process console: process-smi, clear, help, exit");
            return res;
        }
        else if (cmd == "process-smi") {
            if (!proc) {
                res.outputLines.push_back("Attached process no longer exists.");
                ioAttachedProcess.clear();
                return res;
            }
            if (proc->hasMemoryError()) {
                std::ostringstream oss;
                oss << "Process " << proc->name()
                    << " shut down due to memory access violation error that occurred at "
                    << proc->memoryErrorTime() << ". "
                    << proc->memoryErrorAddress() << " invalid.";
                res.outputLines.push_back(oss.str());
                return res;
            }

            res.outputLines.push_back("Process name: " + proc->name());
            res.outputLines.push_back("ID: " + std::to_string(proc->pid()));
            res.outputLines.push_back("");
            res.outputLines.push_back("Logs:");
            for (const auto& log : proc->outputLog()) {
                res.outputLines.push_back(log);
            }
            res.outputLines.push_back("");

            if (proc->state() == ProcessState::TERMINATED) {
                res.outputLines.push_back("Finished!");
            } else {
                res.outputLines.push_back("Current instruction line: " + std::to_string(proc->currentLine()));
                res.outputLines.push_back("Lines of code: " + std::to_string(proc->totalLines()));
            }
            return res;
        }
        else {
            res.outputLines.push_back("Unknown command in process console. Type 'help' or 'exit'.");
            return res;
        }
    }

    // Root mode
    if (cmd == "exit") {
        res.exitRequested = true;
        return res;
    }
    else if (cmd == "clear") {
        res.clearTerminal = true;
        return res;
    }
    else if (cmd == "help") {
        res.outputLines.push_back("Available Commands:");
        res.outputLines.push_back("  initialize");
        res.outputLines.push_back("  screen -s <name> [<memSize>]");
        res.outputLines.push_back("  screen -c <name> [<memSize>] \"<instructions>\"");
        res.outputLines.push_back("  screen -r <name>");
        res.outputLines.push_back("  screen -ls");
        res.outputLines.push_back("  scheduler-start | scheduler-test");
        res.outputLines.push_back("  scheduler-stop");
        res.outputLines.push_back("  process-smi");
        res.outputLines.push_back("  vmstat");
        res.outputLines.push_back("  report-util");
        res.outputLines.push_back("  clear");
        res.outputLines.push_back("  help");
        res.outputLines.push_back("  exit");
        return res;
    }
    else if (cmd == "initialize") {
        if (initializeSystem()) {
            res.outputLines.push_back("System initialized successfully.");
        } else {
            res.outputLines.push_back("Failed to initialize system.");
        }
        return res;
    }

    if (!isInitialized()) {
        res.outputLines.push_back("System not initialized. Please run 'initialize' first.");
        return res;
    }

    if (cmd == "scheduler-start" || cmd == "scheduler-test") {
        if (startBatchGenerator()) {
            res.outputLines.push_back("Scheduler background generation started.");
        } else {
            res.outputLines.push_back("Scheduler background generation is already running.");
        }
    }
    else if (cmd == "scheduler-stop") {
        if (stopBatchGenerator()) {
            res.outputLines.push_back("Scheduler background generation stopped.");
        } else {
            res.outputLines.push_back("Scheduler background generation is not running.");
        }
    }
    else if (cmd == "report-util") {
        std::string absPath;
        if (exportUtilizationReport("", absPath)) {
            res.outputLines.push_back("Report generated at " + absPath + "!");
        } else {
            res.outputLines.push_back("Failed to generate report.");
        }
    }
    else if (cmd == "process-smi") {
        std::string smi = generateProcessSmiReport();
        std::istringstream smiStream(smi);
        std::string line;
        while (std::getline(smiStream, line)) {
            res.outputLines.push_back(line);
        }
    }
    else if (cmd == "vmstat") {
        std::string vm = generateVmstatReport();
        std::istringstream vmStream(vm);
        std::string line;
        while (std::getline(vmStream, line)) {
            res.outputLines.push_back(line);
        }
    }
    else if (cmd == "screen") {
        std::string flag, name;
        iss >> flag;

        if (flag == "-ls") {
            std::string ls = generateScreenLsReport();
            std::istringstream lsStream(ls);
            std::string line;
            while (std::getline(lsStream, line)) {
                res.outputLines.push_back(line);
            }
        }
        else if (flag == "-s") {
            if (iss >> name) {
                uint32_t memSize = 0;
                std::string memTok;
                if (iss >> memTok) {
                    if (!parseStrictUint32(memTok, memSize) || !isValidProcessMemorySize(memSize)) {
                        res.outputLines.push_back("Invalid memory allocation");
                        return res;
                    }
                } else {
                    std::lock_guard<std::mutex> lock(ctrlMtx_);
                    memSize = activeCfg_.minMemPerProc;
                }

                std::shared_ptr<Process> proc;
                {
                    std::lock_guard<std::mutex> lock(ctrlMtx_);
                    proc = pm_ ? pm_->getProcess(name) : nullptr;
                }

                if (proc) {
                    res.outputLines.push_back("Process " + name + " already exists.");
                } else {
                    std::string msg;
                    if (createProcess(name, memSize, msg)) {
                        ioAttachedProcess = name;
                        res.attachedProcessName = name;
                        res.outputLines.push_back("Attached to process " + name);
                    } else {
                        res.outputLines.push_back(msg);
                    }
                }
            } else {
                res.outputLines.push_back("Usage: screen -s <name> [<memSize>]");
            }
        }
        else if (flag == "-c") {
            if (!(iss >> name)) {
                res.outputLines.push_back("Usage: screen -c <name> [<memSize>] \"<instructions>\"");
                return res;
            }

            std::string remaining;
            std::getline(iss, remaining);
            remaining = trimSpaces(remaining);

            uint32_t memSize = 0;
            if (!remaining.empty() && remaining.front() == '"') {
                std::lock_guard<std::mutex> lock(ctrlMtx_);
                memSize = activeCfg_.minMemPerProc;
            } else {
                std::istringstream remStream(remaining);
                std::string memTok;
                if (!(remStream >> memTok)) {
                    res.outputLines.push_back("Usage: screen -c <name> [<memSize>] \"<instructions>\"");
                    return res;
                }
                if (!parseStrictUint32(memTok, memSize) || !isValidProcessMemorySize(memSize)) {
                    res.outputLines.push_back("Invalid memory allocation");
                    return res;
                }
                std::getline(remStream, remaining);
                remaining = trimSpaces(remaining);
            }

            if (remaining.size() < 2 || remaining.front() != '"' || remaining.back() != '"') {
                res.outputLines.push_back("Usage: screen -c <name> [<memSize>] \"<instructions>\"");
                return res;
            }
            std::string instrString = remaining.substr(1, remaining.size() - 2);

            std::string msg;
            if (createProcessFromRawString(name, memSize, instrString, msg)) {
                ioAttachedProcess = name;
                res.attachedProcessName = name;
                res.outputLines.push_back("Attached to process " + name);
            } else {
                res.outputLines.push_back(msg);
            }
        }
        else if (flag == "-r") {
            if (iss >> name) {
                std::shared_ptr<Process> proc;
                {
                    std::lock_guard<std::mutex> lock(ctrlMtx_);
                    proc = pm_ ? pm_->getProcess(name) : nullptr;
                }
                if (!proc) {
                    res.outputLines.push_back("Process " + name + " not found.");
                } else if (proc->hasMemoryError()) {
                    std::ostringstream oss;
                    oss << "Process " << proc->name()
                        << " shut down due to memory access violation error that occurred at "
                        << proc->memoryErrorTime() << ". "
                        << proc->memoryErrorAddress() << " invalid.";
                    res.outputLines.push_back(oss.str());
                } else {
                    ioAttachedProcess = name;
                    res.attachedProcessName = name;
                    res.outputLines.push_back("Attached to process " + name);
                }
            } else {
                res.outputLines.push_back("Usage: screen -r <name>");
            }
        }
        else {
            res.outputLines.push_back("Usage: screen [-s <name> <memSize> | -c <name> <memSize> \"<instructions>\" | -r <name> | -ls]");
        }
    }
    else {
        res.outputLines.push_back("Unknown command: " + cmd);
    }

    return res;
}
