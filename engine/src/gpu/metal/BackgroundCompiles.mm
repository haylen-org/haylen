#include "gpu/metal/BackgroundCompiles.hpp"

#include <algorithm>
#include <utility>

namespace haylen::gpu::metal {

void BackgroundCompiles::start(std::uint64_t pipeline, Compile compile) {
    {
        const std::scoped_lock lock(mutex);
        waiting.push_back({.pipeline = pipeline, .compile = std::move(compile)});
    }

    runNext();
}

// What a compile holds goes once the lock is gone, since its last handle may let go of more.
void BackgroundCompiles::drop(std::uint64_t pipeline) noexcept {
    Waiting dropped;
    const std::scoped_lock lock(mutex);
    const auto found = std::ranges::find(waiting, pipeline, &Waiting::pipeline);
    if (found != waiting.end()) {
        dropped = std::move(*found);
        waiting.erase(found);
    }
}

void BackgroundCompiles::close() noexcept {
    std::deque<Waiting> dropped;
    const std::scoped_lock lock(mutex);
    dropped.swap(waiting);
}

// A compile that ends at once starts the next one from inside its own start, so each turn takes one compile alone.
void BackgroundCompiles::runNext() {
    while (true) {
        Compile next;
        {
            const std::scoped_lock lock(mutex);
            if (waiting.empty() || running == atOnce) {
                return;
            }

            next = std::move(waiting.front().compile);
            waiting.pop_front();
            ++running;
        }

        // clang-format off
        next([held = shared_from_this()] {
            {
                const std::scoped_lock lock(held->mutex);
                --held->running;
            }

            held->runNext();
        });
        // clang-format on
    }
}

} // namespace haylen::gpu::metal
