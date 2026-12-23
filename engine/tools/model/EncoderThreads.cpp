#include "model/EncoderThreads.hpp"

#include <algorithm>
#include <atomic>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace haylen::tools::model {

unsigned EncoderThreads::getCount() noexcept {
    return std::max(1U, std::thread::hardware_concurrency());
}

void EncoderThreads::run(unsigned count, const std::function<void(unsigned index)>& work) {
    std::exception_ptr failure;
    std::mutex guard;
    {
        std::vector<std::jthread> threads;
        threads.reserve(count);
        for (unsigned index = 0; index < count; ++index) {
            // clang-format off
            threads.emplace_back([&work, &failure, &guard, index] {
                try {
                    work(index);
                } catch (...) {
                    const std::scoped_lock lock(guard);
                    if (!failure) {
                        failure = std::current_exception();
                    }
                }
            });
            // clang-format on
        }
    }

    if (failure) {
        std::rethrow_exception(failure);
    }
}

void EncoderThreads::runEach(unsigned count, int items, const std::function<void(int item)>& work) {
    std::atomic<int> next = 0;
    // clang-format off
    run(std::min(count, static_cast<unsigned>(items)), [&](unsigned) {
        for (int item = next++; item < items; item = next++) {
            work(item);
        }
    });
    // clang-format on
}

} // namespace haylen::tools::model
