#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::net {

// A script shares the objects of a match from the authority to a player, binds them to tables and nodes and reads what changed as events.
class StateReplicatorTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            net = require('haylen.net')

            Match = {}
            Match.__index = Match

            function Match.new()
                local types = {
                    {
                        name = 'unit',
                        position = 'position',
                        fields = {
                            {name = 'position', kind = 'vec2', min = -1000, max = 1000, precision = 0.01, interpolate = true},
                            {name = 'health', kind = 'integer', min = 0, max = 100, initial = 100, notify = true},
                            {name = 'title', kind = 'string', maxSize = 16},
                            {name = 'aim', precision = 0.01, writer = 'owner'},
                            {name = 'ammunition', kind = 'integer', audience = 'owner'},
                        },
                    },
                    {name = 'door', fields = {{name = 'open', kind = 'boolean'}}},
                }
                local self = setmetatable({step = 0}, Match)
                self.server = net.newStateReplicator({types = types, authority = true})
                self.client = net.newStateReplicator({types = types, localPlayer = 2})
                self.server:addPlayer(2)
                self.client:addPlayer(1)
                return self
            end

            function Match:carry(from, fromPlayer, to, toPlayer)
                local packet = from:write(toPlayer)
                while packet do
                    to:read(fromPlayer, packet)
                    packet = from:write(toPlayer)
                end
            end

            function Match:run()
                self.step = self.step + 1
                self.server:update(self.step)
                self.server:capture(self.step)
                self:carry(self.server, 1, self.client, 2)
                local events = self.client:update(self.step)
                self.client:capture(self.step)
                self:carry(self.client, 2, self.server, 1)
                return events
            end

            match = Match.new()
            server, client = match.server, match.client
        )");
        // clang-format on
    }

    test::LuaFixture fixture;
};

