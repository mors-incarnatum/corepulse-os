#pragma once

#include "AWindow.h"
#include "../kernel/ConfigHandler.h"
#include <chrono>

class BIOSBootWindow : public AWindow {
public:
    BIOSBootWindow();
    void update(float deltaSeconds) override;
    void draw() override;

private:
    void completeBootAndTransition();

    std::chrono::steady_clock::time_point startTime_;
    Config                                bootCfg_{};
    bool                                  bootCompleted_ = false;
    bool                                  timerStarted_  = false;
};
