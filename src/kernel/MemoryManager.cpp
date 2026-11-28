#include "kernel/MemoryManager.h"
#include "kernel/Process.h"
#include "common/TimeUtils.h"

#include <algorithm>
#include <stdexcept>

void MemoryManager::initialize(uint32_t maxMem,
                               uint32_t frameSize,
                               std::shared_ptr<BackingStoreLogger> logger) {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    maxMemory_ = maxMem;
    memPerFrame_ = frameSize;
    totalFrames_ = (memPerFrame_ > 0) ? (maxMemory_ / memPerFrame_) : 0;
    logger_ = std::move(logger);

    mainMemory_.assign(static_cast<size_t>(totalFrames_) * memPerFrame_, 0);
    frames_.assign(totalFrames_, Frame{});
    pageTables_.clear();
    trackedProcesses_.clear();
    frameQueue_.clear();
    backingPages_.clear();

    numPagedIn_.store(0);
    numPagedOut_.store(0);
}

bool MemoryManager::allocateMemory(const std::shared_ptr<Process>& process, uint32_t size) {
    if (!process || process->isTerminatedOrFaulted() ||
        size == 0 || size > maxMemory_ || totalFrames_ == 0 || memPerFrame_ == 0) {
        return false;
    }
    std::lock_guard<std::mutex> lock(memoryMutex_);

    const int pid = process->pid();
    if (pageTables_.find(pid) == pageTables_.end()) {
        const uint32_t numPages = (size + memPerFrame_ - 1) / memPerFrame_;
        pageTables_[pid] = std::vector<PageTableEntry>(numPages, PageTableEntry{ -1, false });
        trackedProcesses_[pid] = process;
    }
    process->setInMemory(true);
    return true;
}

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
    for (size_t i = 0; i < frames_.size(); ++i) {
        auto& f = frames_[i];
        if (f.allocated && f.ownerPid == pid) {
            const size_t startOffset = i * memPerFrame_;
            std::fill(mainMemory_.begin() + startOffset,
                      mainMemory_.begin() + startOffset + memPerFrame_, uint8_t{0});
            f = Frame{};
        }
    }

    for (auto it = frameQueue_.begin(); it != frameQueue_.end(); ) {
        const int frameIdx = *it;
        if (frameIdx < 0 || frameIdx >= static_cast<int>(frames_.size()) || !frames_[frameIdx].allocated) {
            it = frameQueue_.erase(it);
        } else {
            ++it;
        }
    }

    pageTables_.erase(pid);

    const uint32_t targetPid = static_cast<uint32_t>(pid);
    for (auto it = backingPages_.begin(); it != backingPages_.end(); ) {
        if (static_cast<uint32_t>(it->first >> 32) == targetPid) {
            it = backingPages_.erase(it);
        } else {
            ++it;
        }
    }

    auto procIt = trackedProcesses_.find(pid);
    if (procIt != trackedProcesses_.end()) {
        if (auto p = procIt->second.lock()) {
            p->setInMemory(false);
        }
        trackedProcesses_.erase(procIt);
    }
}

bool MemoryManager::isProcessInMemory(const Process& process) const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    return pageTables_.find(process.pid()) != pageTables_.end();
}

void MemoryManager::writeMemory(Process& process, uint32_t virtualAddress, uint16_t value) {
    if (process.isTerminatedOrFaulted()) {
        throw std::out_of_range("Process terminated");
    }
    const uint32_t procSize = process.memorySize();
    if (procSize < 2 || virtualAddress > procSize - 2) {
        throw std::out_of_range("Memory access violation");
    }

    std::lock_guard<std::mutex> lock(memoryMutex_);
    if (totalFrames_ == 0 || memPerFrame_ == 0) {
        throw std::out_of_range("No memory frames available");
    }

    const uint32_t phys0 = translateByteAddress_nolock(process, virtualAddress);
    mainMemory_[phys0] = static_cast<uint8_t>(value & 0xFF);

    const uint32_t phys1 = translateByteAddress_nolock(process, virtualAddress + 1);
    mainMemory_[phys1] = static_cast<uint8_t>((value >> 8) & 0xFF);
}

