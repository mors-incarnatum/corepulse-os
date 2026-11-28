#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>

class GlobalClock {
public:
    static GlobalClock& getInstance();

    GlobalClock(const GlobalClock&) = delete;
    GlobalClock& operator=(const GlobalClock&) = delete;

    void start(uint32_t tickDurationMs = 2);
    void stop();
    void resetTicks();

    uint64_t getTicks() const noexcept;
    void     delayTicks(uint32_t ticks);

    void setOnTickCallback(std::function<void(uint64_t)> callback);

private:
    GlobalClock() = default;
    ~GlobalClock();

    void loop();

    std::atomic<uint64_t>         cpuTicks_{ 0 };
    std::atomic<bool>             running_{ false };
    uint32_t                      tickDurationMs_ = 2;
    std::thread                   clockThread_;
    mutable std::mutex            cvMtx_;
    std::condition_variable       tickCv_;

    mutable std::mutex            cbMtx_;
    std::function<void(uint64_t)> onTickCallback_;
};
