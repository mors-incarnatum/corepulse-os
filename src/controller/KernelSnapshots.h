#pragma once

#include "common/ConfigTypes.h"
#include <cstdint>
#include <string>
#include <vector>

struct VariableSnapshot {
    std::string name;
    uint16_t    value = 0;
};

struct ProcessSnapshot {
    int          pid                 = 0;
    std::string  name;
    ProcessState state               = ProcessState::NEW;
    int          coreId              = -1;
    int          currentLine         = 0;
    int          totalLines          = 0;
    uint32_t     memorySize          = 0;
    uint32_t     residentMemoryBytes = 0;
    uint32_t     residentPages       = 0;
    uint32_t     totalPages          = 0;
    uint64_t     wakeUpTick          = 0;
    std::string  creationTime;
    std::string  finishedTime;
    bool         hasMemoryError      = false;
    std::string  memoryErrorTime;
    std::string  memoryErrorAddress;
};

struct ProcessDetailSnapshot {
    bool                          found = false;
    ProcessSnapshot               summary;
    std::vector<VariableSnapshot> variables;
    std::vector<std::string>      outputLogs;
};

struct FrameSnapshot {
    int         frameNumber = 0;
    bool        allocated   = false;
    int         ownerPid    = -1;
    std::string ownerName;
    int         pageNumber  = -1;
};

struct CpuStatsSnapshot {
    int      totalCores         = 0;
    int      activeCores        = 0;
    int      availableCores     = 0;
    float    utilizationPercent = 0.0f;
    uint64_t totalCpuTicks      = 0;
    uint64_t activeCpuTicks     = 0;
    uint64_t idleCpuTicks       = 0;
    bool     initialized        = false;
    bool     generatorRunning   = false;
};

struct MemoryStatsSnapshot {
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

struct SystemFrameSnapshot {
    uint64_t                     kernelEpoch  = 0;
    bool                         initialized  = false;
    Config                       activeConfig{};
    CpuStatsSnapshot             cpu{};
    MemoryStatsSnapshot          memory{};
    std::vector<FrameSnapshot>   frames;
    std::vector<ProcessSnapshot> processes;
};