uint16_t MemoryManager::readMemory(Process& process, uint32_t virtualAddress) {
    if (process.isTerminatedOrFaulted()) {
        throw std::out_of_range("Process terminated");
    }
    const uint32_t procSize = process.memorySize();
    if (procSize < 2 || virtualAddress > procSize - 2) {
        throw std::out_of_range("Memory access violation");
    }

    std::lock_guard<std::mutex> lock(memoryMutex_);
    if (totalFrames_ == 0 || memPerFrame_ == 0) {
        throw std::out_of_range("No memory frames available");
    }

    const uint32_t phys0 = translateByteAddress_nolock(process, virtualAddress);
    const uint8_t low = mainMemory_[phys0];

    const uint32_t phys1 = translateByteAddress_nolock(process, virtualAddress + 1);
    const uint8_t high = mainMemory_[phys1];

    return static_cast<uint16_t>(low) | (static_cast<uint16_t>(high) << 8);
}

uint32_t MemoryManager::translateByteAddress_nolock(Process& process, uint32_t virtualByteAddress) {
    if (process.isTerminatedOrFaulted()) {
        throw std::out_of_range("Process terminated before memory access");
    }

    const uint32_t pageIdx = virtualByteAddress / memPerFrame_;
    const uint32_t offset = virtualByteAddress % memPerFrame_;

    const int pid = process.pid();
    auto ptIt = pageTables_.find(pid);
    if (ptIt == pageTables_.end()) {
        const uint32_t reqSize = std::max<uint32_t>(process.memorySize(), virtualByteAddress + 1);
        const uint32_t numPages = (reqSize + memPerFrame_ - 1) / memPerFrame_;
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

        const uint64_t key = makeBackingKey(pid, pageIdx);
        auto bsIt = backingPages_.find(key);
        const size_t startOffset = static_cast<size_t>(frameNum) * memPerFrame_;
        if (bsIt != backingPages_.end() && bsIt->second.size() == memPerFrame_) {
            std::copy(bsIt->second.begin(), bsIt->second.end(), mainMemory_.begin() + startOffset);
            backingPages_.erase(bsIt);
        } else {
            std::fill_n(mainMemory_.begin() + startOffset, memPerFrame_, uint8_t{0});
        }

        logPageEvent("[PAGE-IN] Process " + std::to_string(pid) + " page " + std::to_string(pageIdx) +
                     " paged in to frame " + std::to_string(frameNum) + " " + TimeUtils::nowTimestampParen());
    }

    return static_cast<uint32_t>(entry.frameNumber) * memPerFrame_ + offset;
}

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

    const int victimFrame = frameQueue_.front();
    frameQueue_.pop_front();

    if (victimFrame < 0 || victimFrame >= static_cast<int>(frames_.size())) return;
    const auto& f = frames_[victimFrame];
    if (!f.allocated) return;

    const int ownerPid = f.ownerPid;
    const int pageNumber = f.pageNumber;

    const size_t startOffset = static_cast<size_t>(victimFrame) * memPerFrame_;
    if (startOffset + memPerFrame_ <= mainMemory_.size() && pageNumber >= 0) {
        std::vector<uint8_t> frameBytes(mainMemory_.begin() + startOffset,
                                        mainMemory_.begin() + startOffset + memPerFrame_);
        backingPages_[makeBackingKey(ownerPid, static_cast<uint32_t>(pageNumber))] = std::move(frameBytes);
    }

    auto ptIt = pageTables_.find(ownerPid);
    if (ptIt != pageTables_.end()) {
        if (pageNumber >= 0 && static_cast<size_t>(pageNumber) < ptIt->second.size()) {
            ptIt->second[pageNumber].present = false;
            ptIt->second[pageNumber].frameNumber = -1;
        }
    }

    std::fill(mainMemory_.begin() + startOffset,
              mainMemory_.begin() + startOffset + memPerFrame_, uint8_t{0});
    frames_[victimFrame] = Frame{};
    numPagedOut_.fetch_add(1);

    logPageEvent("[PAGE-OUT] Process " + std::to_string(ownerPid) + " page " + std::to_string(pageNumber) +
                 " evicted from frame " + std::to_string(victimFrame) + " " + TimeUtils::nowTimestampParen());
}

