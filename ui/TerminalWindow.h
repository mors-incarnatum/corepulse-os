#pragma once

#include "AWindow.h"
#include <array>
#include <string>
#include <vector>

class TerminalWindow : public AWindow {
public:
    TerminalWindow();
    void draw() override;

    void executeExternalCommand(const std::string& commandLine);
    void attachToProcessScreen(const std::string& processName);

private:
    static int textEditCallbackStub(ImGuiInputTextCallbackData* data);
    int        handleTextEditCallback(ImGuiInputTextCallbackData* data);
    void       submitCommand(const std::string& cmdLine);

    std::vector<std::string> historyLines_;
    std::vector<std::string> commandHistory_;
    int                      historyPos_       = -1;
    std::string              attachedProcess_;
    std::array<char, 512>    inputBuf_{};
    bool                     scrollToBottom_   = false;
    bool                     reclaimInputFocus_ = false;
};
