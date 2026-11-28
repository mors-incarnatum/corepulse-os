#include "Commands.h"
#include "MemoryManager.h"
#include "TimeUtils.h"
#include "GlobalClock.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <limits>
#include <sstream>
#include <stdexcept>

namespace {

std::string trimCopy(const std::string& str) {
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

} // namespace

// Helper for operand parsing
static uint16_t parseOperand(Process& proc, const std::string& token) {
    if (token.empty()) return 0;
    bool isLiteral = true;
    size_t startIdx = 0;
    if (token[0] == '-' || token[0] == '+') {
        startIdx = 1;
        if (token.size() == 1) isLiteral = false;
    }
    for (size_t i = startIdx; i < token.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(token[i]))) {
            isLiteral = false;
            break;
        }
    }
    if (isLiteral) {
        try {
            long long val = std::stoll(token);
            if (val < 0) return 0;
            if (val > 65535) return 65535;
            return static_cast<uint16_t>(val);
        } catch (...) {
            return 0;
        }
    }
    return proc.getSymbolTable().getVariable(token);
}

// PrintCommand
std::shared_ptr<PrintCommand> PrintCommand::parse(int pid, const std::string& instrStr) {
    std::string s = trimCopy(instrStr);

    size_t idx = 0;
    while (idx < s.size() && !std::isspace(static_cast<unsigned char>(s[idx])) && s[idx] != '(') {
        ++idx;
    }
    while (idx < s.size() && std::isspace(static_cast<unsigned char>(s[idx]))) {
        ++idx;
    }

    bool hadOpenParen = false;
    if (idx < s.size() && s[idx] == '(') {
        hadOpenParen = true;
        ++idx;
    }

    std::string rest = trimCopy(s.substr(idx));
    if (hadOpenParen && !rest.empty() && rest.back() == ')') {
        rest.pop_back();
        rest = trimCopy(rest);
    }

    if (rest.empty()) {
        return std::make_shared<PrintCommand>(pid, "");
    }

    if (rest.front() == '"') {
        size_t closingQuote = rest.find('"', 1);
        if (closingQuote == std::string::npos) {
            return std::make_shared<PrintCommand>(pid, rest);
        }
        std::string msg = rest.substr(1, closingQuote - 1);
        std::string remainder = trimCopy(rest.substr(closingQuote + 1));

        std::string varName;
        if (!remainder.empty() && remainder.front() == '+') {
            varName = trimCopy(remainder.substr(1));
        }
        return std::make_shared<PrintCommand>(pid, msg, varName);
    }

    return std::make_shared<PrintCommand>(pid, "", rest);
}

void PrintCommand::execute(Process& proc) {
    std::string outputText;
    if (!message_.empty()) {
        outputText += message_;
    }
    if (!varName_.empty()) {
        bool isLiteral = true;
        for (char c : varName_) {
            if (!std::isdigit(static_cast<unsigned char>(c))) {
                isLiteral = false;
                break;
            }
        }
        if (isLiteral) {
            outputText += varName_;
        } else {
            uint16_t val = proc.getSymbolTable().getVariable(varName_);
            outputText += std::to_string(val);
        }
    }
    std::string timestamped = TimeUtils::nowTimestampParen()
                              + " Core:" + std::to_string(proc.coreId())
                              + " \"" + outputText + "\"";
    proc.appendOutput(timestamped);
}

// DeclareCommand
void DeclareCommand::execute(Process& proc) {
    proc.getSymbolTable().setVariable(varName_, static_cast<int>(initValue_));
}

// AddCommand
void AddCommand::execute(Process& proc) {
    uint16_t v1 = parseOperand(proc, op1_);
    uint16_t v2 = parseOperand(proc, op2_);
    unsigned long long sum = static_cast<unsigned long long>(v1) + static_cast<unsigned long long>(v2);
    if (sum > 65535) sum = 65535;
    proc.getSymbolTable().setVariable(varName_, static_cast<int>(sum));
}

// SubtractCommand
void SubtractCommand::execute(Process& proc) {
    uint16_t v1 = parseOperand(proc, op1_);
    uint16_t v2 = parseOperand(proc, op2_);
    long long diff = static_cast<long long>(v1) - static_cast<long long>(v2);
    if (diff < 0) diff = 0;
    proc.getSymbolTable().setVariable(varName_, static_cast<int>(diff));
}

