#pragma once

#include "ui/AWindow.h"
#include <array>
#include <cstdint>
#include <string>

class ProcessWindow : public AWindow {
public:
    ProcessWindow(OSKernelController& controller, UIManager& uiManager);
    void draw() override;

    void inspectByPid(int pid);
    void inspectByName(const std::string& processName);
    void openInspectorTab();
    void openCreatorTab();

private:
    void drawInspectorSection();
    void drawCreateProcessSection();

    int                    selectedPid_              = -1;
    std::string            selectedProcessName_;
    bool                   pendingSelectInspectorTab_ = false;
    bool                   focusCreatorTab_          = false;
    bool                   autoScrollLogs_           = true;

    std::array<char, 64>   newProcNameBuf_{};
    int                    memSizeIndex_             = 2; // 64, 128, 256, ...
    bool                   useCustomInstructions_    = false;
    std::array<char, 1024> customInstrBuf_{};
    std::string            statusMessage_;
    bool                   statusIsError_            = false;
};
