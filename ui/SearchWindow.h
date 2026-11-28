#pragma once

#include "AWindow.h"
#include <array>

class SearchWindow : public AWindow {
public:
    SearchWindow();
    void draw() override;

private:
    std::array<char, 128> queryBuf_{};
};
