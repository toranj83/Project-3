#pragma once
#include <mutex>
#include <vector>
#include "common.hpp"

struct Event {
    double time_ms;
    const char* name;
    long long id;
    int thread;
    long long a, b, c;
};

class Logger {
public:
    explicit Logger(Clock::time_point start) : start_(start) {}

    void log(const char* name, long long id, int thread,
             long long a = 0, long long b = 0, long long c = 0) {
        std::lock_guard lock(mutex_);
        const double t = std::chrono::duration<double, std::milli>(Clock::now() - start_).count();
        events_.push_back({t, name, id, thread, a, b, c});
    }

    const std::vector<Event>& events() const { return events_; }

private:
    Clock::time_point start_;
    std::mutex mutex_;
    std::vector<Event> events_;
};