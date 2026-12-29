#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/platform/NativeCallsClient.hpp"
#include "haylen/platform/NativeRepliesClient.hpp"
#include "haylen/platform/Screens.hpp"
#include "platform/EnginePlatform.hpp"
#include "platform/RuntimeServices.hpp"
#include "runtime/Process.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestDevice.hpp"
#include "varn/dataview/DataView.h"
#include "varn/dataview/DataViewJson.h"

namespace haylen::platform {

class NativeCallsTest : public ::testing::Test {
  protected:
    // Opens a screen of the shop and keeps its result.
    static void openPaywall(test::EngineFixture& fixture, std::optional<Bridge::Result>& result) {
        static_cast<void>(fixture.engine().getScreens().open("shop", "paywall", {.json = core::Json::object()}, {}, [&result](Bridge::Result value) { result = std::move(value); }));
    }
};

TEST_F(NativeCallsTest, AnswersTheCallsAndScreensOfAPlatformWithoutNativeParts) {
    test::EngineFixture fixture({}, nullptr, {.nativeParts = test::TestDevice::NativeParts::Unavailable});
    std::optional<Bridge::Result> call;
    std::optional<Bridge::Result> screen;

    static_cast<void>(fixture.engine().getPlatform().call("store.purchase", {.json = core::Json::object()}, [&call](Bridge::Result value) { call = std::move(value); }));
    openPaywall(fixture, screen);
    fixture.frames(3);

    ASSERT_TRUE(call);
    EXPECT_EQ(call->getFailure().code, "noHandler");
    EXPECT_EQ(call->getFailure().message, R"(Nothing answers "store.purchase" on this platform. Check that "plugins" of "haylen.json" lists the plugin that adds it, that the plugin supports this platform and that the name is right.)");
    ASSERT_TRUE(screen);
    EXPECT_EQ(screen->getFailure().code, "noHandler");
    EXPECT_EQ(screen->getFailure().message, R"(Nothing opens the screen "paywall" of the plugin "shop" on this platform. Check that "plugins" of "haylen.json" lists the plugin, that it supports this platform and that the name is right.)");
    EXPECT_TRUE(fixture.engine().getNativeParts().empty());
}

// A share sheet or a paywall that hides the app stays open as long as the person wants, so a capture that the app awaits beside it draws its own frame.
TEST_F(NativeCallsTest, AnswersACaptureWhileAScreenHidesTheApp) {
    test::EngineFixture fixture;
    static_cast<void>(fixture.engine().getScreens().open("shop", "paywall", {.json = core::Json::object()}, {}, {}));
    fixture.frames(3);
    ASSERT_EQ(fixture.device().getScreenRequests().size(), 1U);
    ASSERT_TRUE(fixture.engine().getScreens().isShowing());

    bool captured = false;
    fixture.engine().captureScreen([&captured](const core::Result<graphics::Image>& image) { captured = image.isOk(); });
    EXPECT_TRUE(fixture.frameUntil([&captured] { return captured; }));
    EXPECT_TRUE(fixture.engine().getScreens().isShowing());
}

// A call crosses the contract with its bytes copied and its data views shared, so the native part reads the same memory that the app gave.
TEST_F(NativeCallsTest, HandsACallToTheNativePartsWithItsBuffersAndViews) {
    test::EngineFixture fixture;
    fixture.device().setNativePlugins({"camera"});
    const varn::dataview::DataView frame = varn::dataview::DataView::allocate(16);
    const std::vector<std::byte> header{std::byte{1}, std::byte{2}};
    const core::Json params{{"frame", varn::dataview::DataViewJson::write(frame)}, {"header", {{"$bytes", 0}}}};

    static_cast<void>(fixture.engine().getPlatform().call("camera.show", {.json = params, .buffers = {header}}, {}));

    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 1U);
    const test::TestDevice::PlatformCall& received = fixture.device().getPlatformCalls().front();
    EXPECT_EQ(received.method, "camera.show");
    EXPECT_EQ(core::Json::parse(received.paramsJson), params);
    ASSERT_EQ(received.buffers.size(), 1U);
    EXPECT_EQ(received.buffers.front(), header);
    ASSERT_EQ(received.views.size(), 1U);
    EXPECT_EQ(received.views.front().data(), frame.data());
    EXPECT_EQ(fixture.engine().getNativeParts(), std::vector<std::string>{"camera"});
}

