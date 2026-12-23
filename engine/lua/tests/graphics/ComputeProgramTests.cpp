#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "support/LuaFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::lua::graphics {

// Scripts take the compute programs of their shaders, make storage textures and dispatch the programs with their bindings by name, which the frame runs before its passes.
class ComputeProgramTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> compiled = test::MaterialShaders::read("compute");
        return {{"content/shaders/compute.shader", std::string(compiled.begin(), compiled.end())}};
    }

    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            graphics = require('haylen.graphics')
            program = graphics.newComputeProgram(require('haylen.assets').shader('shaders/compute.shader'), 'scatter')
            painted = graphics.newStorageTexture(8, 8, {format = 'rgba16Float'})
            params = graphics.newBuffer(256, {usage = {'uniform'}, update = 'dynamic'})
            weights = graphics.newBuffer(256, {usage = {'storage'}, update = 'dynamic'})
            results = graphics.newBuffer(260, {usage = {'storage', 'copySource'}, update = 'dynamic'})
            groups = graphics.newBuffer(string.pack('<I4I4I4', 1, 1, 1), {usage = {'indirect'}})
            bindings = {scatter_params = params, weights = weights, results = results, painted = {texture = painted, mipLevel = 0}, source_texture = graphics.whiteTexture()}
        )");
        // clang-format on
    }

    test::LuaFixture fixture{makeFiles()};
};

TEST_F(ComputeProgramTest, ReadsTheProgramAndItsBindings) {
    EXPECT_EQ(fixture.lua("return program.name .. ' ' .. program.shader.name .. ' ' .. table.concat(program.workgroupSize, ',') .. ' ' .. #program.bindings"), "scatter compute 8,8,1 5");
    EXPECT_EQ(fixture.lua("local found = {} for _, b in ipairs(program.bindings) do found[b.name] = b end return found.results.kind .. ' ' .. tostring(found.results.writable) .. ' ' .. found.results.stride .. ' ' .. found.painted.kind .. ' ' .. found.painted.format .. ' ' .. found.painted.textureKind"), "storageBuffer true 4 storageImage rgba16Float flat");
    EXPECT_EQ(fixture.lua("return tostring(painted.storage) .. ' ' .. tostring(graphics.whiteTexture().storage) .. ' ' .. tostring(graphics.capabilities().compute) .. ' ' .. #graphics.capabilities().maxWorkgroupSize"), "true false true 3");
}

TEST_F(ComputeProgramTest, DispatchesInTheNextFrame) {
    fixture.runLua("graphics.dispatch(program, {groups = {1, 1}, bindings = bindings}) graphics.dispatch(program, {indirect = groups, bindings = bindings})");
    fixture.frames(1);

    EXPECT_EQ(fixture.device().getGpu().getLastFrame().computePasses, 1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().dispatches, 2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Scripts ask whether a program of theirs and the algorithms of buffers compiled, which starts the compiles in the background.
TEST_F(ComputeProgramTest, TellsWhenProgramsCompiled) {
    const char* ready = "return tostring(program.ready) .. ' ' .. tostring(graphics.bufferAlgorithmsReady())";
    fixture.device().getGpu().holdPipelines(true);
    fixture.frames(3);
    EXPECT_EQ(fixture.lua(ready), "false false");
    fixture.device().getGpu().holdPipelines(false);
    EXPECT_TRUE(fixture.frameUntil([&] { return fixture.lua(ready) == "true true"; }));
}

TEST_F(ComputeProgramTest, RefusesDispatchesWithSentences) {
    EXPECT_NE(fixture.lua("return select(2, pcall(graphics.dispatch, program, {bindings = {nope = weights}}))").find("The compute program \"compute/scatter\" has no binding \"nope\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return select(2, pcall(graphics.dispatch, program, {groups = {1}, indirect = groups, bindings = bindings}))").find("not from both"), std::string::npos);
    EXPECT_NE(fixture.lua("bindings.painted = graphics.whiteTexture() return select(2, pcall(graphics.dispatch, program, {bindings = bindings}))").find("takes a storage texture"), std::string::npos);
    EXPECT_NE(fixture.lua("return select(2, pcall(graphics.newStorageTexture, 4, 4, {kind = 'cube'}))").find("A storage texture is of the kind"), std::string::npos);
}

} // namespace haylen::lua::graphics
