#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/Screens.hpp"
#include "haylen/platform/native/HaylenNative.h"
#include "haylen/platform/native/NativeApi.hpp"
#include "platform/Process.hpp"
#include "platform/ScreenRelay.hpp"
#include "platform/headless/HeadlessDevice.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::platform {

// The screen that shows belongs to the process, so every test ends the one it left open.
class ScreensTest : public ::testing::Test {
  protected:
    // The screens that a native library opened, by the JSON of their parameters.
    struct LibraryScreens {
        std::vector<std::string> opened;

        static void open(void* user, std::uint64_t, const char* paramsJson, const HaylenNativeBuffer*, std::size_t) {
            static_cast<LibraryScreens*>(user)->opened.emplace_back(paramsJson);
        }
    };

    void TearDown() override {
        if (const std::optional<haylen::platform::ScreenRelay::Screen> showing = haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().getShowing()) {
            haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(showing->id, false, "null");
        }

        static_cast<void>(haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().take());
    }

    // An app with the plugin shop, whose Lua module opens its paywall and keeps what the screen answered and what the listener of screenRestored heard.
    static std::map<std::string, std::string> shopFiles() {
        // clang-format off
        return {
            {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"shop": {}}})"},
            {"plugins/shop/plugin.json", R"({"contract": 1, "id": "shop", "version": "1.0.0", "platforms": ["ios"]})"},
            {"source/main.lua", R"(
                async = require('async')
                haylen = require('haylen')
                bridge = require('haylen.bridge')
                shop = bridge.plugin('shop')
                function open(params, options)
                    answer, failure = nil, nil
                    local promise = shop:openScreenAsync('paywall', params, options)
                    async.spawn(function()
                        local value, _, reason = promise:await()
                        answer, failure = value, reason
                    end)
                    return promise
                end
            )"},
        };
        // clang-format on
    }
};

TEST_F(ScreensTest, OpensTheScreenOnceTheCoverHoldsAndAnswersWithItsResult) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    haylen::platform::Screens& screens = engine.getScreens();
    std::optional<haylen::platform::Bridge::Result> answer;
    const std::uint64_t id = screens.open("shop", "paywall", {.json = {{"offer", "gold"}}}, {.state = {{"level", 3}}}, [&answer](haylen::platform::Bridge::Result result) { answer = std::move(result); });
    EXPECT_TRUE(screens.isShowing());
    EXPECT_EQ(screens.getPendingCount(), 1U);

    // The platform receives the screen at the start of the next frame, when the app is covered already.
    EXPECT_TRUE(fixture.device().getScreenRequests().empty());
    EXPECT_FALSE(engine.isAppCovered());
    fixture.frames(1);
    EXPECT_TRUE(engine.isAppCovered());
    EXPECT_EQ(engine.getAppState(), haylen::core::Engine::AppState::Inactive);
    EXPECT_TRUE(engine.isHalted());
    EXPECT_TRUE(engine.getService<haylen::audio::Audio>().getMixer().isOutputMuted());
    ASSERT_EQ(fixture.device().getScreenRequests().size(), 1U);
    const haylen::platform::ScreenRequest& request = fixture.device().getScreenRequests()[0];
    EXPECT_EQ(request.id, id);
    EXPECT_EQ(request.plugin, "shop");
    EXPECT_EQ(request.screen, "paywall");
    EXPECT_EQ(request.params.json.dump(), R"({"offer":"gold"})");
    EXPECT_EQ(request.state.dump(), R"({"level":3})");
    EXPECT_TRUE(request.opaque);

    // The end of the screen uncovers the app and answers the call in the same frame, and a second end changes nothing.
    fixture.frames(2);
    EXPECT_FALSE(answer);
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(id, true, R"({"bought": true, "receipt": {"$bytes": 0}})", {{std::byte{7}}});
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(id, false, R"("again")");
    fixture.frames(1);
    ASSERT_TRUE(answer);
    EXPECT_TRUE(answer->ok);
    EXPECT_EQ(answer->value.json.dump(), R"({"bought":true,"receipt":{"$bytes":0}})");
    EXPECT_EQ(answer->value.buffers, (std::vector<std::vector<std::byte>>{{std::byte{7}}}));
    EXPECT_FALSE(engine.isAppCovered());
    EXPECT_EQ(engine.getAppState(), haylen::core::Engine::AppState::Active);
    EXPECT_FALSE(engine.getService<haylen::audio::Audio>().getMixer().isOutputMuted());
    EXPECT_FALSE(screens.isShowing());
    EXPECT_EQ(screens.getPendingCount(), 0U);

    // Failures of the platform reach the call with their code.
    answer.reset();
    const std::uint64_t closed = screens.open("shop", "paywall", {}, {}, [&answer](haylen::platform::Bridge::Result result) { answer = std::move(result); });
    fixture.frames(1);
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(closed, false, R"({"message": "The user closed the paywall.", "code": "cancelled"})");
    fixture.frames(1);
    ASSERT_TRUE(answer);
    EXPECT_EQ(answer->error.message, "The user closed the paywall.");
    EXPECT_EQ(answer->error.code, "cancelled");

    // A screen that nobody waits for ends all the same, and so does one that could not open.
    const std::uint64_t unheard = screens.open("shop", "paywall", {}, {}, nullptr);
    screens.open("shop", "offer", {}, {}, nullptr);
    fixture.frames(1);
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(unheard, true, "null");
    fixture.frames(1);
    EXPECT_FALSE(screens.isShowing());
    EXPECT_EQ(screens.getPendingCount(), 0U);
}

