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

    // Compiles the programs that the simulations of one shader share, so a test counts the clears of a new simulation alone. The first simulation owes its images their clears until a frame renders, even once it is gone, and its programs may be ready before any frame, so one frame always renders.
    void compilePrograms(const TextureSimulation::Options& options) {
        const TextureSimulation first(composer, options);
        fixture.frames(1);
        ASSERT_TRUE(fixture.frameUntil([&] { return first.isReady(composer); }));
    }

    void playFrame() {
        composer.beginFrame(fixture.engine().getService<Viewport>(), math::Color::black());
        composer.endFrame(false);
    }

    // The first number of the block of the springs in each draw of the last frame that has one.
    [[nodiscard]] static std::vector<float> readSprings(const gpu::NullDevice& device) {
        std::vector<float> seconds;
        for (const gpu::NullDevice::DrawRecord& draw : device.getLastDraws()) {
            for (const auto& [slot, bytes] : draw.uniforms) {
                if (slot == 0) {
                    std::memcpy(&seconds.emplace_back(), bytes.data(), sizeof(float));
                }
            }
        }

        return seconds;
    }

    test::EngineFixture fixture;
    FrameComposer composer{fixture.engine().getGraphics(), fixture.engine().getJobs()};
};

// The frame clears the new states, then draws every state of every step in the order of the calls with the uniforms of the call, and a step that names its states leaves the others alone.
TEST_F(TextureSimulationTest, StepsItsStatesInOrderWithTheValuesOfEachCall) {
    gpu::NullDevice& device = fixture.device().getGpu();
    device.setRecordingDraws(true);
    TextureSimulation::Options options = makeOptions();
    ASSERT_NO_FATAL_FAILURE(compilePrograms(options));
    TextureSimulation simulation(composer, options);
    simulation.set("spring", std::array{0.25F, 1.0F, 0.0F, 0.0F});
    simulation.step(composer, 2);
    simulation.set("spring", std::array{0.5F, 1.0F, 0.0F, 0.0F});
    const std::array<TextureSimulation::Update, 1> positions{{{.state = "position"}}};
    simulation.step(composer, 1, positions);
    playFrame();

    EXPECT_EQ(readSprings(device), (std::vector<float>{0.25F, 0.25F, 0.25F, 0.25F, 0.5F}));
    // The clears of both images of each state, five steps and the pass of the window.
    EXPECT_EQ(device.getLastFrame().passes.size(), 10U);
    EXPECT_TRUE(device.getLastFrame().passes.back().swapchain);

    playFrame();
    EXPECT_EQ(device.getLastFrame().passes.size(), 1U) << "A frame without a step draws nothing of the simulation.";
}

// Steps that the app asks for while a program compiles wait with the values of their calls, such as a drop into water, and hold back the frame that the splash screen waits for. Once the program compiled they all run in the order of their calls, as those of a simulation that never waited, those of a few frames in each frame.
TEST_F(TextureSimulationTest, HoldsItsStepsUntilItsProgramsCompiled) {
    gpu::NullDevice& device = fixture.device().getGpu();
    core::Engine& engine = fixture.engine();
    FrameComposer& frames = engine.getFrameComposer();
    device.setRecordingDraws(true);
    device.holdPipelines(true);
    TextureSimulation simulation(frames, makeOptions());
    const std::array<TextureSimulation::Update, 1> positions{{{.state = "position"}}};
    std::vector<float> asked;
    for (int frame = 1; frame <= 6; ++frame) {
        const float drop = static_cast<float>(frame);
        simulation.set("spring", std::array{drop, 1.0F, 0.0F, 0.0F});
        simulation.step(frames, 1, positions);
        asked.push_back(drop);
        fixture.frames(1);
        EXPECT_TRUE(readSprings(device).empty());
        EXPECT_FALSE(engine.isFrameComplete());
    }

    device.holdPipelines(false);
    std::vector<float> ran;
    std::vector<std::size_t> counts;
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([&] {
        const std::vector<float> springs = readSprings(device);
        ran.insert(ran.end(), springs.begin(), springs.end());
        if (!springs.empty()) {
            counts.push_back(springs.size());
        }

        return engine.isFrameComplete() && simulation.isReady(frames);
    }));
    // clang-format on
    EXPECT_EQ(ran, asked);
    EXPECT_EQ(counts, (std::vector<std::size_t>{4, 2}));
    EXPECT_EQ(engine.getError(), nullptr);
}

// A program that does not compile fails the frame once with its sentence when steps wait for it, and every step after that.
TEST_F(TextureSimulationTest, ReportsAProgramThatDoesNotCompileOnce) {
    core::Engine& engine = fixture.engine();
    gpu::NullDevice& device = fixture.device().getGpu();
    device.holdPipelines(true);
    TextureSimulation simulation(engine.getFrameComposer(), makeOptions());
    simulation.step(engine.getFrameComposer());
    device.refusePipelines(true);
    device.holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([&engine] { return engine.getError() != nullptr; }));
    EXPECT_NE(engine.getError()->getMessage().find("refused the pipeline"), std::string::npos) << engine.getError()->getMessage();
    EXPECT_FALSE(engine.getFrameComposer().isFollowingSimulations());
    EXPECT_THROW(simulation.step(engine.getFrameComposer()), std::runtime_error);
}

// A simulation that starts in a frame that never renders, such as one of an embedded app whose outer frame failed, still starts at zero in the next frame, since its images hold undefined memory until then.
TEST_F(TextureSimulationTest, ClearsItsStatesInTheFirstFrameThatRenders) {
    FrameComposer inner(fixture.engine().getGraphics(), fixture.engine().getJobs());
    inner.joinFrames(composer, [&inner] { inner.renderFrame(); });
    TextureSimulation::Options options = makeOptions();
    ASSERT_NO_FATAL_FAILURE(compilePrograms(options));
    TextureSimulation simulation(inner, options);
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
