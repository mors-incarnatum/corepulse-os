#pragma once

#include "common/ConfigTypes.h"
#include <string>

class ConfigLoader {
public:
    static bool   load(const std::string& path, Config& outCfg);
    static bool   save(const Config& cfg, const std::string& path);
    static Config sanitize(Config cfg);
};
