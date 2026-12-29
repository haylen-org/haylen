#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::physics2d {

class CollisionShape2DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("physics2d = require('haylen.physics2d') m = require('haylen.math') nodesWorld = require('haylen.nodes').newWorld() world = physics2d.world(nodesWorld, {gravity = {0, 0}}) function run(steps) for i = 1, steps do world:step(1 / 60) end end");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// Shapes are values that bodies share, and a concave polygon splits itself into the convex parts that collide.
TEST_F(CollisionShape2DTest, MakesSharedShapesOfEveryKind) {
    // clang-format off
    fixture.runLua(R"(
        kinds = {
            physics2d.newCircle(10).kind,
            physics2d.newBox({20, 10}).kind,
            physics2d.newCapsule({0, -10}, {0, 10}, 5).kind,
            physics2d.newSegment({0, 0}, {10, 0}).kind,
            physics2d.newPolygon({{0, 0}, {10, 0}, {0, 10}}).kind,
            physics2d.newChain({{0, 0}, {10, 0}}).kind,
            physics2d.newCompound({{shape = physics2d.newCircle(1)}}).kind,
        }
        crate = physics2d.newBox({20, 20})
        first = world:addBody({position = {0, 0}, shape = crate})
        second = world:addBody({position = {100, 0}, shape = crate})
        notched = world:addBody({type = 'static', position = {500, 0}, shape = physics2d.newPolygon({{0, 0}, {40, 0}, {40, 40}, {20, 10}, {0, 40}})})
    )");
    // clang-format on

    EXPECT_EQ(lua("return table.concat(kinds, ' ')"), "circle box capsule segment polygon chain compound");
    EXPECT_EQ(lua("return tostring(first.shape == second.shape) .. ' ' .. tostring(first.shape == crate) .. ' ' .. tostring(first.mass == second.mass)"), "true true true");
    EXPECT_EQ(lua("return tostring(#notched:outlines() >= 2) .. ' ' .. #world:queryPoint({505, 5}) .. ' ' .. #world:queryPoint({520, 30})"), "true 1 0");
}

