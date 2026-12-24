#pragma once
#include <chrono>
#include <cstdint>
namespace automator {
inline bool repeat_pending(std::uint64_t completed,int requested) noexcept {
    return requested==0 || (requested>0 && completed<static_cast<std::uint64_t>(requested));
}
template<class Clock,class Duration>
auto next_click(std::chrono::time_point<Clock,Duration> previous,
                std::chrono::time_point<Clock,Duration> now,
                std::chrono::milliseconds step) {
    auto planned=previous+step;
    return planned<now ? now+step : planned;
}
}
