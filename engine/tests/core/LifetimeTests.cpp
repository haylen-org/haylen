#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/Screens.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestDevice.hpp"

namespace haylen::core {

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

    EXPECT_FALSE(source.getLifetime().guard(std::function<void(int)>()));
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

TEST(LifetimeTest, AnEndActionThatAnotherOneDisconnectsNeverRuns) {
    LifetimeSource source;
    int calls = 0;
    Connection later;
    const Connection first = source.getLifetime().onEnd([&later] { later.disconnect(); });
    later = source.getLifetime().onEnd([&calls] { ++calls; });
    source.end();
    EXPECT_EQ(calls, 0);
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

// The calls of the engine that answer later reach the owner that lives and never the one that ended, while what they were asked for still happens.
TEST(LifetimeTest, EndsTheAnswersOfTheCallsOfTheEngine) {
    test::EngineFixture fixture({}, nullptr, {.nativeParts = test::TestDevice::NativeParts::None});
    Engine& engine = fixture.engine();
    engine.getAssets().defineGroup("nothing", {});

    // clang-format off
    const auto ask = [&engine](const Lifetime& owner, std::set<std::string>& heard) {
        const auto hear = [&heard](const std::string& call) { return [&heard, call](const platform::SystemAnswer&) { heard.insert(call); }; };
        engine.getWindow().setKeepScreenOn(true, hear("keepScreenOn"), owner);
        engine.getWindow().setFullscreen(true, hear("fullscreen"), owner);
        engine.getDisplays().requestEveryScreen(hear("everyScreen"), owner);
        engine.getSystem().writeClipboard("Island", hear("writeClipboard"), owner);
        engine.getSystem().readClipboard([&heard](const platform::SystemAnswer&, const std::string&) { heard.insert("readClipboard"); }, owner);
        engine.captureScreen([&heard](const core::Result<graphics::Image>&) { heard.insert("captureScreen"); }, owner);
        engine.getContent().acquire({}, {}, [&heard](const core::Result<void, content::Error>&) { heard.insert("acquire"); }, owner);
        engine.getAssets().preload("nothing", {}, [&heard](const std::vector<assets::Manager::GroupFailure>&) { heard.insert("preload"); }, owner);
        static_cast<void>(engine.getPlatform().call("nobody.answers", {.json = Json::object()}, [&heard](const platform::Bridge::Result&) { heard.insert("call"); }, std::nullopt, owner));
        static_cast<void>(engine.getScreens().open("nobody", "screen", {.json = Json::object()}, {}, [&heard](const platform::Bridge::Result&) { heard.insert("open"); }, owner));
    };
    // clang-format on

    LifetimeSource gone;
    const Lifetime ended = gone.getLifetime();
    gone.end();
    std::set<std::string> silent;
    ask(ended, silent);

    const LifetimeSource living;
    std::set<std::string> heard;
    ask(living.getLifetime(), heard);
    ASSERT_TRUE(fixture.frameUntil([&heard] { return heard.size() == 10; })) << heard.size();
    fixture.frames(2);

    EXPECT_TRUE(silent.empty()) << *silent.begin();
    EXPECT_EQ(engine.getSystem().getClipboard(), "Island");
}

} // namespace haylen::core
