#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstring>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureSimulation.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Color.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics {

// Simulations that step their states in fragment programs, on the null device, which checks that no pass reads the image it draws into.
class TextureSimulationTest : public ::testing::Test {
  protected:
    static constexpr int kSide = 4;

    [[nodiscard]] static TextureSimulation::Options makeOptions() {
        return {.shader = Shader::parse(test::MaterialShaders::read("simulation"), "shaders/simulation.shader"), .width = kSide, .height = kSide, .states = {{.name = "position"}, {.name = "velocity"}}};
    }

    void playFrame() {
        composer.beginFrame(fixture.engine().getService<Viewport>(), math::Color::black());
        composer.endFrame(false);
    }

    test::EngineFixture fixture;
    FrameComposer composer{fixture.engine().getGraphics(), fixture.engine().getJobs()};
};

// The frame clears the new states, then draws every state of every step in the order of the calls with the uniforms of the call, and a step that names its states leaves the others alone.
TEST_F(TextureSimulationTest, StepsItsStatesInOrderWithTheValuesOfEachCall) {
    gpu::NullDevice& device = fixture.device().getGpu();
    device.setRecordingDraws(true);
    TextureSimulation simulation(composer, makeOptions());
    simulation.set("spring", std::array{0.25F, 1.0F, 0.0F, 0.0F});
    simulation.step(composer, 2);
    simulation.set("spring", std::array{0.5F, 1.0F, 0.0F, 0.0F});
    const std::array<TextureSimulation::Update, 1> positions{{{.state = "position"}}};
    simulation.step(composer, 1, positions);
    playFrame();

    std::vector<float> seconds;
    for (const gpu::NullDevice::DrawRecord& draw : device.getLastDraws()) {
        for (const auto& [slot, bytes] : draw.uniforms) {
            if (slot == 0) {
                std::memcpy(&seconds.emplace_back(), bytes.data(), sizeof(float));
            }
        }
    }

    EXPECT_EQ(seconds, (std::vector<float>{0.25F, 0.25F, 0.25F, 0.25F, 0.5F}));
    // The clears of both images of each state, five steps and the pass of the window.
    EXPECT_EQ(device.getLastFrame().passes.size(), 10U);
    EXPECT_TRUE(device.getLastFrame().passes.back().swapchain);

    playFrame();
    EXPECT_EQ(device.getLastFrame().passes.size(), 1U) << "A frame without a step draws nothing of the simulation.";
}

// A simulation that starts in a frame that never renders, such as one of an embedded app whose outer frame failed, still starts at zero in the next frame, since its images hold undefined memory until then.
TEST_F(TextureSimulationTest, ClearsItsStatesInTheFirstFrameThatRenders) {
    FrameComposer inner(fixture.engine().getGraphics(), fixture.engine().getJobs());
    inner.joinFrames(composer, [&inner] { inner.renderFrame(); });
    TextureSimulation simulation(inner, makeOptions());
    simulation.step(inner);
    inner.beginFrame(fixture.engine().getService<Viewport>(), math::Color::black());
    inner.endFrame(false);
    inner.dropFrame();

    playFrame();
    const auto& passes = fixture.device().getGpu().getLastFrame().passes;
    // The clears of both images of each state and the pass of the window, without the step of the dropped frame.
    ASSERT_EQ(passes.size(), 5U);
    for (std::size_t index = 0; index < 4; ++index) {
        EXPECT_EQ(passes[index].load, gpu::Device::Load::Clear);
    }
}

// A device that draws into no float texture refuses the simulation with the extension that its driver lacks.
TEST_F(TextureSimulationTest, TellsWhyADeviceWithoutFloatTargetsRunsNoSimulation) {
    gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
    capabilities.getFormat(gpu::Device::PixelFormat::Rgba32Float).render = false;
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    Device device(std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities, gpu::Api::WebGl2), jobs);
    FrameComposer portable(device, jobs);
    try {
        static_cast<void>(TextureSimulation(portable, makeOptions()));
        ADD_FAILURE() << "The simulation started without float targets.";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string_view(error.what()).find("lacks the extension \"EXT_color_buffer_float\""), std::string_view::npos) << error.what();
    }
}

TEST_F(TextureSimulationTest, RefusesWhatNoStepRuns) {
    TextureSimulation simulation(composer, makeOptions());
    const std::array<TextureSimulation::Update, 1> missing{{{.state = "position", .program = "missing"}}};
    const std::array<TextureSimulation::Update, 2> twice{{{.state = "position"}, {.state = "position", .program = "halt"}}};
    const std::array<std::pair<std::string_view, std::function<void()>>, 6> refused{{
        {"has no state \"color\"", [&] { static_cast<void>(simulation.getTexture("color")); }},
        {"holds no program \"missing\"", [&] { simulation.step(composer, 1, missing); }},
        {"updates the state \"position\" once", [&] { simulation.step(composer, 1, twice); }},
        {"takes from 1 to 1024 steps", [&] { simulation.step(composer, 0); }},
        {"reads the state of that name", [&] { simulation.setTexture("position", {}); }},
        {"takes a flat texture of colors of 4 by 4 pixels", [&] { simulation.write(composer, "position", fixture.engine().getGraphics().getWhiteTexture()); }},
    }};

    for (const auto& [text, call] : refused) {
        try {
            call();
            ADD_FAILURE() << "Nothing refused the call whose error holds \"" << text << "\".";
        } catch (const std::invalid_argument& error) {
            EXPECT_NE(std::string_view(error.what()).find(text), std::string_view::npos) << error.what();
        }
    }
}

} // namespace haylen::graphics
