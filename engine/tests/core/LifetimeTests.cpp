#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <thread>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::core {

TEST(LifetimeTest, ALifetimeWithoutASourceNeverEnds) {
    const Lifetime lifetime;
    EXPECT_FALSE(lifetime.hasOwner());
    EXPECT_FALSE(lifetime.isEnded());
    EXPECT_TRUE(lifetime == Lifetime());
}

TEST(LifetimeTest, EndsWithItsSourceInEveryCopy) {
    Lifetime copy;
    {
        const LifetimeSource source;
        const Lifetime lifetime = source.getLifetime();
        copy = lifetime;
        EXPECT_TRUE(copy.hasOwner());
        EXPECT_FALSE(copy.isEnded());
        EXPECT_TRUE(copy == lifetime);
    }

    EXPECT_TRUE(copy.isEnded());

    LifetimeSource source;
    const Lifetime before = source.getLifetime();
    source.end();
    EXPECT_TRUE(source.isEnded());
    EXPECT_TRUE(before.isEnded());
    EXPECT_TRUE(source.getLifetime().isEnded());
}

TEST(LifetimeTest, ARestartEndsTheLifetimeItGaveAndGivesANewOne) {
    LifetimeSource source;
    const Lifetime first = source.getLifetime();
    source.restart();
    const Lifetime second = source.getLifetime();
    EXPECT_TRUE(first.isEnded());
    EXPECT_FALSE(second.isEnded());
    EXPECT_FALSE(first == second);
    EXPECT_FALSE(source.isEnded());
}

TEST(LifetimeTest, CopiesAllocateNothing) {
    const LifetimeSource source;
    test::AllocationTracker tracker;
    const Lifetime lifetime = source.getLifetime();
    const Lifetime copy = lifetime;
    EXPECT_FALSE(copy.isEnded());
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST(LifetimeTest, AGuardedCallbackRunsOnlyWhileTheLifetimeLasts) {
    LifetimeSource source;
    int calls = 0;
    const std::function<void(int)> guarded = source.getLifetime().guard(std::function<void(int)>([&calls](int step) { calls += step; }));
    guarded(2);
    source.end();
    guarded(3);
    EXPECT_EQ(calls, 2);

    const std::function<void(int)> unowned = Lifetime().guard(std::function<void(int)>([&calls](int step) { calls += step; }));
    unowned(5);
    EXPECT_EQ(calls, 7);
}

TEST(LifetimeTest, AnotherThreadSeesTheEnd) {
    LifetimeSource source;
    std::atomic<bool> seen = false;

    // clang-format off
    std::thread reader([lifetime = source.getLifetime(), &seen] {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!lifetime.isEnded() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::yield();
        }

        seen = lifetime.isEnded();
    });
    // clang-format on

    source.end();
    reader.join();
    EXPECT_TRUE(seen);
}

} // namespace haylen::core