TEST_F(ScreensTest, DrawsNothingUnderAnOpaqueScreen) {
    test::LuaFixture fixture({{"source/main.lua", "renders = 0 require('haylen.scene').push({render = function() renders = renders + 1 end})"}});
    haylen::platform::Screens& screens = fixture.engine().getScreens();
    const auto rendered = [&fixture] { return std::stoi(fixture.lua("return renders")); };
    fixture.frames(5);
    int before = rendered();
    EXPECT_GT(before, 0);

    // A halted app draws its covered frame once under a screen that lets it show through, and nothing under an opaque one.
    const std::uint64_t translucent = screens.open("shop", "offer", {}, {.opaque = false}, [](const haylen::platform::Bridge::Result&) {});
    fixture.frames(3);
    EXPECT_TRUE(fixture.engine().isHalted());
    EXPECT_EQ(rendered() - before, 1);
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(translucent, true, "null");
    fixture.frames(1);

    before = rendered();
    const std::uint64_t opaque = screens.open("shop", "paywall", {}, {}, [](const haylen::platform::Bridge::Result&) {});
    fixture.frames(3);
    EXPECT_EQ(rendered() - before, 0);
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(opaque, true, "null");
    fixture.frames(1);
    EXPECT_EQ(rendered() - before, 1);
}

TEST_F(ScreensTest, OpensOneScreenAtATime) {
    test::LuaFixture fixture;
    haylen::platform::Screens& screens = fixture.engine().getScreens();
    std::vector<std::string> codes;
    const auto record = [&codes](const haylen::platform::Bridge::Result& result) { codes.push_back(result.ok ? "ok" : result.error.code.get<std::string>()); };

    // A second screen fails while the first shows, whichever app opened it, and never reaches the platform.
    const std::uint64_t first = screens.open("shop", "paywall", {}, {}, record);
    screens.open("shop", "offer", {}, {}, record);
    EXPECT_TRUE(codes.empty()) << "A failure arrives at the next pump, like every answer.";
    fixture.frames(1);
    screens.open("shop", "offer", {}, {}, record);
    fixture.frames(1);
    EXPECT_EQ(codes, (std::vector<std::string>{"busy", "busy"}));
    EXPECT_EQ(fixture.device().getScreenRequests().size(), 1U);
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(first, true, "null");
    fixture.frames(1);
    EXPECT_EQ(codes, (std::vector<std::string>{"busy", "busy", "ok"}));
    EXPECT_FALSE(screens.isShowing());

    // Screens need a plugin, a name, parameters whose bytes came with them and a positive timeout.
    EXPECT_THROW(screens.open("", "paywall", {}, {}, record), std::invalid_argument);
    EXPECT_THROW(screens.open("shop", "", {}, {}, record), std::invalid_argument);
    EXPECT_THROW(screens.open("shop", "paywall", {.json = {{"image", {{"$bytes", 0}}}}}, {}, record), std::invalid_argument);
    EXPECT_THROW(screens.open("shop", "paywall", {}, {.timeout = std::chrono::seconds(0)}, record), std::invalid_argument);
    EXPECT_FALSE(screens.isShowing());
}

