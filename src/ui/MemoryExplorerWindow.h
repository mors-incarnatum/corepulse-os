#pragma once

#include "ui/AWindow.h"
#include <string>
#include <vector>

class MemoryExplorerWindow : public AWindow {
public:
    MemoryExplorerWindow(OSKernelController& controller, UIManager& uiManager);
    void update(float deltaSeconds) override;
    void draw() override;

private:
    void drawFrameGridTab();
    void drawVmstatTab();
    void drawBackingStoreTab();
    void drawUtilizationReportTab();
    void refreshDiskLogs();

    float                    logRefreshTimer_ = 0.0f;
    std::vector<std::string> backingStoreLines_;
    std::vector<std::string> reportLogLines_;
    std::string              lastExportStatus_;
};
