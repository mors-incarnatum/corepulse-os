#pragma once

#include "controller/KernelSnapshots.h"
#include <cstddef>
#include <string>
#include <vector>

class ReportFormatter {
public:
    static std::string formatScreenLs(const CpuStatsSnapshot& cpu,
                                      const std::vector<ProcessSnapshot>& processes);

    static std::string formatProcessSmi(const CpuStatsSnapshot& cpu,
                                        const MemoryStatsSnapshot& mem,
                                        const std::vector<ProcessSnapshot>& processes);

    static std::string formatVmstat(const CpuStatsSnapshot& cpu,
                                    const MemoryStatsSnapshot& mem);

    static std::vector<std::string> readRecentFileLines(const std::string& filePath,
                                                        size_t maxLines = 250);
};
