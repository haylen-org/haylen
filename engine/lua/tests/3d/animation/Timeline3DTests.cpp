#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::animation3d {

// Runs the timelines of `haylen.animation3d` and their players from Lua on the headless engine, over a stage with a door whose animator opens it, a lamp and two cameras.
class Timeline3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            animation3d = require('haylen.animation3d')
            nodes3d = require('haylen.nodes3d')
            open = animation3d.newClip({name = 'open', tracks = {animation3d.newTrack({target = 'Hinge', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 0, 1, 0}})}})
            tree = nodes3d.tree(require('haylen.nodes').newWorld())
            stage = tree:add({name = 'Stage', children = {{name = 'Door', children = {{name = 'Hinge'}}}, {name = 'Lamp'}, {name = 'Cameras', children = {{name = 'Wide'}, {name = 'Close'}}}}})
            animator = animation3d.animator(stage:find('Door'):addComponent('animator3d'))
            animator:addClip(open)
            entrance = animation3d.newTimeline({
                name = 'entrance', duration = 4,
                clips = {{node = 'Door', segments = {{start = 0, duration = 2, clip = 'open', speed = 0.5}}}},
                cameras = {{time = 0, node = 'Cameras/Wide'}, {time = 2.5, node = 'Cameras/Close'}},
                events = {{time = 1, name = 'knock', data = {loud = true}}, {time = 3.5, name = 'bell'}},
                properties = {
                    {node = 'Lamp', property = 'position', keys = {{time = 0, value = {0, 0, 0}}, {time = 2, value = {2, 0, 0}, ease = 'linear'}}},
                    {node = 'Lamp', property = 'visible', keys = {{time = 0, value = false}, {time = 3, value = true}}},
                },
            })
        )");
        // clang-format on
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // clang-format off
    test::LuaFixture fixture{{{"content/scenes/entrance.timeline", R"({"name": "file", "duration": 2, "properties": [{"node": "Lamp", "property": "scale", "keys": [{"time": 0, "value": [1, 1, 1]}, {"time": 2, "value": [3, 3, 3]}]}]})"}}};
    // clang-format on
};