TEST_F(StateReplicatorTest, SharesObjectsByTheNamesOfTheirFields) {
    // clang-format off
    fixture.runLua(R"(
        unit = server:addObject('unit', {owner = 2})
        server:setValue(unit, 'position', m.vec2(3, 4))
        server:setValue(unit, 'title', 'Scout')
        server:setValue(unit, 'ammunition', 12)
        created = match:run()
        client:setValue(unit, 'aim', 0.5)
        server:setValue(unit, 'health', 70)
        match:run()
        changed = client:update(match.step)
        server:update(match.step)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return #created .. ' ' .. created[1].kind .. ' ' .. created[1].type .. ' ' .. tostring(created[1].object == unit)"), "1 created unit true");
    EXPECT_EQ(fixture.lua("return client:value(unit, 'title') .. ' ' .. client:value(unit, 'ammunition') .. ' ' .. client:value(unit, 'health')"), "Scout 12 70");
    EXPECT_EQ(fixture.lua("local place = client:value(unit, 'position') return string.format('%.2f %.2f', place.x, place.y)"), "3.00 4.00");
    EXPECT_EQ(fixture.lua("return string.format('%.2f', server:value(unit, 'aim'))"), "0.50");
    EXPECT_EQ(fixture.lua("return client:type(unit) .. ' ' .. client:owner(unit) .. ' ' .. #client:objects() .. ' ' .. tostring(client:isWritable(unit, 'aim')) .. ' ' .. tostring(client:isWritable(unit, 'health'))"), "unit 2 1 true false");
    EXPECT_EQ(fixture.lua("return tostring(server.authority) .. ' ' .. tostring(client.authority) .. ' ' .. tostring(server.hash == client.hash)"), "true false true");
}

TEST_F(StateReplicatorTest, TellsWhatChangedAndWhatLeft) {
    // clang-format off
    fixture.runLua(R"(
        unit = server:addObject('unit')
        match:run()
        server:setValue(unit, 'health', 40)
        changed = match:run()
        server:setOwner(unit, 2)
        given = match:run()
        server:removeObject(unit)
        removed = match:run()
        kept = client:value(unit, 'health')
        match:run()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return #changed .. ' ' .. changed[1].kind .. ' ' .. changed[1].field .. ' ' .. kept"), "1 changed health 40");
    EXPECT_EQ(fixture.lua("return #given .. ' ' .. given[1].kind .. ' ' .. #removed .. ' ' .. removed[1].kind .. ' ' .. tostring(removed[1].destroyed)"), "1 ownerChanged 1 removed true");
    EXPECT_EQ(fixture.lua("return tostring(client:hasObject(unit)) .. ' ' .. tostring(server:hasObject(unit))"), "false false");
}

TEST_F(StateReplicatorTest, AnotherPlayerTakesTheMatchOver) {
    // clang-format off
    fixture.runLua(R"(
        unit = server:addObject('unit', {owner = 1})
        server:setValue(unit, 'health', 40)
        match:run()

        -- The second object is still on its way to the view of the player.
        late = server:addObject('unit')
        server:setValue(late, 'health', 55)
        server:capture(match.step + 1)
        match:carry(server, 1, client, 2)
        events = client:changeAuthority(2)
        ship = {}
        client:bind(late, ship)
        client:addPlayer(3, {objects = {unit}})
        client:setValue(unit, 'health', 30)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return #events .. ' ' .. events[1].kind .. ' ' .. tostring(events[1].object == late) .. ' ' .. events[2].kind .. ' ' .. tostring(events[2].object == unit)"), "2 created true ownerChanged true");
    EXPECT_EQ(fixture.lua("return tostring(client.authority) .. ' ' .. tostring(client:owner(unit)) .. ' ' .. client:value(unit, 'health') .. ' ' .. ship.health"), "true nil 30 55");
}

TEST_F(StateReplicatorTest, TablesHoldTheFieldsOfAnObject) {
    // clang-format off
    fixture.runLua(R"(
        door = server:addObject('door')
        source = {open = true, other = 'kept'}
        target = {}
        server:bind(door, source)
        match:run()
        client:bind(door, target)
        match:run()
        opened = target.open
        source.open = false
        match:run()
        closed = target.open

        client:unbind(door)
        source.open = true
        match:run()
        left = target.open

        source.open = nil
        missing = select(2, pcall(server.capture, server, 100)).message
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(opened) .. ' ' .. tostring(closed) .. ' ' .. tostring(left) .. ' ' .. source.other"), "true false false kept");
    EXPECT_EQ(fixture.lua("return missing"), R"(A table that holds an object of the type "door" has no "open", which this player writes. Set the field in the table before it captures the state, or bind the table to the other fields alone.)");
}

TEST_F(StateReplicatorTest, ATableThatRefersToTheReplicatorIsCollectedWithIt) {
    // clang-format off
    fixture.runLua(R"(
        local lone = Match.new()
        local door = lone.server:addObject('door')
        local holder = {open = false, state = lone.server}
        lone.server:bind(door, holder)
        lone:run()
        watched = setmetatable({holder}, {__mode = 'v'})
        lone, holder = nil, nil
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(watched[1])"), "nil");
}

TEST_F(StateReplicatorTest, NodesHoldTheFieldsThatTheyHaveAPropertyFor) {
    // clang-format off
    fixture.runLua(R"(
        world = require('haylen.nodes').newWorld()
        local tree = require('haylen.nodes2d').tree(world)
        first, second = tree:add({x = 5, y = 6}), tree:add({})
        unit = server:addObject('unit')
        server:bind(unit, first)
        match:run()
        client:bind(unit, second, {'position'})
        match:run()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f', second.position.x, second.position.y)"), "5.00 6.00");
    EXPECT_NE(fixture.lua("client:bind(unit, second, {'health'})").find(R"(An object of the type "Node2D" cannot hold the field "health" of the type "unit", since it has no property with that name and the kind "integer" that can be written.)"), std::string::npos);
    EXPECT_NE(fixture.lua("client:bind(unit, 'text')").find("table or object of a registered type, such as a node expected"), std::string::npos);
}

TEST_F(StateReplicatorTest, LooksBackAndMeasuresItsPackets) {
    // clang-format off
    fixture.runLua(R"(
        unit = server:addObject('unit', {radius = 10})
        for place = 1, 5 do
            server:setValue(unit, 'position', m.vec2(place, 0))
            match:run()
        end
        between = server:valueAt(unit, 'position', 2.5).x
        newest = client:newestValue(unit, 'position').x
        newestStep = client:newestStep(unit)
        confirmed = server:isConfirmed(unit, 2)
        stats = server:stats(2)

        server:setViewpoint(2, m.vec2(500, 0))
        match:run()
        leaving = client:hasObject(unit)
        relevant = server:isRelevant(unit, 2)
        match:run()
        away = client:hasObject(unit)
        server:setViewpoint(2, nil)
        match:run()
        back = client:hasObject(unit) and server:isRelevant(unit, 2)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return string.format('%.2f %.2f %d %s', between, newest, newestStep, confirmed)"), "2.50 5.00 5 true");
    EXPECT_EQ(fixture.lua("return tostring(stats.sentBytes > 0) .. ' ' .. stats.sentPackets .. ' ' .. stats.sentObjects .. ' ' .. stats.rejectedPackets .. ' ' .. stats.waitingObjects"), "true 5 5 0 0");
    EXPECT_EQ(fixture.lua("return tostring(leaving) .. ' ' .. tostring(relevant) .. ' ' .. tostring(away) .. ' ' .. tostring(back)"), "true false false true");
}

TEST_F(StateReplicatorTest, RefusesWhatTheTypesDoNotDescribe) {
    fixture.runLua("unit = server:addObject('unit') match:run()");

    EXPECT_NE(fixture.lua("server:addObject('tree')").find(R"(The state replicator has no type of objects named "tree".)"), std::string::npos);
    EXPECT_NE(fixture.lua("server:value(unit, 'color')").find(R"(The type "unit" has no field "color".)"), std::string::npos);
    EXPECT_NE(fixture.lua("server:setValue(unit, 'health', 101)").find(R"(The field "health" of the type "unit" takes values from 0 to 100, and 101 is not.)"), std::string::npos);
    EXPECT_NE(fixture.lua("server:setValue(unit, 'health', 'full')").find(R"(The field "health" of the type "unit" takes a value of the kind "integer", and got one of the kind "string".)"), std::string::npos);
    EXPECT_NE(fixture.lua("client:setValue(unit, 'health', 1)").find("belongs to the authority, so this player only reads it."), std::string::npos);
    EXPECT_NE(fixture.lua("client:addObject('unit')").find("Only the authority of the state adds and removes objects"), std::string::npos);
    EXPECT_NE(fixture.lua("net.newStateReplicator({types = {{name = 'unit', fields = {{name = 'speed', size = 4}}}}})").find(R"(Unknown option "size".)"), std::string::npos);
    EXPECT_EQ(fixture.lua("local ok, failure = pcall(client.read, client, 1, 'xx') return tostring(ok) .. ' ' .. failure.code"), "false badData");
}

} // namespace haylen::lua::net
