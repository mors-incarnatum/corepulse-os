#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Canonical process lifecycle states shared across Kernel, Controller, and GUI
enum class ProcessState {
    NEW,
    READY,
    RUNNING,
    WAITING,
    TERMINATED,
    MEMORY_ERROR
};

inline const char* processStateToString(ProcessState state) noexcept {
    switch (state) {
        case ProcessState::NEW:          return "New";
        case ProcessState::READY:        return "Ready";
        case ProcessState::RUNNING:      return "Running";
        case ProcessState::WAITING:      return "Waiting";
        case ProcessState::TERMINATED:   return "Terminated";
        case ProcessState::MEMORY_ERROR: return "Memory Error";
        default:                         return "Unknown";
    }
}

class PCB {
public:
    PCB(int pid, const std::string& name);

    // Identity & Accounting
    int                pid()          const noexcept { return pid_; }
    const std::string& name()         const noexcept { return name_; }
    const std::string& creationTime() const noexcept { return creationTime_; }
    const std::string& finishedTime() const noexcept { return finishedTime_; }
    void               setFinishedTime();

    // Process State
    ProcessState       state()        const noexcept { return state_; }
    void               setState(ProcessState s) noexcept { state_ = s; }

    // Program Counter
    int                currentLine()  const noexcept { return currentLine_; }
    void               setCurrentLine(int line) noexcept { currentLine_ = line; }
    void               advanceLine() noexcept { ++currentLine_; }

    // Scheduling Information
    int                coreId()       const noexcept { return coreId_; }
    void               setCoreId(int id) noexcept { coreId_ = id; }
    uint64_t           wakeUpTick()   const noexcept { return wakeUpTick_; }
    void               setWakeUpTick(uint64_t tick) noexcept { wakeUpTick_ = tick; }

    // Memory Management
    uint32_t           memorySize()       const noexcept { return memorySize_; }
    void               setMemorySize(uint32_t sz) noexcept { memorySize_ = sz; }
    bool               isInMemory()       const noexcept { return inMemory_; }
    void               setInMemory(bool v) noexcept { inMemory_ = v; }

    // Memory Error Tracking
    bool               hasMemoryError()          const noexcept { return memoryError_; }
    void               setMemoryError(bool v) noexcept { memoryError_ = v; }
    const std::string& memoryErrorTime()         const noexcept { return memoryErrorTime_; }
    void               setMemoryErrorTime(const std::string& t) { memoryErrorTime_ = t; }
    const std::string& memoryErrorAddress()      const noexcept { return memoryErrorAddress_; }
    void               setMemoryErrorAddress(const std::string& a) { memoryErrorAddress_ = a; }

    // I/O Log
    void                            appendOutput(const std::string& text);
    const std::vector<std::string>& outputLog() const noexcept { return outputLog_; }

private:
    int                      pid_;
    std::string              name_;
    std::string              creationTime_;
    std::string              finishedTime_;
    ProcessState             state_       = ProcessState::NEW;
    int                      currentLine_ = 0;
    int                      coreId_      = -1;
    uint64_t                 wakeUpTick_  = 0;

    uint32_t                 memorySize_  = 0;
    bool                     inMemory_    = false;
    bool                     memoryError_ = false;
    std::string              memoryErrorTime_;
    std::string              memoryErrorAddress_;

    std::vector<std::string> outputLog_;
};
