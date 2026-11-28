#pragma once

#include "AWindow.h"
#include "../kernel/ConfigHandler.h"
#include <string>

class ConfigWindow : public AWindow {
public:
    ConfigWindow();
    void draw() override;
    void reloadFromController();

private:
    Config      draftCfg_{};
    bool        loaded_        = false;
    int         schedulerIdx_  = 1; // 0 = fcfs, 1 = rr
    std::string statusMessage_;
    bool        statusIsError_ = false;
};
