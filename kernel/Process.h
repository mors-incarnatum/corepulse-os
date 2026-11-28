#pragma once

#include "ICommand.h"
#include "PCB.h"
#include "SymbolTable.h"
#include "../controller/KernelSnapshots.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class Process : public std::enable_shared_from_this<Process> {
public:
    Process(int pid, const std::string& name);

    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    // Identity & Timestamps (returned by value for thread safety)
    int         pid()          const noexcept;
    std::string name()         const;
    std::string creationTime() const;
    std::string finishedTime() const;
    void        setFinishedTime();

    // State Management
    ProcessState state() const;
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

    // Memory Access Violation Tracking (thread-safe value returns)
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

    // Symbol Table & Output Log
    SymbolTable&             getSymbolTable() noexcept { return symbolTable_; }
    const SymbolTable&       getSymbolTable() const noexcept { return symbolTable_; }
    void                     appendOutput(const std::string& text);
    std::vector<std::string> outputLog() const;

    // Atomic Snapshot for UI / Reports
    ProcessSnapshot captureSnapshot(uint32_t residentBytes = 0,
                                    uint32_t residentPages = 0,
                                    uint32_t totalPages = 0) const;

private:
    PCB                                    pcb_;
    std::vector<std::shared_ptr<ICommand>> instructions_;
    mutable std::mutex                     mtx_;
    SymbolTable                            symbolTable_;
};
