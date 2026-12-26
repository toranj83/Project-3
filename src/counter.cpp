#include "common.hpp"

#include <atomic>
#include <barrier>
#include <iostream>
#include <mutex>
#include <thread>

namespace {
constexpr int kRounds = 1000;

template <class F>
void run_two(F body) {
    std::thread a(body), b(body);
    a.join();
    b.join();
}

int broken() {
    std::atomic<int> counter{0};
    std::barrier<> sync(2);
    run_two([&] {
        for (int i = 0; i < kRounds; ++i) {
            const int value = counter.load();
            sync.arrive_and_wait();
            counter.store(value + 1);
            sync.arrive_and_wait();
        }
    });
    return counter.load();
}

int fixed() {
    int counter = 0;
    std::mutex m;
    run_two([&] {
        for (int i = 0; i < kRounds; ++i) {
            std::lock_guard lock(m);
            ++counter;
        }
    });
    return counter;
}

int fetch_add() {
        std::atomic<int> counter{0};
        run_two([&] {
            for (int i = 0; i < kRounds; ++i) counter.fetch_add(1);
        });
        return counter.load();
    }
}  // namespace

void run_counter_demo() {
    const int b = broken(), f = fixed(), a = fetch_add();
    std::cout << "Expected=" << 2 * kRounds << " Broken=" << b << " Fixed=" << f
              << " FetchAdd=" << a << '\n';
}
