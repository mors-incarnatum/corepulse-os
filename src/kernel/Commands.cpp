#include "kernel/Commands.h"
#include "kernel/GlobalClock.h"
#include "kernel/MemoryManager.h"
#include "common/StringUtils.h"
#include "common/TimeUtils.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <sstream>
#include <stdexcept>

namespace {

uint16_t parseOperand(Process& proc, const std::string& token) {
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
            const long long val = std::stoll(token);
            if (val < 0) return 0;
            if (val > 65535) return 65535;
            return static_cast<uint16_t>(val);
        } catch (...) {
            return 0;
        }
    }
    return proc.getSymbolTable().getVariable(token);
}

std::string formatViolationAddress(bool addrParsed, uint32_t vaddr, const std::string& rawToken) {
    if (addrParsed) {
        std::ostringstream oss;
        oss << "0x" << std::hex << vaddr;
        return oss.str();
    }
    const std::string trimmed = StringUtils::trim(rawToken);
    return trimmed.empty() ? "0x0" : trimmed;
}

} // namespace

// PrintCommand
std::shared_ptr<PrintCommand> PrintCommand::parse(int pid, const std::string& instrStr) {
    const std::string s = StringUtils::trim(instrStr);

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

    std::string rest = StringUtils::trim(s.substr(idx));
    if (hadOpenParen && !rest.empty() && rest.back() == ')') {
        rest.pop_back();
        rest = StringUtils::trim(rest);
    }

    if (rest.empty()) {
        return std::make_shared<PrintCommand>(pid, "");
    }

    if (rest.front() == '"') {
        const size_t closingQuote = rest.find('"', 1);
        if (closingQuote == std::string::npos) {
            return std::make_shared<PrintCommand>(pid, rest);
        }
        const std::string msg = rest.substr(1, closingQuote - 1);
        const std::string remainder = StringUtils::trim(rest.substr(closingQuote + 1));

        std::string varName;
        if (!remainder.empty() && remainder.front() == '+') {
            varName = StringUtils::trim(remainder.substr(1));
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
            const uint16_t val = proc.getSymbolTable().getVariable(varName_);
            outputText += std::to_string(val);
        }
    }
    const std::string timestamped = TimeUtils::nowTimestampParen()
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
    const uint16_t v1 = parseOperand(proc, op1_);
    const uint16_t v2 = parseOperand(proc, op2_);
    unsigned long long sum = static_cast<unsigned long long>(v1) + static_cast<unsigned long long>(v2);
    if (sum > 65535) sum = 65535;
    proc.getSymbolTable().setVariable(varName_, static_cast<int>(sum));
}

// SubtractCommand
void SubtractCommand::execute(Process& proc) {
    const uint16_t v1 = parseOperand(proc, op1_);
    const uint16_t v2 = parseOperand(proc, op2_);
    long long diff = static_cast<long long>(v1) - static_cast<long long>(v2);
    if (diff < 0) diff = 0;
    proc.getSymbolTable().setVariable(varName_, static_cast<int>(diff));
}

// SleepCommand
void SleepCommand::execute(Process& proc) {
    if (ticks_ > 0 && clock_ && !proc.isTerminatedOrFaulted()) {
        proc.setWakeUpTick(clock_->getTicks() + static_cast<uint64_t>(ticks_));
        proc.setState(ProcessState::WAITING);
    }
}

// ForCommand (supports arbitrarily nested sub-commands by checking cmd->isFinished())
void ForCommand::execute(Process& proc) {
    if (isFinished()) return;

    if (currentCommandIndex_ < static_cast<int>(commands_.size())) {
        auto& cmd = commands_[currentCommandIndex_];
        if (cmd) {
            cmd->execute(proc);
            if (cmd->isFinished()) {
                ++currentCommandIndex_;
            }
        } else {
            ++currentCommandIndex_;
        }
    }

    if (currentCommandIndex_ >= static_cast<int>(commands_.size())) {
        currentCommandIndex_ = 0;
        ++currentIteration_;
        if (currentIteration_ < iterations_) {
            for (auto& cmd : commands_) {
                if (cmd) {
                    cmd->reset();
                }
            }
        }
    }
}

bool ForCommand::isFinished() const noexcept {
    return currentIteration_ >= iterations_ || iterations_ <= 0 || commands_.empty();
}

void ForCommand::reset() noexcept {
    currentIteration_ = 0;
    currentCommandIndex_ = 0;
    for (auto& cmd : commands_) {
        if (cmd) {
            cmd->reset();
        }
    }
}

// ReadCommand
void ReadCommand::execute(Process& proc) {
    if (!memMgr_) return;
    uint32_t vaddr = 0;
    bool addrParsed = false;
    try {
        if (!StringUtils::parseHexUint32(addressToken_, vaddr)) {
            throw std::out_of_range("Invalid hex address");
        }
        addrParsed = true;
        const uint16_t val = memMgr_->readMemory(proc, vaddr);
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
    }
}

// WriteCommand
void WriteCommand::execute(Process& proc) {
    if (!memMgr_) return;
    uint32_t vaddr = 0;
    bool addrParsed = false;
    try {
        if (!StringUtils::parseHexUint32(addressToken_, vaddr)) {
            throw std::out_of_range("Invalid hex address");
        }
        addrParsed = true;
        const uint16_t val = parseOperand(proc, valueToken_);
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
    }
}
