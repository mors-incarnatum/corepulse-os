#include "CommandGenerator.h"
#include "Commands.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>

// Constructor for CommandGenerator helper
CommandGenerator::CommandGenerator(std::shared_ptr<Process> proc, std::mt19937& gen,
                                   std::shared_ptr<MemoryManager> memMgr)
    : proc_(std::move(proc)),
      gen_(gen),
      valDist_(0, 100),
      memMgr_(std::move(memMgr)) {
    if (proc_) {
        for (const auto& pair : proc_->getSymbolTable().snapshot()) {
            declaredVars_.insert(pair.first);
        }
    }
}

bool CommandGenerator::requiresDeclaredVariable(CommandType type) const noexcept {
    switch (type) {
        case CommandType::DECLARE:
        case CommandType::PRINT:
        case CommandType::SLEEP:
        case CommandType::FOR:
        case CommandType::READ:
        case CommandType::WRITE:
            return false;
        case CommandType::ADD:
        case CommandType::SUBTRACT:
            return true;
    }
    return false;
}

std::string CommandGenerator::getRandomOperand(const std::string& defaultVar) {
    if (gen_() % 2 == 0 || declaredVars_.empty()) {
        return std::to_string(valDist_(gen_));
    } else {
        auto it = declaredVars_.begin();
        std::advance(it, gen_() % declaredVars_.size());
        return *it;
    }
}

std::shared_ptr<ICommand> CommandGenerator::createPrintCommand(const std::string& varName) {
    int pid = proc_ ? proc_->pid() : 0;
    if (varName.empty() || declaredVars_.empty()) {
        return std::make_shared<PrintCommand>(pid, "Hello from CSOPESY");
    } else {
        return std::make_shared<PrintCommand>(pid, "Value: ", varName);
    }
}

std::shared_ptr<ICommand> CommandGenerator::createDeclareCommand(const std::string& varName) {
    int pid = proc_ ? proc_->pid() : 0;
    uint16_t val = static_cast<uint16_t>(valDist_(gen_));
    return std::make_shared<DeclareCommand>(pid, varName, val);
}

std::shared_ptr<ICommand> CommandGenerator::createAddCommand(const std::string& varName) {
    int pid = proc_ ? proc_->pid() : 0;
    std::string op1 = getRandomOperand("x");
    std::string op2 = getRandomOperand("y");
    return std::make_shared<AddCommand>(pid, varName, op1, op2);
}

std::shared_ptr<ICommand> CommandGenerator::createSubtractCommand(const std::string& varName) {
    int pid = proc_ ? proc_->pid() : 0;
    std::string op1 = getRandomOperand("x");
    std::string op2 = getRandomOperand("y");
    return std::make_shared<SubtractCommand>(pid, varName, op1, op2);
}

std::shared_ptr<ICommand> CommandGenerator::createSleepCommand() {
    int pid = proc_ ? proc_->pid() : 0;
    int ticks = 1 + (gen_() % 5);
    return std::make_shared<SleepCommand>(pid, ticks);
}

std::shared_ptr<ICommand> CommandGenerator::createForCommand(int currentDepth) {
    int pid = proc_ ? proc_->pid() : 0;
    int iterations = 2 + (gen_() % 3);
    int numSub = 1 + (gen_() % 2);
    std::vector<std::shared_ptr<ICommand>> subCmds;
    for (int i = 0; i < numSub; ++i) {
        subCmds.push_back(generateCommand(currentDepth + 1));
    }
    return std::make_shared<ForCommand>(pid, iterations, subCmds);
}

std::shared_ptr<ICommand> CommandGenerator::createReadCommand() {
    int pid = proc_ ? proc_->pid() : 0;
    std::string destVar = "varA";
    if (!declaredVars_.empty()) {
        destVar = *declaredVars_.begin();
    }
    uint32_t memSize = proc_ ? proc_->memorySize() : 1024;
    if (memSize == 0) memSize = 1024;
    uint32_t slots = std::max<uint32_t>(1u, memSize / 2);
    uint32_t addr = (gen_() % slots) * 2; // aligned
    std::ostringstream oss;
    oss << "0x" << std::hex << addr;
    return std::make_shared<ReadCommand>(pid, destVar, oss.str(), memMgr_);
}

