#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics3d {

TEST(PhysicsFracture3DTest, BreaksACrateThatFallsHardIntoPiecesThatKeepItsMass) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place)
        world:addBody({type = 'static', shape = physics3d.newBox({40, 1, 40}), position = {0, -0.5, 0}})
        crate = world:addBody({shape = physics3d.newBox({0.6, 0.6, 0.6}), position = {0, 6, 0}})
        mass = crate.mass
        fracture = world:addFracture({maxPieces = 64, pieceLifetime = 30, seed = 5})
        fracture:addBody(crate, {energy = 50, cuts = 3})
        broken = nil
        for step = 1, 120 do
            world:step(1 / 60)
            if #fracture.breaks > 0 then broken = fracture.breaks[1] end
        end
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(crate.valid) .. ' ' .. tostring(broken ~= nil) .. ' ' .. tostring(#broken.pieces >= 2)"), "false true true");
    EXPECT_EQ(fixture.lua("local total = 0 for _, piece in ipairs(broken.pieces) do total = total + piece.mass end return tostring(math.abs(total - mass) < mass * 0.02)"), "true");
    EXPECT_EQ(fixture.lua("return tostring(fracture.pieceCount == #broken.pieces) .. ' ' .. tostring(broken.energy >= 50)"), "true true");
}

TEST(PhysicsFracture3DTest, CutsAndSplitsShapesIntoPiecesThatShatterUses) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        physics3d = require('haylen.physics3d')
        nodes = require('haylen.nodes')
        place = nodes.newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        crate = physics3d.newBox({1, 1, 1})
        cut = physics3d.cutShape(crate, {0, 0, 0}, {cuts = 2, seed = 3})
        cells = physics3d.splitVoronoi(crate, 6, {seed = 2})
        volume = 0
        for _, piece in ipairs(cells) do volume = volume + piece.shape.volume end
        body = world:addBody({shape = crate, position = {0, 2, 0}})
        fracture = world:addFracture()
        fracture:addBody(body, {pieces = cells})
        pieces = fracture:shatter(body, {0, 2, 0})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(#cut >= 2) .. ' ' .. tostring(math.abs(volume - 1) < 0.02) .. ' ' .. tostring(#pieces == #cells)"), "true true true");
    EXPECT_EQ(fixture.lua("return tostring(body.valid) .. ' ' .. tostring(fracture:hasBody(pieces[1]))"), "false false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(fracture.addBody, fracture, pieces[1], {energy = 0}) return message:match('The.*')"), "The \"energy\" that breaks a body must be a finite number of joules above zero.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(world.addFracture, world, {pieces = 3}) return message:match('Unknown.*')"), "Unknown option \"pieces\".");
    EXPECT_EQ(fixture.lua("fracture:remove() return tostring(fracture.valid)"), "false");
}

} // namespace haylen::lua::physics3d