TEST_F(ScreensTest, WaitsUntilTheInactiveAppIsActiveAndThenOpens) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    haylen::platform::Screens& screens = engine.getScreens();
    const std::vector<haylen::platform::ScreenRequest>& requests = fixture.device().getScreenRequests();
    std::vector<std::string> codes;
    const auto record = [&codes](const haylen::platform::Bridge::Result& result) { codes.push_back(result.ok ? "ok" : result.error.code.get<std::string>()); };

    // The screen waits while the window has no focus, without covering the app, and a second screen fails with busy meanwhile.
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    const std::uint64_t id = screens.open("shop", "paywall", {.json = {{"offer", "gold"}}}, {.state = {{"level", 3}}}, record);
    screens.open("shop", "offer", {}, {}, record);
    fixture.frames(3);
    EXPECT_EQ(codes, (std::vector<std::string>{"busy"}));
    EXPECT_FALSE(screens.isShowing());
    EXPECT_FALSE(engine.isAppCovered());
    EXPECT_TRUE(requests.empty());
    EXPECT_EQ(screens.getPendingCount(), 1U);

    // Once the app is active the screen covers it, and the platform receives the screen in the frame after, when the cover holds.
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusGained});
    fixture.frames(1);
    EXPECT_TRUE(screens.isShowing());
    EXPECT_TRUE(requests.empty());
    fixture.frames(1);
    EXPECT_TRUE(engine.isAppCovered());
    ASSERT_EQ(requests.size(), 1U);
    EXPECT_EQ(requests[0].id, id);
    EXPECT_EQ(requests[0].params.json.dump(), R"({"offer":"gold"})");
    EXPECT_EQ(requests[0].state.dump(), R"({"level":3})");
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(id, true, "null");
    fixture.frames(1);
    EXPECT_EQ(codes, (std::vector<std::string>{"busy", "ok"}));

    // Native UI that covers the app holds a screen back the same way until it ends.
    fixture.device().getNativeViews().coverApp();
    fixture.frames(1);
    const std::uint64_t held = screens.open("shop", "paywall", {}, {}, record);
    fixture.frames(2);
    EXPECT_EQ(requests.size(), 1U);
    fixture.device().getNativeViews().uncoverApp();
    fixture.frames(2);
    ASSERT_EQ(requests.size(), 2U);
    EXPECT_EQ(requests[1].id, held);
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(held, true, "null");
    fixture.frames(1);
    EXPECT_EQ(codes, (std::vector<std::string>{"busy", "ok", "ok"}));
    EXPECT_FALSE(engine.isAppCovered());
}

TEST_F(ScreensTest, GivesUpAScreenThatWaitsBeforeItReachesThePlatform) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    haylen::platform::Screens& screens = engine.getScreens();
    std::vector<std::string> codes;
    const auto record = [&codes](const haylen::platform::Bridge::Result& result) { codes.push_back(result.ok ? "ok" : result.error.code.get<std::string>()); };

    // The timeout counts while the screen waits, and a cancel ends a waiting screen at once.
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    screens.open("shop", "paywall", {}, {.timeout = std::chrono::milliseconds(20)}, record);
    ASSERT_TRUE(fixture.frameUntil([&codes] { return !codes.empty(); }));
    const std::uint64_t cancelled = screens.open("shop", "paywall", {}, {}, record);
    EXPECT_TRUE(screens.cancel(cancelled));
    EXPECT_FALSE(screens.cancel(cancelled));

    // Neither screen opens once the app is active, and nothing covered the app.
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusGained});
    fixture.frames(3);
    EXPECT_EQ(codes, (std::vector<std::string>{"timeout", "cancelled"}));
    EXPECT_TRUE(fixture.device().getScreenRequests().empty());
    EXPECT_TRUE(fixture.device().getCancelledScreens().empty());
    EXPECT_FALSE(screens.isShowing());
    EXPECT_FALSE(engine.isAppCovered());
    EXPECT_EQ(screens.getPendingCount(), 0U);
}

