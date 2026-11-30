#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Fills render worlds from Lua on the headless engine with materials and mesh instances, which keep their world alive and refuse another world.
class RenderWorld3DLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            collections = require('haylen.collections')
            graphics3d = require('haylen.graphics3d')
            mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
            material = graphics3d.newMaterial({baseColor = {r = 1, g = 0.5, b = 0.25, a = 1}})
            world = graphics3d.newRenderWorld()
            function f(...)
                local texts = {}
                for index, value in ipairs({...}) do
                    texts[index] = string.format('%.2f', value + 0)
                end
                return table.concat(texts, ' ')
            end
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(RenderWorld3DLuaTest, MaterialsTakeTheirOptionsAsProperties) {
    EXPECT_EQ(lua("return material.alphaMode .. ' ' .. f(material.alphaCutoff, material.baseColor.g) .. ' ' .. tostring(material.doubleSided) .. ' ' .. tostring(material.baseColorTexture)"), "opaque 0.50 0.50 false nil");

    fixture.runLua("other = material other.alphaMode = 'mask' other.alphaCutoff = 0.25 other.doubleSided = true");
    EXPECT_EQ(lua("return material.alphaMode .. ' ' .. f(material.alphaCutoff) .. ' ' .. tostring(material.doubleSided) .. ' ' .. tostring(material == other)"), "mask 0.25 true true");
    EXPECT_EQ(lua("return tostring(material == graphics3d.newMaterial())"), "false");
}

TEST_F(RenderWorld3DLuaTest, InstancesReadAndWriteTheirWorld) {
    fixture.runLua("instance = world:add({mesh = mesh, materials = {material}, transform = m.compose({2, 0, 0})})");
    EXPECT_EQ(lua("return world.size .. ' ' .. tostring(instance.valid) .. ' ' .. tostring(world:contains(instance)) .. ' ' .. f(instance.transform:translation().x, instance.bounds.center.x)"), "1 true true 2.00 2.00");

    fixture.runLua("instance.tint = {r = 0, g = 1, b = 0, a = 1} instance.layers = 4 instance.visible = false instance.materials = {material, graphics3d.newMaterial()}");
    EXPECT_EQ(lua("return f(instance.tint.g) .. ' ' .. instance.layers .. ' ' .. tostring(instance.visible) .. ' ' .. #instance.materials .. ' ' .. tostring(instance.materials[1] == material)"), "1.00 4 false 2 true");

    // A float buffer holds the matrix of each instance by columns, so the translation sits at its 13th to 15th floats.
    fixture.runLua("second = world:add({mesh = mesh, materials = {material}}) buffer = collections.newFloatBuffer(32) for i = 0, 1 do for c = 0, 3 do buffer[i * 16 + c * 5 + 1] = 1 end buffer[i * 16 + 13] = 10 * (i + 1) end world:setTransforms({instance, second}, buffer)");
    EXPECT_EQ(lua("return f(instance.transform:translation().x, second.transform:translation().x)"), "10.00 20.00");

    fixture.runLua("world:remove(instance)");
    EXPECT_EQ(lua("return world.size .. ' ' .. tostring(instance.valid) .. ' ' .. tostring(world:contains(instance))"), "1 false false");
}

TEST_F(RenderWorld3DLuaTest, AnswersWithClearSentencesForWrongValues) {
    fixture.runLua("instance = world:add({mesh = mesh, materials = {material}}) other = graphics3d.newRenderWorld()");

    EXPECT_NE(lua("graphics3d.newMaterial({alphaCuttof = 1})").find("Unknown option \"alphaCuttof\"."), std::string::npos);
    EXPECT_NE(lua("material.alphaCutoff = 2").find("The alpha cutoff of a material must lie from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("world:add({mesh = mesh})").find("A mesh instance needs at least one material."), std::string::npos);
    EXPECT_NE(lua("world:add({materials = {material}})").find("A mesh instance needs a mesh."), std::string::npos);
    EXPECT_NE(lua("world:add({mesh = mesh, materials = {material, mesh}})").find("The item 2 of \"materials\" is not a material."), std::string::npos);
    EXPECT_NE(lua("other:remove(instance)").find("This mesh instance belongs to another render world."), std::string::npos);
    EXPECT_NE(lua("world:setTransforms({instance}, collections.newFloatBuffer(8))").find("Placing the mesh instances needs 16 floats for each one, 16 in all, and the buffer holds 8 from the first position."), std::string::npos);
    EXPECT_NE(lua("world:remove(instance) return instance.transform").find("The mesh instance is not in this render world, since it was removed or belongs to another world."), std::string::npos);
}

} // namespace haylen::lua::graphics3d
