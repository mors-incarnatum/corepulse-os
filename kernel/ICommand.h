#pragma once

#include <memory>
#include <string>

enum class CommandType {
    PRINT,
    DECLARE,
    ADD,
    SUBTRACT,
    SLEEP,
    FOR,
    READ,
    WRITE
};

class Process;

class ICommand {
public:
    ICommand(int pid, CommandType commandType) noexcept
        : pid_(pid), commandType_(commandType) {}

    virtual ~ICommand() = default;

    virtual void execute(Process& proc) = 0;
    virtual bool isFinished() const noexcept { return true; }
    virtual void reset() noexcept {}

    int         pid()         const noexcept { return pid_; }
    CommandType commandType() const noexcept { return commandType_; }

protected:
    int         pid_;
    CommandType commandType_;
};