std::shared_ptr<ICommand> CommandGenerator::createWriteCommand() {
    int pid = proc_ ? proc_->pid() : 0;
    uint32_t memSize = proc_ ? proc_->memorySize() : 1024;
    if (memSize == 0) memSize = 1024;
    uint32_t slots = std::max<uint32_t>(1u, memSize / 2);
    uint32_t addr = (gen_() % slots) * 2; // aligned
    std::ostringstream oss;
    oss << "0x" << std::hex << addr;
    std::string valToken = getRandomOperand("val");
    return std::make_shared<WriteCommand>(pid, oss.str(), valToken, memMgr_);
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
                                 std::shared_ptr<MemoryManager> memMgr) {
    if (!proc) return;
    thread_local std::random_device rd;
    thread_local std::mt19937 gen(rd());
    CommandGenerator generator(proc, gen, memMgr);

    for (int i = 0; i < count; ++i) {
        proc->addInstruction(generator.generateCommand(0));
    }
}

void CommandGenerator::populateFromStrings(std::shared_ptr<Process>& proc,
                                const std::vector<std::string>& instructionStrings,
                                std::shared_ptr<MemoryManager> memMgr) {
    if (!proc) return;
    int pid = proc->pid();
    for (const auto& s : instructionStrings) {
        auto subStrs = splitSemicolonInstructions(s);
        for (const auto& sub : subStrs) {
            auto cmd = parseSingleInstruction(pid, sub, memMgr, 0);
            if (cmd) {
                proc->addInstruction(cmd);
            }
        }
    }
}

std::vector<std::string> CommandGenerator::splitSemicolonInstructions(const std::string& rawBlock) {
    std::vector<std::string> result;
    int bracketDepth = 0;
    int parenDepth = 0;
    bool inQuotes = false;
    bool escaped = false;

    std::string current = "";
    for (size_t i = 0; i < rawBlock.size(); ++i) {
        char c = rawBlock[i];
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
                bracketDepth++;
                current += c;
            } else if (c == ']') {
                if (bracketDepth > 0) bracketDepth--;
                current += c;
            } else if (c == '(') {
                parenDepth++;
                current += c;
            } else if (c == ')') {
                if (parenDepth > 0) parenDepth--;
                current += c;
            } else if (c == ';' && bracketDepth == 0 && parenDepth == 0) {
                // Trim current and push if not empty
                std::string trimmed = current;
                while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.front()))) trimmed.erase(trimmed.begin());
                while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.back()))) trimmed.pop_back();
                if (!trimmed.empty()) {
                    result.push_back(trimmed);
                }
                current.clear();
            } else {
                current += c;
            }
        }
    }
    std::string trimmed = current;
    while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.front()))) trimmed.erase(trimmed.begin());
    while (!trimmed.empty() && std::isspace(static_cast<unsigned char>(trimmed.back()))) trimmed.pop_back();
    if (!trimmed.empty()) {
        result.push_back(trimmed);
    }
    return result;
}

namespace {

std::string trimWhitespace(const std::string& str) {
    size_t first = 0;
    while (first < str.size() && std::isspace(static_cast<unsigned char>(str[first]))) {
        ++first;
    }
    size_t last = str.size();
    while (last > first && std::isspace(static_cast<unsigned char>(str[last - 1]))) {
        --last;
    }
    return str.substr(first, last - first);
}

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

// Helper to split arguments by top-level comma (if present) or top-level whitespace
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
            std::string t = trimWhitespace(current);
            if (!t.empty() || splitByComma) {
                args.push_back(t);
            }
            current.clear();
        } else {
            current += c;
        }
    }

    std::string t = trimWhitespace(current);
    if (!t.empty()) {
        args.push_back(t);
    }
    return args;
}

} // namespace

