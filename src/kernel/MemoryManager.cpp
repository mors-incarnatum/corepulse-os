#include "MemoryManager.h"
#include "Process.h"
#include "TimeUtils.h"

#include <fstream>
#include <iostream>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>

// ══════════════════════════════════════════════════════════════════════
// 1. initialize
// ══════════════════════════════════════════════════════════════════════
void MemoryManager::initialize(uint32_t maxMem, uint32_t frameSize, const std::string& backingStorePath) {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    maxMemory_ = maxMem;
    memPerFrame_ = frameSize;
    totalFrames_ = (memPerFrame_ > 0) ? (maxMemory_ / memPerFrame_) : 0;
    backingStorePath_ = backingStorePath;

    mainMemory_.assign(static_cast<size_t>(totalFrames_) * memPerFrame_, 0);
    frames_.assign(totalFrames_, Frame{});
    pageTables_.clear();
    trackedProcesses_.clear();
    frameQueue_.clear();
    backingPages_.clear();

    numPagedIn_.store(0);
    numPagedOut_.store(0);
    idleCpuTicks_.store(0);
    activeCpuTicks_.store(0);

    // Truncate backing store file
    std::ofstream ofs(backingStorePath_, std::ios::trunc);
}

// ══════════════════════════════════════════════════════════════════════
// 2. allocateMemory
// ══════════════════════════════════════════════════════════════════════
bool MemoryManager::allocateMemory(const std::shared_ptr<Process>& process, uint32_t size) {
    if (!process || size == 0 || size > maxMemory_ || totalFrames_ == 0 || memPerFrame_ == 0) {
        return false;
    }
    std::lock_guard<std::mutex> lock(memoryMutex_);

    int pid = process->pid();
    if (pageTables_.find(pid) == pageTables_.end()) {
        uint32_t numPages = (size + memPerFrame_ - 1) / memPerFrame_;
        pageTables_[pid] = std::vector<PageTableEntry>(numPages, PageTableEntry{ -1, false });
        trackedProcesses_[pid] = process;
    }
    process->setInMemory(true);
    return true;
}

// ══════════════════════════════════════════════════════════════════════
// 3. deallocateMemory & helpers
// ══════════════════════════════════════════════════════════════════════
void MemoryManager::deallocateMemory(Process& process) {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    deallocatePid_nolock(process.pid());
    process.setInMemory(false);
}

void MemoryManager::deallocateMemoryByPid(int pid) {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    deallocatePid_nolock(pid);
}

void MemoryManager::deallocatePid_nolock(int pid) {
    // 1. Free any allocated frames owned by pid
    for (size_t i = 0; i < frames_.size(); ++i) {
        auto& f = frames_[i];
        if (f.allocated && f.ownerPid == pid) {
            size_t startOffset = i * memPerFrame_;
            std::fill(mainMemory_.begin() + startOffset, mainMemory_.begin() + startOffset + memPerFrame_, uint8_t{0});
            f = Frame{};
        }
    }

    // 2. Remove frame indices from frameQueue_ that are no longer allocated
    for (auto it = frameQueue_.begin(); it != frameQueue_.end(); ) {
        int frameIdx = *it;
        if (frameIdx < 0 || frameIdx >= static_cast<int>(frames_.size()) || !frames_[frameIdx].allocated) {
            it = frameQueue_.erase(it);
        } else {
            ++it;
        }
    }

    // 3. Erase page table
    pageTables_.erase(pid);

    // 4. Erase all backing pages for this pid
    const uint32_t targetPid = static_cast<uint32_t>(pid);
    for (auto it = backingPages_.begin(); it != backingPages_.end(); ) {
        if (static_cast<uint32_t>(it->first >> 32) == targetPid) {
            it = backingPages_.erase(it);
        } else {
            ++it;
        }
    }

    // 5. Erase tracked process & notify if alive
    auto procIt = trackedProcesses_.find(pid);
    if (procIt != trackedProcesses_.end()) {
        if (auto p = procIt->second.lock()) {
            p->setInMemory(false);
        }
        trackedProcesses_.erase(procIt);
    }
}

// ══════════════════════════════════════════════════════════════════════
// 4. isProcessInMemory
// ══════════════════════════════════════════════════════════════════════
bool MemoryManager::isProcessInMemory(const Process& process) const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    return pageTables_.find(process.pid()) != pageTables_.end();
}

// ══════════════════════════════════════════════════════════════════════
// 5. writeMemory & readMemory
// ══════════════════════════════════════════════════════════════════════
void MemoryManager::writeMemory(Process& process, uint32_t virtualAddress, uint16_t value) {
    uint32_t procSize = process.memorySize();
    if (procSize < 2 || virtualAddress > procSize - 2) {
        throw std::out_of_range("Memory access violation");
    }

    std::lock_guard<std::mutex> lock(memoryMutex_);
    if (totalFrames_ == 0 || memPerFrame_ == 0) {
        throw std::out_of_range("No memory frames available");
    }

    uint32_t phys0 = translateByteAddress_nolock(process, virtualAddress);
    mainMemory_[phys0] = static_cast<uint8_t>(value & 0xFF);

    uint32_t phys1 = translateByteAddress_nolock(process, virtualAddress + 1);
    mainMemory_[phys1] = static_cast<uint8_t>((value >> 8) & 0xFF);
}

