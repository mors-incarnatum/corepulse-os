#pragma once

#include "ui/AWindow.h"

class Desktop : public AWindow {
public:
    Desktop(OSKernelController& controller, UIManager& uiManager);
    void draw() override;

private:
    void drawDesktopIcons();
    void drawSystemMonitorHUD();
    void drawClockOverlay();
};
