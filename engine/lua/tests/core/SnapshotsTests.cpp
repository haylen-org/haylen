#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

// A script marks the state of its game, writes parts of its own and adds the timers of its simulation, which the snapshots save by step, take back and compare by their hashes, and the sounds of the steps that play again stay silent.
class SnapshotsTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("snapshots = require('haylen.snapshots') m = require('haylen.math')");
    }

    test::LuaFixture fixture;
};

TEST_F(SnapshotsTest, RestoresTheStateOfTheGameInTheTablesThatHoldIt) {
    // clang-format off
    fixture.runLua(R"(
        state = {score = 3, position = m.vec2(1, 2), players = {{x = 1, name = 'a'}, {x = 2, name = 'b'}}, flags = {[true] = 'yes', [1.5] = 'half'}}
        first = state.players[1]
        snapshots.addTable('game', state)
        saved = snapshots.save(0)
        state.score = 9
        state.position = m.vec2(5, 5)
        first.x = 40
        state.players[3] = {x = 5}
        state.extra = 'gone'
        state.flags = nil
        snapshots.save(1)
        snapshots.restore(0)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return state.score .. ' ' .. state.position.x .. ' ' .. state.position.y .. ' ' .. tostring(first == state.players[1]) .. ' ' .. first.x"), "3 1.0 2.0 true 1");
    EXPECT_EQ(fixture.lua("return tostring(state.players[3]) .. ' ' .. tostring(state.extra) .. ' ' .. state.flags[true] .. ' ' .. state.flags[1.5]"), "nil nil yes half");
    EXPECT_EQ(fixture.lua("return tostring(snapshots.save(0) == saved) .. ' ' .. tostring(snapshots.hash(1) ~= saved) .. ' ' .. tostring(snapshots.hasStep(1))"), "true true true");

    // The order in which a table received its keys never changes the hash.
    fixture.runLua("state.letters = {} for code = 97, 122 do state.letters[string.char(code)] = code end snapshots.save(2)");
    fixture.runLua("state.letters = {} for code = 122, 97, -1 do state.letters[string.char(code)] = code end snapshots.save(3)");
    EXPECT_EQ(fixture.lua("return tostring(snapshots.hash(2) == snapshots.hash(3))"), "true");
}

TEST_F(SnapshotsTest, ComparesThePartsOfScriptsWithAnotherMachine) {
    // clang-format off
    fixture.runLua(R"(
        world = {value = 1, kept = {}}
        function world:save(step) self.kept[step] = self.value return self.value * 10 end
        function world:restore(step) self.value = self.kept[step] end
        function world:discard(before) for step in pairs(self.kept) do if step < before then self.kept[step] = nil end end end
        snapshots.add('world', world)
        snapshots.save(4)
        world.value = 2
        snapshots.save(5)
        snapshots.discard(5)
        hashes = snapshots.hashes(5)
        report = snapshots.compare(5, {{name = 'world', hash = 999}, {name = 'score', hash = 1}})
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return #hashes .. ' ' .. hashes[1].name .. ' ' .. hashes[1].hash .. ' ' .. tostring(world.kept[4])"), "1 world 20 nil");
    EXPECT_EQ(fixture.lua("return tostring(snapshots.compare(5, hashes))"), "nil");
    EXPECT_EQ(fixture.lua("local w, s = report.parts[1], report.parts[2] return report.step .. ' ' .. w.name .. ' ' .. w.hash .. ' ' .. w.remoteHash .. ' ' .. s.name .. ' ' .. tostring(s.hash)"), "5 world 20 999 score nil");
}

// Two players of a match that play in one app each take back a step of their own and end with the same state, and the states of the first go with its owner.
TEST_F(SnapshotsTest, KeepsTheStatesOfTwoSimulationsApart) {
    // clang-format off
    fixture.runLua(R"(
        left, right, owner = {x = 0}, {x = 0}, {}
        leftStates, rightStates = snapshots.newSnapshots({owner = owner}), snapshots.newSnapshots()
        leftStates:addTable('game', left)
        rightStates:addTable('game', right)
        leftStates:save(0)
        left.x = 5
        rightStates:save(0)
        right.x = 7
        rightStates:save(1)
        leftStates:restore(0)
        early = left.x .. ' ' .. right.x
        left.x = 7
        leftStates:save(1)
        same = tostring(leftStates:hash(1) == rightStates:hash(1)) .. ' ' .. tostring(rightStates:compare(1, leftStates:hashes(1)))
        owner = nil
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return early .. ' ' .. same .. ' ' .. tostring(snapshots.hasStep(0))"), "0 7 true nil false");
    // What a collected owner holds ends at the end of the frame.
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(leftStates:hasStep(1)) .. ' ' .. tostring(rightStates:hasStep(1))"), "false true");
}

TEST_F(SnapshotsTest, RefusesStatesThatARestoreCannotMakeAgain) {
    fixture.runLua("odd = snapshots.addTable('odd', {inner = {callback = print}})");
    EXPECT_NE(fixture.lua("snapshots.save(0)").find(R"(The state "odd" of the snapshots holds a value of the type function at "inner.callback".)"), std::string::npos);
    EXPECT_NE(fixture.lua("snapshots.restore(0)").find("The snapshots keep no state of the step 0."), std::string::npos);

    fixture.runLua("odd:disconnect() snapshots.addTable('objects', {item = setmetatable({}, {})})");
    EXPECT_NE(fixture.lua("snapshots.save(1)").find(R"(holds a table with a metatable at "item".)"), std::string::npos);
    EXPECT_NE(fixture.lua("snapshots.add('half', {save = function() return 1 end})").find(R"(The part "half" of the snapshots needs the methods "save" and "restore")"), std::string::npos);
}

TEST_F(SnapshotsTest, RollsBackTheTimersOfTheSchedulerOfASimulation) {
    // clang-format off
    fixture.runLua(R"(
        timer = require('haylen.timer')
        scheduler = timer.newScheduler()
        snapshots.add('timers', scheduler)
        fired = {}
        scheduler:after(0.25, function() fired[#fired + 1] = 'once' end)
        repeating = scheduler:every(0.1, function() fired[#fired + 1] = 'tick' end, {count = 2})
        snapshots.save(0)
        for _ = 1, 3 do scheduler:advance(0.1) end
        first = table.concat(fired, ' ')
        fired = {}
        snapshots.restore(0)
        active = repeating.active
        for _ = 1, 3 do scheduler:advance(0.1) end
        second = table.concat(fired, ' ')
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return first .. ', ' .. second .. ', ' .. tostring(active) .. ', ' .. scheduler.size"), "tick tick once, tick tick once, true, 0");
    EXPECT_NE(fixture.lua("snapshots.add('handle', timer.after(1, function() end))").find("a table of methods or an object that keeps its own states expected"), std::string::npos);
}

// The tweens of a scheduler write the fields of the state of the simulation by its steps, and a restore of both plays them again alike with their completion.
TEST_F(SnapshotsTest, RollsBackTheTweensOfTheSchedulerOfASimulation) {
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        scheduler = tween.newScheduler()
        state = {x = 0}
        snapshots.addTable('state', state)
        snapshots.add('tweens', scheduler)
        done = 0
        moving = scheduler:to(state, 1, {x = 8}, {onComplete = function() done = done + 1 end})
        snapshots.save(0)
        function play()
            local seen = {}
            for _ = 1, 4 do
                scheduler:advance(0.25)
                seen[#seen + 1] = string.format('%g', state.x)
            end
            return table.concat(seen, ' ')
        end
        first = play()
        snapshots.restore(0)
        active = moving.active
        second = play()
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return first .. ', ' .. second .. ', ' .. tostring(active) .. ', ' .. done .. ', ' .. scheduler.size"), "2 4 6 8, 2 4 6 8, true, 2, 0");
    EXPECT_NE(fixture.lua("scheduler:to(state, 1, {x = 1}, {tag = 'hud'})").find("Unknown option \"tag\"."), std::string::npos);
}

// A generator of the simulation draws the same numbers again after a rollback, and its state joins the hash of the step, so two machines that drew differently disagree.
TEST_F(SnapshotsTest, RollsBackTheRandomGeneratorsOfASimulation) {
    // clang-format off
    fixture.runLua(R"(
        local m = require('haylen.math')
        generator = m.random(7)
        snapshots.add('random', generator)
        snapshots.save(0)
        function draw()
            local seen = {}
            for _ = 1, 3 do seen[#seen + 1] = generator:integer(1, 1000) end
            return table.concat(seen, ' ')
        end
        first = draw()
        drawn = snapshots.save(1)
        snapshots.restore(0)
        second = draw()
        again = snapshots.save(1)
        generator:integer(1, 1000)
        apart = snapshots.save(1)
        simulating = tostring(snapshots.simulating())
        snapshots.setSimulating(true)
        simulating = simulating .. ' ' .. tostring(snapshots.simulating())
        snapshots.setSimulating(false)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return first == second"), "true");
    EXPECT_EQ(fixture.lua("return drawn == again and again ~= apart"), "true");
    EXPECT_EQ(fixture.lua("return simulating"), "false true");
}

TEST_F(SnapshotsTest, HoldsTheSoundsOfTheStepsThatPlayAgain) {
    // clang-format off
    fixture.runLua(R"(
        audio = require('haylen.audio')
        events = require('haylen.events')
        changes = {}
        events.on('resimulationChanged', function(changed) changes[#changes + 1] = tostring(changed.resimulating) end)
        sound = audio.newSound(string.pack('<hhh', 1, 2, 3), {format = 'int16', sampleRate = 8000, channels = 1})
        snapshots.setResimulating(true)
        held = audio.play(sound)
        holding = audio.holdingPlays()
        snapshots.setResimulating(false)
        played = audio.play(sound)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(held.active) .. ' ' .. tostring(holding) .. ' ' .. tostring(played.active) .. ' ' .. tostring(snapshots.resimulating())"), "false true true false");
    EXPECT_EQ(fixture.lua("return table.concat(changes, ' ')"), "true false");

    // An app holds the plays for a reason of its own, apart from the steps that play again.
    EXPECT_EQ(fixture.lua("audio.setHoldingPlays(true) local quiet = audio.play(sound) local holds = audio.holdingPlays() audio.setHoldingPlays(false) return tostring(quiet.active) .. ' ' .. tostring(holds) .. ' ' .. tostring(audio.holdingPlays()) .. ' ' .. tostring(audio.play(sound).active)"), "false true false true");
}

} // namespace haylen::lua::core
