#include "GlobalClock.h"

#include <chrono>

GlobalClock& GlobalClock::getInstance() {
    static GlobalClock instance;
    return instance;
}

GlobalClock::~GlobalClock() {
    stop();
}

void GlobalClock::start(uint32_t tickDurationMs) {
    if (running_.exchange(true)) return;
    tickDurationMs_ = (tickDurationMs > 0 ? tickDurationMs : 1);
    clockThread_ = std::thread(&GlobalClock::loop, this);
}

void GlobalClock::stop() {
    if (!running_.exchange(false)) return;
    tickCv_.notify_all();
    if (clockThread_.joinable()) {
        clockThread_.join();
    }
}

void GlobalClock::resetTicks() {
    cpuTicks_.store(0);
    tickCv_.notify_all();
}

uint64_t GlobalClock::getTicks() const noexcept {
    return cpuTicks_.load();
}

void GlobalClock::delayTicks(uint32_t ticks) {
    if (ticks == 0 || !running_.load()) return;
    const uint64_t target = cpuTicks_.load() + ticks;
    std::unique_lock<std::mutex> lock(cvMtx_);
    tickCv_.wait(lock, [this, target]() {
        return !running_.load() || cpuTicks_.load() >= target;
    });
}

void GlobalClock::setOnTickCallback(std::function<void(uint64_t)> callback) {
    std::lock_guard<std::mutex> lock(cbMtx_);
    onTickCallback_ = std::move(callback);
}

void GlobalClock::loop() {
    auto nextTick = std::chrono::steady_clock::now() + std::chrono::milliseconds(tickDurationMs_);
    while (running_.load()) {
        std::unique_lock<std::mutex> lock(cvMtx_);
        tickCv_.wait_until(lock, nextTick, [this]() {
            return !running_.load();
        });

        if (!running_.load()) break;

        uint64_t tick = cpuTicks_.fetch_add(1) + 1;
        tickCv_.notify_all();

        std::function<void(uint64_t)> cb;
        {
            std::lock_guard<std::mutex> cbLock(cbMtx_);
            cb = onTickCallback_;
        }
        if (cb) {
            cb(tick);
        }

        nextTick += std::chrono::milliseconds(tickDurationMs_);
    }
}
