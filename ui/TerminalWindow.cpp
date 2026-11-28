#include "TerminalWindow.h"
#include "UIConfig.h"
#include "UIManager.h"
#include "../controller/OSKernelController.h"

#include <algorithm>
#include <cctype>

TerminalWindow::TerminalWindow()
    : AWindow("Command Prompt", WindowLayer::Workspace) {
    historyLines_.push_back("CSOPESY OS Emulator Terminal");
    historyLines_.push_back("Type 'initialize', 'help', or use the quick toolbar above.");
    historyLines_.push_back("");
}

void TerminalWindow::draw() {
    if (!isVisible_) {
        return;
    }

    ImGui::SetNextWindowSize(UIConfig::scale(ImVec2(760.0f, 480.0f)), ImGuiCond_FirstUseEver);
    applyPendingFocus();

    ScopedImGuiWindow win(windowName_.c_str(), &isVisible_);
    if (!win) {
        return;
    }

    // Quick-command toolbar row
    if (ImGui::SmallButton("initialize")) {
        submitCommand("initialize");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("screen -ls")) {
        submitCommand("screen -ls");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("process-smi")) {
        submitCommand("process-smi");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("vmstat")) {
        submitCommand("vmstat");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("scheduler-start")) {
        submitCommand("scheduler-start");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("scheduler-stop")) {
        submitCommand("scheduler-stop");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("report-util")) {
        submitCommand("report-util");
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear")) {
        historyLines_.clear();
    }

    if (!attachedProcess_.empty()) {
        ImGui::SameLine();
        if (ImGui::SmallButton("Open GUI Inspector")) {
            UIManager::getInstance().openProcessInspector(attachedProcess_);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Detach (exit)")) {
            submitCommand("exit");
        }
    }

    ImGui::Separator();

    // Scrollable terminal history child region
    float footerHeight = ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeightWithSpacing();
    if (ImGui::BeginChild("TerminalScrollRegion", ImVec2(0.0f, -footerHeight), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
        for (const auto& line : historyLines_) {
            // Color coding
            if (line.rfind("root:\\>", 0) == 0 || line.rfind("proc:", 0) == 0) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.40f, 0.90f, 0.60f, 1.0f)); // Bright green/cyan
                ImGui::TextUnformatted(line.c_str());
                ImGui::PopStyleColor();
            } else {
                // Check for error/violation keywords
                bool isError = false;
                const char* errKeywords[] = {
                    "Error", "error", "ERROR", "MEMORY_ERROR",
                    "violation", "Violation", "Invalid", "not found", "Failed"
                };
                for (const char* kw : errKeywords) {
                    if (line.find(kw) != std::string::npos) {
                        isError = true;
                        break;
                    }
                }

                if (isError) {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.35f, 0.35f, 1.0f)); // Red
                    ImGui::TextUnformatted(line.c_str());
                    ImGui::PopStyleColor();
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.90f, 0.90f, 0.90f, 1.0f)); // Light gray/white
                    ImGui::TextUnformatted(line.c_str());
                    ImGui::PopStyleColor();
                }
            }
        }

        if (scrollToBottom_ || (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())) {
            ImGui::SetScrollHereY(1.0f);
            scrollToBottom_ = false;
        }
    }
    ImGui::EndChild();

    ImGui::Separator();

    // Prompt prefix label + InputText
    std::string promptStr = attachedProcess_.empty() ? "root:\\> " : ("proc:" + attachedProcess_ + "\\> ");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(promptStr.c_str());
    ImGui::SameLine();

    ImGui::SetNextItemWidth(-1.0f);
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackHistory;

    if (reclaimInputFocus_) {
        ImGui::SetKeyboardFocusHere();
        reclaimInputFocus_ = false;
    }

    if (ImGui::InputText("##TerminalInput", inputBuf_.data(), inputBuf_.size(), flags, &TerminalWindow::textEditCallbackStub, this)) {
        std::string cmd(inputBuf_.data());
        inputBuf_[0] = '\0';
        submitCommand(cmd);
        reclaimInputFocus_ = true;
    }
}

int TerminalWindow::textEditCallbackStub(ImGuiInputTextCallbackData* data) {
    auto* terminal = static_cast<TerminalWindow*>(data->UserData);
    return terminal->handleTextEditCallback(data);
}

int TerminalWindow::handleTextEditCallback(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackHistory) {
        const int oldPos = historyPos_;
        if (data->EventKey == ImGuiKey_UpArrow) {
            if (historyPos_ == -1) {
                if (!commandHistory_.empty()) {
                    historyPos_ = static_cast<int>(commandHistory_.size()) - 1;
                }
            } else if (historyPos_ > 0) {
                historyPos_--;
            }
        } else if (data->EventKey == ImGuiKey_DownArrow) {
            if (historyPos_ != -1) {
                historyPos_++;
                if (historyPos_ >= static_cast<int>(commandHistory_.size())) {
                    historyPos_ = -1;
                }
            }
        }

        if (historyPos_ != oldPos) {
            data->DeleteChars(0, data->BufTextLen);
            if (historyPos_ >= 0 && historyPos_ < static_cast<int>(commandHistory_.size())) {
                data->InsertChars(0, commandHistory_[historyPos_].c_str());
            }
        }
    }
    return 0;
}

void TerminalWindow::submitCommand(const std::string& cmdLine) {
    // Trim leading/trailing whitespace
    auto startIt = std::find_if(cmdLine.begin(), cmdLine.end(), [](unsigned char ch) {
        return !std::isspace(ch);
    });
    auto endIt = std::find_if(cmdLine.rbegin(), cmdLine.rend(), [](unsigned char ch) {
        return !std::isspace(ch);
    }).base();

    std::string trimmed = (startIt < endIt) ? std::string(startIt, endIt) : std::string();

    std::string promptPrefix = attachedProcess_.empty() ? "root:\\> " : ("proc:" + attachedProcess_ + "\\> ");
    historyLines_.push_back(promptPrefix + trimmed);

    if (!trimmed.empty()) {
        if (commandHistory_.empty() || commandHistory_.back() != trimmed) {
            commandHistory_.push_back(trimmed);
        }
    }
    historyPos_ = -1;

    CommandExecutionResult res = OSKernelController::getInstance().executeCliCommand(trimmed, attachedProcess_);

    if (res.clearTerminal) {
        historyLines_.clear();
    }

    for (const auto& line : res.outputLines) {
        historyLines_.push_back(line);
    }

    if (res.exitRequested) {
        hide();
    }

    scrollToBottom_ = true;
}

void TerminalWindow::executeExternalCommand(const std::string& commandLine) {
    show();
    submitCommand(commandLine);
}

void TerminalWindow::attachToProcessScreen(const std::string& processName) {
    show();
    if (!processName.empty()) {
        submitCommand("screen -r " + processName);
    }
}
