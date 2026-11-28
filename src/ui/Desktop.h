#pragma once

#include "AWindow.h"
#include "GLTexture.h"

class Desktop : public AWindow {
public:
    Desktop();
    void draw() override;

private:
    void drawDesktopIcons();
    void drawSystemMonitorHUD();
    void drawClockOverlay();

    GLTexture wallpaperTexture_;
    GLTexture folderIcon_;
    GLTexture chartIcon_;
    GLTexture initIcon_;
    GLTexture searchIcon_;
};
