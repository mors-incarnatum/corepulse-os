#include "controller/CliCommandParser.h"
#include "controller/OSKernelController.h"
#include "common/StringUtils.h"

#include <sstream>

namespace {

void appendMultiline(std::vector<std::string>& out, const std::string& text) {
    std::istringstream stream(text);
    std::string line;
    while (std::getline(stream, line)) {
        out.push_back(std::move(line));
    }
}

} // namespace

CommandExecutionResult CliCommandParser::execute(const std::string& rawCommandLine,
                                                 CliSessionState& ioSession,
                                                 OSKernelController& controller) const {
    CommandExecutionResult res;
    std::istringstream iss(rawCommandLine);
    std::string cmd;
    iss >> cmd;

    const uint64_t currentEpoch = controller.kernelEpoch();
    if (!ioSession.attachedProcess.empty() &&
        (!controller.isInitialized() || ioSession.attachedEpoch != currentEpoch)) {
        ioSession.attachedProcess.clear();
        ioSession.attachedEpoch = 0;
        res.outputLines.push_back("Detached: kernel was re-initialized or shut down.");
        if (cmd.empty()) {
            return res;
        }
    }

    if (cmd.empty()) {
        return res;
    }

    // Attached process console mode
    if (!ioSession.attachedProcess.empty()) {
        const ProcessDetailSnapshot detail = controller.getProcessDetailByName(ioSession.attachedProcess);

        if (cmd == "exit") {
            ioSession.attachedProcess.clear();
            ioSession.attachedEpoch = 0;
            res.attachedProcessName.clear();
            res.outputLines.push_back("Detached from process.");
            return res;
        }
        if (cmd == "clear") {
            res.clearTerminal = true;
            res.attachedProcessName = ioSession.attachedProcess;
            return res;
        }
        if (cmd == "help") {
            res.attachedProcessName = ioSession.attachedProcess;
            res.outputLines.push_back("Available commands in process console: process-smi, clear, help, exit");
            return res;
        }
        if (cmd == "process-smi") {
            if (!detail.found) {
                res.outputLines.push_back("Attached process no longer exists.");
                ioSession.attachedProcess.clear();
                ioSession.attachedEpoch = 0;
                return res;
            }
            res.attachedProcessName = ioSession.attachedProcess;
            const auto& s = detail.summary;
            if (s.hasMemoryError) {
                std::ostringstream oss;
                oss << "Process " << s.name
                    << " shut down due to memory access violation error that occurred at "
                    << s.memoryErrorTime << ". "
                    << s.memoryErrorAddress << " invalid.";
                res.outputLines.push_back(oss.str());
                return res;
            }

            res.outputLines.push_back("Process name: " + s.name);
            res.outputLines.push_back("ID: " + std::to_string(s.pid));
            res.outputLines.push_back("");
            res.outputLines.push_back("Logs:");
            for (const auto& log : detail.outputLogs) {
                res.outputLines.push_back(log);
            }
            res.outputLines.push_back("");

            if (s.state == ProcessState::TERMINATED) {
                res.outputLines.push_back("Finished!");
            } else {
                res.outputLines.push_back("Current instruction line: " + std::to_string(s.currentLine));
                res.outputLines.push_back("Lines of code: " + std::to_string(s.totalLines));
            }
            return res;
        }

        res.attachedProcessName = ioSession.attachedProcess;
        res.outputLines.push_back("Unknown command in process console. Type 'help' or 'exit'.");
        return res;
    }

    // Root mode
    if (cmd == "exit") {
        res.exitRequested = true;
        return res;
    }
    if (cmd == "clear") {
        res.clearTerminal = true;
        return res;
    }
    if (cmd == "help") {
        res.outputLines.push_back("Available Commands:");
        res.outputLines.push_back("  initialize");
        res.outputLines.push_back("  screen -s <name> [<memSize>]");
        res.outputLines.push_back("  screen -c <name> [<memSize>] \"<instructions>\"");
        res.outputLines.push_back("  screen -r <name>");
        res.outputLines.push_back("  screen -ls");
        res.outputLines.push_back("  scheduler-start | scheduler-test");
        res.outputLines.push_back("  scheduler-stop");
        res.outputLines.push_back("  process-smi");
        res.outputLines.push_back("  vmstat");
        res.outputLines.push_back("  report-util");
        res.outputLines.push_back("  clear");
        res.outputLines.push_back("  help");
        res.outputLines.push_back("  exit");
        return res;
    }
    if (cmd == "initialize") {
        if (controller.initializeSystem()) {
            res.outputLines.push_back("System initialized successfully.");
        } else {
            res.outputLines.push_back("Failed to initialize system.");
        }
        return res;
    }

    if (!controller.isInitialized()) {
        res.outputLines.push_back("System not initialized. Please run 'initialize' first.");
        return res;
    }

    if (cmd == "scheduler-start" || cmd == "scheduler-test") {
        if (controller.startBatchGenerator()) {
            res.outputLines.push_back("Scheduler background generation started.");
        } else {
            res.outputLines.push_back("Scheduler background generation is already running.");
        }
    } else if (cmd == "scheduler-stop") {
        if (controller.stopBatchGenerator()) {
            res.outputLines.push_back("Scheduler background generation stopped.");
        } else {
            res.outputLines.push_back("Scheduler background generation is not running.");
        }
    } else if (cmd == "report-util") {
        std::string absPath;
        if (controller.exportUtilizationReport("", absPath)) {
            res.outputLines.push_back("Report generated at " + absPath + "!");
        } else {
            res.outputLines.push_back("Failed to generate report.");
        }
    } else if (cmd == "process-smi") {
        appendMultiline(res.outputLines, controller.generateProcessSmiReport());
    } else if (cmd == "vmstat") {
        appendMultiline(res.outputLines, controller.generateVmstatReport());
    } else if (cmd == "screen") {
        std::string flag, name;
        iss >> flag;

        if (flag == "-ls") {
            appendMultiline(res.outputLines, controller.generateScreenLsReport());
        } else if (flag == "-s") {
            if (iss >> name) {
                const Config activeCfg = controller.getActiveConfig();
                uint32_t memSize = activeCfg.minMemPerProc;
                std::string memTok;
                if (iss >> memTok) {
                    if (!StringUtils::parseStrictUint32(memTok, memSize) ||
                        !ConfigTypes::isValidProcessMemorySize(memSize, activeCfg.maxOverallMem)) {
                        res.outputLines.push_back("Invalid memory allocation");
                        return res;
                    }
                }

                std::string msg;
                if (controller.createProcess(name, memSize, msg)) {
                    ioSession.attachedProcess = name;
                    ioSession.attachedEpoch = controller.kernelEpoch();
                    res.attachedProcessName = name;
                    res.outputLines.push_back("Attached to process " + name);
                } else {
                    res.outputLines.push_back(msg);
                }
            } else {
                res.outputLines.push_back("Usage: screen -s <name> [<memSize>]");
            }
        } else if (flag == "-c") {
            if (!(iss >> name)) {
                res.outputLines.push_back("Usage: screen -c <name> [<memSize>] \"<instructions>\"");
                return res;
            }

            std::string remaining;
            std::getline(iss, remaining);
            remaining = StringUtils::trim(remaining);

            const Config activeCfg = controller.getActiveConfig();
            uint32_t memSize = activeCfg.minMemPerProc;
            if (!remaining.empty() && remaining.front() != '"') {
                std::istringstream remStream(remaining);
                std::string memTok;
                if (!(remStream >> memTok)) {
                    res.outputLines.push_back("Usage: screen -c <name> [<memSize>] \"<instructions>\"");
                    return res;
                }
                if (!StringUtils::parseStrictUint32(memTok, memSize) ||
                    !ConfigTypes::isValidProcessMemorySize(memSize, activeCfg.maxOverallMem)) {
                    res.outputLines.push_back("Invalid memory allocation");
                    return res;
                }
                std::getline(remStream, remaining);
                remaining = StringUtils::trim(remaining);
            }

            if (remaining.size() < 2 || remaining.front() != '"' || remaining.back() != '"') {
                res.outputLines.push_back("Usage: screen -c <name> [<memSize>] \"<instructions>\"");
                return res;
            }
            const std::string instrString = remaining.substr(1, remaining.size() - 2);

            std::string msg;
            if (controller.createProcessFromRawString(name, memSize, instrString, msg)) {
                ioSession.attachedProcess = name;
                ioSession.attachedEpoch = controller.kernelEpoch();
                res.attachedProcessName = name;
                res.outputLines.push_back("Attached to process " + name);
            } else {
                res.outputLines.push_back(msg);
            }
        } else if (flag == "-r") {
            if (iss >> name) {
                const ProcessDetailSnapshot detail = controller.getProcessDetailByName(name);
                if (!detail.found) {
                    res.outputLines.push_back("Process " + name + " not found.");
                } else if (detail.summary.hasMemoryError) {
                    std::ostringstream oss;
                    oss << "Process " << detail.summary.name
                        << " shut down due to memory access violation error that occurred at "
                        << detail.summary.memoryErrorTime << ". "
                        << detail.summary.memoryErrorAddress << " invalid.";
                    res.outputLines.push_back(oss.str());
                } else {
                    ioSession.attachedProcess = name;
                    ioSession.attachedEpoch = controller.kernelEpoch();
                    res.attachedProcessName = name;
                    res.outputLines.push_back("Attached to process " + name);
                }
            } else {
                res.outputLines.push_back("Usage: screen -r <name>");
            }
        } else {
            res.outputLines.push_back("Usage: screen [-s <name> <memSize> | -c <name> <memSize> \"<instructions>\" | -r <name> | -ls]");
        }
    } else {
        res.outputLines.push_back("Unknown command: " + cmd);
    }

    return res;
}