// A shape hands back the geometry it was made of, which drawing code reads to dress the bodies that share it.
TEST_F(CollisionShape2DTest, ReadsTheGeometryOfShapes) {
    // clang-format off
    fixture.runLua(R"(
        circle = physics2d.newCircle(10)
        capsule = physics2d.newCapsule({0, -10}, {0, 10}, 5)
        chain = physics2d.newChain({{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {loop = true})
        notch = physics2d.newPolygon({{0, 0}, {40, 0}, {40, 40}, {20, 10}, {0, 40}})
        compound = physics2d.newCompound({{shape = circle, position = {5, 0}, rotation = 1, sensor = true, friction = 0.2}, {shape = capsule}})
    )");
    // clang-format on

    EXPECT_EQ(lua("return circle.radius .. ' ' .. capsule.radius .. ' ' .. capsule.first.y .. ' ' .. capsule.second.y .. ' ' .. physics2d.newBox({20, 10}).size.x"), "10.0 5.0 -10.0 10.0 20.0");
    EXPECT_EQ(lua("return #chain.points .. ' ' .. tostring(chain.loop) .. ' ' .. #notch.points .. ' ' .. tostring(#notch.pieces >= 2) .. ' ' .. #circle.pieces"), "4 true 5 true 0");
    EXPECT_EQ(lua("local first, second = compound.children[1], compound.children[2] return tostring(first.shape == circle) .. ' ' .. first.position.x .. ' ' .. first.rotation .. ' ' .. tostring(first.sensor) .. ' ' .. string.format('%.1f', first.friction) .. ' ' .. tostring(second.sensor) .. ' ' .. tostring(second.friction)"), "true 5.0 1.0 true 0.2 nil nil");
    EXPECT_EQ(lua("local ok, message = pcall(function() return circle.size end) return tostring(ok) .. ' ' .. tostring(message:find('Only boxes have a size.', 1, true) ~= nil)"), "false true");
}

// The material, filter, sensor flag and events of a body belong to every part of its shape, and a new shape keeps them.
TEST_F(CollisionShape2DTest, SetsTheShapeAndTheSettingsOfABody) {
    // clang-format off
    fixture.runLua(R"(
        crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({20, 20}), density = 2, friction = 0.1, restitution = 0.5, rollingResistance = 0.2, tangentSpeed = 3, oneWay = {0, -1}, category = 4, mask = 6, group = -2, contactEvents = false, hitEvents = false, sensorEvents = false})
        plain = world:addBody({position = {100, 0}, shape = physics2d.newBox({20, 20})})
    )");
    // clang-format on

    EXPECT_EQ(lua("return string.format('%.1f %.1f %.1f %.1f %.1f ', crate.density, crate.friction, crate.restitution, crate.rollingResistance, crate.tangentSpeed) .. crate.oneWay.y"), "2.0 0.1 0.5 0.2 3.0 -1.0");
    EXPECT_EQ(lua("return crate.category .. ' ' .. crate.mask .. ' ' .. crate.group .. ' ' .. tostring(crate.contactEvents) .. ' ' .. tostring(crate.hitEvents) .. ' ' .. tostring(crate.sensorEvents) .. ' ' .. tostring(crate.sensor)"), "4 6 -2 false false false false");
    EXPECT_EQ(lua("return string.format('%.1f %.1f %.1f %.1f', plain.density, plain.friction, plain.restitution, plain.mass * 2 / crate.mass) .. ' ' .. tostring(plain.oneWay)"), "1.0 0.6 0.0 1.0 nil");

    // A new shape gives the body the mass of its area, and a body without a shape has no part a ray could hit.
    EXPECT_EQ(lua("local mass = crate.mass crate.shape = physics2d.newCircle(20) return crate.shape.kind .. ' ' .. tostring(crate.mass > mass * 2) .. ' ' .. crate.density"), "circle true 2.0");
    EXPECT_EQ(lua("crate.category = 1 crate.mask = 1 crate.group = 0 local ray = m.ray2dBetween({-100, 0}, {0, 0}) local hit = world:raycast(ray) crate.shape = nil return tostring(hit.body == crate) .. ' ' .. tostring(crate.shape) .. ' ' .. tostring(world:raycast(ray))"), "true nil nil");
    EXPECT_EQ(lua("crate.sensor = true crate.shape = physics2d.newBox({20, 20}) return tostring(crate.sensor) .. ' ' .. crate.shape.kind"), "true box");
    EXPECT_NE(lua("crate.shape = physics2d.newChain({{0, 0}, {100, 0}})").find("A physics chain cannot be a sensor."), std::string::npos);
    EXPECT_NE(lua("plain.friction = -1").find("A physics material needs a finite density, friction, restitution and rolling resistance of zero or more."), std::string::npos);
    EXPECT_NE(lua("plain.oneWay = {0, 0}").find("A one-way direction needs a finite direction that is not zero."), std::string::npos);
}

