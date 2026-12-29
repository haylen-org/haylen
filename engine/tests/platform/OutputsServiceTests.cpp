#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/OutputsClient.hpp"
#include "platform/ContractOutputs.hpp"
#include "platform/OutputReport.hpp"
#include "platform/OutputsService.hpp"
#include "runtime/headless/Device.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

class OutputsServiceTest : public ::testing::Test {
  protected:
    // An output that the platform opened, with what it was asked for.
    struct Opened {
        std::uint32_t number = 0;
        std::string display;
        Output::Options options;
    };

    // A surface with every handle and size away from its default, so a part that the contract loses shows.
    [[nodiscard]] static gpu::Surface makeSurface() {
        return {.kind = gpu::SurfaceKind::WebCanvas, .layer = reinterpret_cast<void*>(0x10), .window = reinterpret_cast<void*>(0x20), .display = reinterpret_cast<void*>(0x30), .canvas = "!haylen-output-4", .size = {.width = 2560, .height = 1440, .windowWidth = 1280, .windowHeight = 720}, .sampleCount = 4, .vsync = false, .transparent = true};
    }

    [[nodiscard]] static std::vector<Display> twoDisplays() {
        return {
            {.id = "main-id", .name = "main", .bounds = {0.0F, 0.0F, 1920.0F, 1080.0F}, .workArea = {0.0F, 0.0F, 1920.0F, 1080.0F}, .pixelDensity = 1.0F, .refreshRate = 60.0F, .primary = true},
            {.id = "side-id", .name = "side", .bounds = {1920.0F, 0.0F, 1280.0F, 1024.0F}, .workArea = {1920.0F, 0.0F, 1280.0F, 1024.0F}, .pixelDensity = 1.0F, .refreshRate = 60.0F},
        };
    }

    std::vector<Opened> opened;
    std::vector<std::uint32_t> closed;
    std::vector<std::uint32_t> released;
    std::optional<bool> externalDisplays;
    std::string refusal;

    // clang-format off
    OutputsService service{{
        .open = [this](std::uint32_t number, std::string_view display, const Output::Options& options) { opened.push_back({.number = number, .display = std::string(display), .options = options}); return refusal; },
        .close = [this](std::uint32_t number) { closed.push_back(number); },
        .report = [](std::uint32_t) { return OutputReport{.surface = makeSurface(), .pixelDensity = 2.0F, .placed = false}; },
        .prepare = [](std::uint32_t, const gpu::Surface& native) { gpu::Surface prepared = native; prepared.kind = gpu::SurfaceKind::Gl; return prepared; },
        .release = [this](std::uint32_t number) { released.push_back(number); },
        .externalDisplays = [this](bool value) { externalDisplays = value; }}};
    // clang-format on
    OutputsClient client = service.getClient();
};

TEST_F(OutputsServiceTest, HandsTheOutputsOfAPlatformThroughTheContract) {
    refusal = "No window here.";

    EXPECT_EQ(client.open(3, "side-id", ContractOutputs::write(Output::Options{.fullscreen = false, .size = {800.0F, 600.0F}, .title = "Board", .clearColor = math::Color::white()})), "No window here.");
    const OutputReport report = ContractOutputs::read(client.getReport(3));
    client.close(3);
    client.setExternalDisplays(true);

    ASSERT_EQ(opened.size(), 1U);
    EXPECT_EQ(opened.front().number, 3U);
    EXPECT_EQ(opened.front().display, "side-id");
    EXPECT_FALSE(opened.front().options.fullscreen);
    EXPECT_EQ(opened.front().options.size, (math::Vec2{800.0F, 600.0F}));
    EXPECT_EQ(opened.front().options.title, "Board");
    EXPECT_EQ(opened.front().options.clearColor, math::Color::white());
    EXPECT_FALSE(report.ending.has_value());
    ASSERT_TRUE(report.surface.has_value());
    EXPECT_EQ(report.surface->kind, gpu::SurfaceKind::WebCanvas);
    EXPECT_EQ(report.surface->layer, reinterpret_cast<void*>(0x10));
    EXPECT_EQ(report.surface->window, reinterpret_cast<void*>(0x20));
    EXPECT_EQ(report.surface->display, reinterpret_cast<void*>(0x30));
    EXPECT_EQ(report.surface->canvas, "!haylen-output-4");
    EXPECT_EQ(report.surface->size, makeSurface().size);
    EXPECT_EQ(report.surface->sampleCount, 4);
    EXPECT_FALSE(report.surface->vsync);
    EXPECT_TRUE(report.surface->transparent);
    EXPECT_EQ(report.pixelDensity, 2.0F);
    EXPECT_FALSE(report.placed);
    EXPECT_EQ(closed, (std::vector<std::uint32_t>{3}));
    EXPECT_EQ(externalDisplays, std::optional(true));
}

// A platform whose GPU device draws into the surface of a display of a plugin as it is prepares nothing.
TEST_F(OutputsServiceTest, PreparesTheSurfaceOfADisplayOfAPluginThroughThePlatform) {
    const gpu::Surface prepared = ContractOutputs::read(client.prepareSurface(5, ContractOutputs::write(makeSurface())));
    client.releaseSurface(5);
    // clang-format off
    OutputsService plain{{
        .open = [](std::uint32_t, std::string_view, const Output::Options&) { return std::string(); },
        .close = [](std::uint32_t) {},
        .report = [](std::uint32_t) { return OutputReport{}; }}};
    // clang-format on
    const gpu::Surface kept = ContractOutputs::read(plain.getClient().prepareSurface(5, ContractOutputs::write(makeSurface())));
    plain.getClient().releaseSurface(5);
    plain.getClient().setExternalDisplays(true);

    EXPECT_EQ(prepared.kind, gpu::SurfaceKind::Gl);
    EXPECT_EQ(prepared.window, reinterpret_cast<void*>(0x20));
    EXPECT_EQ(released, (std::vector<std::uint32_t>{5}));
    EXPECT_EQ(kept.kind, gpu::SurfaceKind::WebCanvas);
    EXPECT_EQ(kept.size, makeSurface().size);
}

// The output that the platform refuses ends in the next frame with the reason, as an output that the platform ends, so the app hears of it after the call that opened it.
TEST_F(OutputsServiceTest, EndsAnOutputThatThePlatformRefusesInTheNextFrame) {
    test::EngineFixture fixture;
    fixture.device().setDisplays(twoDisplays());
    fixture.engine().handleEvent({.type = Event::Type::DisplaysChanged});
    fixture.device().setOutputRefusal("No outputs here.");
    std::vector<std::string> heard;
    core::LifetimeSource owner;
    fixture.engine().getEvents().on<Outputs::OutputClosed>([&heard](const Outputs::OutputClosed& event, core::EventBus::Event&) { heard.push_back(std::string(event.reason.value_or(""))); }, {.owner = owner.getLifetime()});

    const std::shared_ptr<Output> output = fixture.engine().getOutputs().open("side-id", {});
    EXPECT_TRUE(heard.empty());
    fixture.frames(1);

    EXPECT_EQ(output->getState(), Output::State::Closed);
    EXPECT_EQ(output->getEnding(), Output::Ending::Unsupported);
    EXPECT_EQ(heard, (std::vector<std::string>{"No outputs here."}));
    EXPECT_EQ(fixture.device().getClosedOutputs(), (std::vector<std::uint32_t>{output->getId()}));
}

} // namespace haylen::platform
