#include "scoreboard.hpp"

#include <thread>

bool Scoreboard::consistent() const {
    long long passed = 0;
    for (const Result& r : results_) passed += r.accepted;
    return static_cast<long long>(results_.size()) == completed_ && passed == accepted_;
}

bool Scoreboard::read(int reader, std::chrono::milliseconds hold) {
    if (!rw_) {
        std::lock_guard lock(global_);
        readers_ = 1;
        record("read_enter", -1, reader);
        const bool ok = consistent();
        std::this_thread::sleep_for(hold);
        readers_ = 0;
        record("read_exit", -1, reader);
        return ok;
    }
    {
        std::unique_lock lock(state_);
        // A waiting writer blocks new readers (writer priority).
        can_read_.wait(lock, [&] { return !writing_ && waiting_ == 0; });
        ++readers_;
        record("read_enter", -1, reader);
    }
    const bool ok = consistent();   // no writer can be active here
    std::this_thread::sleep_for(hold);
    {
        std::lock_guard lock(state_);
        --readers_;
        record("read_exit", -1, reader);
        if (readers_ == 0) can_write_.notify_one();
    }
    return ok;
}

void Scoreboard::commit(Result result, int worker) {
    const auto requested = Clock::now();
    auto write = [&] {
        result.commit_wait_ms =
            std::chrono::duration<double, std::milli>(Clock::now() - requested).count();
        results_.push_back(result);
        ++completed_;
        accepted_ += result.accepted;
        log_.log("commit", result.id, worker, result.accepted);
    };

    if (!rw_) {
        std::lock_guard lock(global_);
        writing_ = 1;
        record("write_enter", -1, worker);
        write();
        writing_ = 0;
        record("write_exit", -1, worker);
        return;
    }
    {
        std::unique_lock lock(state_);
        ++waiting_;
        record("write_wait", -1, worker);
        can_write_.wait(lock, [&] { return !writing_ && readers_ == 0; });
        --waiting_;
        writing_ = 1;
        record("write_enter", -1, worker);
    }
    write();   // exclusive: no readers and no other writer
    {
        std::lock_guard lock(state_);
        writing_ = 0;
        record("write_exit", -1, worker);
        if (waiting_ > 0)
            can_write_.notify_one();    // all writers wait for the same condition
        else
            can_read_.notify_all();
    }
}