// Children of a compound that set their own material, filter or sensor flag keep them, while the others take those of the body.
TEST_F(CollisionShape2DTest, GivesTheChildrenOfACompoundTheirOwnSettings) {
    // clang-format off
    fixture.runLua(R"(
        plate = physics2d.newBox({20, 20})
        rack = world:addBody({type = 'static', position = {0, 0}, category = 1, shape = physics2d.newCompound({
            {shape = plate},
            {shape = plate, position = {100, 0}, category = 2},
            {shape = plate, position = {200, 0}, sensor = true},
        })})
        plain = world:addBody({position = {0, 500}, shape = physics2d.newCompound({{shape = plate}})})
        heavy = world:addBody({position = {0, 1000}, shape = physics2d.newCompound({{shape = plate, density = 4}})})
    )");
    // clang-format on

    EXPECT_EQ(lua("local ray = m.ray2dBetween({-100, 0}, {300, 0}) return rack.childCount .. ' ' .. world:raycast(ray).shape .. ' ' .. world:raycast(ray, {mask = 2}).shape"), "3 1 2");
    EXPECT_EQ(lua("local ray = m.ray2dBetween({50, 0}, {300, 0}) local seen = world:raycastAll(ray) local all = world:raycastAll(ray, {sensors = true}) return #seen .. ' ' .. #all .. ' ' .. all[#all].shape .. ' ' .. tostring(all[#all].body == rack)"), "1 2 3 true");
    EXPECT_EQ(lua("local found = world:queryRect({-20, -20, 140, 40}) return #found .. ' ' .. tostring(found[1] == rack)"), "1 true");
    EXPECT_EQ(lua("return string.format('%.1f', heavy.mass / plain.mass)"), "4.0");

    // A body that enters the sensor child is inside the body, and the event names the child it entered.
    // clang-format off
    fixture.runLua(R"(
        world:on('sensorBegin', function(sensor, visitor, shapes) entered = shapes.sensorShape .. ' ' .. tostring(shapes.visitorShape) end)
        visitor = world:addBody({position = {200, 0}, shape = physics2d.newCircle(5)})
        run(2)
    )");
    // clang-format on
    EXPECT_EQ(lua("local inside = rack:overlaps() return entered .. ' ' .. #inside .. ' ' .. tostring(inside[1] == visitor) .. ' ' .. #visitor:overlaps()"), "3 nil 1 true 0");
}

// Children added later join the compound of the body, and removing one moves the indices of the children after it down, as rays and contacts report them.
TEST_F(CollisionShape2DTest, AddsAndRemovesChildrenWhoseIndicesHitsAndContactsReport) {
    // clang-format off
    fixture.runLua(R"(
        rack = world:addBody({type = 'static', position = {0, 0}})
        indices = {
            rack:addChild(physics2d.newBox({20, 20}), {position = {100, 0}}),
            rack:addChild(physics2d.newBox({20, 20}), {position = {200, 0}, rotation = 0.5, friction = 0.1}),
            rack:addChild(physics2d.newCircle(10), {position = {300, 0}, group = 3}),
        }
        function shapeAt(x)
            local hit = world:raycast(m.ray2dBetween({x, -100}, {x, 100}))
            return tostring(hit and hit.shape)
        end
        world:on('contactBegin', function(first, second, contact) touched = first == rack and contact.firstShape or contact.secondShape end)
    )");
    // clang-format on

    EXPECT_EQ(lua("return table.concat(indices, ' ') .. ' ' .. rack.childCount .. ' ' .. rack.shape.kind"), "1 2 3 3 compound");
    EXPECT_EQ(lua("return shapeAt(100) .. ' ' .. shapeAt(200) .. ' ' .. shapeAt(300)"), "1 2 3");
    EXPECT_EQ(lua("rack:removeChild(1) return shapeAt(100) .. ' ' .. shapeAt(200) .. ' ' .. shapeAt(300) .. ' ' .. rack.childCount"), "nil 1 2 2");
    EXPECT_EQ(lua("world:addBody({position = {300, -40}, linearVelocity = {0, 300}, shape = physics2d.newCircle(5)}) run(30) return tostring(touched)"), "2");
    EXPECT_EQ(lua("local first = rack:changeChildren({2, 1}, {{shape = physics2d.newCircle(10), position = {100, 0}}, {shape = physics2d.newCircle(10), position = {200, 0}}}) return first .. ' ' .. shapeAt(100) .. ' ' .. shapeAt(200) .. ' ' .. shapeAt(300) .. ' ' .. rack.childCount"), "1 1 2 nil 2");
    EXPECT_NE(lua("rack:changeChildren({1, 1}, {})").find("The children to take out of a physics body are indices of its children, each once."), std::string::npos);
    EXPECT_NE(lua("rack:removeChild(5)").find("The 2D body has no child 5, since its children go from 1 to 2."), std::string::npos);
    EXPECT_NE(lua("rack:addChild(physics2d.newBox({10, 10}), {offsetX = 1})").find("Unknown option \"offsetX\"."), std::string::npos);
    EXPECT_NE(lua("rack:addChild(physics2d.newCompound({}))").find("A child of a physics compound cannot be a compound."), std::string::npos);
    EXPECT_NE(lua("local box = world:addBody({shape = physics2d.newBox({10, 10})}) return box.childCount").find("Only a body whose shape is a compound, or that has no shape, takes children."), std::string::npos);
}

