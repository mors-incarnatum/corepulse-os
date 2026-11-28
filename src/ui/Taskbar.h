#pragma once

#include "AWindow.h"
#include "GLTexture.h"

class Taskbar : public AWindow {
public:
    Taskbar();
    void draw() override;

private:
    void drawAppIcons();
    void drawOpenWindowPills();
    void drawSystemTray();

    GLTexture startBtnIcon_;
    GLTexture folderIcon_;
    GLTexture initIcon_;
    GLTexture startGenIcon_;
    GLTexture stopGenIcon_;
    GLTexture chartIcon_;
    GLTexture searchIcon_;
};
