#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "graphics/QueuedWork.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureSimulation.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/test/FakePlatformBackgroundHold.hpp"
#include "haylen/test/FakePlatformBackgroundHolds.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/TestApplication.hpp"

namespace haylen::graphics {

// An app that updates in the background steps a simulation there, on a system that keeps every app running and on one that suspends them.
class QueuedWorkTest : public ::testing::Test {
  protected:
    // Provides the holds of a platform that suspends apps in the background.
    class HoldsPlugin final : public core::Plugin {
      public:
        HoldsPlugin() {
            // clang-format off
            holds.answers.hold = [this](HaylenCallback expired, const platform::BackgroundHoldsClient::Options&) {
                core::ContractCallback(expired).release();
                return hold.getClient();
            };
            // clang-format on
        }

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.holds");
            definition.setName("Holds");
            definition.provide(platform::BackgroundHoldsClient::kName, holds.getObject());
        }

      private:
        test::FakePlatformBackgroundHold hold;
        test::FakePlatformBackgroundHolds holds;
    };

    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        return {{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "lifecycle": {"halt": "never"}})"}};
    }

    [[nodiscard]] static TextureSimulation makeSimulation(test::EngineFixture& app) {
        return TextureSimulation(app.engine().getFrameComposer(), {.shader = Shader::parse(test::MaterialShaders::read("simulation"), "shaders/simulation.shader"), .width = 4, .height = 4, .states = {{.name = "position"}, {.name = "velocity"}}});
    }

    // Steps the positions once, in a pass whose uniforms hold the number.
    static void step(test::EngineFixture& app, TextureSimulation& simulation, float number) {
        const std::array<TextureSimulation::Update, 1> positions{{{.state = "position"}}};
        simulation.set("spring", std::array{number, 1.0F, 0.0F, 0.0F});
        simulation.step(app.engine().getFrameComposer(), 1, positions);
    }

    // The numbers of the steps that the last frame of the GPU ran.
    [[nodiscard]] static std::vector<float> readSteps(test::EngineFixture& app) {
        std::vector<float> numbers;
        for (const gpu::NullDevice::DrawRecord& draw : app.device().getGpu().getLastDraws()) {
            for (const auto& [slot, bytes] : draw.uniforms) {
                if (slot == 0) {
                    std::memcpy(&numbers.emplace_back(), bytes.data(), sizeof(float));
                }
            }
        }

        return numbers;
    }
};

// Every update runs its steps and answers its reads though no frame draws, nothing presents, an update without work leaves the GPU alone, and no step runs again once the app draws.
TEST_F(QueuedWorkTest, RunsInTheUpdatesThatDrawNothing) {
    test::EngineFixture app(makeFiles());
    core::Engine& engine = app.engine();
    gpu::NullDevice& device = app.device().getGpu();
    TextureSimulation simulation = makeSimulation(app);
    ASSERT_TRUE(app.frameUntil([&] { return simulation.isReady(engine.getFrameComposer()); }));
    device.setRecordingDraws(true);
    engine.handleEvent({.type = platform::Event::Type::Suspended});
    app.frames(1);

    for (int update = 1; update <= 3; ++update) {
        const auto number = static_cast<float>(update);
        step(app, simulation, number);
        step(app, simulation, number + 0.5F);
        app.frames(1);
        EXPECT_EQ(readSteps(app), (std::vector<float>{number, number + 0.5F}));
        for (const gpu::NullDevice::PassRecord& pass : device.getLastFrame().passes) {
            EXPECT_FALSE(pass.swapchain);
        }
    }

    const std::array<std::byte, 16> zeros{};
    const Buffer numbers = engine.getGraphics().createBuffer(zeros, {.usage = {.storage = true, .copySource = true}});
    bool answered = false;
    engine.getGraphics().readBuffer(numbers, 0, zeros.size(), [&answered](const std::optional<std::vector<std::uint8_t>>& bytes, const std::string&) { answered = bytes.has_value(); });
    EXPECT_TRUE(app.frameUntil([&answered] { return answered; }));

    const std::uint64_t committed = device.getCommittedFrames();
    app.frames(3);
    EXPECT_EQ(device.getCommittedFrames(), committed);

    engine.handleEvent({.type = platform::Event::Type::Resumed});
    app.frames(1);
    EXPECT_TRUE(readSteps(app).empty());
    EXPECT_EQ(engine.getError(), nullptr);
}

// A system that suspends apps runs nothing on the GPU in the background, so the steps wait there up to the bound and run in order once the app comes back.
TEST_F(QueuedWorkTest, WaitsWithinABoundWhereTheSystemSuspendsApps) {
    test::EngineFixture app(makeFiles(), std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) { set.add(std::make_unique<HoldsPlugin>()); }));
    core::Engine& engine = app.engine();
    gpu::NullDevice& device = app.device().getGpu();
    TextureSimulation simulation = makeSimulation(app);
    ASSERT_TRUE(app.frameUntil([&] { return simulation.isReady(engine.getFrameComposer()); }));
    device.setRecordingDraws(true);
    engine.handleEvent({.type = platform::Event::Type::Suspended});
    app.frames(1);

    const std::uint64_t committed = device.getCommittedFrames();
    std::vector<float> asked(QueuedWork::kMaxHeldPasses);
    std::iota(asked.begin(), asked.end(), 1.0F);
    for (const float number : asked) {
        step(app, simulation, number);
    }

    EXPECT_THROW(step(app, simulation, 0.0F), std::runtime_error);
    app.frames(3);
    EXPECT_EQ(device.getCommittedFrames(), committed);

    engine.handleEvent({.type = platform::Event::Type::Resumed});
    app.frames(1);
    EXPECT_EQ(readSteps(app), asked);
    EXPECT_EQ(engine.getError(), nullptr);
}

} // namespace haylen::graphics
