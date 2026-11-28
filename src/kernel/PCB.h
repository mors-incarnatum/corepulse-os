#pragma once

#include "common/ConfigTypes.h"
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

class PCB {
public:
    static constexpr size_t MAX_OUTPUT_LINES = 1000;

    PCB(int pid, const std::string& name);

    // Identity & Accounting
    int                pid()          const noexcept { return pid_; }
    const std::string& name()         const noexcept { return name_; }
    const std::string& creationTime() const noexcept { return creationTime_; }
    const std::string& finishedTime() const noexcept { return finishedTime_; }
    void               setFinishedTime();

    // Process State (guards terminal states against stale revival)
    ProcessState       state()        const noexcept { return state_; }
    void               setState(ProcessState s) noexcept;

    // Program Counter & Instruction Count
    int                currentLine()  const noexcept { return currentLine_; }
    void               setCurrentLine(int line) noexcept { currentLine_ = line; }
    void               advanceLine() noexcept { ++currentLine_; }
    int                totalLines()   const noexcept { return totalLines_; }
    void               setTotalLines(int total) noexcept { totalLines_ = total; }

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

    // Bounded I/O Log
    void                   appendOutput(const std::string& text);
    std::vector<std::string> outputLogCopy() const;

private:
    int                      pid_;
    std::string              name_;
    std::string              creationTime_;
    std::string              finishedTime_;
    ProcessState             state_       = ProcessState::NEW;
    int                      currentLine_ = 0;
    int                      totalLines_  = 0;
    int                      coreId_      = -1;
    uint64_t                 wakeUpTick_  = 0;

    uint32_t                 memorySize_  = 0;
    bool                     inMemory_    = false;
    bool                     memoryError_ = false;
    std::string              memoryErrorTime_;
    std::string              memoryErrorAddress_;

    std::deque<std::string>  outputLog_;
};
