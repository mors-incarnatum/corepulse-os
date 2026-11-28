#include "kernel/CommandGenerator.h"
#include "kernel/Commands.h"
#include "common/StringUtils.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace {

bool hasTopLevelComma(const std::string& argsStr) {
    int bracketDepth = 0;
    int parenDepth = 0;
    bool inQuotes = false;
    bool escaped = false;
    for (char c : argsStr) {
        if (inQuotes) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') inQuotes = false;
        } else {
            if (c == '"') inQuotes = true;
            else if (c == '[') ++bracketDepth;
            else if (c == ']' && bracketDepth > 0) --bracketDepth;
            else if (c == '(') ++parenDepth;
            else if (c == ')' && parenDepth > 0) --parenDepth;
            else if (c == ',' && bracketDepth == 0 && parenDepth == 0) return true;
        }
    }
    return false;
}

std::vector<std::string> splitArgs(const std::string& argsStr) {
    std::vector<std::string> args;
    const bool splitByComma = hasTopLevelComma(argsStr);
    int bracketDepth = 0;
    int parenDepth = 0;
    bool inQuotes = false;
    bool escaped = false;
    std::string current;

    for (char c : argsStr) {
        if (inQuotes) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') inQuotes = false;
            current += c;
            continue;
        }

        if (c == '"') {
            inQuotes = true;
            current += c;
        } else if (c == '[') {
            ++bracketDepth;
            current += c;
        } else if (c == ']') {
            if (bracketDepth > 0) --bracketDepth;
            current += c;
        } else if (c == '(') {
            ++parenDepth;
            current += c;
        } else if (c == ')') {
            if (parenDepth > 0) --parenDepth;
            current += c;
        } else if (bracketDepth == 0 && parenDepth == 0 &&
                   ((splitByComma && c == ',') || (!splitByComma && std::isspace(static_cast<unsigned char>(c))))) {
            std::string t = StringUtils::trim(current);
            if (!t.empty() || splitByComma) {
                args.push_back(t);
            }
            current.clear();
        } else {
            current += c;
        }
    }

    std::string t = StringUtils::trim(current);
    if (!t.empty()) {
        args.push_back(t);
    }
    return args;
}

bool hasBalancedWrapperParens(const std::string& s) {
    if (s.size() < 2 || s.front() != '(' || s.back() != ')') {
        return false;
    }
    int depth = 0;
    bool inQuotes = false;
    bool escaped = false;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (inQuotes) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') inQuotes = false;
            continue;
        }
        if (c == '"') {
            inQuotes = true;
        } else if (c == '(') {
            ++depth;
        } else if (c == ')') {
            --depth;
            if (depth == 0 && i + 1 < s.size()) {
                return false;
            }
            if (depth < 0) {
                return false;
            }
        }
    }
    return depth == 0;
}

} // namespace

CommandGenerator::CommandGenerator(std::shared_ptr<Process> proc, std::mt19937& gen,
                                   std::shared_ptr<MemoryManager> memMgr,
                                   std::shared_ptr<GlobalClock> clock)
    : proc_(std::move(proc)),
      gen_(gen),
      valDist_(0, 100),
      memMgr_(std::move(memMgr)),
      clock_(std::move(clock)) {
    if (proc_) {
        for (const auto& pair : proc_->getSymbolTable().snapshot()) {
            declaredVars_.insert(pair.first);
        }
    }
}

std::string CommandGenerator::getRandomOperand(const std::string& /*defaultVar*/) {
    if (gen_() % 2 == 0 || declaredVars_.empty()) {
        return std::to_string(valDist_(gen_));
    }
    auto it = declaredVars_.begin();
    std::advance(it, gen_() % declaredVars_.size());
    return *it;
}

std::shared_ptr<ICommand> CommandGenerator::createPrintCommand(const std::string& varName) {
    int pid = proc_ ? proc_->pid() : 0;
    if (varName.empty() || declaredVars_.empty()) {
        return std::make_shared<PrintCommand>(pid, "Hello from CSOPESY");
    }
    return std::make_shared<PrintCommand>(pid, "Value: ", varName);
}

std::shared_ptr<ICommand> CommandGenerator::createDeclareCommand(const std::string& varName) {
    int pid = proc_ ? proc_->pid() : 0;
    uint16_t val = static_cast<uint16_t>(valDist_(gen_));
    return std::make_shared<DeclareCommand>(pid, varName, val);
}

