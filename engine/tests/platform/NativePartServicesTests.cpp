#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/gpu/ColorMatrix.hpp"
#include "haylen/gpu/FrameFormat.hpp"
#include "haylen/gpu/FrameKind.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/platform/BridgeClient.hpp"
#include "haylen/platform/BridgeHandlerProvider.hpp"
#include "haylen/platform/BridgeHandlersClient.hpp"
#include "haylen/platform/BridgeHandlersProvider.hpp"
#include "haylen/platform/CoversClient.hpp"
#include "haylen/platform/DataViewsClient.hpp"
#include "haylen/platform/NativeRepliesClient.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/ScreenOpenerProvider.hpp"
#include "haylen/platform/ScreenOpenersClient.hpp"
#include "haylen/platform/Screens.hpp"
#include "haylen/platform/StreamsClient.hpp"
#include "haylen/platform/VideoStreamClient.hpp"
#include "runtime/Process.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestApplication.hpp"
#include "varn/dataview/DataView.h"
#include "varn/dataview/DataViewJson.h"

namespace haylen::platform {

// The services through which plugins in any language that calls C answer the calls of apps, open their screens, push their streams, cover the app and share data views.
class NativePartServicesTest : public ::testing::Test {
  protected:
    // Keeps the calls it receives and the calls that the app gave up, and answers through the native replies.
    class Handler final : public BridgeHandlerProvider {
      public:
        void call(const NativeCallsClient::Call& call) override {
            calls.push_back(call.id);
        }

        void cancel(std::uint64_t id) noexcept override {
            cancelled.push_back(id);
        }

        std::vector<std::uint64_t> calls;
        std::vector<std::uint64_t> cancelled;
    };

    class Opener final : public ScreenOpenerProvider {
      public:
        void open(const ScreensClient::Request& request) override {
            opened.push_back(request.id);
            if (fails) {
                throw std::runtime_error("The shop is closed.");
            }
        }

        void cancel(std::uint64_t id) noexcept override {
            cancelled.push_back(id);
        }

        bool fails = false;
        std::vector<std::uint64_t> opened;
        std::vector<std::uint64_t> cancelled;
    };

    // A plugin that wraps `haylen.platform.BridgeHandlers` and answers the method `studio.ping` with a handler of its own, which no registry holds.
    class Studio final : public core::Plugin, public BridgeHandlersProvider {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.studio");
            definition.wrap(BridgeHandlersClient::kName, BridgeHandlersProvider::getObject(), wrapped);
        }

        HaylenHandle add(std::string_view method, BridgeHandlerClient handler, HaylenOwner owner) override {
            return BridgeHandlersClient(wrapped).add(method, handler, owner);
        }

        void remove(HaylenHandle handler) override {
            BridgeHandlersClient(wrapped).remove(handler);
        }

        BridgeHandlerClient find(std::string_view method) noexcept override {
            if (method == "studio.ping") {
                return ping.getClient();
            }

            return BridgeHandlersClient(wrapped).find(method);
        }

        Handler ping;

      private:
        HaylenObject wrapped{};
    };

    // A callback of `pushGpuFrame` that keeps the time of every frame whose buffer the engine let go of.
    [[nodiscard]] static HaylenCallback hearReleases(std::vector<double>& released) {
        return core::ContractCallback::make<VideoStreamClient::Released>([&released](const VideoStreamClient::Released& frame) { released.push_back(frame.timestamp); });
    }

    [[nodiscard]] static NativeRepliesClient getReplies(test::EngineFixture& fixture) {
        return fixture.engine().getClient<NativeRepliesClient>();
    }
};