TEST_F(ScreensTest, FailsInTheBackground) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    haylen::platform::Screens& screens = engine.getScreens();
    std::vector<haylen::platform::Bridge::Result> answers;
    const auto record = [&answers](haylen::platform::Bridge::Result result) { answers.push_back(std::move(result)); };

    // A screen fails at once in the background, and a screen that waits fails once the app goes there.
    engine.handleEvent({.type = haylen::platform::Event::Type::Suspended});
    screens.open("shop", "paywall", {}, {}, record);
    fixture.frames(1);
    engine.handleEvent({.type = haylen::platform::Event::Type::Resumed});
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    screens.open("shop", "offer", {}, {}, record);
    fixture.frames(1);
    EXPECT_EQ(answers.size(), 1U);
    engine.handleEvent({.type = haylen::platform::Event::Type::Suspended});
    fixture.frames(1);
    engine.handleEvent({.type = haylen::platform::Event::Type::Resumed});
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusGained});
    fixture.frames(2);

    ASSERT_EQ(answers.size(), 2U);
    EXPECT_EQ(answers[0].error.code, "notActive");
    EXPECT_EQ(answers[0].error.message, "The screen \"paywall\" of \"shop\" cannot open while the app is in the background.");
    EXPECT_EQ(answers[1].error.code, "notActive");
    EXPECT_EQ(answers[1].error.message, "The screen \"offer\" of \"shop\" cannot open while the app is in the background.");
    EXPECT_TRUE(fixture.device().getScreenRequests().empty());
    EXPECT_FALSE(screens.isShowing());
    EXPECT_EQ(screens.getPendingCount(), 0U);
}

TEST_F(ScreensTest, KeepsTheAppCoveredUntilACancelledScreenIsGone) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    haylen::platform::Screens& screens = engine.getScreens();
    std::vector<std::string> codes;
    const auto record = [&codes](const haylen::platform::Bridge::Result& result) { codes.push_back(result.ok ? "ok" : result.error.code.get<std::string>()); };

    // The call fails at once, while the platform dismisses the screen and the cover lasts until it reports the screen gone.
    const std::uint64_t id = screens.open("shop", "paywall", {}, {}, record);
    fixture.frames(1);
    EXPECT_TRUE(screens.cancel(id));
    EXPECT_FALSE(screens.cancel(id));
    EXPECT_EQ(fixture.device().getCancelledScreens(), (std::vector<std::uint64_t>{id}));
    fixture.frames(1);
    EXPECT_EQ(codes, (std::vector<std::string>{"cancelled"}));
    EXPECT_TRUE(engine.isAppCovered());
    std::vector<std::string> restored;
    engine.getPlatform().on("shop.screenRestored", [&restored](const haylen::platform::Bridge::Payload& payload) { restored.push_back(payload.json.dump()); });
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(id, false, R"({"message": "Dismissed.", "code": "cancelled"})");
    fixture.frames(1);
    EXPECT_FALSE(engine.isAppCovered());
    EXPECT_TRUE(restored.empty()) << "The app gave the screen up, so its end reaches nobody.";

    // A screen cancelled before it reached the platform never reaches it.
    const std::uint64_t early = screens.open("shop", "paywall", {}, {}, record);
    EXPECT_TRUE(screens.cancel(early));
    EXPECT_FALSE(screens.isShowing());
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getScreenRequests().size(), 1U);
    EXPECT_FALSE(engine.isAppCovered());
    EXPECT_EQ(codes, (std::vector<std::string>{"cancelled", "cancelled"}));
}

TEST_F(ScreensTest, GivesUpAScreenWhoseTimeoutPassed) {
    test::LuaFixture fixture;
    haylen::platform::Screens& screens = fixture.engine().getScreens();
    std::optional<haylen::platform::Bridge::Result> answer;
    const std::uint64_t id = screens.open("shop", "paywall", {}, {.timeout = std::chrono::milliseconds(20)}, [&answer](haylen::platform::Bridge::Result result) { answer = std::move(result); });
    ASSERT_TRUE(fixture.frameUntil([&answer] { return answer.has_value(); }));
    EXPECT_EQ(answer->error.code, "timeout");
    EXPECT_EQ(answer->error.message, "The screen \"paywall\" of \"shop\" timed out.");
    EXPECT_EQ(fixture.device().getCancelledScreens(), (std::vector<std::uint64_t>{id}));
    EXPECT_TRUE(screens.isShowing());
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(id, false, R"({"message": "Dismissed.", "code": "cancelled"})");
    fixture.frames(1);
    EXPECT_FALSE(screens.isShowing());
}

