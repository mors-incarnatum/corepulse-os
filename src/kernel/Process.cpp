#include "kernel/Process.h"

Process::Process(int pid, const std::string& name) : pcb_(pid, name) {}

int Process::pid() const noexcept {
    return pcb_.pid();
}

std::string Process::name() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.name();
}

std::string Process::creationTime() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.creationTime();
}

std::string Process::finishedTime() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.finishedTime();
}

void Process::setFinishedTime() {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setFinishedTime();
}

ProcessState Process::state() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.state();
}

bool Process::isTerminatedOrFaulted() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return isTerminalProcessState(pcb_.state());
}

void Process::setState(ProcessState s) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setState(s);
}

void Process::forceTerminate(const std::string& reason) {
    std::lock_guard<std::mutex> lock(mtx_);
    if (pcb_.state() != ProcessState::MEMORY_ERROR) {
        pcb_.setState(ProcessState::TERMINATED);
    }
    pcb_.setCoreId(-1);
    if (pcb_.finishedTime().empty()) {
        pcb_.setFinishedTime();
    }
    if (!reason.empty()) {
        pcb_.appendOutput(reason);
    }
}

int Process::currentLine() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.currentLine();
}

int Process::totalLines() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.totalLines();
}

bool Process::isFinished() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.currentLine() >= pcb_.totalLines();
}

void Process::advanceLine() {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.advanceLine();
}

int Process::coreId() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.coreId();
}

void Process::setCoreId(int id) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setCoreId(id);
}

uint64_t Process::wakeUpTick() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.wakeUpTick();
}

void Process::setWakeUpTick(uint64_t tick) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setWakeUpTick(tick);
}

uint32_t Process::memorySize() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.memorySize();
}

void Process::setMemorySize(uint32_t sz) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setMemorySize(sz);
}

bool Process::isInMemory() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.isInMemory();
}

void Process::setInMemory(bool v) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setInMemory(v);
}

bool Process::hasMemoryError() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.hasMemoryError();
}

void Process::setMemoryError(bool v) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setMemoryError(v);
}

std::string Process::memoryErrorTime() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.memoryErrorTime();
}

void Process::setMemoryErrorTime(const std::string& t) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setMemoryErrorTime(t);
}

std::string Process::memoryErrorAddress() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.memoryErrorAddress();
}

void Process::setMemoryErrorAddress(const std::string& a) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setMemoryErrorAddress(a);
}

void Process::recordMemoryViolation(const std::string& hexAddr, const std::string& timeHHMMSS) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.setMemoryError(true);
    pcb_.setMemoryErrorAddress(hexAddr);
    pcb_.setMemoryErrorTime(timeHHMMSS);
    if (pcb_.finishedTime().empty()) {
        pcb_.setFinishedTime();
    }
    pcb_.setState(ProcessState::MEMORY_ERROR);
}

void Process::addInstruction(std::shared_ptr<ICommand> cmd) {
    std::lock_guard<std::mutex> lock(mtx_);
    if (cmd) {
        instructions_.push_back(std::move(cmd));
        pcb_.setTotalLines(static_cast<int>(instructions_.size()));
    }
}

std::shared_ptr<ICommand> Process::currentInstruction() const {
    std::lock_guard<std::mutex> lock(mtx_);
    const int idx = pcb_.currentLine();
    if (idx < 0 || idx >= static_cast<int>(instructions_.size())) {
        return nullptr;
    }
    return instructions_[idx];
}

void Process::releaseInstructions() {
    std::lock_guard<std::mutex> lock(mtx_);
    instructions_.clear();
    instructions_.shrink_to_fit();
}

void Process::appendOutput(const std::string& text) {
    std::lock_guard<std::mutex> lock(mtx_);
    pcb_.appendOutput(text);
}

std::vector<std::string> Process::outputLog() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return pcb_.outputLogCopy();
}

ProcessStateSnapshot Process::captureStateSnapshot() const {
    std::lock_guard<std::mutex> lock(mtx_);
    ProcessStateSnapshot snap;
    snap.pid                = pcb_.pid();
    snap.name               = pcb_.name();
    snap.state              = pcb_.state();
    snap.coreId             = pcb_.coreId();
    snap.currentLine        = pcb_.currentLine();
    snap.totalLines         = pcb_.totalLines();
    snap.memorySize         = pcb_.memorySize();
    snap.inMemory           = pcb_.isInMemory();
    snap.wakeUpTick         = pcb_.wakeUpTick();
    snap.creationTime       = pcb_.creationTime();
    snap.finishedTime       = pcb_.finishedTime();
    snap.hasMemoryError     = pcb_.hasMemoryError();
    snap.memoryErrorTime    = pcb_.memoryErrorTime();
    snap.memoryErrorAddress = pcb_.memoryErrorAddress();
    return snap;
}
