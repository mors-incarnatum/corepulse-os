#include "ConfigHandler.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>

ConfigHandler& ConfigHandler::getInstance() {
    static ConfigHandler instance;
    return instance;
}

bool ConfigHandler::load(const std::string& path) {
    std::lock_guard<std::mutex> lock(mtx_);
    Config temp{};
    std::ifstream file(path);
    if (!file.is_open()) {
        cfg_ = sanitize(temp);
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        // Strip trailing \r if present
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        // Skip empty lines or comments
        size_t start = 0;
        while (start < line.size() && std::isspace(static_cast<unsigned char>(line[start]))) {
            start++;
        }
        if (start >= line.size() || line[start] == '#') {
            continue;
        }

        std::istringstream iss(line);
        std::string key;
        if (!(iss >> key)) {
            continue;
        }

        // Lowercase key
        for (char& c : key) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }

        if (key == "scheduler") {
            std::string val;
            if (iss >> val) {
                // Strip quotes if any
                if (!val.empty() && val.front() == '"') {
                    val.erase(0, 1);
                }
                if (!val.empty() && val.back() == '"') {
                    val.pop_back();
                }
                for (char& c : val) {
                    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                }
                temp.scheduler = val;
            }
        } else {
            int64_t val64 = 0;
            if (iss >> val64) {
                val64 = std::clamp<int64_t>(val64, 0, static_cast<int64_t>(std::numeric_limits<uint32_t>::max()));
                uint32_t uval = static_cast<uint32_t>(val64);

                if (key == "num-cpu") {
                    temp.numCpu = uval;
                } else if (key == "quantum-cycles") {
                    temp.quantumCycles = uval;
                } else if (key == "batch-process-freq") {
                    temp.batchProcessFreq = uval;
                } else if (key == "min-ins") {
                    temp.minIns = uval;
                } else if (key == "max-ins") {
                    temp.maxIns = uval;
                } else if (key == "delay-per-exec" || key == "delays-per-exec") {
                    temp.delayPerExec = uval;
                } else if (key == "max-overall-mem") {
                    temp.maxOverallMem = uval;
                } else if (key == "mem-per-frame") {
                    temp.memPerFrame = uval;
                } else if (key == "min-mem-per-proc") {
                    temp.minMemPerProc = uval;
                } else if (key == "max-mem-per-proc") {
                    temp.maxMemPerProc = uval;
                }
            }
        }
    }

    cfg_ = sanitize(temp);
    return true;
}

bool ConfigHandler::save(const Config& cfg, const std::string& path) {
    Config clean = sanitize(cfg);
    std::ofstream file(path, std::ios::trunc);
    if (!file.is_open()) {
        return false;
    }

    file << "num-cpu " << clean.numCpu << "\n";
    file << "scheduler " << clean.scheduler << "\n";
    file << "quantum-cycles " << clean.quantumCycles << "\n";
    file << "batch-process-freq " << clean.batchProcessFreq << "\n";
    file << "min-ins " << clean.minIns << "\n";
    file << "max-ins " << clean.maxIns << "\n";
    file << "delay-per-exec " << clean.delayPerExec << "\n";
    file << "max-overall-mem " << clean.maxOverallMem << "\n";
    file << "mem-per-frame " << clean.memPerFrame << "\n";
    file << "min-mem-per-proc " << clean.minMemPerProc << "\n";
    file << "max-mem-per-proc " << clean.maxMemPerProc << "\n";

    file.flush();
    if (!file.good()) {
        return false;
    }

    std::lock_guard<std::mutex> lock(mtx_);
    cfg_ = clean;
    return true;
}

void ConfigHandler::setConfig(const Config& cfg) {
    std::lock_guard<std::mutex> lock(mtx_);
    cfg_ = sanitize(cfg);
}

Config ConfigHandler::getConfig() const {
    std::lock_guard<std::mutex> lock(mtx_);
    return cfg_;
}

uint32_t ConfigHandler::nearestPowerOfTwo(uint32_t v, uint32_t minVal, uint32_t maxVal) noexcept {
    if (minVal > maxVal) {
        maxVal = minVal;
    }
    uint32_t clamped = std::clamp(v, minVal, maxVal);

    if (clamped == 0) {
        return minVal;
    }

    uint32_t l = 1;
    while (l <= clamped && l != 0) {
        uint32_t next = l << 1;
        if (next == 0 || next > clamped) {
            break;
        }
        l = next;
    }
    uint32_t low = l;
    
    uint32_t high = low;
    if (low == clamped) {
        high = low;
    } else {
        if (low <= 0x40000000u) {
            high = low << 1;
        } else {
            high = low;
        }
    }

    bool lowValid = (low >= minVal && low <= maxVal);
    bool highValid = (high >= minVal && high <= maxVal);

    if (lowValid && highValid) {
        if (low == high) {
            return low;
        }
        if ((high - clamped) <= (clamped - low)) {
            return high;
        } else {
            return low;
        }
    } else if (highValid) {
        return high;
    } else if (lowValid) {
        return low;
    } else {
        return clamped;
    }
}

Config ConfigHandler::sanitize(Config cfg) {
    cfg.numCpu = std::clamp(cfg.numCpu, 1u, 128u);

    std::erase(cfg.scheduler, '"');
    for (char& c : cfg.scheduler) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (cfg.scheduler != "fcfs" && cfg.scheduler != "rr") {
        cfg.scheduler = "rr";
    }

    cfg.quantumCycles = std::max(1u, cfg.quantumCycles);
    cfg.batchProcessFreq = std::max(1u, cfg.batchProcessFreq);
    cfg.minIns = std::max(1u, cfg.minIns);
    cfg.maxIns = std::max(cfg.minIns, cfg.maxIns);

    cfg.maxOverallMem = nearestPowerOfTwo(cfg.maxOverallMem, 64u, 65536u);
    cfg.memPerFrame = nearestPowerOfTwo(cfg.memPerFrame, 16u, cfg.maxOverallMem);
    cfg.minMemPerProc = nearestPowerOfTwo(cfg.minMemPerProc, 64u, 65536u);
    cfg.maxMemPerProc = nearestPowerOfTwo(std::max(cfg.minMemPerProc, cfg.maxMemPerProc), cfg.minMemPerProc, 65536u);

    return cfg;
}
