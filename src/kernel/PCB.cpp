#include "PCB.h"
#include "TimeUtils.h"

PCB::PCB(int pid, const std::string& name)
    : pid_(pid),
      name_(name),
      creationTime_(TimeUtils::nowTimestampParen()) {
}

void PCB::setFinishedTime() {
    finishedTime_ = TimeUtils::nowTimestampParen();
}

void PCB::appendOutput(const std::string& text) {
    outputLog_.push_back(text);
}