// A script error may quote bytes that are not UTF-8, which reach the platform replaced instead of failing the report.
TEST_F(NativeCallsTest, ReportsAFailureWithTextThatIsNotUtf8Replaced) {
    test::EngineFixture fixture;
    const NativeCallsClient calls = RuntimeServices::find<NativeCallsClient>(Process::getCurrent().getKernel());

    EnginePlatform::reportToPlatform(calls, core::Json{{"message", std::string("Broken \xff text.")}});

    ASSERT_FALSE(fixture.device().getErrorReports().empty());
    EXPECT_EQ(fixture.device().getErrorReports().back().at("message"), "Broken \xEF\xBF\xBD text.");
}

// A native listener hears the events of its name with their registered fields, objects and enums by their names, from the frame its engine follows it, and nothing once it is removed.
TEST_F(NativeCallsTest, HandsTheEventsOfTheEngineToNativeListeners) {
    test::EngineFixture fixture;
    const NativeRepliesClient replies = RuntimeServices::require<NativeRepliesClient>(Process::getCurrent().getKernel());
    const HaylenHandle listener = replies.listen("appErrorRaised", test::Owners::make(Process::getCurrent().getKernel()));
    fixture.frames(1);

    const core::AppError::Frame frame{.source = "source/main.lua", .line = 3, .function = "main chunk", .kind = core::AppError::Frame::Kind::Main};
    const core::AppError error("The level broke.", {.message = "The level broke.", .file = "source/main.lua", .line = 3, .frames = {frame}});
    static_cast<void>(fixture.engine().getEvents().emit(core::Engine::AppErrorRaised{.error = error, .phase = "frame"}));

    ASSERT_EQ(fixture.device().getNativeDeliveries().size(), 1U);
    const test::TestDevice::NativeDelivery& delivered = fixture.device().getNativeDeliveries().front();
    EXPECT_EQ(delivered.event, "appErrorRaised");
    EXPECT_EQ(delivered.payload.at("message"), "The level broke.");
    EXPECT_EQ(delivered.payload.at("phase"), "frame");
    ASSERT_EQ(delivered.payload.at("frames").size(), 1U);
    EXPECT_EQ(delivered.payload.at("frames").at(0).at("source"), "source/main.lua");
    EXPECT_EQ(delivered.payload.at("frames").at(0).at("kind"), "main");

    replies.removeListener(listener);
    fixture.frames(1);
    static_cast<void>(fixture.engine().getEvents().emit(core::Engine::AppErrorRaised{.error = core::AppError("The level broke again."), .phase = "frame"}));
    EXPECT_EQ(fixture.device().getNativeDeliveries().size(), 1U);
    EXPECT_THROW(replies.removeListener(listener), core::ContractError);

    // The end of an owner takes its listeners out, as it does with everything else that a plugin registered.
    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    static_cast<void>(replies.listen("appErrorRaised", owner));
    lifetimes.end(owner);
    fixture.frames(1);
    static_cast<void>(fixture.engine().getEvents().emit(core::Engine::AppErrorRaised{.error = core::AppError("The level broke once more."), .phase = "frame"}));
    EXPECT_EQ(fixture.device().getNativeDeliveries().size(), 1U);
}

TEST_F(NativeCallsTest, CarriesTheAnswersOfNativePartsOfAnyLanguage) {
    test::EngineFixture fixture;
    const NativeRepliesClient replies = RuntimeServices::require<NativeRepliesClient>(Process::getCurrent().getKernel());
    std::optional<Bridge::Result> result;
    std::vector<core::Json> events;
    const core::Connection connection = fixture.engine().getPlatform().on("camera.ready", [&events](const Bridge::Payload& payload) { events.push_back(payload.json); });

    const std::uint64_t id = fixture.engine().getPlatform().call("camera.scan", {.json = core::Json::object()}, [&result](Bridge::Result value) { result = std::move(value); });
    const std::array<std::byte, 3> code{std::byte{7}, std::byte{8}, std::byte{9}};
    const std::array<HaylenBytes, 1> buffers{HaylenBytes{.data = code.data(), .size = code.size()}};
    replies.resolve({.id = id, .ok = true, .value = R"({"code": {"$bytes": 0}})", .buffers = buffers});
    replies.emit({.name = "camera.ready", .payload = R"({"lens": "back"})"});
    fixture.frames(1);

    ASSERT_TRUE(result);
    ASSERT_TRUE(result->isOk());
    ASSERT_EQ(result->getValue().buffers.size(), 1U);
    EXPECT_EQ(result->getValue().buffers.front(), std::vector<std::byte>(code.begin(), code.end()));
    ASSERT_EQ(events.size(), 1U);
    EXPECT_EQ(events.front().at("lens"), "back");

    try {
        replies.emit({.payload = "{}"});
        FAIL() << "An event without a name was sent.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::platform
