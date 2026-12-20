#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

#include "haylen/core/Connection.hpp"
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

TEST(LifetimeTest, RunsItsEndActionsOnceInTheOrderTheyWereAdded) {
    LifetimeSource source;
    std::vector<int> order;
    const Connection first = source.getLifetime().onEnd([&order] { order.push_back(1); });
    const Connection second = source.getLifetime().onEnd([&order] { order.push_back(2); });
    EXPECT_TRUE(first.isConnected());
    EXPECT_TRUE(order.empty());

    source.end();
    source.end();
    EXPECT_EQ(order, (std::vector<int>{1, 2}));
    EXPECT_FALSE(first.isConnected());
    EXPECT_FALSE(second.isConnected());
}

TEST(LifetimeTest, AnEndActionThatDisconnectsBeforeTheEndNeverRuns) {
    LifetimeSource source;
    int calls = 0;
    Connection removed = source.getLifetime().onEnd([&calls] { calls += 1; });
    Connection blocked = source.getLifetime().onEnd([&calls] { calls += 10; });
    const Connection kept = source.getLifetime().onEnd([&calls] { calls += 100; });
    removed.disconnect();
    blocked.setBlocked(true);
    EXPECT_FALSE(removed.isConnected());
    EXPECT_TRUE(blocked.isBlocked());

    source.end();
    EXPECT_EQ(calls, 100);
}

TEST(LifetimeTest, AnEndActionThatDisconnectsLeavesTheLifetimeAtOnce) {
    const LifetimeSource source;
    auto token = std::make_shared<int>(0);
    const std::weak_ptr<int> watched = token;
    Connection connection = source.getLifetime().onEnd([token] {});
    token.reset();
    EXPECT_FALSE(watched.expired());

    connection.disconnect();
    EXPECT_TRUE(watched.expired());
}

TEST(LifetimeTest, AnEndActionAddedAfterTheEndRunsAtOnce) {
    LifetimeSource source;
    source.end();
    int calls = 0;
    const Connection connection = source.getLifetime().onEnd([&calls] { ++calls; });
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(connection.isConnected());

    const Connection unowned = Lifetime().onEnd([&calls] { ++calls; });
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(unowned.isConnected());
}

TEST(LifetimeTest, ARestartRunsTheEndActionsOfTheLifetimeItEnded) {
    LifetimeSource source;
    int first = 0;
    int second = 0;
    const Connection before = source.getLifetime().onEnd([&first] { ++first; });
    source.restart();
    EXPECT_EQ(first, 1);

    const Connection after = source.getLifetime().onEnd([&second] { ++second; });
    EXPECT_EQ(second, 0);
    source.restart();
    EXPECT_EQ(first, 1);
    EXPECT_EQ(second, 1);
}

TEST(LifetimeTest, RunsItsEndActionsOnTheThreadThatEndsIt) {
    LifetimeSource source;
    std::thread::id ranOn;
    const Connection connection = source.getLifetime().onEnd([&ranOn] { ranOn = std::this_thread::get_id(); });

    std::thread ender([&source] { source.end(); });
    const std::thread::id enderId = ender.get_id();
    ender.join();
    EXPECT_EQ(ranOn, enderId);
}

TEST(LifetimeTest, AnEndActionMayAddAnotherToTheLifetimeThatEnds) {
    LifetimeSource source;
    const Lifetime lifetime = source.getLifetime();
    int calls = 0;
    Connection inner;
    const Connection outer = lifetime.onEnd([&lifetime, &calls, &inner] { inner = lifetime.onEnd([&calls] { ++calls; }); });
    source.end();
    EXPECT_EQ(calls, 1);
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
