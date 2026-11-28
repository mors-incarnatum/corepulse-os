#pragma once

#include "AWindow.h"
#include <array>

class StartMenu : public AWindow {
public:
    StartMenu();
    void draw() override;

private:
    std::array<char, 128> quickFilterBuf_{};
};