uint16_t MemoryManager::readMemory(Process& process, uint32_t virtualAddress) {
    uint32_t procSize = process.memorySize();
    if (procSize < 2 || virtualAddress > procSize - 2) {
        throw std::out_of_range("Memory access violation");
    }

    std::lock_guard<std::mutex> lock(memoryMutex_);
    if (totalFrames_ == 0 || memPerFrame_ == 0) {
        throw std::out_of_range("No memory frames available");
    }

    uint32_t phys0 = translateByteAddress_nolock(process, virtualAddress);
    uint8_t low = mainMemory_[phys0];

    uint32_t phys1 = translateByteAddress_nolock(process, virtualAddress + 1);
    uint8_t high = mainMemory_[phys1];

    return static_cast<uint16_t>(low) | (static_cast<uint16_t>(high) << 8);
}

// ══════════════════════════════════════════════════════════════════════
// 6. translateByteAddress_nolock
// ══════════════════════════════════════════════════════════════════════
uint32_t MemoryManager::translateByteAddress_nolock(Process& process, uint32_t virtualByteAddress) {
    uint32_t pageIdx = virtualByteAddress / memPerFrame_;
    uint32_t offset = virtualByteAddress % memPerFrame_;

    int pid = process.pid();
    auto ptIt = pageTables_.find(pid);
    if (ptIt == pageTables_.end()) {
        uint32_t reqSize = std::max<uint32_t>(process.memorySize(), virtualByteAddress + 1);
        uint32_t numPages = (reqSize + memPerFrame_ - 1) / memPerFrame_;
        pageTables_[pid] = std::vector<PageTableEntry>(numPages, PageTableEntry{ -1, false });
        trackedProcesses_[pid] = process.weak_from_this();
        ptIt = pageTables_.find(pid);
    }

    auto& pt = ptIt->second;
    if (pageIdx >= pt.size()) {
        pt.resize(pageIdx + 1, PageTableEntry{ -1, false });
    }

    auto& entry = pt[pageIdx];
    if (!entry.present) {
        int frameNum = -1;
        if (!findFreeFrame_nolock(frameNum)) {
            evictOldestFrame_nolock();
            if (!findFreeFrame_nolock(frameNum)) {
                throw std::out_of_range("Out of memory: unable to find or evict frame");
            }
        }

        entry.frameNumber = frameNum;
        entry.present = true;

        frames_[frameNum] = Frame{ true, pid, process.name(), static_cast<int>(pageIdx) };
        frameQueue_.push_back(frameNum);
        numPagedIn_.fetch_add(1);

        uint64_t key = makeBackingKey(pid, pageIdx);
        auto bsIt = backingPages_.find(key);
        size_t startOffset = static_cast<size_t>(frameNum) * memPerFrame_;
        if (bsIt != backingPages_.end() && bsIt->second.size() == memPerFrame_) {
            std::copy(bsIt->second.begin(), bsIt->second.end(), mainMemory_.begin() + startOffset);
        } else {
            std::fill_n(mainMemory_.begin() + startOffset, memPerFrame_, uint8_t{0});
        }

        std::string logLine = "[PAGE-IN] Process " + std::to_string(pid) + " page " + std::to_string(pageIdx) +
                              " paged in to frame " + std::to_string(frameNum) + " " + TimeUtils::nowTimestampParen();
        appendBackingStoreLog_nolock(logLine);
    }

    return static_cast<uint32_t>(entry.frameNumber) * memPerFrame_ + offset;
}

// ══════════════════════════════════════════════════════════════════════
// 7. findFreeFrame_nolock & evictOldestFrame_nolock
// ══════════════════════════════════════════════════════════════════════
bool MemoryManager::findFreeFrame_nolock(int& outFrameNumber) const {
    for (size_t i = 0; i < frames_.size(); ++i) {
        if (!frames_[i].allocated) {
            outFrameNumber = static_cast<int>(i);
            return true;
        }
    }
    return false;
}

void MemoryManager::evictOldestFrame_nolock() {
    if (frameQueue_.empty()) return;

    int victimFrame = frameQueue_.front();
    frameQueue_.pop_front();

    if (victimFrame < 0 || victimFrame >= static_cast<int>(frames_.size())) return;
    const auto& f = frames_[victimFrame];
    if (!f.allocated) return;

    const int ownerPid = f.ownerPid;
    const int pageNumber = f.pageNumber;

    size_t startOffset = static_cast<size_t>(victimFrame) * memPerFrame_;
    if (startOffset + memPerFrame_ <= mainMemory_.size()) {
        std::vector<uint8_t> frameBytes(mainMemory_.begin() + startOffset, mainMemory_.begin() + startOffset + memPerFrame_);
        backingPages_[makeBackingKey(ownerPid, static_cast<uint32_t>(pageNumber))] = std::move(frameBytes);
    }

    auto ptIt = pageTables_.find(ownerPid);
    if (ptIt != pageTables_.end()) {
        if (pageNumber >= 0 && static_cast<size_t>(pageNumber) < ptIt->second.size()) {
            ptIt->second[pageNumber].present = false;
            ptIt->second[pageNumber].frameNumber = -1;
        }
    }

    std::fill(mainMemory_.begin() + startOffset, mainMemory_.begin() + startOffset + memPerFrame_, uint8_t{0});
    frames_[victimFrame] = Frame{};
    numPagedOut_.fetch_add(1);

    std::string logLine = "[PAGE-OUT] Process " + std::to_string(ownerPid) + " page " + std::to_string(pageNumber) +
                          " evicted from frame " + std::to_string(victimFrame) + " " + TimeUtils::nowTimestampParen();
    appendBackingStoreLog_nolock(logLine);
}

