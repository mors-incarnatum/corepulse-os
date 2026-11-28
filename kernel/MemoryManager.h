#pragma once

#include "../controller/KernelSnapshots.h"

#include <atomic>
#include <cstdint>
#include <deque>
#include <list>
#include <map>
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

class MemoryManager {
public:
    MemoryManager() = default;
    ~MemoryManager() = default;

    MemoryManager(const MemoryManager&) = delete;
    MemoryManager& operator=(const MemoryManager&) = delete;
    MemoryManager(MemoryManager&&) = delete;
    MemoryManager& operator=(MemoryManager&&) = delete;

    void initialize(uint32_t maxMem, uint32_t frameSize, const std::string& backingStorePath = "csopesy-backing-store.txt");

    // Process virtual memory lifecycle
    bool allocateMemory(const std::shared_ptr<Process>& process, uint32_t size);
    void deallocateMemory(Process& process);
    void deallocateMemoryByPid(int pid);
    bool isProcessInMemory(const Process& process) const;

    // Cross-page safe 2-byte virtual memory access (throws std::out_of_range on violation)
    void     writeMemory(Process& process, uint32_t virtualAddress, uint16_t value);
    uint16_t readMemory(Process& process, uint32_t virtualAddress);

    // Metrics & Snapshots
    uint32_t getTotalMemory() const noexcept { return maxMemory_; }
    uint32_t getMemPerFrame() const noexcept { return memPerFrame_; }
    uint32_t getUsedMemory() const;
    uint32_t getFreeMemory() const;
    uint32_t getActiveMemory() const;
    uint32_t getInactiveMemory() const;
    double   getMemoryUtilization() const;

    uint32_t getNumProcessesInMemory() const;
    void     getProcessPageCounts(int pid, uint32_t& outResidentBytes, uint32_t& outResidentPages, uint32_t& outTotalPages) const;

    // CPU tick accounting
    uint64_t getIdleCpuTicks()   const noexcept { return idleCpuTicks_.load(); }
    uint64_t getActiveCpuTicks() const noexcept { return activeCpuTicks_.load(); }
    void     incrementIdleTicks(uint64_t ticks) noexcept   { idleCpuTicks_.fetch_add(ticks); }
    void     incrementActiveTicks(uint64_t ticks) noexcept { activeCpuTicks_.fetch_add(ticks); }

    uint32_t getNumPagedIn()  const noexcept { return numPagedIn_.load(); }
    uint32_t getNumPagedOut() const noexcept { return numPagedOut_.load(); }

    MemoryStatsSnapshot        captureStatsSnapshot() const;
    std::vector<FrameSnapshot> captureFrameSnapshots() const;

private:
    uint32_t translateByteAddress_nolock(Process& process, uint32_t virtualByteAddress);
    bool     findFreeFrame_nolock(int& outFrameNumber) const;
    void     evictOldestFrame_nolock();
    void     deallocatePid_nolock(int pid);
    void     appendBackingStoreLog_nolock(const std::string& line);

    static uint64_t makeBackingKey(int pid, uint32_t pageIdx) noexcept {
        return (static_cast<uint64_t>(static_cast<uint32_t>(pid)) << 32) | static_cast<uint64_t>(pageIdx);
    }

    mutable std::mutex memoryMutex_;
    uint32_t           maxMemory_   = 0;
    uint32_t           memPerFrame_ = 0;
    uint32_t           totalFrames_ = 0;
    std::string        backingStorePath_ = "csopesy-backing-store.txt";

    std::atomic<uint32_t> numPagedIn_{ 0 };
    std::atomic<uint32_t> numPagedOut_{ 0 };
    std::atomic<uint64_t> idleCpuTicks_{ 0 };
    std::atomic<uint64_t> activeCpuTicks_{ 0 };

    std::vector<Frame>                                   frames_;
    std::unordered_map<int, std::vector<PageTableEntry>> pageTables_;
    std::unordered_map<int, std::weak_ptr<Process>>      trackedProcesses_;
    std::deque<int>                                      frameQueue_;
    std::vector<uint8_t>                                 mainMemory_;

    // O(1) in-memory backing store keyed by (pid, pageIdx)
    std::unordered_map<uint64_t, std::vector<uint8_t>>   backingPages_;
};
