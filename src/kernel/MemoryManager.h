#pragma once

#include "kernel/BackingStoreLogger.h"

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

class Process;

struct Frame {
    bool        allocated  = false;
    int         ownerPid   = -1;
    std::string ownerName;
    int         pageNumber = -1;
};

struct PageTableEntry {
    int  frameNumber = -1;
    bool present     = false;
};

struct PageCountInfo {
    uint32_t residentBytes = 0;
    uint32_t residentPages = 0;
    uint32_t totalPages    = 0;
};

struct MemoryStats {
    uint32_t totalMemoryBytes     = 0;
    uint32_t usedMemoryBytes      = 0;
    uint32_t freeMemoryBytes      = 0;
    uint32_t activeMemoryBytes    = 0;
    uint32_t inactiveMemoryBytes  = 0;
    uint32_t memPerFrame          = 0;
    uint32_t totalFrames          = 0;
    uint32_t usedFrames           = 0;
    float    utilizationPercent   = 0.0f;
    uint32_t numProcessesInMemory = 0;
    uint32_t numPagedIn           = 0;
    uint32_t numPagedOut          = 0;
};

class MemoryManager {
public:
    MemoryManager() = default;
    ~MemoryManager() = default;

    MemoryManager(const MemoryManager&) = delete;
    MemoryManager& operator=(const MemoryManager&) = delete;
    MemoryManager(MemoryManager&&) = delete;
    MemoryManager& operator=(MemoryManager&&) = delete;

    void initialize(uint32_t maxMem,
                    uint32_t frameSize,
                    std::shared_ptr<BackingStoreLogger> logger = nullptr);

    // Process virtual memory lifecycle
    bool allocateMemory(const std::shared_ptr<Process>& process, uint32_t size);
    void deallocateMemory(Process& process);
    void deallocateMemoryByPid(int pid);
    bool isProcessInMemory(const Process& process) const;

    // Cross-page safe 2-byte virtual memory access (throws std::out_of_range on violation)
    void     writeMemory(Process& process, uint32_t virtualAddress, uint16_t value);
    uint16_t readMemory(Process& process, uint32_t virtualAddress);

    // Metrics & Snapshots (pure kernel structs, no controller coupling)
    uint32_t getTotalMemory() const noexcept { return maxMemory_; }
    uint32_t getMemPerFrame() const noexcept { return memPerFrame_; }
    uint32_t getUsedMemory() const;
    uint32_t getFreeMemory() const;
    uint32_t getActiveMemory() const;
    uint32_t getInactiveMemory() const;
    double   getMemoryUtilization() const;

    uint32_t                              getNumProcessesInMemory() const;
    PageCountInfo                         getProcessPageCounts(int pid) const;
    std::unordered_map<int, PageCountInfo> getAllProcessPageCounts() const;

    uint32_t getNumPagedIn()  const noexcept { return numPagedIn_.load(); }
    uint32_t getNumPagedOut() const noexcept { return numPagedOut_.load(); }

    MemoryStats        captureStats() const;
    std::vector<Frame> captureFrames() const;

private:
    uint32_t translateByteAddress_nolock(Process& process, uint32_t virtualByteAddress);
    bool     findFreeFrame_nolock(int& outFrameNumber) const;
    void     evictOldestFrame_nolock();
    void     deallocatePid_nolock(int pid);
    uint32_t countResidentProcesses_nolock() const;
    void     logPageEvent(const std::string& line) const;

    static uint64_t makeBackingKey(int pid, uint32_t pageIdx) noexcept {
        return (static_cast<uint64_t>(static_cast<uint32_t>(pid)) << 32) | static_cast<uint64_t>(pageIdx);
    }

    mutable std::mutex                  memoryMutex_;
    uint32_t                            maxMemory_   = 0;
    uint32_t                            memPerFrame_ = 0;
    uint32_t                            totalFrames_ = 0;
    std::shared_ptr<BackingStoreLogger> logger_;

    std::atomic<uint32_t> numPagedIn_{ 0 };
    std::atomic<uint32_t> numPagedOut_{ 0 };

    std::vector<Frame>                                   frames_;
    std::unordered_map<int, std::vector<PageTableEntry>> pageTables_;
    std::unordered_map<int, std::weak_ptr<Process>>      trackedProcesses_;
    std::deque<int>                                      frameQueue_;
    std::vector<uint8_t>                                 mainMemory_;

    // O(1) in-memory backing store keyed by (pid, pageIdx)
    std::unordered_map<uint64_t, std::vector<uint8_t>>   backingPages_;
};