std::shared_ptr<ICommand> CommandGenerator::parseSingleInstruction(
    int pid,
    const std::string& instrStr,
    std::shared_ptr<MemoryManager> memMgr,
    int depth) {

    std::string s = trimWhitespace(instrStr);
    if (s.empty()) return nullptr;

    // Extract command keyword
    size_t idx = 0;
    while (idx < s.size() && !std::isspace(static_cast<unsigned char>(s[idx])) && s[idx] != '(' && s[idx] != '[') {
        ++idx;
    }
    std::string ukw = s.substr(0, idx);
    for (auto& c : ukw) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }

    std::string rest = trimWhitespace(s.substr(idx));

    // Only unwrap outer (...) when wrapped in matching outer parentheses
    if (rest.size() >= 2 && rest.front() == '(' && rest.back() == ')') {
        rest = trimWhitespace(rest.substr(1, rest.size() - 2));
    }

    if (ukw == "PRINT") {
        return PrintCommand::parse(pid, instrStr);
    }
    if (ukw == "DECLARE") {
        auto args = splitArgs(rest);
        std::string var = args.empty() ? "var" : args[0];
        uint16_t initVal = 0;
        if (args.size() > 1 && !args[1].empty()) {
            try {
                unsigned long parsed = std::stoul(args[1]);
                initVal = static_cast<uint16_t>(std::min<unsigned long>(parsed, 65535ul));
            } catch (...) {
                initVal = 0;
            }
        }
        return std::make_shared<DeclareCommand>(pid, var, initVal);
    }
    if (ukw == "ADD") {
        auto args = splitArgs(rest);
        std::string var = (args.size() > 0) ? args[0] : "res";
        std::string op1 = (args.size() > 1) ? args[1] : "0";
        std::string op2 = (args.size() > 2) ? args[2] : "0";
        return std::make_shared<AddCommand>(pid, var, op1, op2);
    }
    if (ukw == "SUBTRACT" || ukw == "SUB") {
        auto args = splitArgs(rest);
        std::string var = (args.size() > 0) ? args[0] : "res";
        std::string op1 = (args.size() > 1) ? args[1] : "0";
        std::string op2 = (args.size() > 2) ? args[2] : "0";
        return std::make_shared<SubtractCommand>(pid, var, op1, op2);
    }
    if (ukw == "SLEEP") {
        int ticks = 1;
        try {
            ticks = std::max(0, std::stoi(rest));
        } catch (...) {
            ticks = 1;
        }
        return std::make_shared<SleepCommand>(pid, ticks);
    }
    if (ukw == "READ") {
        auto args = splitArgs(rest);
        std::string dest = (args.size() > 0) ? args[0] : "var";
        std::string addr = (args.size() > 1) ? args[1] : "0x0";
        return std::make_shared<ReadCommand>(pid, dest, addr, memMgr);
    }
    if (ukw == "WRITE") {
        auto args = splitArgs(rest);
        std::string addr = (args.size() > 0) ? args[0] : "0x0";
        std::string val = (args.size() > 1) ? args[1] : "0";
        return std::make_shared<WriteCommand>(pid, addr, val, memMgr);
    }
    if (ukw == "FOR") {
        auto args = splitArgs(rest);
        std::string bodyStr;
        int repeats = 2;
        for (const auto& arg : args) {
            if (!arg.empty() && (arg.front() == '[' || arg.front() == '(')) {
                bodyStr = arg;
            } else {
                try {
                    size_t pos = 0;
                    int parsed = std::stoi(arg, &pos);
                    if (pos == arg.size()) {
                        repeats = std::max(0, parsed);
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

        std::vector<std::shared_ptr<ICommand>> subCmds;
        if (depth < 3) {
            auto subInstructions = splitSemicolonInstructions(bodyStr);
            for (const auto& subIns : subInstructions) {
                auto subCmd = parseSingleInstruction(pid, subIns, memMgr, depth + 1);
                if (subCmd) {
                    subCmds.push_back(subCmd);
                }
            }
        }
        return std::make_shared<ForCommand>(pid, repeats, std::move(subCmds));
    }

    // Fallback
    return std::make_shared<PrintCommand>(pid, instrStr);
}
