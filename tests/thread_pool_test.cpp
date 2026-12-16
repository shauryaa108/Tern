#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#include "test_util.hpp"
#include "thread_pool.hpp"

using namespace tern;
using namespace std::chrono_literals;

void runs_all_tasks() {
    std::atomic<int> count{0};
    {
        ThreadPool pool(4, 1000);
        for (int i = 0; i < 500; ++i) CHECK(pool.try_submit([&] { ++count; }));
        pool.shutdown();  // drains the queue
    }
    CHECK(count == 500);
}

void bounded_queue_rejects_when_full() {
    std::atomic<bool> release{false};
    ThreadPool pool(1, 2);
    CHECK(pool.try_submit([&] { while (!release) std::this_thread::sleep_for(1ms); }));
    std::this_thread::sleep_for(50ms);  // worker picks it up
    CHECK(pool.try_submit([] {}));
    CHECK(pool.try_submit([] {}));
    CHECK(!pool.try_submit([] {}));   // queue (size 2) is full
    CHECK(pool.queue_depth() == 2);
    release = true;
    pool.shutdown();
    CHECK(!pool.try_submit([] {}));   // closed after shutdown
}

void survives_throwing_task() {
    std::atomic<int> count{0};
    ThreadPool pool(2, 10);
    pool.try_submit([] { throw 42; });
    pool.try_submit([&] { ++count; });
    pool.shutdown();
    CHECK(count == 1);
}

void many_producers() {
    std::atomic<int> done{0};
    ThreadPool pool(4, 100000);
    std::vector<std::thread> producers;
    for (int t = 0; t < 4; ++t) {
        producers.emplace_back([&] {
            for (int i = 0; i < 1000; ++i) pool.try_submit([&] { ++done; });
        });
    }
    for (auto& p : producers) p.join();
    pool.shutdown();
    CHECK(done == 4000);
}

int main() {
    RUN(runs_all_tasks);
    RUN(bounded_queue_rejects_when_full);
    RUN(survives_throwing_task);
    RUN(many_producers);
    std::cout << "thread_pool_test: all passed\n";
    return 0;
}