std::shared_ptr<ICommand> CommandGenerator::createAddCommand(const std::string& varName) {
    int pid = proc_ ? proc_->pid() : 0;
    return std::make_shared<AddCommand>(pid, varName, getRandomOperand("x"), getRandomOperand("y"));
}

std::shared_ptr<ICommand> CommandGenerator::createSubtractCommand(const std::string& varName) {
    int pid = proc_ ? proc_->pid() : 0;
    return std::make_shared<SubtractCommand>(pid, varName, getRandomOperand("x"), getRandomOperand("y"));
}

std::shared_ptr<ICommand> CommandGenerator::createSleepCommand() {
    int pid = proc_ ? proc_->pid() : 0;
    int ticks = 1 + static_cast<int>(gen_() % 5);
    return std::make_shared<SleepCommand>(pid, ticks, clock_);
}

std::shared_ptr<ICommand> CommandGenerator::createForCommand(int currentDepth) {
    int pid = proc_ ? proc_->pid() : 0;
    int iterations = 2 + static_cast<int>(gen_() % 3);
    int numSub = 1 + static_cast<int>(gen_() % 2);
    std::vector<std::shared_ptr<ICommand>> subCmds;
    for (int i = 0; i < numSub; ++i) {
        subCmds.push_back(generateCommand(currentDepth + 1));
    }
    return std::make_shared<ForCommand>(pid, iterations, std::move(subCmds));
}

std::shared_ptr<ICommand> CommandGenerator::createReadCommand() {
    int pid = proc_ ? proc_->pid() : 0;
    std::string destVar = declaredVars_.empty() ? "varA" : *declaredVars_.begin();
    uint32_t memSize = proc_ ? proc_->memorySize() : 1024;
    if (memSize < 2) memSize = 1024;
    uint32_t slots = std::max<uint32_t>(1u, memSize / 2);
    uint32_t addr = (gen_() % slots) * 2;
    std::ostringstream oss;
    oss << "0x" << std::hex << addr;
    return std::make_shared<ReadCommand>(pid, destVar, oss.str(), memMgr_);
}

std::shared_ptr<ICommand> CommandGenerator::createWriteCommand() {
    int pid = proc_ ? proc_->pid() : 0;
    uint32_t memSize = proc_ ? proc_->memorySize() : 1024;
    if (memSize < 2) memSize = 1024;
    uint32_t slots = std::max<uint32_t>(1u, memSize / 2);
    uint32_t addr = (gen_() % slots) * 2;
    std::ostringstream oss;
    oss << "0x" << std::hex << addr;
    return std::make_shared<WriteCommand>(pid, oss.str(), getRandomOperand("val"), memMgr_);
}

std::shared_ptr<ICommand> CommandGenerator::generateCommand(int currentDepth) {
    std::vector<CommandType> allowedTypes;
    if (declaredVars_.empty()) {
        allowedTypes.push_back(CommandType::DECLARE);
        allowedTypes.push_back(CommandType::PRINT);
        allowedTypes.push_back(CommandType::SLEEP);
    } else {
        allowedTypes.push_back(CommandType::PRINT);
        allowedTypes.push_back(CommandType::DECLARE);
        allowedTypes.push_back(CommandType::ADD);
        allowedTypes.push_back(CommandType::SUBTRACT);
        allowedTypes.push_back(CommandType::SLEEP);
        if (memMgr_ != nullptr) {
            allowedTypes.push_back(CommandType::READ);
            allowedTypes.push_back(CommandType::WRITE);
        }
    }
    if (currentDepth < 3) {
        allowedTypes.push_back(CommandType::FOR);
    }

    CommandType chosen = allowedTypes[gen_() % allowedTypes.size()];
    std::string varName = "var" + std::string(1, static_cast<char>('A' + (gen_() % 3)));

    switch (chosen) {
        case CommandType::PRINT:
            return createPrintCommand(declaredVars_.empty() ? "" : *declaredVars_.begin());
        case CommandType::DECLARE: {
            auto cmd = createDeclareCommand(varName);
            declaredVars_.insert(varName);
            return cmd;
        }
        case CommandType::ADD:
            return createAddCommand(declaredVars_.empty() ? "varA" : *declaredVars_.begin());
        case CommandType::SUBTRACT:
            return createSubtractCommand(declaredVars_.empty() ? "varA" : *declaredVars_.begin());
        case CommandType::SLEEP:
            return createSleepCommand();
        case CommandType::FOR:
            return createForCommand(currentDepth);
        case CommandType::READ:
            return createReadCommand();
        case CommandType::WRITE:
            return createWriteCommand();
    }
    return std::make_shared<PrintCommand>(proc_ ? proc_->pid() : 0, "fallback");
}

