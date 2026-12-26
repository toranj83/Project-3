#pragma once
#include <deque>
#include <mutex>
#include <semaphore>
#include "logger.hpp"

class BoundedQueue {
public:
    BoundedQueue(int capacity, Logger& log) : empty_(capacity), full_(0), log_(log) {}

    void push(const Job& job, int thread) {
        empty_.acquire();
        {
            std::lock_guard lock(mutex_);
            items_.push_back(job);
            log_.log("enqueue", job.id, thread, static_cast<long long>(items_.size()));
        }
        full_.release();
    }

    Job pop(int worker) {
        full_.acquire();
        Job job;
        {
            std::lock_guard lock(mutex_);
            job = items_.front();
            items_.pop_front();
            log_.log("dequeue", job.id, worker, static_cast<long long>(items_.size()));
        }
        empty_.release();
        return job;
    }

private:
    std::counting_semaphore<> empty_, full_;
    std::mutex mutex_;
    std::deque<Job> items_;
    Logger& log_;
};