// ══════════════════════════════════════════════════════════════════════
// 8. appendBackingStoreLog_nolock
// ══════════════════════════════════════════════════════════════════════
void MemoryManager::appendBackingStoreLog_nolock(const std::string& line) {
    if (backingStorePath_.empty()) return;
    std::ofstream ofs(backingStorePath_, std::ios::app);
    if (ofs.is_open()) {
        ofs << line << '\n';
    }
}

// ══════════════════════════════════════════════════════════════════════
// 9. Metrics & Snapshots
// ══════════════════════════════════════════════════════════════════════
uint32_t MemoryManager::getUsedMemory() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    uint32_t usedFrames = 0;
    for (const auto& f : frames_) {
        if (f.allocated) usedFrames++;
    }
    return usedFrames * memPerFrame_;
}

uint32_t MemoryManager::getFreeMemory() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    uint32_t usedFrames = 0;
    for (const auto& f : frames_) {
        if (f.allocated) usedFrames++;
    }
    uint32_t freeFrames = (totalFrames_ > usedFrames) ? (totalFrames_ - usedFrames) : 0;
    return freeFrames * memPerFrame_;
}

uint32_t MemoryManager::getActiveMemory() const {
    return getUsedMemory();
}

uint32_t MemoryManager::getInactiveMemory() const {
    return getFreeMemory();
}

double MemoryManager::getMemoryUtilization() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    if (maxMemory_ == 0) return 0.0;
    uint32_t usedBytes = 0;
    for (const auto& f : frames_) {
        if (f.allocated) usedBytes += memPerFrame_;
    }
    return (static_cast<double>(usedBytes) / static_cast<double>(maxMemory_)) * 100.0;
}

uint32_t MemoryManager::getNumProcessesInMemory() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    return static_cast<uint32_t>(pageTables_.size());
}

void MemoryManager::getProcessPageCounts(int pid, uint32_t& outResidentBytes, uint32_t& outResidentPages, uint32_t& outTotalPages) const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    outResidentBytes = 0;
    outResidentPages = 0;
    outTotalPages = 0;

    auto it = pageTables_.find(pid);
    if (it != pageTables_.end()) {
        const auto& pt = it->second;
        outTotalPages = static_cast<uint32_t>(pt.size());
        for (const auto& entry : pt) {
            if (entry.present) {
                outResidentPages++;
            }
        }
        outResidentBytes = outResidentPages * memPerFrame_;
    }
}

MemoryStatsSnapshot MemoryManager::captureStatsSnapshot() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    uint32_t usedFrames = 0;
    for (const auto& f : frames_) {
        if (f.allocated) usedFrames++;
    }
    uint32_t freeFrames = (totalFrames_ > usedFrames) ? (totalFrames_ - usedFrames) : 0;
    uint32_t usedBytes = usedFrames * memPerFrame_;
    uint32_t freeBytes = freeFrames * memPerFrame_;
    float util = (maxMemory_ == 0) ? 0.0f : static_cast<float>((static_cast<double>(usedBytes) / static_cast<double>(maxMemory_)) * 100.0);

    MemoryStatsSnapshot snap{};
    snap.totalMemoryBytes = maxMemory_;
    snap.usedMemoryBytes = usedBytes;
    snap.freeMemoryBytes = freeBytes;
    snap.activeMemoryBytes = usedBytes;
    snap.inactiveMemoryBytes = freeBytes;
    snap.memPerFrame = memPerFrame_;
    snap.totalFrames = totalFrames_;
    snap.usedFrames = usedFrames;
    snap.utilizationPercent = util;
    snap.numProcessesInMemory = static_cast<uint32_t>(pageTables_.size());
    snap.numPagedIn = numPagedIn_.load();
    snap.numPagedOut = numPagedOut_.load();
    return snap;
}

std::vector<FrameSnapshot> MemoryManager::captureFrameSnapshots() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    std::vector<FrameSnapshot> result;
    result.reserve(frames_.size());
    for (size_t i = 0; i < frames_.size(); ++i) {
        const auto& f = frames_[i];
        FrameSnapshot fs{};
        fs.frameNumber = static_cast<int>(i);
        fs.allocated = f.allocated;
        fs.ownerPid = f.ownerPid;
        fs.ownerName = f.ownerName;
        fs.pageNumber = f.pageNumber;
        result.push_back(fs);
    }
    return result;
}
