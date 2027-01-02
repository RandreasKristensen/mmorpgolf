#pragma once

// Splits independent work (one ground vertex, one mesh chunk, one course) over
// the machine's cores while a course loads. Each index must write only its own
// result, so the outcome is the same on any number of threads. Serial in the
// server module, which has no threads.

#include <algorithm>
#include <cstddef>

#ifndef __wasm__
#include <atomic>
#include <thread>
#include <vector>
#endif

// Calls a worker with every index below `count`, `block` at a time. Each thread
// makes its own worker with `make_worker()`, so the worker can own scratch space.
template <typename worker_maker>
void parallel_with(const std::size_t count, const std::size_t block, const worker_maker& make_worker) {
    if (count == 0) {
        return;
    }
#ifndef __wasm__
    const std::size_t step = std::max<std::size_t>(1, block);
    std::atomic<std::size_t> next{0};
    const auto run = [&] {
        auto work = make_worker();
        for (std::size_t first = next.fetch_add(step); first < count; first = next.fetch_add(step)) {
            for (std::size_t i = first; i < std::min(count, first + step); ++i) {
                work(i);
            }
        }
    };
    const std::size_t blocks = (count + step - 1) / step;
    const std::size_t helpers = std::min<std::size_t>(std::max(1U, std::thread::hardware_concurrency()), blocks) - 1;
    std::vector<std::thread> threads;
    threads.reserve(helpers);
    for (std::size_t i = 0; i < helpers; ++i) {
        threads.emplace_back(run);
    }
    run();
    for (std::thread& thread : threads) {
        thread.join();
    }
#else
    static_cast<void>(block);
    auto work = make_worker();
    for (std::size_t i = 0; i < count; ++i) {
        work(i);
    }
#endif
}

// The same for work that needs no scratch space.
template <typename index_work>
void parallel_for(const std::size_t count, const std::size_t block, const index_work& work) {
    parallel_with(count, block, [&work] { return [&work](const std::size_t i) { work(i); }; });
}
