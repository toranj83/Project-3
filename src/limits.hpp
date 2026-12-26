#pragma once
#include <condition_variable>
#include <mutex>
#include <semaphore>
#include "logger.hpp"

class Slots {
public:
    Slots(int count, Logger& log) : free_(count), log_(log) {}

    void acquire(long long id, int worker) {
        free_.acquire();
        std::lock_guard lock(mutex_);
        log_.log("slot_acquire", id, worker, ++active_);
    }

    void release(long long id, int worker) {
        {
            std::lock_guard lock(mutex_);
            log_.log("slot_release", id, worker, --active_);
        }
        free_.release();
    }

private:
    std::counting_semaphore<> free_;
    std::mutex mutex_;
    int active_ = 0;
    Logger& log_;
};

class ResourceMonitor {
public:
    ResourceMonitor(Resources total, Logger& log) : total_(total), available_(total), log_(log) {}

    void acquire(const Resources& need, long long id, int worker) {
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [&] {
            return need.cpu <= available_.cpu && need.mem <= available_.mem &&
                   need.gpu <= available_.gpu;
        });
        available_.cpu -= need.cpu;
        available_.mem -= need.mem;
        available_.gpu -= need.gpu;
        record("resource_acquire", id, worker);
    }

    void release(const Resources& need, long long id, int worker) {
        {
            std::lock_guard lock(mutex_);
            available_.cpu += need.cpu;
            available_.mem += need.mem;
            available_.gpu += need.gpu;
            record("resource_release", id, worker);
        }
        changed_.notify_all();
    }

private:
    void record(const char* name, long long id, int worker) {
        log_.log(name, id, worker, total_.cpu - available_.cpu,
                 total_.mem - available_.mem, total_.gpu - available_.gpu);
    }

    const Resources total_;
    Resources available_;
    std::mutex mutex_;
    std::condition_variable changed_;
    Logger& log_;
};