// A player shows the sequence at its time, reports the events it passes to owned listeners and moves to a time without them.
TEST_F(Timeline3DTest, PlaysASequenceOverTheNodesOfItsRoot) {
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        player = animation3d.newTimelinePlayer(entrance, stage)
        player:on('event', function(event) heard[#heard + 1] = event.name .. (event.data and event.data.loud and '!' or '') end)
        player:on('complete', function(event) heard[#heard + 1] = 'complete ' .. event.name end)
    )");
    // clang-format on
    EXPECT_EQ(lua("return entrance.name .. ' ' .. entrance.duration .. ' ' .. player.camera.name .. ' ' .. tostring(stage:find('Lamp').visible) .. ' ' .. animator.clip .. ' ' .. tostring(animator.paused)"), "entrance 4.0 Wide false open true");
    EXPECT_EQ(lua("player:update(1) return string.format('%.2f %.2f %s', stage:find('Lamp').x, animator.time, table.concat(heard, ' '))"), "1.00 0.50 knock!");
    EXPECT_EQ(lua("player.time = 3 return string.format('%.2f %s %s %d', stage:find('Lamp').x, player.camera.name, tostring(stage:find('Lamp').visible), #heard)"), "2.00 Close true 1");
    EXPECT_EQ(lua("player:update(2) return table.concat(heard, ' ') .. ' ' .. tostring(player.finished)"), "knock! bell complete entrance true");
    EXPECT_EQ(lua("player:play() return player.time .. ' ' .. tostring(player.paused) .. ' ' .. player.timeline.name .. ' ' .. player.root.name"), "0.0 false entrance Stage");
    EXPECT_EQ(lua("player:stop() return tostring(player.paused) .. ' ' .. player.loop .. ' ' .. player.speed"), "true once 1.0");
}

// The cuts reach their listeners with the camera, and two segments that overlap crossfade by the curve that the second one names.
TEST_F(Timeline3DTest, ReportsItsCutsAndCrossfadesOverlaps) {
    // clang-format off
    fixture.runLua(R"(
        cuts = {}
        player = animation3d.newTimelinePlayer(entrance, stage)
        player:on('cameraCut', function(cut) cuts[#cuts + 1] = string.format('%s %s %.1f', cut.name, cut.camera.name, cut.time) end)
        player:update(3)
        player.time = 1
    )");
    // clang-format on
    EXPECT_EQ(lua("return table.concat(cuts, ', ')"), "entrance Close 3.0, entrance Wide 1.0");

    fixture.runLua("animator:addClip(open:renamed('again')) player = animation3d.newTimelinePlayer(animation3d.newTimeline({duration = 2, clips = {{node = 'Door', segments = {{start = 0, duration = 1, clip = 'open'}, {start = 0.5, duration = 1, clip = 'again', ease = 'sineInOut'}}}}}), stage, {time = 0.75})");
    EXPECT_EQ(lua("return animator.clip .. ' ' .. tostring(animator.crossfading)"), "again true");
}

// A tool reads the entries of a sequence, changes them and makes a new sequence of them, while the first one stays as it was.
TEST_F(Timeline3DTest, ListsItsEntriesInTheFormThatMakesThem) {
    // clang-format off
    EXPECT_EQ(lua(R"(
        local properties = entrance.properties
        properties[1].keys[2].value[1] = 5
        copy = animation3d.newTimeline({name = 'copy', duration = 4, clips = entrance.clips, cameras = entrance.cameras, sounds = entrance.sounds, events = entrance.events, properties = properties})
        local segment, key = copy.clips[1].segments[1], copy.properties[1].keys[2]
        return table.concat({copy.clips[1].node, segment.clip, segment.speed, segment.ease, copy.cameras[2].node, #copy.sounds, copy.events[1].name, tostring(copy.events[1].data.loud), copy.properties[2].property, copy.properties[2].keys[2].interpolation, key.value[1], entrance.properties[1].keys[2].value[1]}, ' ')
    )"), "Door open 0.5 linear Cameras/Close 0 knock true visible step 5 2");
    EXPECT_EQ(lua(R"(
        local lit = animation3d.newTimeline({duration = 2, sounds = {{start = 0, duration = 1, node = 'Lamp', sound = 'hum.ogg', offset = 0.5}, {start = 1, duration = 1, node = 'Lamp'}}, properties = {{node = 'Lamp', property = 'light3d.intensity', keys = {{time = 0, value = 3}}}}})
        return lit.sounds[1].sound .. ' ' .. lit.sounds[1].offset .. ' ' .. tostring(lit.sounds[2].sound) .. ' ' .. lit.properties[1].property .. ' ' .. lit.properties[1].keys[1].value
    )"), "hum.ogg 0.5 nil light3d.intensity 3");
    // clang-format on
}

// An editor replaces a sequence that plays with one it changed, which the player follows at its time, and a description that the player cannot play leaves the sequence as it was.
TEST_F(Timeline3DTest, ReplacesASequenceUnderItsPlayer) {
    // clang-format off
    fixture.runLua(R"(
        cuts = {}
        player = animation3d.newTimelinePlayer(entrance, stage)
        player:on('cameraCut', function(cut) cuts[#cuts + 1] = cut.camera and cut.camera.name or 'none' end)
        player:update(1)
        entrance:replace({name = 'edited', duration = 2, cameras = {{time = 0, node = 'Cameras/Close'}}, properties = {{node = 'Lamp', property = 'position', keys = {{time = 0, value = {0, 3, 0}}}}}})
    )");
    // clang-format on
    EXPECT_EQ(lua("return string.format('%s %.1f %.1f %.1f %s', player.timeline.name, entrance.duration, player.time, stage:find('Lamp').y, table.concat(cuts, ' '))"), "edited 2.0 1.0 3.0 Close");
    EXPECT_NE(lua("entrance:replace({duration = 2, cameras = {{time = 0, node = 'Gone'}}})").find("\"Gone\""), std::string::npos);
    EXPECT_NE(lua("entrance:replace({duration = 2, scenes = {}})").find("\"timeline:replace\""), std::string::npos);
    EXPECT_EQ(lua("return entrance.name"), "edited");
}

// A sequence loads from a `.timeline` file of the package, and the options of a player take effect.
TEST_F(Timeline3DTest, LoadsASequenceFromItsFile) {
    EXPECT_EQ(lua("local t = animation3d.newTimeline('scenes/entrance.timeline') return t.name .. ' ' .. t.duration"), "file 2.0");
    EXPECT_EQ(lua("local p = animation3d.newTimelinePlayer(animation3d.newTimeline('scenes/entrance.timeline'), stage, {time = 1, loop = 'loop', speed = 2, paused = true}) return string.format('%.2f %s %s %.1f', stage:find('Lamp').scale.x, p.loop, tostring(p.camera), p.speed)"), "2.00 loop nil 2.0");
}

// Descriptions, players and options that cannot work fail with sentences.
TEST_F(Timeline3DTest, RefusesWhatItCannotPlay) {
    EXPECT_NE(lua("animation3d.newTimeline({duration = 2, scenes = {}})").find("\"scenes\""), std::string::npos);
    EXPECT_NE(lua("animation3d.newTimelinePlayer(animation3d.newTimeline({duration = 2, cameras = {{time = 0, node = 'Top'}}}), stage)").find("names the node \"Top\", which \"Stage\" lacks under it."), std::string::npos);
    EXPECT_NE(lua("animation3d.newTimelinePlayer(entrance, stage, {rewind = true})").find("Unknown option \"rewind\"."), std::string::npos);
    EXPECT_NE(lua("animation3d.newTimelinePlayer(entrance, stage).time = 9").find("from 0 to"), std::string::npos);
    EXPECT_NE(lua("animation3d.newTimelinePlayer(entrance, stage):on('frame', function() end)").find("frame"), std::string::npos);
}

} // namespace haylen::lua::animation3d
