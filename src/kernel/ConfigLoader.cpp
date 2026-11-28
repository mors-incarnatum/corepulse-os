#include "kernel/ConfigLoader.h"
#include "common/StringUtils.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>

bool ConfigLoader::load(const std::string& path, Config& outCfg) {
    Config temp{};
    std::ifstream file(path);
    if (!file.is_open()) {
        outCfg = sanitize(temp);
        return false;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        const std::string trimmed = StringUtils::trim(line);
        if (trimmed.empty() || trimmed.front() == '#') {
            continue;
        }

        std::istringstream iss(trimmed);
        std::string key;
        if (!(iss >> key)) {
            continue;
        }

        key = StringUtils::toLowerCopy(key);

        if (key == "scheduler") {
            std::string val;
            if (iss >> val) {
                if (!val.empty() && val.front() == '"') {
                    val.erase(0, 1);
                }
                if (!val.empty() && val.back() == '"') {
                    val.pop_back();
                }
                temp.scheduler = StringUtils::toLowerCopy(val);
            }
        } else {
            int64_t val64 = 0;
            if (iss >> val64) {
                val64 = std::clamp<int64_t>(val64, 0, static_cast<int64_t>(std::numeric_limits<uint32_t>::max()));
                const uint32_t uval = static_cast<uint32_t>(val64);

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

    outCfg = sanitize(temp);
    return true;
}

bool ConfigLoader::save(const Config& cfg, const std::string& path) {
    const Config clean = sanitize(cfg);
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
    return file.good();
}

Config ConfigLoader::sanitize(Config cfg) {
    return ConfigTypes::sanitize(std::move(cfg));
}
