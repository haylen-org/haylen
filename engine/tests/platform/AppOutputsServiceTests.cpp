#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/platform/AppOutputsClient.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "platform/OutputReport.hpp"
#include "runtime/headless/Device.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

// Plugins of any language show pictures on the other displays through the contract, next to the outputs that the app opens.
class AppOutputsServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        std::vector<Display> displays;
        for (const std::string name : {"main", "side", "wall"}) {
            const float left = 1920.0F * static_cast<float>(displays.size());
            displays.push_back({.id = name + "-id", .name = name, .bounds = {left, 0.0F, 1920.0F, 1080.0F}, .workArea = {left, 40.0F, 1920.0F, 1040.0F}, .pixelDensity = 1.0F, .refreshRate = 60.0F, .primary = displays.empty()});
        }

        fixture.device().setDisplays(displays);
        fixture.engine().handleEvent({.type = Event::Type::DisplaysChanged});
    }

    void show(std::uint32_t output, int width, int height) {
        fixture.device().setOutputReport(output, {.surface = gpu::Surface{.size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}}, .pixelDensity = 2.0F});
        fixture.engine().handleEvent({.type = Event::Type::OutputChanged, .output = output});
        fixture.frames(1);
    }

    [[nodiscard]] std::vector<std::uint32_t> list() const {
        std::vector<std::uint32_t> numbers;
        outputs.listOutputs(HaylenSink{.write = &AppOutputsServiceTest::keep, .user = &numbers});
        return numbers;
    }

    static void keep(void* user, const void* item) noexcept {
        static_cast<std::vector<std::uint32_t>*>(user)->push_back(static_cast<const HaylenPlatformAppOutputsDescription*>(item)->output);
    }

    [[nodiscard]] static HaylenResult refusalOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        ADD_FAILURE() << "The call passed.";
        return HAYLEN_RESULT_OK;
    }

    test::EngineFixture fixture;
    AppOutputsClient outputs = fixture.engine().getClient<AppOutputsClient>();
    core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    OutputsClient::Options covering{.fullscreen = true, .size = {800.0F, 600.0F}};
};

TEST_F(AppOutputsServiceTest, AnOutputOfAPluginShowsItsTargetUntilItsOwnerEnds) {
    const std::shared_ptr<Output> scores = fixture.engine().getOutputs().open("wall-id", {});
    const HaylenOwner owner = lifetimes.create({});
    const std::uint32_t output = outputs.open("side-id", covering, owner);
    EXPECT_EQ(list(), (std::vector<std::uint32_t>{scores->getId(), output}));
    EXPECT_EQ(outputs.describe(output).state, AppOutputsClient::State::Opening);
    EXPECT_EQ(refusalOf([&] { static_cast<void>(outputs.getTarget(output, 0)); }), HAYLEN_RESULT_FAILED);

    show(output, 1280, 720);
    const AppOutputsClient::Description shown = outputs.describe(output);
    EXPECT_EQ(shown.state, AppOutputsClient::State::Shown);
    EXPECT_EQ(shown.display, "side-id");
    EXPECT_EQ(shown.size, (math::Vec2{1280.0F, 720.0F}));
    EXPECT_EQ(shown.pixelDensity, 2.0F);
    const auto targets = fixture.engine().getClient<graphics::RenderTargetsClient>();
    EXPECT_EQ(targets.describe(outputs.getTarget(output, owner)).width, 1280U);

    lifetimes.end(owner);
    EXPECT_EQ(list(), (std::vector<std::uint32_t>{scores->getId()}));
    EXPECT_EQ(refusalOf([&] { static_cast<void>(outputs.describe(output)); }), HAYLEN_RESULT_STALE);
}

TEST_F(AppOutputsServiceTest, RefusesADisplayThatShowsNoOutput) {
    for (const char* display : {"main-id", "gone-id"}) {
        EXPECT_EQ(refusalOf([&] { static_cast<void>(outputs.open(display, covering, 0)); }), HAYLEN_RESULT_INVALID) << display;
    }
}

} // namespace haylen::platform