// SleepCommand
void SleepCommand::execute(Process& proc) {
    if (ticks_ > 0) {
        proc.setState(ProcessState::WAITING);
        proc.setWakeUpTick(GlobalClock::getInstance().getTicks() + static_cast<uint64_t>(ticks_));
    }
}

// ForCommand
void ForCommand::execute(Process& proc) {
    if (isFinished()) return;
    if (currentCommandIndex_ < static_cast<int>(commands_.size())) {
        auto& cmd = commands_[currentCommandIndex_];
        if (cmd) {
            cmd->execute(proc);
        }
        currentCommandIndex_++;
    }
    if (currentCommandIndex_ >= static_cast<int>(commands_.size())) {
        currentCommandIndex_ = 0;
        currentIteration_++;
        if (currentIteration_ < iterations_) {
            for (auto& cmd : commands_) {
                if (cmd) cmd->reset();
            }
        }
    }
}

bool ForCommand::isFinished() const noexcept {
    return currentIteration_ >= iterations_ || commands_.empty();
}

void ForCommand::reset() noexcept {
    currentIteration_ = 0;
    currentCommandIndex_ = 0;
    for (auto& cmd : commands_) {
        if (cmd) cmd->reset();
    }
}

// Helper for hex address parsing
static uint32_t parseHexAddress(const std::string& token) {
    std::string s = trimCopy(token);

    if (s.size() <= 2 || s[0] != '0' || (s[1] != 'x' && s[1] != 'X')) {
        throw std::out_of_range("Invalid hex address");
    }
    std::string hexDigits = s.substr(2);
    for (char c : hexDigits) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) {
            throw std::out_of_range("Invalid hex address");
        }
    }
    size_t idx = 0;
    unsigned long long val = 0;
    try {
        val = std::stoull(hexDigits, &idx, 16);
    } catch (...) {
        throw std::out_of_range("Invalid hex address");
    }
    if (idx != hexDigits.size() || val > std::numeric_limits<uint32_t>::max()) {
        throw std::out_of_range("Invalid hex address");
    }
    return static_cast<uint32_t>(val);
}

static std::string formatViolationAddress(bool addrParsed, uint32_t vaddr, const std::string& rawToken) {
    if (addrParsed) {
        std::ostringstream oss;
        oss << "0x" << std::hex << vaddr;
        return oss.str();
    }
    std::string trimmed = trimCopy(rawToken);
    return trimmed.empty() ? "0x0" : trimmed;
}

// ReadCommand
void ReadCommand::execute(Process& proc) {
    if (!memMgr_) return;
    uint32_t vaddr = 0;
    bool addrParsed = false;
    try {
        vaddr = parseHexAddress(addressToken_);
        addrParsed = true;
        uint16_t val = memMgr_->readMemory(proc, vaddr);
        proc.getSymbolTable().setVariable(destVarName_, static_cast<int>(val));

        std::ostringstream hs;
        hs << "0x" << std::hex << vaddr;
        proc.appendOutput(
            TimeUtils::nowTimestampParen() + " Core:" + std::to_string(proc.coreId())
            + " READ " + destVarName_ + " <- " + std::to_string(val) + " from " + hs.str()
        );
    } catch (const std::out_of_range&) {
        proc.recordMemoryViolation(
            formatViolationAddress(addrParsed, vaddr, addressToken_),
            TimeUtils::nowTimestampHHMMSS());
        memMgr_->deallocateMemory(proc);
    }
}

// WriteCommand
void WriteCommand::execute(Process& proc) {
    if (!memMgr_) return;
    uint32_t vaddr = 0;
    bool addrParsed = false;
    try {
        vaddr = parseHexAddress(addressToken_);
        addrParsed = true;
        uint16_t val = parseOperand(proc, valueToken_);
        memMgr_->writeMemory(proc, vaddr, val);

        std::ostringstream hs;
        hs << "0x" << std::hex << vaddr;
        proc.appendOutput(
            TimeUtils::nowTimestampParen() + " Core:" + std::to_string(proc.coreId())
            + " WRITE " + std::to_string(val) + " -> " + hs.str()
        );
    } catch (const std::out_of_range&) {
        proc.recordMemoryViolation(
            formatViolationAddress(addrParsed, vaddr, addressToken_),
            TimeUtils::nowTimestampHHMMSS());
        memMgr_->deallocateMemory(proc);
    }
}
