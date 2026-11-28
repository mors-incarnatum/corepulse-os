#include "kernel/BackingStoreLogger.h"

BackingStoreLogger::~BackingStoreLogger() {
    stop();
}

void BackingStoreLogger::initialize(const std::string& filePath, bool truncateFile) {
    stop();

    std::lock_guard<std::mutex> lock(mtx_);
    filePath_ = filePath;
    queue_.clear();
    if (!filePath_.empty()) {
        std::ios::openmode mode = truncateFile ? std::ios::trunc : std::ios::app;
        file_.open(filePath_, mode);
    }
    running_ = true;
    workerThread_ = std::thread(&BackingStoreLogger::writerLoop, this);
}

void BackingStoreLogger::enqueue(std::string line) {
    std::lock_guard<std::mutex> lock(mtx_);
    if (!running_ || filePath_.empty()) {
        return;
    }
    if (queue_.size() >= MAX_PENDING_LINES) {
        queue_.pop_front();
    }
    queue_.push_back(std::move(line));
    cv_.notify_one();
}

void BackingStoreLogger::flush() {
    std::unique_lock<std::mutex> lock(mtx_);
    if (!running_) {
        return;
    }
    flushCv_.wait(lock, [this]() {
        return (queue_.empty() && !writing_) || !running_;
    });
    if (file_.is_open()) {
        file_.flush();
    }
}

void BackingStoreLogger::stop() {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        if (!running_) {
            if (file_.is_open()) {
                file_.close();
            }
            return;
        }
        running_ = false;
    }
    cv_.notify_all();
    flushCv_.notify_all();
    if (workerThread_.joinable()) {
        workerThread_.join();
    }
    std::lock_guard<std::mutex> lock(mtx_);
    if (file_.is_open()) {
        file_.flush();
        file_.close();
    }
}

void BackingStoreLogger::writerLoop() {
    while (true) {
        std::deque<std::string> batch;
        {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait(lock, [this]() {
                return !queue_.empty() || !running_;
            });

            if (queue_.empty() && !running_) {
                flushCv_.notify_all();
                break;
            }

            batch.swap(queue_);
            writing_ = true;
        }

        if (file_.is_open()) {
            for (const auto& line : batch) {
                file_ << line << '\n';
            }
            file_.flush();
        }

        {
            std::lock_guard<std::mutex> lock(mtx_);
            writing_ = false;
            if (queue_.empty()) {
                flushCv_.notify_all();
            }
        }
    }
}
