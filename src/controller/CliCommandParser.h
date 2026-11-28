#pragma once

#include <cstdint>
#include <string>
#include <vector>

class OSKernelController;

struct CliSessionState {
    std::string attachedProcess;
    uint64_t    attachedEpoch = 0;
};

struct CommandExecutionResult {
    std::vector<std::string> outputLines;
    bool                     clearTerminal = false;
    bool                     exitRequested = false;
    std::string              attachedProcessName;
};

class CliCommandParser {
public:
    CommandExecutionResult execute(const std::string& rawCommandLine,
                                   CliSessionState& ioSession,
                                   OSKernelController& controller) const;
};