TEST_F(ScreensTest, HandsTheEndToTheNextAppWithTheStateAfterARestart) {
    test::LuaFixture fixture(shopFiles());
    fixture.runLua("open({offer = 'gold'}, {state = {level = 3, deck = {'a', 'b'}}})");
    fixture.frames(1);
    ASSERT_EQ(fixture.device().getScreenRequests().size(), 1U);
    const std::uint64_t id = fixture.device().getScreenRequests()[0].id;

    // The screen outlives the app, so the restarted app is covered from its first frame and opens no other screen.
    fixture.restart();
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(haylen.appCovered()) .. ' ' .. tostring(bridge.screenShowing())"), "true true");
    fixture.runLua("open()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return failure ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return failure.code"), "busy");

    // The end waits for the first listener of screenRestored, however late it connects, with the state the earlier app gave.
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(id, true, R"({"bought": true, "receipt": {"$bytes": 0}})", {{std::byte{'o'}, std::byte{'k'}}});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(haylen.appCovered()) .. ' ' .. tostring(bridge.screenShowing())"), "false false");
    fixture.runLua("restored = {} shop:on('screenRestored', function(ending) restored[#restored + 1] = ending end)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local ending = restored[1] return table.concat({#restored, ending.screen, tostring(ending.result.bought), ending.result.receipt, ending.state.level, ending.state.deck[2], tostring(ending.error)}, ' ')"), "1 paywall true ok 3 b nil");

    // A screen that the platform kept across the end of the process ends the same way, with its failure as the error.
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().restore("shop", "paywall", R"({"level": 4})", false, R"({"message": "The user closed the paywall.", "code": "cancelled"})");
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().restore("shop", "", "null", true, "null");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local ending = restored[2] return table.concat({#restored, ending.screen, ending.state.level, ending.error.code, ending.error.message, tostring(ending.result)}, ' ')"), "2 paywall 4 cancelled The user closed the paywall. nil");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(ScreensTest, OpensScreensFromLuaWithOptions) {
    test::LuaFixture fixture(shopFiles());
    fixture.runLua("first = open({offer = 'gold', image = bridge.bytes('\\1\\2')}, {state = {level = 3}, opaque = false, timeout = 30})");
    EXPECT_EQ(fixture.lua("return tostring(bridge.screenShowing()) .. ' ' .. tostring(first:isDone())"), "true false");
    fixture.frames(1);
    ASSERT_EQ(fixture.device().getScreenRequests().size(), 1U);
    const haylen::platform::ScreenRequest& request = fixture.device().getScreenRequests()[0];
    EXPECT_EQ(request.params.json.dump(), R"({"image":{"$bytes":0},"offer":"gold"})");
    EXPECT_EQ(request.params.buffers, (std::vector<std::vector<std::byte>>{{std::byte{1}, std::byte{2}}}));
    EXPECT_EQ(request.state.dump(), R"({"level":3})");
    EXPECT_FALSE(request.opaque);

    // The result settles the promise, whose await returns it, with the bytes of the platform as a string.
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(request.id, true, R"({"bought": true, "receipt": {"$bytes": 0}})", {{std::byte{'o'}, std::byte{'k'}}});
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return answer ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return table.concat({tostring(first:isDone()), tostring(answer.bought), answer.receipt, tostring(failure)}, ' ')"), "true true ok nil");

    // A cancellation rejects the promise with the code cancelled and dismisses the screen.
    fixture.runLua("cancellation = haylen.newCancellation() second = open(nil, {cancel = cancellation}) cancellation:cancel()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return failure ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return table.concat({failure.code, failure.message}, ' ')"), "cancelled The screen \"paywall\" of \"shop\" was cancelled.");
    EXPECT_TRUE(fixture.device().getCancelledScreens().empty()) << "The screen never reached the platform.";

    // Options are checked like the options of every call.
    EXPECT_NE(fixture.lua("return shop:openScreenAsync('')").find("A screen of the plugin \"shop\" needs a name."), std::string::npos);
    EXPECT_NE(fixture.lua("return shop:openScreenAsync('paywall', nil, {modal = true})").find("modal"), std::string::npos);
    EXPECT_NE(fixture.lua("return shop:openScreenAsync('paywall', nil, {timeout = 0})").find("The timeout of a screen is a positive number of seconds."), std::string::npos);
    EXPECT_NE(fixture.lua("return shop:openScreenAsync('paywall', nil, {state = {image = bridge.bytes('x')}})").find("The state of a screen is JSON without bytes."), std::string::npos);
    EXPECT_FALSE(fixture.engine().getScreens().isShowing());
}

