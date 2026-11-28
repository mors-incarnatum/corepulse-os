#pragma once

#include "ui/AWindow.h"
#include <array>

class SearchWindow : public AWindow {
public:
    SearchWindow(OSKernelController& controller, UIManager& uiManager);
    void draw() override;

private:
    std::array<char, 128> queryBuf_{};
};
