#include <gtest/gtest.h>

#include <string>

#include "support/GiveUpCheck.hpp"
#include "support/GltfFiles.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Bakes, makes, keeps and plays the vertex animations of `haylen.graphics3d` from Lua on the headless engine.
class VertexAnimation3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            assets = require('haylen.assets')
            async = require('async')
            graphics3d = require('haylen.graphics3d')
            m = require('haylen.math')
            local function raised(height)
                return graphics3d.newMeshData({positions = {m.vec3(0, height, 0), m.vec3(1, height, 0), m.vec3(0, height + 1, 0)}, normals = {m.vec3(0, 0, 1), m.vec3(0, 0, 1), m.vec3(0, 0, 1)}, indices = {1, 2, 3}})
            end
            clips = {{name = 'Rise', framesPerSecond = 4, frames = {raised(0), raised(1), raised(2), raised(3)}}, {name = 'Fall', framesPerSecond = 2, loop = false, frames = {raised(2), raised(0)}}}
            mesh = raised(0)
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture{test::GltfFiles::getPackageFiles()};
};

TEST_F(VertexAnimation3DTest, MakesAnAnimationOfFramesAndReadsItsFileBack) {
    fixture.runLua("data = graphics3d.newVertexAnimationData({mesh = mesh, clips = clips, materials = {2}})");
    EXPECT_EQ(lua("local rise, fall = data.clips[1], data.clips[2] return string.format('%s %g %g %d %s | %s %g %d %s', rise.name, rise.duration, rise.framesPerSecond, rise.frameCount, tostring(rise.loop), fall.name, fall.duration, fall.frameCount, tostring(fall.loop))"), "Rise 1 4 4 true | Fall 0.5 2 false");
    EXPECT_EQ(lua("local vertex = data:sample('Rise', 0.375, 1) return string.format('%.2f %.2f %s', vertex.position.y, vertex.normal.z, tostring(vertex.tangent))"), "1.50 1.00 nil");
    EXPECT_EQ(lua("return string.format('%g %g %d %d %d', data.box.min.y, data.box.max.y, data.mesh.vertexCount, data.materials[1], data.byteSize)"), "0 4 3 2 144");
    EXPECT_EQ(lua("local again = graphics3d.decodeVertexAnimation(data:encode(), 'crowd/fan.vertexanimation') return tostring(again:encode() == data:encode()) .. ' ' .. #again.clips"), "true 2");
    EXPECT_EQ(lua("return tostring(graphics3d.newVertexAnimationData({mesh = mesh, clips = clips, materials = {false}}).materials[1])"), "false");
}

TEST_F(VertexAnimation3DTest, NamesTheMistakesOfAnAnimation) {
    EXPECT_NE(lua("graphics3d.newVertexAnimationData({clips = clips})").find("A vertex animation needs its \"mesh\""), std::string::npos);
    EXPECT_NE(lua("graphics3d.newVertexAnimationData({mesh = mesh})").find("A vertex animation needs its \"clips\""), std::string::npos);
    EXPECT_NE(lua("graphics3d.newVertexAnimationData({mesh = mesh, clips = {{name = 'Walk'}}})").find("The clip \"Walk\" of a vertex animation has no frames."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newVertexAnimationData({mesh = mesh, clips = {{name = 'Walk', rate = 2}}})").find("Unknown option \"rate\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newVertexAnimationData({mesh = mesh, clips = clips, materials = {0}})").find("The item 1 of the \"materials\" of a vertex animation is neither the place of a material, counted from 1, nor false for a slot without one."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newVertexAnimationData({mesh = mesh, clips = clips}):sample('Run', 0, 1)").find("The vertex animation has no clip named \"Run\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.newVertexAnimationData({mesh = mesh, clips = clips}):sample('Rise', 0, 4)").find("The vertex animation has 3 vertices, counted from 1, and none at the place 4."), std::string::npos);
    EXPECT_NE(lua("graphics3d.decodeVertexAnimation('HVA', 'crowd/fan.vertexanimation')").find("crowd/fan.vertexanimation"), std::string::npos);
}