void MemoryManager::logPageEvent(const std::string& line) const {
    if (logger_) {
        logger_->enqueue(line);
    }
}

uint32_t MemoryManager::countResidentProcesses_nolock() const {
    uint32_t count = 0;
    for (const auto& [pid, pt] : pageTables_) {
        (void)pid;
        for (const auto& entry : pt) {
            if (entry.present) {
                ++count;
                break;
            }
        }
    }
    return count;
}

uint32_t MemoryManager::getUsedMemory() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    uint32_t usedFrames = 0;
    for (const auto& f : frames_) {
        if (f.allocated) ++usedFrames;
    }
    return usedFrames * memPerFrame_;
}

uint32_t MemoryManager::getFreeMemory() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    uint32_t usedFrames = 0;
    for (const auto& f : frames_) {
        if (f.allocated) ++usedFrames;
    }
    const uint32_t freeFrames = (totalFrames_ > usedFrames) ? (totalFrames_ - usedFrames) : 0;
    return freeFrames * memPerFrame_;
}

uint32_t MemoryManager::getActiveMemory() const {
    return getUsedMemory();
}

uint32_t MemoryManager::getInactiveMemory() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    return static_cast<uint32_t>(backingPages_.size()) * memPerFrame_;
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
    return countResidentProcesses_nolock();
}

PageCountInfo MemoryManager::getProcessPageCounts(int pid) const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    PageCountInfo info{};
    auto it = pageTables_.find(pid);
    if (it != pageTables_.end()) {
        const auto& pt = it->second;
        info.totalPages = static_cast<uint32_t>(pt.size());
        for (const auto& entry : pt) {
            if (entry.present) {
                ++info.residentPages;
            }
        }
        info.residentBytes = info.residentPages * memPerFrame_;
    }
    return info;
}

std::unordered_map<int, PageCountInfo> MemoryManager::getAllProcessPageCounts() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    std::unordered_map<int, PageCountInfo> result;
    result.reserve(pageTables_.size());
    for (const auto& [pid, pt] : pageTables_) {
        PageCountInfo info{};
        info.totalPages = static_cast<uint32_t>(pt.size());
        for (const auto& entry : pt) {
            if (entry.present) {
                ++info.residentPages;
            }
        }
        info.residentBytes = info.residentPages * memPerFrame_;
        result.emplace(pid, info);
    }
    return result;
}

MemoryStats MemoryManager::captureStats() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    uint32_t usedFrames = 0;
    for (const auto& f : frames_) {
        if (f.allocated) ++usedFrames;
    }
    const uint32_t freeFrames = (totalFrames_ > usedFrames) ? (totalFrames_ - usedFrames) : 0;
    const uint32_t usedBytes = usedFrames * memPerFrame_;
    const uint32_t freeBytes = freeFrames * memPerFrame_;
    const uint32_t inactiveBytes = static_cast<uint32_t>(backingPages_.size()) * memPerFrame_;
    const float util = (maxMemory_ == 0)
        ? 0.0f
        : static_cast<float>((static_cast<double>(usedBytes) / static_cast<double>(maxMemory_)) * 100.0);

    MemoryStats snap{};
    snap.totalMemoryBytes     = maxMemory_;
    snap.usedMemoryBytes      = usedBytes;
    snap.freeMemoryBytes      = freeBytes;
    snap.activeMemoryBytes    = usedBytes;
    snap.inactiveMemoryBytes  = inactiveBytes;
    snap.memPerFrame          = memPerFrame_;
    snap.totalFrames          = totalFrames_;
    snap.usedFrames           = usedFrames;
    snap.utilizationPercent   = util;
    snap.numProcessesInMemory = countResidentProcesses_nolock();
    snap.numPagedIn           = numPagedIn_.load();
    snap.numPagedOut          = numPagedOut_.load();
    return snap;
}

std::vector<Frame> MemoryManager::captureFrames() const {
    std::lock_guard<std::mutex> lock(memoryMutex_);
    return frames_;
}