void CommandGenerator::populateInstructions(std::shared_ptr<Process>& proc, int count,
                                            std::shared_ptr<MemoryManager> memMgr,
                                            std::shared_ptr<GlobalClock> clock) {
    if (!proc) return;
    thread_local std::random_device rd;
    thread_local std::mt19937 gen(rd());
    CommandGenerator generator(proc, gen, std::move(memMgr), std::move(clock));

    for (int i = 0; i < count; ++i) {
        proc->addInstruction(generator.generateCommand(0));
    }
}

bool CommandGenerator::populateFromStrings(std::shared_ptr<Process>& proc,
                                           const std::vector<std::string>& instructionStrings,
                                           std::shared_ptr<MemoryManager> memMgr,
                                           std::shared_ptr<GlobalClock> clock,
                                           std::string& outError) {
    outError.clear();
    if (!proc) {
        outError = "Invalid process handle.";
        return false;
    }

    const int pid = proc->pid();
    std::vector<std::shared_ptr<ICommand>> parsedCommands;

    for (const auto& s : instructionStrings) {
        auto subStrs = splitSemicolonInstructions(s);
        for (const auto& sub : subStrs) {
            auto cmd = parseSingleInstruction(pid, sub, memMgr, clock, 0, outError);
            if (!cmd) {
                if (outError.empty()) {
                    outError = "Invalid instruction: " + sub;
                }
                return false;
            }
            parsedCommands.push_back(std::move(cmd));
        }
    }

    if (parsedCommands.empty()) {
        outError = "Invalid command: instruction count must be 1..50.";
        return false;
    }

    for (auto& cmd : parsedCommands) {
        proc->addInstruction(std::move(cmd));
    }
    return true;
}

std::vector<std::string> CommandGenerator::splitSemicolonInstructions(const std::string& rawBlock) {
    std::vector<std::string> result;
    int bracketDepth = 0;
    int parenDepth = 0;
    bool inQuotes = false;
    bool escaped = false;

    std::string current;
    for (size_t i = 0; i < rawBlock.size(); ++i) {
        const char c = rawBlock[i];
        if (inQuotes) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inQuotes = false;
            }
            current += c;
        } else {
            if (c == '"') {
                inQuotes = true;
                current += c;
            } else if (c == '[') {
                ++bracketDepth;
                current += c;
            } else if (c == ']') {
                if (bracketDepth > 0) --bracketDepth;
                current += c;
            } else if (c == '(') {
                ++parenDepth;
                current += c;
            } else if (c == ')') {
                if (parenDepth > 0) --parenDepth;
                current += c;
            } else if (c == ';' && bracketDepth == 0 && parenDepth == 0) {
                std::string trimmed = StringUtils::trim(current);
                if (!trimmed.empty()) {
                    result.push_back(std::move(trimmed));
                }
                current.clear();
            } else {
                current += c;
            }
        }
    }
    std::string trimmed = StringUtils::trim(current);
    if (!trimmed.empty()) {
        result.push_back(std::move(trimmed));
    }
    return result;
}