// A handler of the contract answers before the native parts of the platform, and the call that the app gives up reaches it as a cancel.
TEST_F(NativePartServicesTest, AnswersACallWithAHandlerOfTheContractBeforeThePlatform) {
    test::EngineFixture fixture;
    fixture.device().setNativePlugins({"camera"});
    Handler handler;
    const BridgeHandlersClient handlers = fixture.engine().getClient<BridgeHandlersClient>();
    const HaylenHandle added = handlers.add("camera.scan", handler.getClient(), test::Owners::make(fixture.engine()));
    std::optional<Bridge::Result> result;

    const std::uint64_t id = fixture.engine().getPlatform().call("camera.scan", {.json = core::Json::object()}, [&result](Bridge::Result value) { result = std::move(value); });
    getReplies(fixture).resolve({.id = id, .ok = true, .value = R"({"code": "ABC"})"});
    fixture.frames(1);

    ASSERT_EQ(handler.calls, std::vector<std::uint64_t>{id});
    EXPECT_TRUE(fixture.device().getPlatformCalls().empty());
    ASSERT_TRUE(result);
    ASSERT_TRUE(result->isOk());
    EXPECT_EQ(result->getValue().json.at("code"), "ABC");

    const std::uint64_t given = fixture.engine().getPlatform().call("camera.scan", {.json = core::Json::object()}, {});
    EXPECT_TRUE(fixture.engine().getPlatform().cancel(given));
    EXPECT_EQ(handler.cancelled, std::vector<std::uint64_t>{given});
    handlers.remove(added);
}

TEST_F(NativePartServicesTest, KeepsOneNamedHandlerForEachMethodUntilItsOwnerEnds) {
    test::EngineFixture fixture;
    Handler first;
    Handler second;
    core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    const BridgeHandlersClient handlers = fixture.engine().getClient<BridgeHandlersClient>();
    handlers.add("maps.route", first.getClient(), owner);

    try {
        handlers.add("maps.route", second.getClient(), test::Owners::make(fixture.engine()));
        FAIL() << "A second handler took a method that has one.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), "The method \"maps.route\" has a handler already. Each method holds one handler.");
    }

    EXPECT_THROW(handlers.add("", second.getClient(), test::Owners::make(fixture.engine())), core::ContractError);
    EXPECT_THROW(getReplies(fixture).emit({.name = "", .payload = "{}"}), core::ContractError);

    lifetimes.end(owner);
    const HaylenHandle added = handlers.add("maps.route", second.getClient(), test::Owners::make(fixture.engine()));
    static_cast<void>(fixture.engine().getPlatform().call("maps.route", {.json = core::Json::object()}, {}));

    EXPECT_TRUE(first.calls.empty());
    EXPECT_EQ(second.calls.size(), 1U);
    handlers.remove(added);
}

// Code that is no script calls a method of another plugin through the contract, hears its events and gives a call up with its owner.
TEST_F(NativePartServicesTest, CallsThePluginsAndHearsTheirEventsThroughTheContract) {
    test::EngineFixture fixture;
    Handler handler;
    fixture.engine().getClient<BridgeHandlersClient>().add("camera.scan", handler.getClient(), test::Owners::make(fixture.engine()));
    const BridgeClient bridge = fixture.engine().getClient<BridgeClient>();
    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    std::vector<std::string> answers;
    const auto hear = [&answers] { return core::ContractCallback::make<BridgeClient::Answer>([&answers](const BridgeClient::Answer& answer) { answers.push_back((answer.ok ? "ok " : "failed ") + std::string(answer.value)); }); };

    const HaylenHandle scan = bridge.call({.method = "camera.scan", .params = R"({"kind": "qr"})"}, hear());
    ASSERT_EQ(handler.calls.size(), 1U);
    getReplies(fixture).resolve({.id = handler.calls.back(), .ok = true, .value = R"({"code":"ABC"})"});
    fixture.frames(1);
    EXPECT_EQ(answers, std::vector<std::string>{R"(ok {"code":"ABC"})"});
    EXPECT_THROW(bridge.cancel(scan), core::ContractError);

    // The end of the owner tells the plugin that nobody waits, and an answer that comes later reaches nobody.
    const HaylenOwner owner = lifetimes.create({});
    static_cast<void>(bridge.call({.method = "camera.scan", .owner = owner}, hear()));
    lifetimes.end(owner);
    EXPECT_EQ(handler.cancelled, std::vector<std::uint64_t>{handler.calls.back()});
    getReplies(fixture).resolve({.id = handler.calls.back(), .ok = true, .value = "1"});
    fixture.frames(2);
    EXPECT_EQ(answers.size(), 1U);

    // A retained event waits for the first listener of its name.
    std::vector<std::string> events;
    getReplies(fixture).emit({.name = "camera.ready", .payload = R"({"lens":2})", .retain = true});
    fixture.frames(1);
    const HaylenHandle listener = bridge.listen("camera.ready", core::ContractCallback::make<BridgeClient::Event>([&events](const BridgeClient::Event& event) { events.emplace_back(event.payload); }), test::Owners::make(fixture.engine()));
    fixture.frames(1);
    bridge.removeListener(listener);
    getReplies(fixture).emit({.name = "camera.ready", .payload = "{}"});
    fixture.frames(1);
    EXPECT_EQ(events, std::vector<std::string>{R"({"lens":2})"});

    EXPECT_THROW(static_cast<void>(bridge.call({.method = "camera.scan", .params = "{"}, hear())), core::ContractError);
    EXPECT_THROW(static_cast<void>(bridge.call({.method = ""}, hear())), core::ContractError);
}