TEST_F(CollisionShape2DTest, RefusesShapesThatCannotCollide) {
    EXPECT_NE(lua("physics2d.newCircle(0)").find("A physics circle needs a positive, finite radius."), std::string::npos);
    EXPECT_NE(lua("physics2d.newBox({10, -1})").find("A physics box needs a positive, finite size."), std::string::npos);
    EXPECT_NE(lua("physics2d.newCapsule({0, 0}, {0, 10}, 0)").find("A physics capsule needs a positive, finite radius."), std::string::npos);
    EXPECT_NE(lua("physics2d.newSegment({1, 1}, {1, 1})").find("A physics segment needs two different ends."), std::string::npos);
    EXPECT_NE(lua("physics2d.newPolygon({{0, 0}, {10, 0}})").find("A physics polygon needs at least three points."), std::string::npos);
    EXPECT_NE(lua("physics2d.newPolygon({{0, 0}, {10, 0}, {20, 0}})").find("A physics polygon needs an outline with an area."), std::string::npos);
    EXPECT_NE(lua("physics2d.newChain({{0, 0}, {10, 0}, {10, 10}}, {loop = true})").find("A physics chain needs at least four points for a loop and two for an open chain."), std::string::npos);
    EXPECT_EQ(lua("local part = physics2d.newChain({{0, 0}, {10, 0}}, {ghosts = {{-10, 5}, {20, 5}}}) return part.ghosts[1].x .. ' ' .. part.ghosts[2].x .. ' ' .. tostring(physics2d.newCircle(1).ghosts)"), "-10.0 20.0 nil");
    EXPECT_NE(lua("physics2d.newChain({{0, 0}, {10, 0}}, {ghosts = {{0, 0}}})").find("The \"ghosts\" of a physics chain are two points, the one before its first point and the one after its last."), std::string::npos);
    EXPECT_NE(lua("physics2d.newChain({{0, 0}, {10, 0}, {10, 10}, {0, 10}}, {loop = true, ghosts = {{0, 0}, {1, 1}}})").find("Only an open physics chain takes ghosts, since a loop goes on with its own points."), std::string::npos);
    EXPECT_NE(lua("physics2d.newChain({{0, 0}, {10, 0}}, {closed = true})").find("Unknown option \"closed\"."), std::string::npos);
    EXPECT_NE(lua("physics2d.newCompound({{shape = physics2d.newCompound({})}})").find("A child of a physics compound cannot be a compound. List its children in the compound instead."), std::string::npos);
    EXPECT_NE(lua("physics2d.newCompound({{position = {0, 0}}})").find("haylen.CollisionShape2D expected"), std::string::npos);
    EXPECT_NE(lua("physics2d.newCompound({{shape = physics2d.newCircle(1), spin = 1}})").find("Unknown option \"spin\"."), std::string::npos);
    EXPECT_NE(lua("physics2d.newCompound({{shape = physics2d.newCircle(1), density = -1}})").find("A physics material needs a finite density, friction, restitution and rolling resistance of zero or more."), std::string::npos);
    EXPECT_NE(lua("world:addBody({shape = physics2d.newChain({{0, 0}, {100, 0}}), sensor = true})").find("A physics chain cannot be a sensor."), std::string::npos);
    EXPECT_NE(lua("world:addBody({shape = physics2d.newBox({10, 10}), bounce = 1})").find("Unknown option \"bounce\"."), std::string::npos);
    EXPECT_NE(lua("world:raycast(m.ray2d({0, 0}, {1, 0}, 10), {sensor = true})").find("Unknown option \"sensor\"."), std::string::npos);
    EXPECT_EQ(lua("return world.bodyCount"), "0");
}

} // namespace haylen::lua::physics2d
