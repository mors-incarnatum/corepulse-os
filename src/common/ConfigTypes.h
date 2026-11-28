#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>

// Canonical process lifecycle states shared across Kernel, Controller, and UI.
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

constexpr bool isTerminalProcessState(ProcessState state) noexcept {
    return state == ProcessState::TERMINATED || state == ProcessState::MEMORY_ERROR;
}

struct Config {
    uint32_t    numCpu           = 4;
    std::string scheduler        = "rr";
    uint32_t    quantumCycles    = 4;
    uint32_t    batchProcessFreq = 1;
    uint32_t    minIns           = 1000;
    uint32_t    maxIns           = 2000;
    uint32_t    delayPerExec     = 0;
    uint32_t    maxOverallMem    = 16384;
    uint32_t    memPerFrame      = 64;
    uint32_t    minMemPerProc    = 64;
    uint32_t    maxMemPerProc    = 256;
};

namespace ConfigTypes {

constexpr uint32_t kMinMemoryBytes = 64u;
constexpr uint32_t kMaxMemoryBytes = 65536u;
constexpr uint32_t kMinFrameBytes  = 16u;

constexpr bool isPowerOfTwo(uint32_t v) noexcept {
    return v > 0u && (v & (v - 1u)) == 0u;
}

constexpr uint32_t nearestPowerOfTwo(uint32_t v, uint32_t minVal, uint32_t maxVal) noexcept {
    if (minVal > maxVal) {
        maxVal = minVal;
    }
    const uint32_t clamped = std::clamp(v, minVal, maxVal);
    if (clamped == 0u) {
        return minVal;
    }

    uint32_t low = 1u;
    while (low <= clamped) {
        const uint32_t next = low << 1u;
        if (next == 0u || next > clamped) {
            break;
        }
        low = next;
    }

    uint32_t high = low;
    if (low != clamped && low <= 0x40000000u) {
        high = low << 1u;
    }

    const bool lowValid  = (low >= minVal && low <= maxVal);
    const bool highValid = (high >= minVal && high <= maxVal);

    if (lowValid && highValid) {
        if (low == high) return low;
        return ((high - clamped) <= (clamped - low)) ? high : low;
    }
    if (highValid) return high;
    if (lowValid)  return low;
    return clamped;
}

constexpr bool isValidProcessMemorySize(uint32_t bytes, uint32_t maxOverallMem = kMaxMemoryBytes) noexcept {
    return isPowerOfTwo(bytes) &&
           bytes >= kMinMemoryBytes &&
           bytes <= kMaxMemoryBytes &&
           bytes <= maxOverallMem;
}

inline Config sanitize(Config cfg) {
    cfg.numCpu = std::clamp(cfg.numCpu, 1u, 128u);

    std::erase(cfg.scheduler, '"');
    for (char& c : cfg.scheduler) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (cfg.scheduler != "fcfs" && cfg.scheduler != "rr") {
        cfg.scheduler = "rr";
    }

    cfg.quantumCycles    = std::max(1u, cfg.quantumCycles);
    cfg.batchProcessFreq = std::max(1u, cfg.batchProcessFreq);
    cfg.minIns           = std::max(1u, cfg.minIns);
    cfg.maxIns           = std::max(cfg.minIns, cfg.maxIns);

    cfg.maxOverallMem = nearestPowerOfTwo(cfg.maxOverallMem, kMinMemoryBytes, kMaxMemoryBytes);
    cfg.memPerFrame   = nearestPowerOfTwo(cfg.memPerFrame, kMinFrameBytes, cfg.maxOverallMem);
    cfg.minMemPerProc = nearestPowerOfTwo(std::min(cfg.minMemPerProc, cfg.maxOverallMem),
                                          kMinMemoryBytes, cfg.maxOverallMem);
    cfg.maxMemPerProc = nearestPowerOfTwo(std::clamp(cfg.maxMemPerProc, cfg.minMemPerProc, cfg.maxOverallMem),
                                          cfg.minMemPerProc, cfg.maxOverallMem);
    return cfg;
}

} // namespace ConfigTypes
