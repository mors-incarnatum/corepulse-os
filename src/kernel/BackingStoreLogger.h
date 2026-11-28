#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>

// Asynchronous file sink for MemoryManager [PAGE-IN] / [PAGE-OUT] audit logs.
// Keeps disk I/O off MemoryManager::memoryMutex_ to prevent stalling CPU cores and the 60 FPS GUI.
class BackingStoreLogger {
public:
    static constexpr size_t MAX_PENDING_LINES = 8192;

    BackingStoreLogger() = default;
    ~BackingStoreLogger();

    BackingStoreLogger(const BackingStoreLogger&) = delete;
    BackingStoreLogger& operator=(const BackingStoreLogger&) = delete;

    void initialize(const std::string& filePath, bool truncateFile = true);
    void enqueue(std::string line);
    void flush();
    void stop();

private:
    void writerLoop();

    std::mutex              mtx_;
    std::condition_variable cv_;
    std::condition_variable flushCv_;
    std::deque<std::string> queue_;
    std::ofstream           file_;
    std::string             filePath_;
    std::thread             workerThread_;
    bool                    running_ = false;
    bool                    writing_ = false;
};
