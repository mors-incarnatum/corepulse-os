#pragma once

#include "kernel/ICommand.h"
#include "kernel/Process.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class GlobalClock;
class MemoryManager;

class PrintCommand : public ICommand {
public:
    PrintCommand(int pid, std::string message, std::string varName = "")
        : ICommand(pid, CommandType::PRINT), message_(std::move(message)), varName_(std::move(varName)) {}

    static std::shared_ptr<PrintCommand> parse(int pid, const std::string& instrStr);
    void execute(Process& proc) override;

private:
    std::string message_;
    std::string varName_;
};

class DeclareCommand : public ICommand {
public:
    DeclareCommand(int pid, std::string varName, uint16_t initValue = 0)
        : ICommand(pid, CommandType::DECLARE), varName_(std::move(varName)), initValue_(initValue) {}

    void execute(Process& proc) override;

private:
    std::string varName_;
    uint16_t    initValue_;
};

class AddCommand : public ICommand {
public:
    AddCommand(int pid, std::string varName, std::string op1, std::string op2)
        : ICommand(pid, CommandType::ADD),
          varName_(std::move(varName)), op1_(std::move(op1)), op2_(std::move(op2)) {}

    void execute(Process& proc) override;

private:
    std::string varName_;
    std::string op1_;
    std::string op2_;
};

class SubtractCommand : public ICommand {
public:
    SubtractCommand(int pid, std::string varName, std::string op1, std::string op2)
        : ICommand(pid, CommandType::SUBTRACT),
          varName_(std::move(varName)), op1_(std::move(op1)), op2_(std::move(op2)) {}

    void execute(Process& proc) override;

private:
    std::string varName_;
    std::string op1_;
    std::string op2_;
};

class SleepCommand : public ICommand {
public:
    SleepCommand(int pid, int ticks, std::shared_ptr<GlobalClock> clock) noexcept
        : ICommand(pid, CommandType::SLEEP), ticks_(ticks), clock_(std::move(clock)) {}

    void execute(Process& proc) override;

private:
    int                          ticks_;
    std::shared_ptr<GlobalClock> clock_;
};

class ForCommand : public ICommand {
public:
    ForCommand(int pid, int iterations, std::vector<std::shared_ptr<ICommand>> commands)
        : ICommand(pid, CommandType::FOR),
          iterations_(iterations),
          commands_(std::move(commands)) {}

    void execute(Process& proc) override;
    bool isFinished() const noexcept override;
    void reset() noexcept override;

    int iterations() const noexcept { return iterations_; }
    const std::vector<std::shared_ptr<ICommand>>& commands() const noexcept { return commands_; }

private:
    int                                    iterations_          = 0;
    std::vector<std::shared_ptr<ICommand>> commands_;
    int                                    currentIteration_    = 0;
    int                                    currentCommandIndex_ = 0;
};

class ReadCommand : public ICommand {
public:
    ReadCommand(int pid, std::string destVarName, std::string addressToken,
                std::shared_ptr<MemoryManager> memMgr)
        : ICommand(pid, CommandType::READ),
          destVarName_(std::move(destVarName)),
          addressToken_(std::move(addressToken)),
          memMgr_(std::move(memMgr)) {}

    void execute(Process& proc) override;

private:
    std::string                    destVarName_;
    std::string                    addressToken_;
    std::shared_ptr<MemoryManager> memMgr_;
};

class WriteCommand : public ICommand {
public:
    WriteCommand(int pid, std::string addressToken, std::string valueToken,
                 std::shared_ptr<MemoryManager> memMgr)
        : ICommand(pid, CommandType::WRITE),
          addressToken_(std::move(addressToken)),
          valueToken_(std::move(valueToken)),
          memMgr_(std::move(memMgr)) {}

    void execute(Process& proc) override;

private:
    std::string                    addressToken_;
    std::string                    valueToken_;
    std::shared_ptr<MemoryManager> memMgr_;
};