// The clips of a model bake on a worker from the bytes of its file, with the options of the bake. The file has no normals, so its flat shaded triangles keep corners of their own, which no level of detail joins.
TEST_F(VertexAnimation3DTest, BakesTheClipsOfAModel) {
    // clang-format off
    fixture.runLua(R"(
        async.spawn(function()
            local bytes = assets.bytes('character.glb')
            baked = graphics3d.bakeVertexAnimationAsync(bytes, {name = 'character.glb', heldClips = {'Wave'}, framesPerSecond = 10, lods = {levels = 1, maxError = 1}}):await()
            local ok, failure = pcall(function() graphics3d.bakeVertexAnimationAsync(bytes, {name = 'character.glb', clips = {'Run'}}):await() end)
            local many, count = pcall(function() graphics3d.bakeVertexAnimationAsync(bytes, {name = 'character.glb', lods = {levels = 9}}):await() end)
            levels = tostring(count)
            refusal = tostring(failure)
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return lua("return refusal ~= nil") == "true"; }));
    EXPECT_EQ(lua("return baked.clips[1].name .. ' ' .. tostring(baked.clips[1].loop) .. ' ' .. #baked.mesh.lods .. ' ' .. tostring(baked.materials[1])"), "Wave false 0 false");
    EXPECT_NE(lua("return levels").find("A mesh takes 1 to 8 levels of detail, but 9 were asked for."), std::string::npos);
    EXPECT_NE(lua("return refusal").find("The model \"character.glb\" has no clip named \"Run\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.bakeVertexAnimationAsync('', {rate = 2})").find("Unknown option \"rate\"."), std::string::npos);
}

TEST_F(VertexAnimation3DTest, GivesUpItsBakesWhenTheOwnerOrTheCancellationEndsFirst) {
    fixture.runLua("model = assets.bytes('character.glb')");
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        for _, way in ipairs({'owner', 'cancel'}) do
            local tie = way == 'owner' and owner or cancellation
            giveUp('graphics3d.bakeVertexAnimationAsync', way, graphics3d.bakeVertexAnimationAsync(model, {[way] = tie}))
            giveUp('graphics3d.newVertexAnimationDataAsync', way, graphics3d.newVertexAnimationDataAsync({mesh = mesh, clips = clips, [way] = tie}))
        end
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    EXPECT_EQ(check.settle(), "");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// An animation gives its instances their custom data and its slots the materials of the model.
TEST_F(VertexAnimation3DTest, PlaysACrowdOfInstances) {
    // clang-format off
    fixture.runLua(R"(
        animation = graphics3d.newVertexAnimation(graphics3d.newVertexAnimationData({mesh = mesh, clips = clips, materials = {1}}), 'Fan')
        world = graphics3d.renderWorld(require('haylen.nodes').newWorld())
        world.time = 10
        materials = animation:newMaterials({graphics3d.newMaterial({roughness = 0.75, doubleSided = true})})
        fan = world:add({mesh = animation.mesh, materials = materials, customData = animation:customData({clip = 'Fall', speed = 2, time = 0.5, worldTime = world.time})})
    )");
    // clang-format on
    EXPECT_EQ(lua("local data = fan.customData return string.format('%g %g %g %g', data.x, data.y, data.z, data.w)"), "-19.5 2 1 0");
    EXPECT_EQ(lua("return string.format('%d %s %g %d %s', #materials, tostring(materials[1].doubleSided), materials[1]:get('crowd_settings').r, animation.texture.width, animation.clips[2].name)"), "1 true 0.75 2048 Fall");
    EXPECT_EQ(lua("local own = graphics3d.newMaterial({shader = graphics3d.surfaceShader('vertexAnimation')}) animation:writeTo(own) return own:get('vertex_animation_box').a"), "3.0");
    EXPECT_NE(lua("animation:customData({speed = 2})").find("An instance of a vertex animation needs the name of the \"clip\" that it plays."), std::string::npos);
    EXPECT_NE(lua("animation:customData({clip = 'Run'})").find("The vertex animation has no clip named \"Run\"."), std::string::npos);
    EXPECT_NE(lua("animation:writeTo(graphics3d.newMaterial({}))").find("Only a material whose surface shader pastes the block \"haylen_vertex_animation3d\" takes a vertex animation."), std::string::npos);
    EXPECT_NE(lua("animation:newMaterials({})").find("The vertex animation draws with the material 1 of its model, but the list holds 0."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
