#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"
#include "support/SkeletonFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::animation {

class StateGraphTest : public ::testing::Test {
  protected:
    // clang-format off
    static constexpr const char* kGraph = R"json({
        "parameters": {"speed": 0, "grounded": true, "attack": "trigger", "facing": [0, 1]},
        "initial": "idle",
        "states": {
            "idle": {"by": "facing", "points": [{"clip": "idleDown", "at": [0, 1]}, {"clip": "idleUp", "at": [0, -1]}, {"clip": "idleLeft", "at": [-1, 0]}, {"clip": "idleRight", "at": [1, 0]}]},
            "run": {"by": "facing", "points": [{"clip": "runDown", "at": [0, 1]}, {"clip": "runUp", "at": [0, -1]}, {"clip": "runLeft", "at": [-1, 0]}, {"clip": "runRight", "at": [1, 0]}]},
            "slash": {"clip": "slash"},
            "fall": {"clip": "fall"}
        },
        "transitions": [
            {"from": "any", "to": "fall", "when": "not grounded"},
            {"from": "fall", "to": "idle", "when": "grounded"},
            {"from": "any", "to": "slash", "when": "attack and grounded"},
            {"from": "slash", "to": "idle", "exitShare": 1},
            {"from": "idle", "to": "run", "when": "speed > 0.1"},
            {"from": "run", "to": "idle", "when": "speed <= 0.1 or (facing.x == 0 and facing.y == 0)"}
        ]
    })json";

    // A sprite animator with every clip of the graph, the slash once and the others looping, in the global `animator`.
    static constexpr const char* kSpriteAnimator = R"(
        animation = require('haylen.animation')
        animation2d = require('haylen.animation2d')
        local graphics2d = require('haylen.graphics2d')
        local sheet = require('haylen.assets').texture('hero.png')
        animator = animation2d.newSpriteAnimator(graphics2d.newSprite(sheet))
        for _, name in ipairs({'idleDown', 'idleUp', 'idleLeft', 'idleRight', 'runDown', 'runUp', 'runLeft', 'runRight', 'fall'}) do
            animator:add(name, animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16}))
        end
        animator:add('slash', animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16, loop = 'once'}))
    )";
    // clang-format on

    [[nodiscard]] static test::LuaFixture makeFixture() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 16, 0xFFFFFFFFU);
        return test::LuaFixture({{"content/hero.png", std::string(image.begin(), image.end())}, {"content/hero.animgraph", kGraph}});
    }
};

