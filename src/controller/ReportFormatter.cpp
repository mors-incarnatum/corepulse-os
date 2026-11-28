#include "controller/ReportFormatter.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <sstream>

std::string ReportFormatter::formatScreenLs(const CpuStatsSnapshot& cpu,
                                            const std::vector<ProcessSnapshot>& processes) {
    if (!cpu.initialized) {
        return "System not initialized.\n";
    }

    std::ostringstream oss;
    oss << "CPU utilization: " << static_cast<int>(cpu.utilizationPercent) << "%\n";
    oss << "Cores used: " << cpu.activeCores << "\n";
    oss << "Cores available: " << cpu.availableCores << "\n\n";

    oss << "-----------------------------------------\n";
    oss << "Active / Queued processes:\n";

    for (const auto& p : processes) {
        if (!isTerminalProcessState(p.state)) {
            std::string locStr = (p.coreId >= 0)
                ? ("Core: " + std::to_string(p.coreId))
                : ("Core: N/A [" + std::string(processStateToString(p.state)) + "]");
            oss << std::left << std::setw(12) << p.name
                << std::setw(28) << p.creationTime
                << std::setw(20) << locStr
                << p.currentLine << " / " << p.totalLines << "\n";
        }
    }

    oss << "\nFinished / Crashed processes:\n";
    for (const auto& p : processes) {
        if (p.state == ProcessState::TERMINATED) {
            oss << std::left << std::setw(12) << p.name
                << std::setw(28) << p.finishedTime
                << std::setw(20) << "Finished"
                << p.totalLines << " / " << p.totalLines << "\n";
        } else if (p.state == ProcessState::MEMORY_ERROR) {
            std::string status = "Memory Error (" + p.memoryErrorAddress + ")";
            oss << std::left << std::setw(12) << p.name
                << std::setw(28) << p.finishedTime
                << std::setw(20) << status
                << p.currentLine << " / " << p.totalLines << "\n";
        }
    }
    oss << "-----------------------------------------\n";
    return oss.str();
}

std::string ReportFormatter::formatProcessSmi(const CpuStatsSnapshot& cpu,
                                              const MemoryStatsSnapshot& mem,
                                              const std::vector<ProcessSnapshot>& processes) {
    if (!cpu.initialized) {
        return "System not initialized.\n";
    }

    std::ostringstream oss;
    oss << "--------------------------------------\n";
    oss << "| PROCESS-SMI V01.00 Driver Version: 01.00 |\n";
    oss << "--------------------------------------\n";
    oss << "CPU utilization: " << static_cast<int>(cpu.utilizationPercent) << "%\n";
    oss << "Memory Usage: " << mem.usedMemoryBytes << " Bytes / " << mem.totalMemoryBytes << " Bytes\n";
    oss << "Memory Utilization: " << std::fixed << std::setprecision(0) << mem.utilizationPercent << "%\n\n";

    oss << "--------------------------------------\n";
    oss << "Active processes and memory usage:\n";
    oss << "--------------------------------------\n";

    for (const auto& p : processes) {
        if (!isTerminalProcessState(p.state)) {
            oss << std::left << std::setw(16) << p.name
                << std::setw(12) << processStateToString(p.state)
                << p.residentMemoryBytes << " / " << p.memorySize << " Bytes\n";
        }
    }
    oss << "--------------------------------------\n";
    return oss.str();
}

std::string ReportFormatter::formatVmstat(const CpuStatsSnapshot& cpu,
                                          const MemoryStatsSnapshot& mem) {
    if (!cpu.initialized) {
        return "System not initialized.\n";
    }

    std::ostringstream oss;
    oss << std::setw(14) << mem.totalMemoryBytes    << " Bytes total memory\n";
    oss << std::setw(14) << mem.usedMemoryBytes     << " Bytes used memory\n";
    oss << std::setw(14) << mem.activeMemoryBytes   << " Bytes active memory\n";
    oss << std::setw(14) << mem.inactiveMemoryBytes << " Bytes inactive (paged-out) memory\n";
    oss << std::setw(14) << mem.freeMemoryBytes     << " Bytes free memory\n";
    oss << std::setw(14) << 0                       << " Bytes buffer memory\n";
    oss << std::setw(14) << 0                       << " Bytes swap cache\n";
    oss << std::setw(14) << 0                       << " Bytes total swap\n";
    oss << std::setw(14) << 0                       << " Bytes used swap\n";
    oss << std::setw(14) << 0                       << " Bytes free swap\n";
    oss << std::setw(14) << 0                       << " non-nice user cpu ticks\n";
    oss << std::setw(14) << 0                       << " nice user cpu ticks\n";
    oss << std::setw(14) << cpu.activeCpuTicks      << " system cpu ticks\n";
    oss << std::setw(14) << cpu.idleCpuTicks        << " idle cpu ticks\n";
    oss << std::setw(14) << 0                       << " IO-wait cpu ticks\n";
    oss << std::setw(14) << 0                       << " IRQ cpu ticks\n";
    oss << std::setw(14) << 0                       << " softirq cpu ticks\n";
    oss << std::setw(14) << 0                       << " stolen cpu ticks\n";
    oss << std::setw(14) << mem.numPagedIn          << " pages paged in\n";
    oss << std::setw(14) << mem.numPagedOut         << " pages paged out\n";
    oss << std::setw(14) << 0                       << " pages swapped in\n";
    oss << std::setw(14) << 0                       << " pages swapped out\n";
    oss << std::setw(14) << 0                       << " interrupts\n";
    oss << std::setw(14) << 0                       << " CPU context switches\n";
    oss << std::setw(14) << 0                       << " boot time\n";
    oss << std::setw(14) << 0                       << " forks\n";
    return oss.str();
}

std::vector<std::string> ReportFormatter::readRecentFileLines(const std::string& filePath, size_t maxLines) {
    std::vector<std::string> lines;
    if (maxLines == 0 || filePath.empty()) {
        return lines;
    }

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return lines;
    }

    const std::ifstream::pos_type fileSizePos = file.tellg();
    if (fileSizePos <= 0) {
        return lines;
    }

    uint64_t pos = static_cast<uint64_t>(fileSizePos);
    constexpr uint64_t kChunkSize = 16384;
    size_t newlineCount = 0;
    std::string tailBytes;

    // Seek backwards in chunks until we gather at least maxLines + 1 newlines
    while (pos > 0 && newlineCount <= maxLines) {
        const uint64_t readSize = std::min<uint64_t>(kChunkSize, pos);
        pos -= readSize;
        file.seekg(static_cast<std::streamoff>(pos), std::ios::beg);

        std::string chunk(static_cast<size_t>(readSize), '\0');
        file.read(chunk.data(), static_cast<std::streamsize>(readSize));
        const std::streamsize got = file.gcount();
        if (got <= 0) {
            break;
        }
        chunk.resize(static_cast<size_t>(got));
        newlineCount += static_cast<size_t>(std::count(chunk.begin(), chunk.end(), '\n'));
        tailBytes.insert(0, chunk);
    }

    std::istringstream iss(tailBytes);
    std::string line;
    // If we stopped mid-file (not at offset 0), discard the potentially truncated first partial line
    if (pos > 0) {
        std::getline(iss, line);
    }
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(std::move(line));
    }

    if (lines.size() > maxLines) {
        lines.erase(lines.begin(), lines.begin() + static_cast<std::ptrdiff_t>(lines.size() - maxLines));
    }
    return lines;
}
