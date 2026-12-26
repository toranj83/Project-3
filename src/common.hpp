#pragma once
#include <chrono>
#include <string>
#include <vector>

using Clock = std::chrono::steady_clock;

struct Resources {
    long long cpu = 0, mem = 0, gpu = 0;
};

struct Job {
    long long id = -1, user = 0;
    Resources need;
    long long duration_ms = 0;
    int accepted = 0;
    Clock::time_point submitted{};
};

struct Result {
    long long id, user;
    int accepted;
    Resources need;
    int worker;
    double queue_ms, resource_ms, run_ms, total_ms, commit_wait_ms;
};

struct Config {
    std::string input = "workloads/mixed.csv", out = "runs/demo";
    std::string mode = "multi", board = "rw";
    int producers = 4, workers = 8, queue = 4, slots = 3, readers = 3, read_ms = 3;
    Resources total{8, 16, 2};
};

std::vector<Job> load_jobs(const std::string& path);
void run_counter_demo();
void run_judge(const Config& cfg, const std::vector<Job>& jobs);
