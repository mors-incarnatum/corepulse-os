#pragma once

#include "ui/AWindow.h"
#include <array>

class StartMenu : public AWindow {
public:
    StartMenu(OSKernelController& controller, UIManager& uiManager);
    void draw() override;

private:
    std::array<char, 128> quickFilterBuf_{};
};