TEST_F(StateGraphTest, MovesBetweenStatesByConditionsTriggersAndExitTimes) {
    test::LuaFixture fixture = makeFixture();
    fixture.runLua(kSpriteAnimator);
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        player = animation.newStateGraph('hero.animgraph'):newPlayer(animator)
        local changes = {}
        player:on('stateChanged', function(event) changes[#changes + 1] = event.from .. '>' .. event.to end, {owner = player})
        local trail = {}
        local function note() trail[#trail + 1] = player.state .. ':' .. player.clip end
        note()
        player:set('speed', 1)
        player:update(0.016)
        note()
        player:trigger('attack')
        player:update(0.016)
        player:update(0.016)
        note()
        animator:update(0.2)
        player:update(0.016)
        note()
        animator:update(0.3)
        player:update(0.016)
        note()
        player:update(0.016)
        note()
        player:set('grounded', false)
        player:update(0.016)
        player:update(0.016)
        note()
        return table.concat(trail, ' ') .. ' ' .. table.concat(changes, ',') .. ' ' .. animator.current
    )"), "idle:idleDown run:runDown slash:slash slash:slash idle:idleDown run:runDown fall:fall idle>run,run>slash,slash>idle,idle>run,run>fall fall");
    // clang-format on
    EXPECT_EQ(fixture.lua("player:set('attack', true) return tostring(player:get('attack'))"), "false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(player.trigger, player, 'speed') return message:match('The parameter.*')"), "The parameter \"speed\" is a number, not a trigger.");
}

TEST_F(StateGraphTest, TurnsTheBlendSpaceWithHysteresisAndKeepsTheShareOfThePass) {
    test::LuaFixture fixture = makeFixture();
    fixture.runLua(kSpriteAnimator);
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        player = animation.newStateGraph('hero.animgraph'):newPlayer(animator)
        player:set('facing', {1, 0})
        player:update(0)
        local trail = {player.clip}
        animator:update(0.25)
        player:set('facing', {1, 1.1})
        player:update(0)
        trail[#trail + 1] = player.clip
        player:set('facing', {1, 2})
        player:update(0)
        trail[#trail + 1] = player.clip .. '@' .. animator.frame
        player:set('facing', {0, 0})
        player:set('speed', 1)
        player:update(0)
        trail[#trail + 1] = player.clip
        return table.concat(trail, ' ')
    )"), "idleRight idleRight idleDown@3 runDown");
    // clang-format on
}

TEST_F(StateGraphTest, PlaysOnEveryKindOfAnimationObject) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 96, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/hero.json", test::SkeletonFiles::kAtlas}, {"content/hero.png", std::string(image.begin(), image.end())}, {"content/hero.skeleton2d", test::SkeletonFiles::kSkeleton}});
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local animation = require('haylen.animation')
        local animation2d = require('haylen.animation2d')
        local assets = require('haylen.assets')
        local graph = animation.newStateGraph({initial = 'wave', parameters = {lifting = false}, states = {wave = {clip = 'wave'}, lift = {clip = 'lift'}}, transitions = {{from = 'wave', to = 'lift', when = 'lifting', fade = 0.25}}})
        local world = require('haylen.nodes').newWorld()
        local hero = require('haylen.nodes2d').tree(world):add({name = 'Hero'})
        local animator = animation2d.animator(hero:addComponent('animator2d'))
        animator.skeleton = assets.load('hero.skeleton2d')
        local player = graph:newPlayer(animator)
        local before = animator.clip
        player:set('lifting', true)
        player:update(0)
        local sheet = assets.texture('hero.png')
        local strip = animation2d.fromGrid(sheet, {frameWidth = 16, frameHeight = 16})
        local batch = animation2d.newAnimatedBatch(sheet, {wave = strip, lift = strip})
        batch:add({animation = 'wave'})
        batch:add({animation = 'wave'})
        local member = graph:newPlayer(batch, {sprite = 2})
        member:set('lifting', true)
        member:update(0)
        local ok, message = pcall(graph.newPlayer, graph, {})
        return before .. ' ' .. animator.clip .. ' ' .. batch:animation(1) .. ' ' .. batch:animation(2) .. ' ' .. message:match('A state graph.*')
    )"), "wave lift wave lift A state graph plays on a sprite animator, an animated batch, a 2D animator or a 3D animator.");
    // clang-format on
}

TEST_F(StateGraphTest, ExplainsBadDescriptionsAndParameters) {
    test::LuaFixture fixture = makeFixture();
    fixture.runLua(kSpriteAnimator);
    fixture.runLua("player = animation.newStateGraph('hero.animgraph'):newPlayer(animator)");
    EXPECT_EQ(fixture.lua("local graph = animation.newStateGraph('hero.animgraph') return #graph.states .. ' ' .. graph.parameters.attack"), "4 trigger");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(player.set, player, 'height', 2) return message:match('The state graph.*')"), "The state graph has no parameter \"height\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(player.enter, player, 'swim') return message:match('The state graph.*')"), "The state graph has no state \"swim\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation.newStateGraph, {states = {a = {clip = 'a'}}, transitions = {{to = 'b'}}}) return message:match('The key.*')"), "The key \"transitions[0].to\" of the table of \"animation.newStateGraph\" names no state or machine of the graph.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation.newStateGraph, {states = {a = {clip = 'a'}}, transitions = {{from = 'b', to = 'a'}}}) return message:match('The key.*')"), "The key \"transitions[0].from\" of the table of \"animation.newStateGraph\" names no state or machine of the graph.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation.newStateGraph, {parameters = {v = {0, 0}}, states = {a = {clip = 'a'}}, transitions = {{to = 'a', when = 'v > 1'}}}) return message:match('The key.*')"), "The key \"transitions[0].when\" of the table of \"animation.newStateGraph\" reads the vector \"v\" without \".x\" or \".y\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation.newStateGraph, {parameters = {n = 0}, states = {a = {clip = 'a'}}, transitions = {{to = 'a', when = '(n > 1'}}}) return message:match('The key.*')"), "The key \"transitions[0].when\" of the table of \"animation.newStateGraph\" misses a closing parenthesis.");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation.newStateGraph, {parameters = {n = 'fast'}, states = {a = {clip = 'a'}}}) return message:match('The key.*')"), "The key \"parameters.n\" of the table of \"animation.newStateGraph\" needs a number, a boolean, \"trigger\" or a vector of two numbers, not \"fast\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(animation.newStateGraph, {states = {a = {clip = 'a'}}, speed = 1}) return message:match('The table.*')"), "The table of \"animation.newStateGraph\" has the unknown key \"speed\". It takes \"parameters\", \"trees\", \"states\", \"transitions\" or \"initial\".");
}

