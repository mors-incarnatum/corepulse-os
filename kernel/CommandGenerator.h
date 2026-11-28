#pragma once

#include "ICommand.h"
#include "MemoryManager.h"
#include "Process.h"

#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

class CommandGenerator {
public:
    static void populateInstructions(std::shared_ptr<Process>& proc, int count,
                                     std::shared_ptr<MemoryManager> memMgr = nullptr);

    static void populateFromStrings(std::shared_ptr<Process>& proc,
                                    const std::vector<std::string>& instructionStrings,
                                    std::shared_ptr<MemoryManager> memMgr = nullptr);

    static std::vector<std::string> splitSemicolonInstructions(const std::string& rawBlock);

private:
    CommandGenerator(std::shared_ptr<Process> proc, std::mt19937& gen,
                     std::shared_ptr<MemoryManager> memMgr);

    std::shared_ptr<ICommand> generateCommand(int currentDepth);
    bool requiresDeclaredVariable(CommandType type) const noexcept;

    std::shared_ptr<ICommand> createPrintCommand(const std::string& varName);
    std::shared_ptr<ICommand> createDeclareCommand(const std::string& varName);
    std::shared_ptr<ICommand> createAddCommand(const std::string& varName);
    std::shared_ptr<ICommand> createSubtractCommand(const std::string& varName);
    std::shared_ptr<ICommand> createSleepCommand();
    std::shared_ptr<ICommand> createForCommand(int currentDepth);
    std::shared_ptr<ICommand> createReadCommand();
    std::shared_ptr<ICommand> createWriteCommand();

    std::string getRandomOperand(const std::string& defaultVar);

    static std::shared_ptr<ICommand> parseSingleInstruction(
        int pid,
        const std::string& instrStr,
        std::shared_ptr<MemoryManager> memMgr,
        int depth = 0);

    std::shared_ptr<Process>              proc_;
    std::mt19937&                         gen_;
    std::uniform_int_distribution<int>    valDist_;
    std::set<std::string>                 declaredVars_;
    std::shared_ptr<MemoryManager>        memMgr_;
};