TEST_F(NativePartServicesTest, OpensAScreenOfAPluginThroughTheContract) {
    test::EngineFixture fixture;
    Opener opener;
    fixture.engine().getClient<ScreenOpenersClient>().add("shop", "paywall", opener.getClient(), test::Owners::make(fixture.engine()));
    std::string end;
    static_cast<void>(fixture.engine().getClient<BridgeClient>().openScreen({.plugin = "shop", .screen = "paywall"}, core::ContractCallback::make<BridgeClient::Answer>([&end](const BridgeClient::Answer& answer) { end = answer.value; })));
    fixture.frames(2);
    ASSERT_EQ(opener.opened.size(), 1U);
    getReplies(fixture).finishScreen({.id = opener.opened.front(), .ok = true, .value = R"({"bought":true})"});
    fixture.frames(2);
    EXPECT_EQ(end, R"({"bought":true})");
}

// The engine sends each call of the app to the handler that the resolved registry finds, so a plugin that stands in front of the registry answers methods of its own.
TEST_F(NativePartServicesTest, SendsACallToTheHandlerThatTheResolvedRegistryFinds) {
    Studio* studio = nullptr;
    // clang-format off
    test::EngineFixture fixture({}, std::make_unique<test::TestApplication>(nullptr, [&studio](core::PluginSet& set) {
        auto plugin = std::make_unique<Studio>();
        studio = plugin.get();
        set.add(std::move(plugin));
    }));
    // clang-format on
    ASSERT_NE(studio, nullptr);
    Handler handler;
    const BridgeHandlersClient handlers = fixture.engine().getClient<BridgeHandlersClient>();
    const HaylenHandle added = handlers.add("maps.route", handler.getClient(), test::Owners::make(fixture.engine()));

    const std::uint64_t ping = fixture.engine().getPlatform().call("studio.ping", {.json = core::Json::object()}, {});
    const std::uint64_t route = fixture.engine().getPlatform().call("maps.route", {.json = core::Json::object()}, {});
    fixture.frames(1);

    EXPECT_EQ(studio->ping.calls, std::vector<std::uint64_t>{ping});
    EXPECT_EQ(handler.calls, std::vector<std::uint64_t>{route});
    EXPECT_TRUE(handlers.find("maps.route").isPresent());
    EXPECT_FALSE(handlers.find("maps.nowhere").isPresent());
    handlers.remove(added);
    EXPECT_FALSE(handlers.find("maps.route").isPresent());
}

