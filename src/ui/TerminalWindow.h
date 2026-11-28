#pragma once

#include "controller/CliCommandParser.h"
#include "ui/AWindow.h"
#include <array>
#include <deque>
#include <string>
#include <vector>

class TerminalWindow : public AWindow {
public:
    static constexpr size_t MAX_HISTORY_LINES = 2000;

    TerminalWindow(OSKernelController& controller, UIManager& uiManager);
    void draw() override;

    void executeExternalCommand(const std::string& commandLine);
    void attachToProcessScreen(const std::string& processName);

private:
    static int textEditCallbackStub(ImGuiInputTextCallbackData* data);
    int        handleTextEditCallback(ImGuiInputTextCallbackData* data);
    void       appendHistoryLine(std::string line);
    void       submitCommand(const std::string& cmdLine);

    std::deque<std::string>  historyLines_;
    std::vector<std::string> commandHistory_;
    int                      historyPos_        = -1;
    CliSessionState          session_{};
    std::array<char, 512>    inputBuf_{};
    bool                     scrollToBottom_    = false;
    bool                     reclaimInputFocus_ = false;
};
