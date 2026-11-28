#include "kernel/PCB.h"
#include "common/TimeUtils.h"

PCB::PCB(int pid, const std::string& name)
    : pid_(pid),
      name_(name),
      creationTime_(TimeUtils::nowTimestampParen()) {
}

void PCB::setFinishedTime() {
    finishedTime_ = TimeUtils::nowTimestampParen();
}

void PCB::setState(ProcessState s) noexcept {
    // Once a process reaches a terminal state (TERMINATED or MEMORY_ERROR),
    // forbid reverting to non-terminal states and preserve MEMORY_ERROR over TERMINATED.
    if (isTerminalProcessState(state_)) {
        if (state_ == ProcessState::MEMORY_ERROR) {
            return;
        }
        if (!isTerminalProcessState(s)) {
            return;
        }
    }
    state_ = s;
}

void PCB::appendOutput(const std::string& text) {
    if (outputLog_.size() >= MAX_OUTPUT_LINES) {
        outputLog_.pop_front();
    }
    outputLog_.push_back(text);
}

std::vector<std::string> PCB::outputLogCopy() const {
    return std::vector<std::string>(outputLog_.begin(), outputLog_.end());
}