// An opener of the contract opens its screen before the platform, and the end that it sends through the native replies answers the screen.
TEST_F(NativePartServicesTest, OpensAScreenWithAnOpenerOfTheContract) {
    test::EngineFixture fixture;
    Opener opener;
    const ScreenOpenersClient openers = fixture.engine().getClient<ScreenOpenersClient>();
    const HaylenHandle added = openers.add("shop", "paywall", opener.getClient(), test::Owners::make(fixture.engine()));
    std::optional<Bridge::Result> result;

    static_cast<void>(fixture.engine().getScreens().open("shop", "paywall", {.json = core::Json::object()}, {}, [&result](Bridge::Result value) { result = std::move(value); }));
    fixture.frames(2);
    ASSERT_EQ(opener.opened.size(), 1U);
    getReplies(fixture).finishScreen({.id = opener.opened.front(), .ok = true, .value = R"({"bought": true})"});
    fixture.frames(2);

    ASSERT_TRUE(result);
    ASSERT_TRUE(result->isOk());
    EXPECT_EQ(result->getValue().json.at("bought"), true);
    EXPECT_TRUE(openers.find("shop", "paywall").isPresent());
    EXPECT_FALSE(openers.find("shop", "receipt").isPresent());
    openers.remove(added);
    EXPECT_FALSE(openers.find("shop", "paywall").isPresent());
}

// A screen whose opener fails covers nothing, so the app goes on with the failure and opens the next screen.
TEST_F(NativePartServicesTest, EndsAScreenWhoseOpenerFails) {
    test::EngineFixture fixture;
    Opener opener;
    opener.fails = true;
    fixture.engine().getClient<ScreenOpenersClient>().add("shop", "paywall", opener.getClient(), test::Owners::make(fixture.engine()));
    std::optional<Bridge::Result> result;

    static_cast<void>(fixture.engine().getScreens().open("shop", "paywall", {.json = core::Json::object()}, {}, [&result](Bridge::Result value) { result = std::move(value); }));
    fixture.frames(3);

    ASSERT_TRUE(result);
    EXPECT_FALSE(result->isOk());
    EXPECT_NE(result->getFailure().message.find("The shop is closed."), std::string::npos) << result->getFailure().message;
    EXPECT_FALSE(fixture.engine().getScreens().isShowing());
}

TEST_F(NativePartServicesTest, PushesTheFramesAndSamplesOfAPluginIntoItsStreams) {
    test::EngineFixture fixture;
    const StreamsClient streams = fixture.engine().getClient<StreamsClient>();
    const VideoStreamClient video = streams.openVideo({.plugin = "camera", .name = "preview", .format = StreamsClient::PixelFormat::Rgba8});
    const std::array<std::byte, 8> pixels{};
    video.push({.pixels = pixels, .width = 2, .height = 1, .stride = 8});

    const AudioStreamClient audio = streams.openAudio({.plugin = "microphone", .name = "input", .sampleRate = 48000, .channels = 2, .format = StreamsClient::SampleFormat::Float32, .capacity = 4});
    const std::array<float, 12> samples{};
    EXPECT_EQ(audio.push(std::as_bytes(std::span(samples))), 4U);

    EXPECT_NE(Process::getCurrent().getPluginStreams().findVideo("camera", "preview"), nullptr);
    EXPECT_NE(Process::getCurrent().getPluginStreams().findAudio("microphone", "input"), nullptr);
    EXPECT_THROW(video.push({.pixels = pixels, .width = 2, .height = 2, .stride = 8}), core::ContractError);
    EXPECT_THROW(static_cast<void>(audio.push(std::as_bytes(std::span(samples).first(3)))), core::ContractError);
    EXPECT_THROW(static_cast<void>(streams.openVideo({.plugin = "camera", .name = "preview", .format = StreamsClient::PixelFormat::Bgra8})), core::ContractError);
}

