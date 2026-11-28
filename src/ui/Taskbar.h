#pragma once

#include "ui/AWindow.h"

class Taskbar : public AWindow {
public:
    Taskbar(OSKernelController& controller, UIManager& uiManager);
    void draw() override;

private:
    void drawAppIcons();
    void drawOpenWindowPills();
    void drawSystemTray();
};