// A changed file of a graph reloads into the players that play it, as every asset reloads in development.
TEST_F(StateGraphTest, ReloadsAChangedFileIntoThePlayersOfItsGraph) {
    test::LuaFixture fixture = makeFixture();
    fixture.runLua(kSpriteAnimator);
    // clang-format off
    fixture.runLua(R"(
        player = animation.newStateGraph('hero.animgraph'):newPlayer(animator)
        changes = {}
        player:on('stateChanged', function(event) changes[#changes + 1] = event.from .. '>' .. event.to end, {owner = player})
        player:set('speed', 1)
        player:update(0.1)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat(changes, ', ')"), "idle>run");
    fixture.runLua("changes = {}");
    haylen::assets::Manager& assets = fixture.engine().getAssets();

    // The state that plays stays with the clip that the file names now, and the speed keeps its value.
    fixture.package().setFile("content/hero.animgraph", test::TestFiles::bytes(R"({"parameters": {"speed": 0}, "initial": "idle", "states": {"idle": {"clip": "idleUp"}, "run": {"clip": "runLeft"}}})"));
    EXPECT_EQ(assets.reload("hero.animgraph"), (haylen::assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(fixture.lua("return player.state .. ' ' .. player.clip .. ' ' .. animator.current .. ' ' .. player:get('speed') .. ' ' .. #changes"), "run runLeft runLeft 1.0 0");

    // A file without the state enters the initial state.
    fixture.package().setFile("content/hero.animgraph", test::TestFiles::bytes(R"({"parameters": {"speed": 0}, "initial": "idle", "states": {"idle": {"clip": "idleUp"}}})"));
    EXPECT_EQ(assets.reload("hero.animgraph"), (haylen::assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(fixture.lua("return player.state .. ' ' .. player.clip .. ' ' .. table.concat(changes, ', ')"), "idle idleUp run>idle");

    // A file that names a clip that the animator lacks fails, and the players keep the graph they play.
    fixture.package().setFile("content/hero.animgraph", test::TestFiles::bytes(R"({"states": {"idle": {"clip": "swim"}}})"));
    EXPECT_THROW(static_cast<void>(assets.reload("hero.animgraph")), std::invalid_argument);
    EXPECT_EQ(fixture.lua("return player.clip .. ' ' .. #animation.newStateGraph('hero.animgraph').states"), "idleUp 1");
}

// A source of parameters of Lua runs once at the start of every update, before the update reads a parameter, until its connection ends.
TEST_F(StateGraphTest, RunsTheSourcesOfParametersOfLuaOncePerUpdate) {
    test::LuaFixture fixture = makeFixture();
    fixture.runLua(kSpriteAnimator);
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        player = animation.newStateGraph({parameters = {tired = false}, states = {idle = {clip = 'idleDown'}, rest = {clip = 'fall'}}, transitions = {{from = 'idle', to = 'rest', when = 'tired'}, {from = 'rest', to = 'idle', when = 'not tired'}}}):newPlayer(animator)
        stamina = 1
        calls = 0
        source = player:on('update', function(seconds)
            calls = calls + 1
            stamina = stamina - seconds
            player:set('tired', stamina < 0.5)
        end, {owner = player})
        player:update(0.25)
        local first = player.state
        player:update(0.5)
        local second = player.state
        source:disconnect()
        stamina = 1
        player:update(0.25)
        return first .. ' ' .. second .. ' ' .. player.state .. ' ' .. calls
    )"), "idle rest rest 2");
    // clang-format on
    EXPECT_EQ(fixture.lua("local ok, message = pcall(player.on, player, 'tick', function() end) return message:match('The .*')"), "The state graph player has no event \"tick\". Its events are \"stateChanged\" and \"update\".");
    EXPECT_NE(fixture.lua("player:on('update', function() error('The source failed.') end, {owner = player}) player:update(0.1)").find("The source failed."), std::string::npos);
}

TEST_F(StateGraphTest, TravelsToAStateAndRefusesTreesOnASpriteAnimator) {
    test::LuaFixture fixture = makeFixture();
    fixture.runLua(kSpriteAnimator);
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        player = animation.newStateGraph('hero.animgraph'):newPlayer(animator)
        player:travel('slash')
        local before = tostring(player.traveling)
        player:update(0.1)
        return before .. ' ' .. player.state .. ' ' .. tostring(player.traveling)
    )"), "true slash false");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(player.travel, player, 'swim') return message:match('The state graph.*')"), "The state graph has no state \"swim\".");
    EXPECT_EQ(fixture.lua(R"(
        local graph = animation.newStateGraph({parameters = {lean = 0}, states = {a = {tree = {node = 'blend2', inputs = {'fall', 'slash'}, by = 'lean'}}}})
        local ok, message = pcall(graph.newPlayer, graph, animator)
        return message:match('The state.*')
    )"), "The state \"a\" plays a blend tree, which its target cannot blend, since it shows one clip at a time. Play the tree on a 2D or a 3D animator.");
    // clang-format on
}

} // namespace haylen::lua::animation