// A plugin hears through its callback that the engine let go of the buffer of a frame that a newer one replaced, and of a frame that the stream refuses before the error reaches it.
TEST_F(NativePartServicesTest, HandsTheBuffersOfGpuFramesBackToThePlugin) {
    std::vector<double> released;
    test::EngineFixture fixture;
    const VideoStreamClient video = fixture.engine().getClient<StreamsClient>().openVideo({.plugin = "camera", .name = "buffers", .format = StreamsClient::PixelFormat::Bgra8});
    EXPECT_FALSE(video.importsGpuFrames(gpu::FrameKind::HardwareBuffer, gpu::FrameFormat::Rgba8)) << "No engine drew the stream yet.";
    EXPECT_FALSE(video.importsGpuFrames(static_cast<gpu::FrameKind>(9), gpu::FrameFormat::Rgba8));

    gpu::PlatformFrame frame{.kind = gpu::FrameKind::HardwareBuffer, .handle = 1, .width = 4, .height = 2, .format = gpu::FrameFormat::Rgba8, .chromaHandle = -1, .fence = -1};
    video.pushGpuFrame(frame, 1.0, hearReleases(released));
    video.pushGpuFrame(frame, 2.0, hearReleases(released));
    EXPECT_EQ(released, std::vector<double>{1.0});

    frame.width = 0;
    try {
        video.pushGpuFrame(frame, 3.0, hearReleases(released));
        ADD_FAILURE() << "The stream takes a frame without a width.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }

    frame.width = 4;
    frame.kind = static_cast<gpu::FrameKind>(9);
    EXPECT_THROW(video.pushGpuFrame(frame, 4.0, hearReleases(released)), core::ContractError);

    frame.kind = gpu::FrameKind::HardwareBuffer;
    frame.format = gpu::FrameFormat::Nv12;
    frame.matrix = static_cast<gpu::ColorMatrix>(7);
    EXPECT_THROW(video.pushGpuFrame(frame, 5.0, hearReleases(released)), core::ContractError);
    EXPECT_EQ(released, (std::vector<double>{1.0, 3.0, 4.0, 5.0}));
}

// A camera of Android names no matrix and no range for its video, which its driver then picks, while a frame of video in any other buffer names both.
TEST_F(NativePartServicesTest, TakesVideoOfUnknownColorsOnlyInHardwareBuffers) {
    std::vector<double> released;
    test::EngineFixture fixture;
    const VideoStreamClient video = fixture.engine().getClient<StreamsClient>().openVideo({.plugin = "camera", .name = "colors", .format = StreamsClient::PixelFormat::Rgba8});
    const gpu::PlatformFrame camera{.kind = gpu::FrameKind::HardwareBuffer, .handle = 1, .width = 4, .height = 2, .format = gpu::FrameFormat::Nv12, .chromaHandle = -1, .fence = -1};
    EXPECT_NO_THROW(video.pushGpuFrame(camera, 1.0, hearReleases(released)));
    EXPECT_TRUE(released.empty());

    gpu::PlatformFrame pixels = camera;
    pixels.kind = gpu::FrameKind::PixelBuffer;
    pixels.matrix = gpu::ColorMatrix::Bt709;
    try {
        video.pushGpuFrame(pixels, 2.0, hearReleases(released));
        ADD_FAILURE() << "The stream takes a pixel buffer of video without its range.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_NE(std::string(error.what()).find("matrix and the range"), std::string::npos) << error.what();
    }

    EXPECT_EQ(released, std::vector<double>{2.0});
}

TEST_F(NativePartServicesTest, HaltsTheAppWhileACoverLasts) {
    test::EngineFixture fixture;
    const CoversClient covers = fixture.engine().getClient<CoversClient>();

    const CoverClient cover = covers.cover();
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Inactive);

    cover.release();
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Active);
}

// A view that a plugin allocates reaches the app through its token, which names the same memory.
TEST_F(NativePartServicesTest, SharesTheMemoryOfAViewThroughItsToken) {
    test::EngineFixture fixture;
    const DataViewsClient views = fixture.engine().getClient<DataViewsClient>();
    varn_dataview* view = views.allocate(4);
    const std::array<std::byte, 2> written{std::byte{5}, std::byte{6}};
    views.write(view, 2, written);

    const core::Json token = core::Json::parse(views.getToken(view));
    const std::vector<varn::dataview::DataView> shared = varn::dataview::DataViewJson::acquire(token);
    ASSERT_EQ(shared.size(), 1U);
    EXPECT_EQ(shared.front().data()[3], std::byte{6});
    EXPECT_EQ(views.read(view).size(), 4U);
    EXPECT_THROW(views.write(view, 3, written), core::ContractError);
    views.release(view);
}

} // namespace haylen::platform
