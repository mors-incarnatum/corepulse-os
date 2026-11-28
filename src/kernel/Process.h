#pragma once

#include "kernel/ICommand.h"
#include "kernel/PCB.h"
#include "kernel/SymbolTable.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct ProcessStateSnapshot {
    int          pid                 = 0;
    std::string  name;
    ProcessState state               = ProcessState::NEW;
    int          coreId              = -1;
    int          currentLine         = 0;
    int          totalLines          = 0;
    uint32_t     memorySize          = 0;
    bool         inMemory            = false;
    uint64_t     wakeUpTick          = 0;
    std::string  creationTime;
    std::string  finishedTime;
    bool         hasMemoryError      = false;
    std::string  memoryErrorTime;
    std::string  memoryErrorAddress;
};

class Process : public std::enable_shared_from_this<Process> {
public:
    Process(int pid, const std::string& name);

    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    // Identity & Timestamps
    int         pid()          const noexcept;
    std::string name()         const;
    std::string creationTime() const;
    std::string finishedTime() const;
    void        setFinishedTime();

    // State Management
    ProcessState state() const;
    bool         isTerminatedOrFaulted() const;
    void         setState(ProcessState s);
    void         forceTerminate(const std::string& reason = "");

    // Instruction Pointer
    int  currentLine() const;
    int  totalLines()  const;
    bool isFinished()  const;
    void advanceLine();

    // Core & Sleep Scheduling
    int      coreId() const;
    void     setCoreId(int id);
    uint64_t wakeUpTick() const;
    void     setWakeUpTick(uint64_t tick);

    // Memory Attributes
    uint32_t memorySize() const;
    void     setMemorySize(uint32_t sz);
    bool     isInMemory() const;
    void     setInMemory(bool v);

    // Memory Access Violation Tracking
    bool        hasMemoryError() const;
    void        setMemoryError(bool v);
    std::string memoryErrorTime() const;
    void        setMemoryErrorTime(const std::string& t);
    std::string memoryErrorAddress() const;
    void        setMemoryErrorAddress(const std::string& a);
    void        recordMemoryViolation(const std::string& hexAddr, const std::string& timeHHMMSS);

    // Instructions
    void                      addInstruction(std::shared_ptr<ICommand> cmd);
    std::shared_ptr<ICommand> currentInstruction() const;
    void                      releaseInstructions();

    // Symbol Table & Output Log
    SymbolTable&             getSymbolTable() noexcept { return symbolTable_; }
    const SymbolTable&       getSymbolTable() const noexcept { return symbolTable_; }
    void                     appendOutput(const std::string& text);
    std::vector<std::string> outputLog() const;

    // Pure Kernel Snapshot
    ProcessStateSnapshot captureStateSnapshot() const;

private:
    PCB                                    pcb_;
    std::vector<std::shared_ptr<ICommand>> instructions_;
    mutable std::mutex                     mtx_;
    SymbolTable                            symbolTable_;
};
