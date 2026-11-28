#include "controller/OSKernelController.h"
#include "controller/CliCommandParser.h"
#include "common/ConfigTypes.h"

#include <cassert>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

std::string testArtifactPath(const std::string& filename) {
    const std::filesystem::path dir("build/tests/artifacts");
    std::filesystem::create_directories(dir);
    return (dir / filename).string();
}

template <typename Pred>
bool waitUntil(Pred&& pred, int timeoutMs = 4000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (pred()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return pred();
}

void testNestedForLoop() {
    OSKernelController ctrl(testArtifactPath("test1_config.txt"),
                            testArtifactPath("test1_backing.txt"));
    Config cfg{};
    cfg.numCpu        = 2;
    cfg.scheduler     = "rr";
    cfg.quantumCycles = 4;
    cfg.delayPerExec  = 0;
    cfg.maxOverallMem = 16384;
    cfg.memPerFrame   = 64;
    assert(ctrl.reinitializeSystem(cfg));

    std::string msg;
    const std::string nestedScript =
        "DECLARE v 0; FOR([ADD v v 1; FOR([PRINT(\"tick=\" + v)], 2)], 3); PRINT(\"final=\" + v)";
    assert(ctrl.createProcessFromRawString("nested_proc", 256, nestedScript, msg));

    const bool finished = waitUntil([&]() {
        const auto d = ctrl.getProcessDetailByName("nested_proc");
        return d.found && d.summary.state == ProcessState::TERMINATED;
    });
    assert(finished);

    const auto detail = ctrl.getProcessDetailByName("nested_proc");
    assert(detail.found);
    assert(detail.summary.state == ProcessState::TERMINATED);

    bool foundV = false;
    for (const auto& var : detail.variables) {
        if (var.name == "v") {
            assert(var.value == 3);
            foundV = true;
        }
    }
    assert(foundV);

    int tickCount = 0;
    bool foundFinal = false;
    for (const auto& line : detail.outputLogs) {
        if (line.find("tick=") != std::string::npos) {
            ++tickCount;
        }
        if (line.find("final=3") != std::string::npos) {
            foundFinal = true;
        }
    }
    assert(tickCount == 6);
    assert(foundFinal);

    ctrl.shutdownSystem();
    std::cout << "[PASS] testNestedForLoop\n";
}

void testMemoryErrorPreserved() {
    OSKernelController ctrl(testArtifactPath("test2_config.txt"),
                            testArtifactPath("test2_backing.txt"));
    Config cfg{};
    cfg.numCpu        = 2;
    cfg.scheduler     = "fcfs";
    cfg.delayPerExec  = 0;
    cfg.maxOverallMem = 4096;
    cfg.memPerFrame   = 64;
    assert(ctrl.reinitializeSystem(cfg));

    std::string msg;
    assert(ctrl.createProcessFromRawString("fault_proc", 256, "WRITE 0xFFFF 99; PRINT(\"done\")", msg));

    const bool faulted = waitUntil([&]() {
        const auto d = ctrl.getProcessDetailByName("fault_proc");
        return d.found && isTerminalProcessState(d.summary.state);
    });
    assert(faulted);

    const auto detail = ctrl.getProcessDetailByName("fault_proc");
    assert(detail.summary.state == ProcessState::MEMORY_ERROR);
    assert(detail.summary.hasMemoryError);
    assert(detail.summary.residentPages == 0);
    assert(detail.summary.memoryErrorAddress == "0xffff");

    for (const auto& line : detail.outputLogs) {
        assert(line.find("done") == std::string::npos);
    }

    const std::string screenLs = ctrl.generateScreenLsReport();
    assert(screenLs.find("Memory Error") != std::string::npos);

    ctrl.shutdownSystem();
    std::cout << "[PASS] testMemoryErrorPreserved\n";
}

void testRoundRobinNonStarvation() {
    OSKernelController ctrl(testArtifactPath("test3_config.txt"),
                            testArtifactPath("test3_backing.txt"));
    Config cfg{};
    cfg.numCpu        = 2;
    cfg.scheduler     = "rr";
    cfg.quantumCycles = 2;
    cfg.delayPerExec  = 0;
    cfg.maxOverallMem = 16384;
    cfg.memPerFrame   = 64;
    assert(ctrl.reinitializeSystem(cfg));

    std::string msg;
    const std::string longScript = "DECLARE a 1; FOR([ADD a a 1; SLEEP 1], 120)";
    for (int i = 0; i < 4; ++i) {
        assert(ctrl.createProcessFromRawString("long_" + std::to_string(i), 256, longScript, msg));
    }

    // Wait briefly so the 4 long processes are actively cycling through memory & RR queue
    std::this_thread::sleep_for(std::chrono::milliseconds(40));

    // Enqueue a short 5th process: with a unified fair queue it must not starve behind activeQueue_
    assert(ctrl.createProcessFromRawString("short_5th", 256, "DECLARE x 42; PRINT(\"fast=\" + x)", msg));

    const bool fifthFinished = waitUntil([&]() {
        const auto d = ctrl.getProcessDetailByName("short_5th");
        return d.found && d.summary.state == ProcessState::TERMINATED;
    }, 3000);
    assert(fifthFinished);

    ctrl.shutdownSystem();
    std::cout << "[PASS] testRoundRobinNonStarvation\n";
}

void testConcurrentTerminateProcess() {
    OSKernelController ctrl(testArtifactPath("test4_config.txt"),
                            testArtifactPath("test4_backing.txt"));
    Config cfg{};
    cfg.numCpu        = 4;
    cfg.scheduler     = "rr";
    cfg.quantumCycles = 2;
    cfg.delayPerExec  = 0;
    cfg.maxOverallMem = 8192;
    cfg.memPerFrame   = 64;
    assert(ctrl.reinitializeSystem(cfg));

    std::string msg;
    const std::string busyScript =
        "DECLARE x 1; FOR([WRITE 0x0000 x; READ x 0x0000; SLEEP 1; ADD x x 1], 25)";
    for (int i = 0; i < 12; ++i) {
        assert(ctrl.createProcessFromRawString("stress_" + std::to_string(i), 256, busyScript, msg));
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(25));

    for (int i = 0; i < 6; ++i) {
        const auto d = ctrl.getProcessDetailByName("stress_" + std::to_string(i));
        assert(d.found);
        std::string termMsg;
        assert(ctrl.terminateProcess(d.summary.pid, termMsg));
    }

    const bool allDone = waitUntil([&]() {
        const auto procs = ctrl.getProcessSnapshots();
        for (const auto& p : procs) {
            if (!isTerminalProcessState(p.state)) {
                return false;
            }
        }
        return procs.size() == 12;
    }, 6000);
    assert(allDone);

    const auto procs = ctrl.getProcessSnapshots();
    for (int i = 0; i < 6; ++i) {
        const auto d = ctrl.getProcessDetailByName("stress_" + std::to_string(i));
        assert(d.found);
        assert(d.summary.state == ProcessState::TERMINATED);
        assert(d.summary.residentPages == 0);
    }

    const auto memStats = ctrl.getMemoryStats();
    assert(memStats.usedFrames == 0);
    assert(memStats.numProcessesInMemory == 0);

    ctrl.shutdownSystem();
    std::cout << "[PASS] testConcurrentTerminateProcess\n";
}

void testValidationMetricsAndSessionEpoch() {
    OSKernelController ctrl(testArtifactPath("test5_config.txt"),
                            testArtifactPath("test5_backing.txt"));
    Config cfg{};
    cfg.numCpu        = 2;
    cfg.scheduler     = "rr";
    cfg.quantumCycles = 4;
    cfg.maxOverallMem = 4096;
    cfg.memPerFrame   = 64;
    cfg.minMemPerProc = 64;
    cfg.maxMemPerProc = 4096;
    assert(ctrl.reinitializeSystem(cfg));

    std::string msg;
    // Unknown instruction must be rejected rather than silently converted to PRINT
    assert(!ctrl.createProcessFromRawString("bad_ins", 256, "FOOBAR 123", msg));
    assert(msg.find("unknown instruction") != std::string::npos);

    // Memory size exceeding maxOverallMem must be rejected
    assert(!ctrl.createProcess("too_big", 32768, msg));
    assert(msg.find("exceeds max-overall-mem") != std::string::npos);

    // vmstat must report Bytes, not K
    const std::string vmstat = ctrl.generateVmstatReport();
    assert(vmstat.find(" Bytes total memory") != std::string::npos);
    assert(vmstat.find(" K total memory") == std::string::npos);

    // CLI session must auto-detach if kernel epoch changes via reinitializeSystem
    CliSessionState session{};
    auto res1 = ctrl.executeCliCommand("screen -s cli_proc 256", session);
    assert(session.attachedProcess == "cli_proc");
    assert(session.attachedEpoch == ctrl.kernelEpoch());
    (void)res1;

    assert(ctrl.reinitializeSystem(cfg));
    auto res2 = ctrl.executeCliCommand("process-smi", session);
    assert(session.attachedProcess.empty());
    assert(!res2.outputLines.empty());
    assert(res2.outputLines[0].find("Detached") != std::string::npos);

    ctrl.shutdownSystem();
    std::cout << "[PASS] testValidationMetricsAndSessionEpoch\n";
}

} // namespace

int main() {
    testNestedForLoop();
    testMemoryErrorPreserved();
    testRoundRobinNonStarvation();
    testConcurrentTerminateProcess();
    testValidationMetricsAndSessionEpoch();
    std::cout << "All CorePulse OS headless kernel tests passed.\n";
    return 0;
}
