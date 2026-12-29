#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "support/LuaFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::lua::graphics {

// Scripts make simulations of a shader, step them by a count or by the programs of their states and read the texture of each state.
class TextureSimulationTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> compiled = test::MaterialShaders::read("simulation");
        return {{"content/shaders/simulation.shader", std::string(compiled.begin(), compiled.end())}};
    }

    // clang-format off
    static constexpr const char* kMake = R"(
        graphics = require('haylen.graphics')
        shader = require('haylen.assets').shader('shaders/simulation.shader')
        made, failure = pcall(graphics.newTextureSimulation, shader, {width = 8, height = 4, uniforms = {spring = {0.1, 2, 0, 0}}, states = {position = {format = 'rgba16Float'}, velocity = {}}})
    )";
    // clang-format on
};

TEST_F(TextureSimulationTest, StepsAndReadsItsStates) {
    test::LuaFixture fixture{makeFiles()};
    fixture.runLua(kMake);
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(failure.ready)") == "true"; }));

    // A program that no step took before compiles first, and the step waits for it. A program that is ready at once draws its step in the next frame, so the frame after that one is the first without a step.
    fixture.runLua("failure:step({programs = {velocity = 'halt'}})");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(failure.ready)") == "true"; }));
    fixture.frames(2);
    const std::size_t idle = fixture.device().getGpu().getLastFrame().passes.size();
    // clang-format off
    fixture.runLua(R"(
        simulation = failure
        simulation:set('spring', {0.2, 2, 0, 0})
        simulation:step(3)
        simulation:step({count = 2, programs = {velocity = 'halt'}})
    )");
    // clang-format on
    fixture.frames(1);

    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().passes.size(), idle + 8) << "Three steps of two states and two of one.";
    EXPECT_EQ(fixture.lua("local t = simulation:texture('position') return t.width .. ' ' .. t.height .. ' ' .. t.format .. ' ' .. simulation.states.velocity.format .. ' ' .. string.format('%.1f', simulation:get('spring').r)"), "8 4 rgba16Float rgba32Float 0.2");
    EXPECT_NE(fixture.lua("return select(2, pcall(simulation.step, simulation, {programs = {color = 'halt'}}))").find("has no state \"color\""), std::string::npos);
    EXPECT_NE(fixture.lua("return select(2, pcall(graphics.newTextureSimulation, shader, {width = 8, height = 4, states = {position = {}}, spring = {0.1, 2, 0, 0}}))").find("Unknown option \"spring\"."), std::string::npos) << "A uniform stands in its own table, so an option of a later version never takes its name.";
    EXPECT_NE(fixture.lua("return select(2, pcall(graphics.newTextureSimulation, shader, {width = 8, height = 4, states = {position = {}}, uniforms = 2}))").find("name each uniform and texture of the shader with its value"), std::string::npos);
}

// The states hold what only the GPU knew, so they start at zero on the device that replaces a lost one, and the event names them so the app writes its start again.
TEST_F(TextureSimulationTest, StartsItsStatesAtZeroAgainAfterTheGpuIsLost) {
    test::LuaFixture fixture{makeFiles()};
    fixture.runLua(kMake);
    // clang-format off
    fixture.runLua(R"(
        simulation = failure
        require('haylen.events').on('graphicsRestored', function(restored)
            local named = 0
            for _, texture in ipairs(restored.textures) do
                if texture == simulation:texture('position') or texture == simulation:texture('velocity') then named = named + 1 end
            end
            lost = named
        end)
    )");
    // clang-format on
    fixture.frames(2);
    const std::size_t idle = fixture.device().getGpu().getLastFrame().passes.size();
    fixture.device().getGpu().lose();
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(lost)") != "nil"; }));
    EXPECT_EQ(fixture.lua("return tostring(lost)"), "2");
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().passes.size(), idle + 4) << "The first frame clears both images of each state.";
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(TextureSimulationTest, AnswersUnsupportedWithoutFloatTargets) {
    // clang-format off
    const auto makeDevice = []() -> std::unique_ptr<haylen::gpu::Device> {
        haylen::gpu::Device::Capabilities capabilities = haylen::gpu::NullDevice::getDefaultCapabilities();
        capabilities.getFormat(haylen::gpu::Device::PixelFormat::Rgba32Float).render = false;
        return std::make_unique<haylen::gpu::NullDevice>(haylen::gpu::Language::None, capabilities, haylen::gpu::Api::OpenGlEs);
    };
    // clang-format on
    test::LuaFixture fixture{makeFiles(), nullptr, {.gpuDevice = makeDevice}};
    fixture.runLua(kMake);
    EXPECT_EQ(fixture.lua("return tostring(made) .. ' ' .. failure.code .. ' ' .. tostring(failure.message:find('EXT_color_buffer_float', 1, true) ~= nil)"), "false unsupported true");
}

} // namespace haylen::lua::graphics
