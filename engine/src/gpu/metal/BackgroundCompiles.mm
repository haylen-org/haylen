#include "gpu/metal/BackgroundCompiles.hpp"

#include <algorithm>
#include <utility>

namespace haylen::gpu::metal {

void BackgroundCompiles::start(std::uint64_t pipeline, Compile compile) {
    add({.pipeline = pipeline, .compile = std::move(compile)});
    runNext();
}

void BackgroundCompiles::add(Waiting next) {
    const std::scoped_lock lock(mutex);
    if (!closed) {
        waiting.push_back(std::move(next));
    }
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
    closed = true;
}

// A compile that ends at once starts the next one from inside its own start, so each turn takes one compile alone.
void BackgroundCompiles::runNext() {
    while (true) {
        Waiting next;
        {
            const std::scoped_lock lock(mutex);
            if (waiting.empty() || running == atOnce) {
                return;
            }

            next = std::move(waiting.front());
            waiting.pop_front();
            ++running;
        }

        // clang-format off
        next.compile(next.attempt, [held = shared_from_this(), next](Outcome outcome) {
            {
                const std::scoped_lock lock(held->mutex);
                --held->running;
            }

            if (outcome == Outcome::Again && next.attempt < kMostAttempts) {
                held->add({.pipeline = next.pipeline, .compile = next.compile, .attempt = next.attempt + 1});
            }

            held->runNext();
        });
        // clang-format on
    }
}

} // namespace haylen::gpu::metal
