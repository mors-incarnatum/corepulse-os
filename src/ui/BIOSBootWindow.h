#pragma once

#include "common/ConfigTypes.h"
#include "ui/AWindow.h"
#include <chrono>

class BIOSBootWindow : public AWindow {
public:
    BIOSBootWindow(OSKernelController& controller, UIManager& uiManager);
    void update(float deltaSeconds) override;
    void draw() override;

private:
    void completeBootAndTransition();

    std::chrono::steady_clock::time_point startTime_;
    Config                                bootCfg_{};
    bool                                  bootCompleted_ = false;
    bool                                  timerStarted_  = false;
};