std::shared_ptr<ICommand> CommandGenerator::parseSingleInstruction(
    int pid,
    const std::string& instrStr,
    std::shared_ptr<MemoryManager> memMgr,
    std::shared_ptr<GlobalClock> clock,
    int depth,
    std::string& outError) {

    const std::string s = StringUtils::trim(instrStr);
    if (s.empty()) {
        outError = "Empty instruction.";
        return nullptr;
    }

    size_t idx = 0;
    while (idx < s.size() && !std::isspace(static_cast<unsigned char>(s[idx])) && s[idx] != '(' && s[idx] != '[') {
        ++idx;
    }
    const std::string ukw = StringUtils::toUpperCopy(s.substr(0, idx));
    std::string rest = StringUtils::trim(s.substr(idx));

    if (hasBalancedWrapperParens(rest)) {
        rest = StringUtils::trim(rest.substr(1, rest.size() - 2));
    }

    if (ukw == "PRINT") {
        return PrintCommand::parse(pid, instrStr);
    }
    if (ukw == "DECLARE") {
        auto args = splitArgs(rest);
        if (args.empty() || args[0].empty()) {
            outError = "DECLARE requires at least a variable name.";
            return nullptr;
        }
        uint16_t initVal = 0;
        if (args.size() > 1 && !args[1].empty()) {
            try {
                const unsigned long parsed = std::stoul(args[1]);
                initVal = static_cast<uint16_t>(std::min<unsigned long>(parsed, 65535ul));
            } catch (...) {
                outError = "Invalid initial value in DECLARE: " + args[1];
                return nullptr;
            }
        }
        return std::make_shared<DeclareCommand>(pid, args[0], initVal);
    }
    if (ukw == "ADD") {
        auto args = splitArgs(rest);
        if (args.size() < 3) {
            outError = "ADD requires 3 arguments: ADD <dest> <op1> <op2>.";
            return nullptr;
        }
        return std::make_shared<AddCommand>(pid, args[0], args[1], args[2]);
    }
    if (ukw == "SUBTRACT" || ukw == "SUB") {
        auto args = splitArgs(rest);
        if (args.size() < 3) {
            outError = "SUBTRACT requires 3 arguments: SUBTRACT <dest> <op1> <op2>.";
            return nullptr;
        }
        return std::make_shared<SubtractCommand>(pid, args[0], args[1], args[2]);
    }
    if (ukw == "SLEEP") {
        if (rest.empty()) {
            outError = "SLEEP requires a tick count.";
            return nullptr;
        }
        try {
            size_t pos = 0;
            const int ticks = std::stoi(rest, &pos);
            if (pos != rest.size() || ticks < 0) {
                outError = "Invalid tick count in SLEEP: " + rest;
                return nullptr;
            }
            return std::make_shared<SleepCommand>(pid, ticks, std::move(clock));
        } catch (...) {
            outError = "Invalid tick count in SLEEP: " + rest;
            return nullptr;
        }
    }
    if (ukw == "READ") {
        auto args = splitArgs(rest);
        if (args.size() < 2) {
            outError = "READ requires 2 arguments: READ <var> <hex_address>.";
            return nullptr;
        }
        return std::make_shared<ReadCommand>(pid, args[0], args[1], std::move(memMgr));
    }
    if (ukw == "WRITE") {
        auto args = splitArgs(rest);
        if (args.size() < 2) {
            outError = "WRITE requires 2 arguments: WRITE <hex_address> <value>.";
            return nullptr;
        }
        return std::make_shared<WriteCommand>(pid, args[0], args[1], std::move(memMgr));
    }
    if (ukw == "FOR") {
        if (depth >= 3) {
            outError = "FOR loop nesting depth exceeded (max 3).";
            return nullptr;
        }
        auto args = splitArgs(rest);
        std::string bodyStr;
        int repeats = -1;
        for (const auto& arg : args) {
            if (!arg.empty() && (arg.front() == '[' || arg.front() == '(')) {
                bodyStr = arg;
            } else {
                try {
                    size_t pos = 0;
                    int parsed = std::stoi(arg, &pos);
                    if (pos == arg.size() && parsed >= 0) {
                        repeats = parsed;
                    } else if (bodyStr.empty()) {
                        bodyStr = arg;
                    }
                } catch (...) {
                    if (bodyStr.empty()) bodyStr = arg;
                }
            }
        }
        if (bodyStr.size() >= 2 && bodyStr.front() == '[' && bodyStr.back() == ']') {
            bodyStr = bodyStr.substr(1, bodyStr.size() - 2);
        }
        if (bodyStr.empty() || repeats < 0) {
            outError = "FOR requires [<instructions>] and iteration count.";
            return nullptr;
        }

        std::vector<std::shared_ptr<ICommand>> subCmds;
        auto subInstructions = splitSemicolonInstructions(bodyStr);
        if (subInstructions.empty()) {
            outError = "FOR body cannot be empty.";
            return nullptr;
        }
        for (const auto& subIns : subInstructions) {
            auto subCmd = parseSingleInstruction(pid, subIns, memMgr, clock, depth + 1, outError);
            if (!subCmd) {
                return nullptr;
            }
            subCmds.push_back(std::move(subCmd));
        }
        return std::make_shared<ForCommand>(pid, repeats, std::move(subCmds));
    }

    outError = "Invalid command: unknown instruction '" + ukw + "'.";
    return nullptr;
}
