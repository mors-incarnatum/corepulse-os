#pragma once

#include <cstdint>
#include <mutex>
#include <string>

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

class ConfigHandler {
public:
    static ConfigHandler& getInstance();

    ConfigHandler(const ConfigHandler&) = delete;
    ConfigHandler& operator=(const ConfigHandler&) = delete;

    bool   load(const std::string& path);
    bool   save(const Config& cfg, const std::string& path);
    void   setConfig(const Config& cfg);
    Config getConfig() const;

    static Config sanitize(Config cfg);
    static uint32_t nearestPowerOfTwo(uint32_t v, uint32_t minVal, uint32_t maxVal) noexcept;

private:
    ConfigHandler() = default;
    ~ConfigHandler() = default;

    Config             cfg_{};
    mutable std::mutex mtx_;
};
