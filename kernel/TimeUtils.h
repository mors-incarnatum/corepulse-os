#pragma once

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>

namespace TimeUtils {

inline bool toLocalTime(std::time_t rawTime, std::tm& outTm) noexcept {
#if defined(_MSC_VER) || defined(_WIN32)
    return localtime_s(&outTm, &rawTime) == 0;
#else
    return localtime_r(&rawTime, &outTm) != nullptr;
#endif
}

inline std::string nowTimestampParen() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t raw = std::chrono::system_clock::to_time_t(now);
    std::tm buf{};
    if (!toLocalTime(raw, buf)) {
        return "(00/00/0000 00:00:00AM)";
    }
    std::ostringstream oss;
    oss << "(" << std::put_time(&buf, "%m/%d/%Y %I:%M:%S%p") << ")";
    return oss.str();
}

inline std::string nowTimestampHHMMSS() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t raw = std::chrono::system_clock::to_time_t(now);
    std::tm buf{};
    if (!toLocalTime(raw, buf)) {
        return "00:00:00";
    }
    std::ostringstream oss;
    oss << std::put_time(&buf, "%H:%M:%S");
    return oss.str();
}

inline std::string nowDesktopClock() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t raw = std::chrono::system_clock::to_time_t(now);
    std::tm buf{};
    if (!toLocalTime(raw, buf)) {
        return "System Clock Unavailable";
    }
    std::ostringstream oss;
    oss << std::put_time(&buf, "%A, %b %d, %Y | %I:%M:%S %p");
    return oss.str();
}

inline std::string nowTrayClock() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t raw = std::chrono::system_clock::to_time_t(now);
    std::tm buf{};
    if (!toLocalTime(raw, buf)) {
        return "00:00";
    }
    std::ostringstream oss;
    oss << std::put_time(&buf, "%I:%M %p");
    return oss.str();
}

} // namespace TimeUtils
