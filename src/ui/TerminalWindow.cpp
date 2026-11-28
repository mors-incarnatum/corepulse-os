#include "ui/TerminalWindow.h"
#include "common/StringUtils.h"
#include "controller/OSKernelController.h"
#include "ui/UIManager.h"

TerminalWindow::TerminalWindow(OSKernelController& controller, UIManager& uiManager)
    : AWindow("Command Prompt", WindowLayer::Workspace, controller, uiManager) {
    appendHistoryLine("CSOPESY OS Emulator Terminal");
    appendHistoryLine("Type 'initialize', 'help', or use the quick toolbar above.");
    appendHistoryLine("");
}

void TerminalWindow::appendHistoryLine(std::string line) {
    if (historyLines_.size() >= MAX_HISTORY_LINES) {
        historyLines_.pop_front();
    }
    historyLines_.push_back(std::move(line));
}

void TerminalWindow::draw() {
    if (!isVisible_) {
        return;
    }

    const auto& snap = uiManager_.frameSnapshot();
    if (!session_.attachedProcess.empty() &&
        (!snap.initialized || session_.attachedEpoch != snap.kernelEpoch)) {
        session_.attachedProcess.clear();
        session_.attachedEpoch = 0;
        appendHistoryLine("[Session] Detached because kernel was re-initialized or shut down.");
        scrollToBottom_ = true;
    }

    ImGui::SetNextWindowSize(uiManager_.scale(ImVec2(760.0f, 480.0f)), ImGuiCond_FirstUseEver);
    applyPendingFocus();

    ScopedImGuiWindow win(windowName_.c_str(), &isVisible_);
    if (!win) {
        return;
    }

    if (ImGui::SmallButton("initialize"))      submitCommand("initialize");
    ImGui::SameLine();
    if (ImGui::SmallButton("screen -ls"))      submitCommand("screen -ls");
    ImGui::SameLine();
    if (ImGui::SmallButton("process-smi"))     submitCommand("process-smi");
    ImGui::SameLine();
    if (ImGui::SmallButton("vmstat"))          submitCommand("vmstat");
    ImGui::SameLine();
    if (ImGui::SmallButton("scheduler-start")) submitCommand("scheduler-start");
    ImGui::SameLine();
    if (ImGui::SmallButton("scheduler-stop"))  submitCommand("scheduler-stop");
    ImGui::SameLine();
    if (ImGui::SmallButton("report-util"))     submitCommand("report-util");
    ImGui::SameLine();
    if (ImGui::SmallButton("Clear"))           historyLines_.clear();

    if (!session_.attachedProcess.empty()) {
        ImGui::SameLine();
        if (ImGui::SmallButton("Open GUI Inspector")) {
            uiManager_.openProcessInspector(session_.attachedProcess);
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Detach (exit)")) {
            submitCommand("exit");
        }
    }

    ImGui::Separator();

    const float footerHeight = ImGui::GetStyle().ItemSpacing.y + ImGui::GetFrameHeightWithSpacing();
    if (ImGui::BeginChild("TerminalScrollRegion", ImVec2(0.0f, -footerHeight),
                          ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
        for (const auto& line : historyLines_) {
            if (line.rfind("root:\\>", 0) == 0 || line.rfind("proc:", 0) == 0) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.40f, 0.90f, 0.60f, 1.0f));
                ImGui::TextUnformatted(line.c_str());
                ImGui::PopStyleColor();
            } else {
                bool isError = false;
                static constexpr const char* errKeywords[] = {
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
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.35f, 0.35f, 1.0f));
                    ImGui::TextUnformatted(line.c_str());
                    ImGui::PopStyleColor();
                } else {
                    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.90f, 0.90f, 0.90f, 1.0f));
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

    const std::string promptStr = session_.attachedProcess.empty()
        ? "root:\\> "
        : ("proc:" + session_.attachedProcess + "\\> ");
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(promptStr.c_str());
    ImGui::SameLine();

    ImGui::SetNextItemWidth(-1.0f);
    ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackHistory;

    if (reclaimInputFocus_) {
        ImGui::SetKeyboardFocusHere();
        reclaimInputFocus_ = false;
    }

    if (ImGui::InputText("##TerminalInput", inputBuf_.data(), inputBuf_.size(), flags,
                         &TerminalWindow::textEditCallbackStub, this)) {
        const std::string cmd(inputBuf_.data());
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
                --historyPos_;
            }
        } else if (data->EventKey == ImGuiKey_DownArrow) {
            if (historyPos_ != -1) {
                ++historyPos_;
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
    const std::string trimmed = StringUtils::trim(cmdLine);

    const std::string promptPrefix = session_.attachedProcess.empty()
        ? "root:\\> "
        : ("proc:" + session_.attachedProcess + "\\> ");
    appendHistoryLine(promptPrefix + trimmed);

    if (!trimmed.empty()) {
        if (commandHistory_.empty() || commandHistory_.back() != trimmed) {
            commandHistory_.push_back(trimmed);
        }
    }
    historyPos_ = -1;

    const CommandExecutionResult res = controller_.executeCliCommand(trimmed, session_);
    uiManager_.forceRefreshSnapshot();

    if (res.clearTerminal) {
        historyLines_.clear();
    }

    for (const auto& line : res.outputLines) {
        appendHistoryLine(line);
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