TEST_F(ScreensTest, OpensTheScreensThatNativeLibrariesRegister) {
    test::LuaFixture fixture;
    haylen::platform::Screens& screens = fixture.engine().getScreens();
    const HaylenNativeApi& api = fixture.engine().getService<haylen::platform::PlatformPlugin>().getNativeApi().getTable();
    LibraryScreens library;
    api.registerScreen("", "paywall", &LibraryScreens::open, nullptr, &library);
    api.registerScreen("shop", "paywall", &LibraryScreens::open, nullptr, &library);

    // The library opens the screen before the platform is asked, and a screen without a cancel function keeps showing until the library ends it.
    std::optional<haylen::platform::Bridge::Result> answer;
    const std::uint64_t id = screens.open("shop", "paywall", {.json = {{"offer", "gold"}}}, {}, [&answer](haylen::platform::Bridge::Result result) { answer = std::move(result); });
    fixture.frames(1);
    EXPECT_EQ(library.opened, (std::vector<std::string>{R"({"offer":"gold"})"}));
    EXPECT_TRUE(fixture.device().getScreenRequests().empty());
    EXPECT_TRUE(screens.cancel(id));
    fixture.frames(1);
    EXPECT_TRUE(screens.isShowing());
    api.finishScreen(id, 0, nullptr, nullptr, 0);
    fixture.frames(1);
    EXPECT_FALSE(screens.isShowing());
    ASSERT_TRUE(answer.has_value());
    EXPECT_EQ(answer->error.code, "cancelled");

    // A null opener removes the screen, which then goes to the platform.
    api.registerScreen("shop", "paywall", nullptr, nullptr, nullptr);
    const std::uint64_t platformScreen = screens.open("shop", "paywall", {}, {}, nullptr);
    fixture.frames(1);
    EXPECT_EQ(library.opened.size(), 1U);
    ASSERT_EQ(fixture.device().getScreenRequests().size(), 1U);
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(platformScreen, true, "null");

    // Covers of libraries nest, an uncover without a cover changes nothing, and a window reaches no null target.
    api.uncoverApp();
    api.coverApp();
    fixture.frames(1);
    EXPECT_TRUE(fixture.engine().isAppCovered());
    api.uncoverApp();
    fixture.frames(1);
    EXPECT_FALSE(fixture.engine().isAppCovered());
    EXPECT_EQ(api.getWindow(nullptr), 0);
}

TEST_F(ScreensTest, RestartsTheAppFromLua) {
    test::LuaFixture fixture;
    EXPECT_FALSE(fixture.engine().isRestartRequested());
    fixture.runLua("require('haylen').requestRestart()");
    EXPECT_TRUE(fixture.engine().isRestartRequested());
}

TEST_F(ScreensTest, TakesTheEndsOfScreensFromOtherThreads) {
    test::LuaFixture fixture;
    haylen::platform::Screens& screens = fixture.engine().getScreens();
    int answers = 0;
    for (int round = 0; round < 20; ++round) {
        const std::uint64_t id = screens.open("shop", "paywall", {}, {}, [&answers](const haylen::platform::Bridge::Result& result) { answers += result.ok ? 1 : 0; });
        fixture.frames(1);
        std::atomic<bool> done = false;
        // clang-format off
        std::jthread native([id, &done] {
            haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(id, true, R"({"round": true})");
            haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().restore("shop", "paywall", "null", true, "null");
            done.store(true);
        });
        // clang-format on
        ASSERT_TRUE(fixture.frameUntil([&done] { return done.load(); })) << "The native thread never finished.";
        native.join();
        fixture.frames(1);
    }

    EXPECT_EQ(answers, 20);
    EXPECT_FALSE(screens.isShowing());
    EXPECT_FALSE(fixture.engine().isAppCovered());
}

TEST_F(ScreensTest, DropsTheEndThatArrivedBeforeTheAppGaveTheScreenUp) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    haylen::platform::Screens& screens = engine.getScreens();
    std::vector<std::string> codes;
    std::vector<std::string> restored;
    engine.getPlatform().on("shop.screenRestored", [&restored](const haylen::platform::Bridge::Payload& payload) { restored.push_back(payload.json.dump()); });

    // The platform ends the screen between two frames, and a timer of the app gives the screen up in the next frame, before the pump takes the end.
    const std::uint64_t id = screens.open("shop", "paywall", {}, {}, [&codes](const haylen::platform::Bridge::Result& result) { codes.push_back(result.ok ? "ok" : result.error.code.get<std::string>()); });
    fixture.frames(1);
    haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(id, true, R"({"bought": true})");
    EXPECT_TRUE(screens.cancel(id));
    fixture.frames(2);
    EXPECT_EQ(codes, (std::vector<std::string>{"cancelled"}));
    EXPECT_TRUE(restored.empty()) << "The app gave the screen up, so its end reaches nobody.";
    EXPECT_FALSE(engine.isAppCovered());
}

} // namespace haylen::lua::platform
