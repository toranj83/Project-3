#pragma once
#include <condition_variable>
#include <mutex>
#include <vector>
#include "logger.hpp"

class Scoreboard {
public:
    Scoreboard(bool rw, Logger& log) : rw_(rw), log_(log) {}

    bool read(int reader, std::chrono::milliseconds hold);
    void commit(Result result, int worker);

    // Call only after all threads have been joined.
    const std::vector<Result>& results() const { return results_; }
    long long accepted() const { return accepted_; }

private:
    bool consistent() const;
    void record(const char* name, long long id, int thread) {
        log_.log(name, id, thread, readers_, writing_, waiting_);
    }

    const bool rw_;
    Logger& log_;

    std::mutex global_;

    std::mutex state_;
    std::condition_variable can_read_, can_write_;

    int readers_ = 0, writing_ = 0, waiting_ = 0;

    // The shared table.
    std::vector<Result> results_;
    long long completed_ = 0, accepted_ = 0;
};
