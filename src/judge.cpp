#include "common.hpp"
#include "limits.hpp"
#include "logger.hpp"
#include "queue.hpp"
#include "scoreboard.hpp"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <thread>

namespace {
double ms(Clock::time_point from, Clock::time_point to) {
    return std::chrono::duration<double, std::milli>(to - from).count();
}

std::ofstream open_csv(const std::filesystem::path& path) {
        std::ofstream out(path);
        if (!out) throw std::runtime_error("cannot write " + path.string());
        out << std::fixed << std::setprecision(3);
        return out;
    }
}

void run_judge(const Config& cfg, const std::vector<Job>& jobs) {
    std::filesystem::create_directories(cfg.out);

    const auto start = Clock::now();
    Logger log(start);
    BoundedQueue queue(cfg.queue, log);
    Slots slots(cfg.slots, log);
    ResourceMonitor monitor(cfg.total, log);
    Scoreboard board(cfg.board == "rw", log);
    const bool multi = cfg.mode == "multi";

    std::atomic<size_t> next_job{0};
    std::atomic<long long> rejected{0}, reads{0}, bad_reads{0};
    std::atomic<bool> stop_readers{false};

    auto producer = [&](int self) {
        for (size_t i; (i = next_job.fetch_add(1)) < jobs.size();) {
            Job job = jobs[i];
            const Resources& n = job.need;
            if (n.cpu > cfg.total.cpu || n.mem > cfg.total.mem || n.gpu > cfg.total.gpu) {
                log.log("reject", job.id, self);
                ++rejected;
                continue;
            }
            job.submitted = Clock::now();
            log.log("submit", job.id, self);
            queue.push(job, self);
        }
    };

    auto worker = [&](int self) {
        for (;;) {
            const Job job = queue.pop(self);
            if (job.id == -1) break;
            const auto dequeued = Clock::now();
            log.log("request", job.id, self, job.need.cpu, job.need.mem, job.need.gpu);

            if (multi) monitor.acquire(job.need, job.id, self);
            else slots.acquire(job.id, self);

            const auto run_start = Clock::now();
            log.log("run_start", job.id, self);
            std::this_thread::sleep_for(std::chrono::milliseconds(job.duration_ms));
            const auto run_end = Clock::now();
            log.log("run_end", job.id, self);

            if (multi) monitor.release(job.need, job.id, self);
            else slots.release(job.id, self);

            board.commit({job.id, job.user, job.accepted, job.need, self,
                          ms(job.submitted, dequeued), ms(dequeued, run_start),
                          ms(run_start, run_end), ms(job.submitted, run_end), 0.0},
                         self);
        }
    };

    auto reader = [&](int self) {
        while (!stop_readers.load()) {
            if (!board.read(self, std::chrono::milliseconds(cfg.read_ms))) ++bad_reads;
            ++reads;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    };

    std::vector<std::thread> readers, workers, producers;
    for (int i = 0; i < cfg.readers; ++i) readers.emplace_back(reader, i);
    for (int i = 0; i < cfg.workers; ++i) workers.emplace_back(worker, i);
    for (int i = 0; i < cfg.producers; ++i) producers.emplace_back(producer, i);

    for (auto& t : producers) t.join();
    for (int i = 0; i < cfg.workers; ++i) queue.push(Job{}, -1);
    for (auto& t : workers) t.join();
    const double elapsed = ms(start, Clock::now());
    stop_readers = true;
    for (auto& t : readers) t.join();
    const double full_elapsed = ms(start, Clock::now());

    const std::filesystem::path dir = cfg.out;
    double queue_sum = 0, resource_sum = 0, wait_sum = 0;

    auto results = open_csv(dir / "results.csv");
    results << "id,user,accepted,cpu,mem,gpu,worker,queue_ms,resource_ms,run_ms,total_ms,commit_wait_ms\n";
    for (const Result& r : board.results()) {
        results << r.id << ',' << r.user << ',' << r.accepted << ',' << r.need.cpu << ','
                << r.need.mem << ',' << r.need.gpu << ',' << r.worker << ',' << r.queue_ms << ','
                << r.resource_ms << ',' << r.run_ms << ',' << r.total_ms << ','
                << r.commit_wait_ms << '\n';
        queue_sum += r.queue_ms;
        resource_sum += r.resource_ms;
        wait_sum += r.commit_wait_ms;
    }

    const size_t completed = board.results().size();
    const double n = completed ? static_cast<double>(completed) : 1.0;
    auto summary = open_csv(dir / "summary.csv");
    summary << "input,rejected,completed,accepted,bad_reads,reads,elapsed_ms,full_elapsed_ms,"
               "throughput,mean_queue_ms,mean_resource_ms,mean_commit_wait_ms,workers,queue,"
               "slots,cpu,mem,gpu,mode,board\n";
    summary << jobs.size() << ',' << rejected << ',' << completed << ',' << board.accepted() << ','
            << bad_reads << ',' << reads << ',' << elapsed << ',' << full_elapsed << ','
            << (completed ? 1000.0 * completed / elapsed : 0.0) << ',' << queue_sum / n << ','
            << resource_sum / n << ',' << wait_sum / n << ',' << cfg.workers << ',' << cfg.queue
            << ',' << cfg.slots << ',' << cfg.total.cpu << ',' << cfg.total.mem << ','
            << cfg.total.gpu << ',' << cfg.mode << ',' << cfg.board << '\n';

    auto events = open_csv(dir / "events.csv");
    events << "time_ms,event,id,thread,a,b,c\n";
    for (const Event& e : log.events())
        events << e.time_ms << ',' << e.name << ',' << e.id << ',' << e.thread << ',' << e.a << ','
               << e.b << ',' << e.c << '\n';

    for (std::ofstream* f : {&results, &summary, &events})
        if (!f->flush()) throw std::runtime_error("error while writing output");
}
